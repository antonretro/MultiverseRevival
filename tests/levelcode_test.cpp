// Level share code checks.
// Run: build/mvr_levelcode_tests <game data folder> [more folders]   (each needs Resources/Map)
// 1. Every level (.sfmb_map and .map) -> writer bytes -> MVR1 and MVR2 code -> decode gives the same bytes.
// 2. Bad codes (empty, wrong prefix, unknown version, bad characters, truncated, bad checksum, appended junk, random
//    damage) give an error text, never a crash; a damaged code never decodes to a different level.
// Prints the code lengths (characters) so the typical size is known.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>
#include "engine/assets/Codec.h"
#include "engine/assets/Level.h"
#include "engine/assets/LevelWriter.h"
#include "game/levels/LevelCode.h"

namespace fs = std::filesystem;
using namespace mvr;

static int failures = 0;
static void check(bool ok, const std::string& what) {
    if (!ok) {
        ++failures;
        if (failures < 30) std::printf("FAIL %s\n", what.c_str());
    }
}

static char pickChar(int r) {
    static const char a[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    return a[r % 64];
}

static void stats(const char* label, std::vector<size_t> v) {
    if (v.empty()) return;
    std::sort(v.begin(), v.end());
    std::printf("%s: min %zu, median %zu, p90 %zu, max %zu chars (%zu levels)\n", label, v.front(), v[v.size() / 2],
                v[v.size() * 9 / 10], v.back(), v.size());
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::printf("usage: mvr_levelcode_tests <game data folder> [more folders]\n");
        return 2;
    }
    // Fixed cases that need no data.
    check(!decodeLevelCode("").ok, "empty");
    check(!decodeLevelCode("   \n ").ok, "blank");
    check(!decodeLevelCode("hello world").ok, "words");
    check(!decodeLevelCode("MVR1-").ok, "prefix only");
    check(!decodeLevelCode("MVR1-AAAA").ok, "too short");
    check(!decodeLevelCode("MVR9-AAAAAAAAAAAAAAAA").ok, "future version");
    check(decodeLevelCode("MVR9-AAAAAAAAAAAAAAAA").error.find("newer") != std::string::npos, "future version text");
    check(!decodeLevelCode("XYZ1-AAAAAAAAAAAAAAAA").ok, "wrong prefix");
    check(!decodeLevelCode("MVR1-AAAA AAAA!AAAAAAAA").ok, "bad char");
    check(!decodeLevelCode(std::string(5000, 'A')).ok, "long garbage");
    check(!decodeLevelCode("MVR1-" + std::string(100000, 'A')).ok, "long zeros");
    check(!decodeLevelCode(std::string(9u << 20, 'A')).ok, "far too long");
    check(!decodeLevelCode("MVR1-AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA").error.empty(), "error text");

    std::vector<size_t> len1, len2;
    int levels = 0, orig = 0, origSame = 0, smaller = 0, fuzzed = 0, fuzzErrors = 0;
    std::srand(1234);
    for (int a = 1; a < argc; ++a) {
        const fs::path maps = fs::path(argv[a]) / "Resources" / "Map";
        if (!fs::exists(maps)) continue;
        for (const auto& e : fs::recursive_directory_iterator(maps)) {
            if (!e.is_regular_file()) continue;
            const std::string ext = e.path().extension().string();
            if (ext != ".sfmb_map" && ext != ".map") continue;
            const std::string path = e.path().string();
            Level lv;
            try { lv = loadLevel(path); } catch (const std::exception&) { continue; }
            ++levels;
            if (levels == 1) {  // an upload carries the uploader's name, never the file's ("Nintendo" showed online)
                std::string up, err;
                const bool made = levelFileToCode(path, up, err, kLatestLevelCodeVersion, "ProfileName");
                const DecodedLevelCode d = decodeLevelCode(up);
                check(made && d.ok && d.info.creator == "ProfileName", "upload code says the profile name as Creator " + path);
            }
            const std::vector<uint8_t> bytes = encodeBJson(levelToJson(lv));
            if (ext == ".sfmb_map") {
                ++orig;
                if (codec::readFile(path) == bytes) ++origSame;
            }
            std::string c1, c2;
            for (int v = 1; v <= 2; ++v) {
                const std::string code = encodeLevelCode(bytes, v);
                check(!code.empty() && code.rfind("MVR" + std::to_string(v) + "-", 0) == 0, "encode v" + std::to_string(v) + " " + path);
                const DecodedLevelCode d = decodeLevelCode(code);
                check(d.ok, "decode v" + std::to_string(v) + " " + path + ": " + d.error);
                check(d.ok && d.file == bytes, "bytes differ v" + std::to_string(v) + " " + path);
                check(d.ok && d.version == v, "version " + path);
                check(d.ok && d.info.pagesW == lv.widthTiles / 16 && d.info.pagesH == lv.heightTiles / 16 && d.info.title == lv.title,
                      "info " + path);
                // Wrapped with spaces and line breaks (a chat does that), still the same level.
                std::string wrapped;
                for (size_t i = 0; i < code.size(); ++i) { wrapped += code[i]; if (i % 60 == 59) wrapped += (i % 120 == 59 ? "\r\n" : " "); }
                const DecodedLevelCode w = decodeLevelCode("  " + wrapped + "\n");
                check(w.ok && w.file == bytes, "wrapped " + path);
                (v == 1 ? c1 : c2) = code;
            }
            len1.push_back(c1.size());
            len2.push_back(c2.size());
            if (c2.size() < c1.size()) ++smaller;

            // A few damaged copies of every 7th level's code.
            if (levels % 7 == 0) {
                const std::string& code = c2;
                std::vector<std::string> bad;
                bad.push_back(code.substr(0, code.size() / 2));                       // cut in half
                bad.push_back(code.substr(0, code.size() - 3));                       // last chars missing
                bad.push_back(code.substr(0, 9));                                     // almost nothing
                bad.push_back("MVR1" + code.substr(4));                               // other version, same body
                bad.push_back("mvx" + code.substr(3));                                // wrong prefix
                bad.push_back(code + "AAAA");                                         // junk appended
                bad.push_back(code + "!");                                            // bad character at the end
                std::string crc = code;
                crc[5] = crc[5] == 'A' ? 'B' : 'A';                                   // checksum byte changed
                bad.push_back(crc);
                for (const std::string& b : bad) {
                    const DecodedLevelCode d = decodeLevelCode(b);
                    check(!d.ok && !d.error.empty(), "bad code accepted for " + path);
                }
                for (int k = 0; k < 12; ++k) {
                    std::string m = code;
                    const size_t at = 5 + static_cast<size_t>(std::rand()) % (m.size() - 5);
                    m[at] = pickChar(std::rand());
                    const DecodedLevelCode d = decodeLevelCode(m);
                    ++fuzzed;
                    if (!d.ok) { ++fuzzErrors; check(!d.error.empty(), "fuzz error text"); }
                    else check(d.file == bytes, "damaged code decoded to a different level " + path);
                }
            }
        }
    }
    check(levels > 0, "no levels found");
    stats("MVR1 (file bytes, deflate)", len1);
    stats("MVR2 (tiles raw, deflate)", len2);
    std::printf("levels %d, MVR2 shorter in %d; .sfmb_map files: %d, byte-identical to writer output: %d\n", levels, smaller, orig, origSame);
    std::printf("damage tests: %d random edits, %d refused, rest decoded to the identical level\n", fuzzed, fuzzErrors);
    if (failures) { std::printf("%d FAILURES\n", failures); return 1; }
    std::printf("levelcode tests passed\n");
    return 0;
}
