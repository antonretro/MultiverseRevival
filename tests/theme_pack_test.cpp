// Theme packs, Beta 7 step 1 (game/packs/ThemePack.h, docs/BETA7_MODULAR_PLAN.md): pack.json parsing and the ThemePacks
// folder scan - folder packs, .pak packs (stored + zlib entries, written here in the MVRPACK1 layout of tools/make_pack.py),
// old Data/Styles packs, broken files, newer-game packs, unknown features, duplicates and missing requirements.
// build/mvr_theme_pack_tests
#include <miniz.h>

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "game/packs/ThemePack.h"

namespace fs = std::filesystem;
using namespace mvr::packs;

static int failures = 0;
#define CHECK(c, what) do { if (!(c)) { std::printf("FAIL: %s\n", what); ++failures; } } while (0)

static void writeFile(const fs::path& p, const std::string& text) {
    fs::create_directories(p.parent_path());
    std::ofstream f(p, std::ios::binary | std::ios::trunc);
    f.write(text.data(), static_cast<std::streamsize>(text.size()));
}

static void put(std::string& s, uint64_t v, int n) {
    for (int i = 0; i < n; ++i) s.push_back(static_cast<char>((v >> (8 * i)) & 0xFF));
}

// A pak in the make_pack.py layout: (some leading bytes), blobs, index, footer. `zip` entries are zlib-compressed.
static void writePak(const fs::path& p, const std::vector<std::pair<std::string, std::string>>& files, bool zipAll = false) {
    std::string out = "lead";  // an exe or empty-addon.bin comes first in real paks: offsets are from the pack start
    const uint64_t start = out.size();
    std::string index;
    put(index, files.size(), 4);
    for (const auto& [path, data] : files) {
        std::string blob = data;
        uint8_t method = 0;
        if (zipAll) {
            mz_ulong n = mz_compressBound(static_cast<mz_ulong>(data.size()));
            std::vector<unsigned char> buf(n);
            mz_compress(buf.data(), &n, reinterpret_cast<const unsigned char*>(data.data()), static_cast<mz_ulong>(data.size()));
            blob.assign(reinterpret_cast<const char*>(buf.data()), n);
            method = 1;
        }
        const uint64_t off = out.size() - start;
        out += blob;
        put(index, path.size(), 2);
        index += path;
        put(index, off, 8);
        put(index, blob.size(), 8);
        put(index, data.size(), 8);
        index.push_back(static_cast<char>(method));
    }
    const uint64_t indexOff = out.size();
    out += index;
    put(out, start, 8);
    put(out, indexOff, 8);
    put(out, index.size(), 8);
    out += "MVRPACK1";
    writeFile(p, out);
}

static const Installed* find(const std::vector<Installed>& v, const std::string& file) {
    for (const Installed& p : v)
        if (p.path.filename().string() == file) return &p;
    return nullptr;
}

static void manifestTests() {
    Manifest m;
    std::string err;
    CHECK(parseManifest(R"({"format":1,"id":"SMB3","kind":"style","name":"Super Mario Bros. 3","version":"1.0",
        "gameVersion":"1.0 Beta 7","styles":["SMB3"],"requires":["MarioCore"],"features":["PhysicsMode","Endings"],
        "credits":["neoarc",{"name":"MylesWS","role":"Peach sprites"},{"role":"no name: skipped"}],
        "icon":"icon.png","size":123,"extra":"ignored"})", m, err), "full manifest parses");
    CHECK(m.format == 1 && m.id == "SMB3" && m.kind == Kind::Style && m.name == "Super Mario Bros. 3", "full manifest fields");
    CHECK(m.needs.size() == 1 && m.needs[0] == "MarioCore" && m.features.size() == 2 && m.size == 123, "lists + size");
    CHECK(m.credits.size() == 2 && m.credits[1].name == "MylesWS" && m.credits[1].role == "Peach sprites", "credits both shapes");

    CHECK(parseManifest("\xEF\xBB\xBF{\"id\":\"A\"}", m, err) && m.name == "A" && m.format == 0, "BOM skipped, name defaults to id");
    CHECK(parseManifest(R"({"id":"Old","author":"YH2014_FR"})", m, err) && m.credits.size() == 1 && m.credits[0].name == "YH2014_FR",
          "legacy author becomes a credit");
    CHECK(!parseManifest("{not json", m, err) && err == "not valid JSON", "bad JSON refused");
    CHECK(!parseManifest(R"({"name":"x"})", m, err) && err == "no id", "missing id refused");
    CHECK(!parseManifest(R"({"id":"../evil"})", m, err), "path id refused");
    CHECK(!parseManifest(R"({"id":"a","icon":"../../x.png"})", m, err), "icon leaving the pack refused");
    CHECK(!parseManifest(R"({"id":"a","icon":"C:/x.png"})", m, err), "absolute icon refused");
    CHECK(!parseManifest(R"({"id":"a","kind":"script"})", m, err), "unknown kind refused");
    CHECK(!parseManifest(R"({"id":"a","requires":["ok","bad/id"]})", m, err), "bad requires id refused");
    CHECK(!parseManifest(R"({"id":"a","format":"1"})", m, err), "format must be a number");
    CHECK(parseManifest(R"({"id":"a","format":7})", m, err) && m.format == 7, "newer format still parses");

    CHECK(validId("SMW Vanilla") && validId("SML2.Up-To_Date+") && !validId("") && !validId("..") && !validId("a/b") &&
              !validId("dot.") && !validId(std::string(49, 'a')), "validId rules");
}

