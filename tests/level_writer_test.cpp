// Level writer checks against the original files.
// Run: build/mvr_level_writer_tests <game data folder>   (e.g. the Demo 2.1 folder; needs Resources/Map)
// 1. Every .sfmb_map re-encodes byte-for-byte from its own parsed MessagePack (proves the encoder matches).
// 2. Every level (.sfmb_map and .map) saved with saveLevel loads back with identical tiles and fields.
#include <cstdio>
#include <filesystem>
#include <string>
#include "engine/assets/Codec.h"
#include "engine/assets/Level.h"
#include "engine/assets/LevelWriter.h"

namespace fs = std::filesystem;
using namespace mvr;

int main(int argc, char** argv) {
    if (argc < 2) {
        std::printf("usage: mvr_level_writer_tests <game data folder> [more folders]\n");
        return 2;
    }
    int failures = 0, exact = 0, roundTrips = 0;
    // The LAN reader has no backing file. Invalid dimensions, runs and oversized compressed data must fail in memory.
    auto rejects = [&](const nlohmann::json& stage) {
        const std::string text = stage.dump();
        try {
            loadLevelBytes(std::vector<uint8_t>(text.begin(), text.end()), "LAN/stage.map");
            ++failures;
            std::printf("FAIL accepted malformed stage bytes\n");
        } catch (const std::runtime_error&) {}
    };
    rejects({{"MaxPage", -1}, {"TileData", "1x0,1x0"}});
    rejects({{"MaxPage", 1}, {"TileData", "256x0,1x1"}});
    rejects({{"MaxPage", 1}, {"TileData", codec::base64Encode(codec::zlibDeflate(std::vector<uint8_t>(513, 0)))}});
    const fs::path tmp = fs::temp_directory_path() / "mvr_level_writer_test.sfmb_map";
    for (int a = 1; a < argc; ++a) {
        const fs::path maps = fs::path(argv[a]) / "Resources" / "Map";
        if (!fs::exists(maps)) continue;
        for (const auto& e : fs::recursive_directory_iterator(maps)) {
            if (!e.is_regular_file()) continue;
            const std::string ext = e.path().extension().string();
            if (ext != ".sfmb_map" && ext != ".map") continue;
            const std::string path = e.path().string();
            Level lv;
            try { lv = loadLevel(path); } catch (const std::exception&) { continue; }  // unreadable originals are the loader's test

            if (ext == ".sfmb_map") {
                const auto original = codec::readFile(path);
                const auto payload = codec::bJsonPayload(original);
                const auto again = encodeMsgPack(nlohmann::json::from_msgpack(payload));
                if (again == payload) ++exact;
                else {
                    ++failures;
                    size_t i = 0;
                    while (i < again.size() && i < payload.size() && again[i] == payload[i]) ++i;
                    std::printf("FAIL re-encode differs at byte %zu (%zu vs %zu bytes): %s\n", i, again.size(), payload.size(), path.c_str());
                }
            }

            try {
                saveLevel(lv, tmp.string());
                const Level back = loadLevel(tmp.string());
                bool ok = back.tiles == lv.tiles && back.widthTiles == lv.widthTiles && back.heightTiles == lv.heightTiles &&
                          back.objects.size() == lv.objects.size() && back.title == lv.title && back.theme == lv.theme;
                nlohmann::json a1 = back.raw, b1 = lv.raw;
                // Fields the writer sets on purpose: tiles, version, and the page counts (old files may omit them).
                for (auto* j : {&a1, &b1})
                    for (const char* k : {"TileData", "Version", "MaxPage", "MaxVerticalPage"}) j->erase(k);
                // Keys the writer always adds (like the original editor): ignore when the original lacked them, and
                // treat an empty list and null alike.
                for (auto it = a1.begin(); it != a1.end();) {
                    if (!b1.contains(it.key())) it = a1.erase(it);
                    else ++it;
                }
                for (auto it = b1.begin(); it != b1.end(); ++it)
                    if (it->is_array() && it->empty() && a1.contains(it.key()) && a1[it.key()].is_null()) a1[it.key()] = *it;
                if (failures < 3) {
                    if (!ok) std::printf("  tiles %d, size %d, objects %d, title %d, theme %d\n", back.tiles == lv.tiles,
                                         back.widthTiles == lv.widthTiles && back.heightTiles == lv.heightTiles,
                                         back.objects.size() == lv.objects.size(), back.title == lv.title, back.theme == lv.theme);
                    for (auto it = b1.begin(); it != b1.end(); ++it)
                        if (!a1.contains(it.key()) || a1[it.key()] != it.value())
                            std::printf("  field %s: %.80s -> %.80s\n", it.key().c_str(), it.value().dump().c_str(),
                                        a1.contains(it.key()) ? a1[it.key()].dump().c_str() : "(missing)");
                }
                ok = ok && a1 == b1;
                if (ok) ++roundTrips;
                else { ++failures; std::printf("FAIL round trip: %s\n", path.c_str()); }
            } catch (const std::exception& ex) {
                ++failures;
                std::printf("FAIL save/load %s: %s\n", path.c_str(), ex.what());
            }
        }
    }
    fs::remove(tmp);
    std::printf("%d byte-exact re-encodes, %d save/load round trips, %d failures\n", exact, roundTrips, failures);
    if (failures == 0) std::printf("all passed\n");
    return failures == 0 ? 0 : 1;
}