int main() {
    manifestTests();

    const fs::path dir = fs::temp_directory_path() / "mvr_theme_pack_test";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir);

    CHECK(scan(dir / "missing").empty(), "missing folder: empty list");

    // A good pak: zlib entries, a requirement that is installed (MarioCore below), an icon.
    const std::string icon = "PNGDATA-not-really-a-png-but-bytes";
    writePak(dir / "SMB3.pak", {{"Data/v7.8/Resources/GameThemes/SMB3/ThemeSettings.sfmb_theme", "x"},
                                {"ThemePacks/SMB3/pack.json", R"({"format":1,"id":"SMB3","version":"1.0","requires":["MarioCore"],
                                   "styles":["SMB3"],"icon":"icon.png","gameVersion":"1.0 Beta 7"})"},
                                {"ThemePacks/SMB3/icon.png", icon}}, true);
    writePak(dir / "SMW.MVRPACK", {{"ThemePacks/SMW/pack.json", R"({"format":1,"id":"SMW","requires":["MarioCore"]})"}});
    writeFile(dir / "SMW2.mvrpack.part", "a download in progress");
    writePak(dir / "MarioCore.pak",{{"ThemePacks/MarioCore/pack.json", R"({"format":1,"id":"MarioCore","kind":"core"})"}});
    // Needs a newer game.
    writePak(dir / "Future.pak", {{"ThemePacks/Future/pack.json", R"({"format":1,"id":"Future","gameVersion":"2.0"})"}});
    writePak(dir / "NewFormat.pak", {{"ThemePacks/NewFormat/pack.json", R"({"format":2,"id":"NewFormat"})"}});
    // Broken paks.
    writeFile(dir / "Garbage.pak", "this is not a pak at all, and long enough to have a footer-sized tail");
    writePak(dir / "NoManifest.pak", {{"Data/x.png", "x"}});
    writePak(dir / "TwoManifests.pak", {{"ThemePacks/A/pack.json", R"({"id":"A"})"}, {"ThemePacks/B/pack.json", R"({"id":"B"})"}});
    writePak(dir / "WrongId.pak", {{"ThemePacks/Folder/pack.json", R"({"format":1,"id":"Other"})"}});
    // Truncated download: a good pak cut short.
    {
        writePak(dir / "tmp.bin", {{"ThemePacks/Cut/pack.json", R"({"id":"Cut"})"}});
        std::ifstream f(dir / "tmp.bin", std::ios::binary);
        std::string all((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        f.close();
        writeFile(dir / "Cut.pak", all.substr(0, all.size() - 10));
        fs::remove(dir / "tmp.bin");
    }
    // Folder packs.
    writeFile(dir / "Flipper" / "pack.json", R"({"format":1,"id":"Flipper","features":["Flip","PhysicsMode","Dimension"]})");
    writeFile(dir / "NeedsMissing" / "pack.json", R"({"format":1,"id":"NeedsMissing","requires":["Nope"]})");
    writeFile(dir / "NeedsBroken" / "pack.json", R"({"format":1,"id":"NeedsBroken","requires":["NeedsMissing"]})");
    writeFile(dir / "BadJson" / "pack.json", "{oops");
    writeFile(dir / "SMBPlus" / "pack.json", R"({"id":"SMBPlus","style":"SMBPlus","name":"Super Mario Bros +","author":"wiktortheepicguy"})");
    writeFile(dir / "SMBPlus" / "ThemeSettings.sfmb_theme", "x");
    writeFile(dir / "BareStyle" / "ThemeSettings.json", "{}");
    writeFile(dir / "BareStyle" / "Sprite" / "Tile.png", "12345");
    // Duplicates: two copies of one id, the higher version wins wherever it sorts.
    writeFile(dir / "Dup A" / "pack.json", R"({"format":1,"id":"Dup","version":"1.0"})");
    writeFile(dir / "Dup B" / "pack.json", R"({"format":1,"id":"Dup","version":"1.1"})");
    // Not packs.
    fs::create_directories(dir / "EmptyFolder");
    writeFile(dir / "readme.txt", "drop packs here");
    writeFile(dir / ".hidden.pak", "x");
    writeFile(dir / "SMW.pak.part", "partial download");

    ScanOptions opt;
    opt.gameVersion = "1.0 Beta 7";
    const std::vector<Installed> all = scan(dir, opt);
    for (const Installed& p : all)
        std::printf("  %-16s %-8s %-20s %s\n", p.path.filename().string().c_str(), kindName(p.manifest.kind), statusName(p.status),
                    p.problem.c_str());

    const Installed* smb3 = find(all, "SMB3.pak");
    CHECK(smb3 && smb3->isPak && smb3->usable() && smb3->manifest.id == "SMB3", "good pak is usable");
    CHECK(smb3 && smb3->manifestPath == "ThemePacks/SMB3/pack.json" && smb3->bytes > 0, "pak manifest path + size");
    std::vector<uint8_t> bytes;
    CHECK(smb3 && readPackFile(*smb3, "icon.png", bytes) && std::string(bytes.begin(), bytes.end()) == icon, "icon read from a zlib pak");
    CHECK(smb3 && !readPackFile(*smb3, "../MarioCore/pack.json", bytes), "readPackFile refuses ..");
    CHECK(smb3 && !readPackFile(*smb3, "icon.png", bytes, 4), "readPackFile respects maxBytes");
    std::vector<std::string> names;
    CHECK(pakEntries(dir / "SMB3.pak", names) && names.size() == 3, "pakEntries lists the index");
    CHECK(!pakEntries(dir / "Garbage.pak", names), "pakEntries refuses garbage");

    const Installed* smw = find(all, "SMW.MVRPACK");
    CHECK(smw && smw->isPak && smw->usable(), ".mvrpack (any case) is a pack file");
    CHECK(isPackFileName("a.mvrpack") && isPackFileName("A.PAK") && !isPackFileName("a.mvrpack.part") && !isPackFileName(".pak") &&
              !isPackFileName("a.zip"), "isPackFileName");
    const Installed* core = find(all, "MarioCore.pak");
    CHECK(core && core->usable() && core->manifest.kind == Kind::Core, "core pak");
    const Installed* fut = find(all, "Future.pak");
    CHECK(fut && fut->status == Status::NeedsNewerGame, "gameVersion 2.0 needs a newer game");
    const Installed* nf = find(all, "NewFormat.pak");
    CHECK(nf && nf->status == Status::NeedsNewerGame, "format 2 needs a newer game");
    for (const char* f : {"Garbage.pak", "NoManifest.pak", "TwoManifests.pak", "WrongId.pak", "Cut.pak"}) {
        const Installed* b = find(all, f);
        CHECK(b && b->status == Status::Broken && !b->problem.empty(), (std::string(f) + " is broken").c_str());
    }
    const Installed* flip = find(all, "Flipper");
    CHECK(flip && flip->status == Status::NeedsNewerGame && flip->missingFeatures.size() == 2 &&
              flip->missingFeatures[0] == "Flip" && flip->missingFeatures[1] == "Dimension", "unknown features listed");
    const Installed* nm = find(all, "NeedsMissing");
    CHECK(nm && nm->status == Status::MissingRequirement && nm->missingPacks.size() == 1 && nm->missingPacks[0] == "Nope",
          "missing requirement");
    const Installed* nb = find(all, "NeedsBroken");
    CHECK(nb && nb->status == Status::MissingRequirement, "requirement that is itself unusable");
    const Installed* bj = find(all, "BadJson");
    CHECK(bj && bj->status == Status::Broken && bj->manifest.id == "BadJson", "bad JSON folder broken, named by folder");
    const Installed* plus = find(all, "SMBPlus");
    CHECK(plus && plus->usable() && plus->manifest.kind == Kind::Legacy && plus->manifest.styles.size() == 1 &&
              plus->manifest.styles[0] == "SMBPlus" && plus->manifest.name == "Super Mario Bros +", "old Data/Styles pack listed");
    const Installed* bare = find(all, "BareStyle");
    CHECK(bare && bare->usable() && bare->manifest.kind == Kind::Legacy && bare->bytes == 7, "pack.json-less style pack + size");
    const Installed* da = find(all, "Dup A");
    const Installed* db = find(all, "Dup B");
    CHECK(da && db && da->status == Status::Duplicate && db->usable(), "higher version wins a duplicate id");

    for (const char* f : {"EmptyFolder", "readme.txt", ".hidden.pak", "SMW.pak.part", "SMW2.mvrpack.part"})
        CHECK(!find(all, f), (std::string(f) + " is not a pack").c_str());
    CHECK(all.size() == 18, "18 packs listed");

    // Same folder without a game version / measuring: version checks skipped, folders not added up.
    ScanOptions loose;
    loose.measureFolders = false;
    const std::vector<Installed> all2 = scan(dir, loose);
    const Installed* fut2 = find(all2, "Future.pak");
    const Installed* bare2 = find(all2, "BareStyle");
    CHECK(fut2 && fut2->usable(), "no gameVersion given: not checked");
    CHECK(bare2 && bare2->bytes == 0, "measureFolders off");

    // installPackFile (double-click / "Open with" a .mvrpack, plan step 3b).
    {
        const fs::path src = dir / "inst_src", tp = dir / "inst_tp";
        fs::create_directories(src, ec);
        const fs::path good = src / "Downloaded copy (1).mvrpack";
        writePak(good, {{"ThemePacks/SMWX/pack.json", R"({"format":1,"id":"SMWX","name":"SMW X","version":"1.0"})"},
                        {"Data/SMWX/a.txt", "v1"}});
        ScanOptions o;
        o.gameVersion = "1.0 Beta 7";
        const std::vector<fs::path> tps{tp};
        FileInstall r = installPackFile(good, tps, {}, o);
        CHECK(r.ok && !r.waiting && r.id == "SMWX" && r.name == "SMW X", "install: good pack ok");
        CHECK(fs::is_regular_file(tp / "SMWX.mvrpack") && fs::is_regular_file(good), "install: named by id, source kept");
        CHECK(!fs::exists(tp / "SMWX.mvrpack.part"), "install: no .part left");
        CHECK(installedFromFile(tps, "SMWX"), "install: marked installed from file");
        const std::vector<Installed> after = scan(tp, o);
        CHECK(after.size() == 1 && after[0].usable() && after[0].manifest.id == "SMWX", "install: scan sees it usable (.local is no pack)");
        CHECK(looksLikeThemePack(good), "looksLikeThemePack: a theme pack");

        r = installPackFile(tp / "SMWX.mvrpack", tps, {}, o);
        CHECK(r.ok && r.alreadyThere, "install: the installed file itself = already there");

        r = installPackFile(good, tps, {"smwx"}, o);  // from file over from file: no question; in use (any case): .new
        CHECK(r.ok && r.waiting && fs::is_regular_file(tp / "SMWX.mvrpack.new"), "install: pack in use -> .new");

        // A downloaded (signed) pack with the same id is never replaced without the player's OK.
        const fs::path tp2 = dir / "inst_tp2";
        const std::vector<fs::path> tps2{tp2};
        fs::create_directories(tp2, ec);
        writePak(tp2 / "SMWX.mvrpack", {{"ThemePacks/SMWX/pack.json", R"({"format":1,"id":"SMWX","version":"1.0"})"}});
        r = installPackFile(good, tps2, {}, o);
        CHECK(!r.ok && r.needsConfirm && !installedFromFile(tps2, "SMWX") && !fs::exists(tp2 / "SMWX.mvrpack.part"),
              "install: downloaded pack with that id -> needsConfirm, nothing copied");
        r = installPackFile(good, tps2, {}, o, /*replaceOk*/ true);
        CHECK(r.ok && installedFromFile(tps2, "SMWX"), "install: replaceOk (the player said yes) replaces it");
        clearInstalledFromFile(tp2, "SMWX");
        CHECK(!installedFromFile(tps2, "SMWX"), "clearInstalledFromFile: a download removes the mark");

        // Size cap and bounds.
        r = installPackFile(good, tps, {}, o, false, /*maxBytes*/ 64);
        CHECK(!r.ok && r.error.find("too big") != std::string::npos, "install: over the size cap refused");
        {
            std::ifstream in(good, std::ios::binary);
            const std::string all((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            writeFile(src / "cut.mvrpack", all.substr(0, all.size() / 2));             // truncated: no footer
            writeFile(src / "cut2.mvrpack", all.substr(all.size() / 2));               // footer kept, index offset past the start
            std::string huge = all;                                                    // footer claims a giant index
            for (int i = 0; i < 8; ++i) huge[huge.size() - 16 + i] = static_cast<char>(0xff);
            writeFile(src / "huge.mvrpack", huge);
        }
        for (const char* n : {"cut.mvrpack", "cut2.mvrpack", "huge.mvrpack"}) {
            r = installPackFile(src / n, tps2, {}, o);
            CHECK(!r.ok && !r.error.empty(), (std::string("install: bad footer / index refused: ") + n).c_str());
        }

        // Entry paths must stay inside the pack.
        const std::pair<const char*, const char*> unsafe[] = {
            {"dots.mvrpack", "Data/../../evil.txt"}, {"abs.mvrpack", "/etc/evil.txt"}, {"back.mvrpack", "\\evil.txt"},
            {"drive.mvrpack", "C:/evil.txt"}, {"stream.mvrpack", "Data/a.txt:evil"}, {"bs.mvrpack", "Data\\..\\..\\evil.txt"}};
        for (const auto& u : unsafe) {
            writePak(src / u.first, {{"ThemePacks/Evil/pack.json", R"({"format":1,"id":"Evil"})"}, {u.second, "x"}});
            r = installPackFile(src / u.first, tps2, {}, o);
            CHECK(!r.ok && r.error.find("unsafe") != std::string::npos && !fs::exists(tp2 / "Evil.mvrpack"),
                  (std::string("install: unsafe entry path refused: ") + u.second).c_str());
        }

        // The id is only a file name.
        writePak(src / "dot.mvrpack", {{"ThemePacks/.hidden/pack.json", R"({"format":1,"id":".hidden"})"}});
        r = installPackFile(src / "dot.mvrpack", tps2, {}, o);
        CHECK(!r.ok && !fs::exists(tp2 / ".hidden.mvrpack"), "install: id starting with '.' refused");
        writePak(src / "trail.mvrpack", {{"ThemePacks/Bad./pack.json", R"({"format":1,"id":"Bad."})"}});
        r = installPackFile(src / "trail.mvrpack", tps2, {}, o);
        CHECK(!r.ok, "install: id ending in '.' refused");

        const fs::path junk = src / "junk.mvrpack";
        writeFile(junk, "not a pack at all");
        r = installPackFile(junk, tps, {}, o);
        CHECK(!r.ok && !r.error.empty() && !fs::exists(tp / "junk.mvrpack"), "install: not a pack refused");
        CHECK(!looksLikeThemePack(junk), "looksLikeThemePack: junk is not");
        writePak(src / "data.pak", {{"Data/Demo 2.1/x.txt", "base data, no pack.json"}});
        CHECK(!looksLikeThemePack(src / "data.pak"), "looksLikeThemePack: a game data .pak (no pack.json) is not");

        const fs::path future = src / "future.mvrpack";
        writePak(future, {{"ThemePacks/Fut/pack.json", R"({"format":1,"id":"Fut","gameVersion":"9.0"})"}});
        r = installPackFile(future, tps, {}, o);
        CHECK(!r.ok && r.error.find("newer") != std::string::npos && !fs::exists(tp / "Fut.mvrpack"),
              "install: needs a newer game refused");

        const fs::path wrong = src / "wrong.mvrpack";  // id is not its folder: broken
        writePak(wrong, {{"ThemePacks/A/pack.json", R"({"format":1,"id":"B"})"}});
        r = installPackFile(wrong, tps, {}, o);
        CHECK(!r.ok && !fs::exists(tp / "B.mvrpack"), "install: id/folder mismatch refused");

        r = installPackFile(src / "missing.mvrpack", tps, {}, o);
        CHECK(!r.ok, "install: missing file refused");
    }

    fs::remove_all(dir, ec);
    if (failures == 0) std::printf("theme pack tests passed\n");
    return failures == 0 ? 0 : 1;
}
