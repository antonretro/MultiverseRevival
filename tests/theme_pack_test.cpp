// Theme packs, Beta 7 step 1 (game/packs/ThemePack.h, docs/BETA7_MODULAR_PLAN.md): pack.json parsing and the ThemePacks
// folder scan - folder packs, .pak packs (stored + zlib entries, written here in the MVRPACK1 layout of tools/make_pack.py),
// old Data/Styles packs, broken files, newer-game packs, unknown features, duplicates and missing requirements.
// build/mvr_theme_pack_tests
#include <miniz.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "game/packs/ThemePack.h"
#include "engine/assets/Theme.h"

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
        if (data.starts_with("@link:")) {
            method = 2;
            blob = data.substr(6);
        } else if (zipAll) {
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
        put(index, method == 2 ? 0 : data.size(), 8);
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
    // "notice" (Mario Core's Nintendo line, TV box test): a plain string is English; an object is by UI language.
    CHECK(parseManifest(R"({"id":"MarioCore","notice":"Trademark line."})", m, err) && noticeFor(m, "es") == "Trademark line.",
          "notice string: shown in every language");
    CHECK(parseManifest(R"({"id":"MarioCore","notice":{"en":"EN line","es":"ES line"}})", m, err) && noticeFor(m, "es") == "ES line" &&
              noticeFor(m, "ja") == "EN line",
          "notice by language, English when the language has none");
    CHECK(parseManifest(R"({"id":"SMB3"})", m, err) && noticeFor(m, "en").empty(), "no notice: nothing shown");
    // Review: a Mario Core built before the notice field (version 1.0, never updated) still shows the Nintendo line.
    CHECK(parseManifest(R"({"id":"MarioCore","kind":"core","version":"1.0"})", m, err) &&
              noticeFor(m, "en") == std::string(kNintendoNotice),
          "old Mario Core without \"notice\": the Nintendo line anyway");
    CHECK(parseManifest(R"({"id":"OtherCore","kind":"core"})", m, err) && noticeFor(m, "en").empty(),
          "a fan-made core pack without a notice: no Nintendo line");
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
    for (const char* dev : {"CON", "nul", "Aux", "prn", "COM1", "com9", "LPT1", "lpt9", "NUL.txt", "con.pack", "CON .x"})
        CHECK(!validId(dev), (std::string("validId: Windows device name refused: ") + dev).c_str());
    CHECK(validId("Console") && validId("COM0") && validId("LPT10") && validId("Nullify") && validId("COM") && validId("aux2"),
          "validId: names that only start like a device are fine");
}

// A temporary install copy ("*.file.part") left in a ThemePacks folder.
static bool hasPart(const fs::path& d) {
    std::error_code ec;
    for (fs::directory_iterator it(d, ec), end; !ec && it != end; it.increment(ec)) {
        const std::string n = it->path().filename().string();
        if (n.size() > 5 && n.compare(n.size() - 5, 5, ".part") == 0) { std::printf("  (left: %s)\n", n.c_str()); return true; }
    }
    return false;
}

int main(int argc, char** argv) {
    // Optional integration check with local packs. Keep generated files in
    // a fresh directory so the result can also be opened in the game.
    if (argc == 4 && std::string(argv[1]) == "--round-trip") {
        const auto installed = scan(argv[2]);
        const Installed* core = nullptr;
        for (const auto& pack : installed)
            if (pack.manifest.id == "MarioCore") core = &pack;
        const fs::path out = argv[3];
        if (!fs::create_directory(out)) return 2;
        int count = 0;
        for (const auto& pack : installed) {
            if (!pack.isPak || pack.manifest.kind != Kind::Style) continue;
            std::string error;
            const auto id = copyStyle(pack, core, out, error);
            std::printf("%s -> %s %s\n", pack.manifest.id.c_str(), id.c_str(), error.c_str());
            if (id.empty()) return 1;
            mvr::ThemeSettings check;
            check.load((out / id).string());
            if (!check.raw().is_object() || check.raw().value("Theme", "") != id) return 1;
            ++count;
        }
        return count > 0 && scan(out).size() == static_cast<size_t>(count) ? 0 : 1;
    }
    manifestTests();

    const fs::path dir = fs::temp_directory_path() / "mvr_theme_pack_test";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir);

    CHECK(scan(dir / "missing").empty(), "missing folder: empty list");

    // A good pak: zlib entries, a requirement that is installed (MarioCore below), an icon.
    const std::string icon = "PNGDATA-not-really-a-png-but-bytes";
    writePak(dir / "SMB3.pak", {{"Data/v7.8/Resources/GameThemes/SMB3/ThemeSettings.sfmb_theme", R"({"Theme":"SMB3"})"},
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
    if (smb3) {
        std::string err;
        const auto dest = dir / ".creator";
        fs::create_directory(dest);
        const auto name = copyStyle(*smb3, nullptr, dest, err);
        CHECK(name == "My SMB3" && err.empty(), "copy a compressed game style");
        CHECK(copyStyle(*smb3, nullptr, dest, err) == "My SMB3 2", "a second copy leaves the first alone");
        const auto copies = scan(dest, opt);
        const auto* first = find(copies, "My SMB3");
        CHECK(first && first->usable() && first->manifest.kind == Kind::Legacy &&
              first->manifest.styles == std::vector<std::string>{"My SMB3"}, "editable style rescans with its own identity");
        const auto src = dir / ".templates";
        fs::create_directory(src);
        writePak(src / "core.pak", {{"ThemePacks/MarioCore/pack.json", R"({"format":1,"id":"MarioCore","kind":"core"})"},
                                     {"Data/base/test.png", "pixels"}}, true);
        writePak(src / "fan.pak", {{"ThemePacks/Fan/pack.json", R"({"format":1,"id":"Fan","credits":["A"]})"},
            {"Data/Styles/Fan/ThemeSettings.json", R"({"Theme":"Fan","DefaultTheme":"Castle",
              "SupportedCharacters":"Luigi, Peach","GameThemeDefinitions":{"BgLayerDefinition":[
              {"ScrollRatio":0.25},{"ScrollRatio":0.5,"ScrollRatioY":0.75,"UseSameScrollRatioForXY":true}]}})"}, {"Data/Styles/Fan/Sprite/test.png", "@link:Data/base/test.png"},
            {"Data/Styles/Fan/pack.json", R"({"mergedInto":"A","style":"Old"})"}, {"Data/Styles/Fan/run.exe", "skip"},
            {"Data/Styles/Fan/BGM/field.bgm", "song"}, {"Data/Styles/Fan/Sprite/items.mvb3", "items"},
            {"Data/Styles/Fan/layout.ui", "layout"}});
        writePak(src / "bad.pak", {{"ThemePacks/Bad/pack.json", R"({"format":1,"id":"Bad"})"},
            {"Data/Styles/Bad/ThemeSettings.json", "{}"}, {"Data/Styles/Bad/../escaped.png", "bad"}});
        writePak(src / "multi.pak", {{"ThemePacks/Multi/pack.json", R"({"format":1,"id":"Multi"})"},
            {"Data/v7.25/Resources/GameThemes/Multi/ThemeSettings.json", "{}"},
            {"Data/v7.25/Resources/GameThemes/Multi/Sprite/Item.sprite", "wrong"},
            {"Data/v7.25/Resources/GameThemes/Multi/Sprite/Other.png", "extra"},
            {"Data/v7.8/Resources/GameThemes/Multi/ThemeSettings.json", "{}"},
            {"Data/v7.8/Resources/GameThemes/Multi/Sprite/Item.sprite", "matched"}});
        writePak(src / "broken-settings.pak", {{"ThemePacks/Invalid/pack.json", R"({"format":1,"id":"Invalid"})"},
            {"Data/Styles/Invalid/ThemeSettings.sfmb_theme", "x"}});
        const auto templates = scan(src, opt);
        const auto* invalid = find(templates, "broken-settings.pak");
        CHECK(invalid && copyStyle(*invalid, nullptr, dest, err).empty() && !fs::exists(dest / "My Invalid"),
              "unreadable settings leave no broken copy");
        const auto* multi = find(templates, "multi.pak");
        CHECK(multi && copyStyle(*multi, nullptr, dest, err) == "My Multi" &&
              fs::file_size(dest / "My Multi/Sprite/Item.sprite") == 7 && !fs::exists(dest / "My Multi/Sprite/Other.png"),
              "copy prefers one coherent 7.8 folder over the larger 7.25 clone");
        const auto* fan = find(templates, "fan.pak");
        const auto* bad = find(templates, "bad.pak");
        CHECK(fan && copyStyle(*fan, nullptr, dest, err).empty() && !fs::exists(dest / "My Fan"), "missing link leaves no copy");
        CHECK(fan && copyStyle(*fan, find(templates, "core.pak"), dest, err) == "My Fan", "copy links from core");
        mvr::ThemeSettings reopened;
        reopened.load((dest / "My Fan").string());
        CHECK(reopened.raw().is_object() && reopened.raw().value("Theme", "") == "My Fan" &&
              reopened.raw().value("DefaultTheme", "") == "Castle" &&
              fs::exists(dest / "My Fan/ThemeSettings.sfmb_theme"), "copy reopens with its own key and original settings");
        const auto& loaded = reopened.raw();
        CHECK(loaded.contains("PlayableCharacterDefinitions") &&
              loaded.at("PlayableCharacterDefinitions") == nlohmann::json::parse(R"([{"type":7002},{"type":7004}])"),
              "Demo roster respects the supported characters");
        if (loaded.contains("GameThemeDefinitions")) {
            const auto& layers = loaded.at("GameThemeDefinitions").at("BgLayerDefinition");
            CHECK(layers.at(0).value("ScrollRatioY", -1.0) == 0.25 && !layers.at(0).value("UseSameScrollRatioForXY", true) &&
                  layers.at(1).value("ScrollRatioY", -1.0) == 0.75 && layers.at(1).value("UseSameScrollRatioForXY", false),
                  "Demo layers inherit missing scroll values without overwriting explicit ones");
        } else CHECK(false, "Demo layer definitions preserved");
        const auto result = scan(dest, opt);
        const auto* custom = find(result, "My Fan");
        std::vector<uint8_t> pixels;
        CHECK(custom && custom->manifest.credits.size() == 1 && readPackFile(*custom, "Sprite/test.png", pixels) &&
              std::string(pixels.begin(), pixels.end()) == "pixels" && !fs::exists(dest / "My Fan/run.exe"), "loose files, credits, no executable");
        CHECK(fs::exists(dest / "My Fan/BGM/field.bgm") && fs::exists(dest / "My Fan/Sprite/items.mvb3") &&
              fs::exists(dest / "My Fan/layout.ui"), "editable copies retain pack data formats");
        CHECK(bad && copyStyle(*bad, nullptr, dest, err).empty() && !fs::exists(dest / "escaped.png") &&
              !fs::exists(dest / "My Bad"), "unsafe paths do not escape or leave a partial style");
    }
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
        CHECK(!hasPart(tp), "install: no .part left");
        CHECK(installedFromFile(tp / "SMWX.mvrpack"), "install: marked installed from file");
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
        CHECK(!r.ok && r.needsConfirm && !installedFromFile(tp2 / "SMWX.mvrpack") && !hasPart(tp2),
              "install: downloaded pack with that id -> needsConfirm, nothing copied");
        r = installPackFile(good, tps2, {}, o, /*replaceOk*/ true);
        CHECK(r.ok && installedFromFile(tp2 / "SMWX.mvrpack"), "install: replaceOk (the player said yes) replaces it");
        clearInstalledFromFile(tp2 / "SMWX.mvrpack");
        CHECK(!installedFromFile(tp2 / "SMWX.mvrpack"), "clearInstalledFromFile: a download removes the mark");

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

        // Only the folders official packs use (allow-list); never another pack's ThemePacks folder.
        const std::pair<const char*, const char*> outside[] = {
            {"lang.mvrpack", "Ours/lang/en.txt"}, {"base.mvrpack", "Base/x.txt"}, {"root.mvrpack", "MultiverseRevival.exe"},
            {"other.mvrpack", "ThemePacks/SMB3/pack.png"}};
        for (const auto& u : outside) {
            writePak(src / u.first, {{"ThemePacks/Out/pack.json", R"({"format":1,"id":"Out"})"}, {u.second, "x"}});
            r = installPackFile(src / u.first, tps2, {}, o);
            CHECK(!r.ok && r.error.find("outside") != std::string::npos && !fs::exists(tp2 / "Out.mvrpack") && !hasPart(tp2),
                  (std::string("install: file outside the allowed folders refused: ") + u.second + " [" + r.error + "]").c_str());
        }
        writePak(src / "allowed.mvrpack", {{"ThemePacks/Ok/pack.json", R"({"format":1,"id":"Ok"})"}, {"ThemePacks/Ok/icon.png", "i"},
                                           {"Data/Styles/Ok/a.txt", "a"}, {"Music/ok.ogg", "m"},
                                           {"Ours/Resources/Sprite/Costumes/ok.png", "c"}, {"Ours/WorldMap/Art/ok.png", "w"}});
        r = installPackFile(src / "allowed.mvrpack", tps2, {}, o);
        CHECK(r.ok && fs::is_regular_file(tp2 / "Ok.mvrpack"), "install: official-pack folders allowed");

        // A device-name id is refused before it becomes a file name.
        writePak(src / "dev.mvrpack", {{"ThemePacks/NUL/pack.json", R"({"format":1,"id":"NUL"})"}});
        r = installPackFile(src / "dev.mvrpack", tps2, {}, o);
        CHECK(!r.ok && !hasPart(tp2), ("install: device-name id refused [" + r.error + "] ok=" + std::to_string(r.ok)).c_str());

        // Non-ASCII file name (u8path both ways): installs, and the mark keeps the name.
        {
            const fs::path uni = src / fs::u8path("Th\xC3\xA8me \xE3\x83\x9E\xE3\x83\xAA\xE3\x82\xAA.mvrpack");
            writePak(uni, {{"ThemePacks/Uni/pack.json", R"({"format":1,"id":"Uni","name":"Uni"})"}});
            const fs::path tpU = dir / fs::u8path("inst_\xC3\xBC");
            r = installPackFile(uni, {tpU}, {}, o);
            CHECK(r.ok && fs::is_regular_file(tpU / "Uni.mvrpack") && installedFromFile(tpU / "Uni.mvrpack"),
                  "install: non-ASCII source and folder names");
            std::ifstream mark(tpU / "Uni.mvrpack.local", std::ios::binary);
            std::string line;
            std::getline(mark, line);
            CHECK(line == "Th\xC3\xA8me \xE3\x83\x9E\xE3\x83\xAA\xE3\x82\xAA.mvrpack", "install: the mark holds the UTF-8 name");
        }

        // The installed pack has another file name: that file is replaced in place (no second copy that could win).
        {
            const fs::path tpN = dir / "inst_named";
            fs::create_directories(tpN, ec);
            writePak(tpN / "my smw.mvrpack", {{"ThemePacks/SMWX/pack.json", R"({"format":1,"id":"SMWX","version":"0.9"})"}});
            r = installPackFile(good, {tpN}, {}, o, /*replaceOk*/ true);
            CHECK(r.ok && r.dest == tpN / "my smw.mvrpack" && !fs::exists(tpN / "SMWX.mvrpack") &&
                      installedFromFile(tpN / "my smw.mvrpack"), "install: replaces the matched pack under its own name");
            const std::vector<Installed> got = scan(tpN, o);
            CHECK(got.size() == 1 && got[0].manifest.version == "1.0", "install: one SMWX left, the new version");
            r = installPackFile(good, {tpN}, {"SMWX"}, o, true);  // open: "<its name>.new"
            CHECK(r.ok && r.waiting && fs::is_regular_file(tpN / "my smw.mvrpack.new"), "install: matched pack in use -> its .new");
            // in use means the MATCHED pack: another id being open does not make this a .new
            const fs::path tpM = dir / "inst_inuse";
            r = installPackFile(good, {tpM}, {"SMWX"}, o);
            CHECK(r.ok && !r.waiting && fs::is_regular_file(tpM / "SMWX.mvrpack"), "install: nothing installed yet -> not .new");
        }

        // A folder pack with that id is never overwritten: a clear error.
        {
            const fs::path tpF = dir / "inst_folder";
            writeFile(tpF / "SMWX" / "pack.json", R"({"format":1,"id":"SMWX"})");
            r = installPackFile(good, {tpF}, {}, o, true);
            CHECK(!r.ok && r.error.find("folder") != std::string::npos && !fs::exists(tpF / "SMWX.mvrpack") && !hasPart(tpF),
                  "install: folder pack with that id -> refused with a reason");
        }

        // Read-only first folder: the next one takes it.
        {
            const fs::path blocked = dir / "inst_blocked";  // a FILE where the folder should be: nothing can go in it
            writeFile(blocked, "x");
            const fs::path tpB = dir / "inst_fallback";
            r = installPackFile(good, {blocked, tpB}, {}, o);
            CHECK(r.ok && fs::is_regular_file(tpB / "SMWX.mvrpack"), "install: falls back to the next ThemePacks folder");
        }

        // Quitting mid-install: a set cancel flag stops the copy, nothing is left or installed.
        {
            const fs::path tpC = dir / "inst_cancel";
            std::atomic<bool> quit{true};
            r = installPackFile(good, {tpC}, {}, o, false, kMaxPackFileBytes, &quit);
            CHECK(!r.ok && !fs::exists(tpC / "SMWX.mvrpack") && !hasPart(tpC), "install: cancelled -> nothing left");
            std::atomic<bool> go{false};
            r = installPackFile(good, {tpC}, {}, o, false, kMaxPackFileBytes, &go);
            CHECK(r.ok && fs::is_regular_file(tpC / "SMWX.mvrpack"), "install: an unset cancel flag installs");
            // A copy cut off by a hard kill is swept at the next start; a paused download's .part is not ours.
            writeFile(tpC / ".from-file-123-0.file.part", "half");
            writeFile(tpC / ".from-file-456-0.file.part", "still copying");  // written just now: another install's
            writeFile(tpC / "SMB3.mvrpack.part", "download");
            const auto old = fs::file_time_type::clock::now() - std::chrono::minutes(5);
            fs::last_write_time(tpC / ".from-file-123-0.file.part", old, ec);
            fs::last_write_time(tpC / "SMB3.mvrpack.part", old, ec);
            removeStaleFileParts({tpC});
            CHECK(!fs::exists(tpC / ".from-file-123-0.file.part") && fs::exists(tpC / ".from-file-456-0.file.part") &&
                      fs::exists(tpC / "SMB3.mvrpack.part") && fs::exists(tpC / "SMWX.mvrpack"),
                  "removeStaleFileParts: only our own leftovers, older than a minute");
        }

        // "Restart now" never reopens the pack file the game was started with.
        {
            const std::vector<std::string> flags{"--play-level", "--snapshot"};
            const std::vector<std::string> in{"C:/Downloads/SMB3.mvrpack", "--play-level", "x.mvrpack", "Data/v7.8", "--editor",
                                              "D:/a.MVRPACK", "--snapshot", "out"};
            const std::vector<std::string> want{"--play-level", "x.mvrpack", "Data/v7.8", "--editor", "--snapshot", "out"};
            CHECK(withoutPackFiles(in, flags) == want, "withoutPackFiles: pack files dropped, flag values kept");
            CHECK(isPackFileArg("a.mvrpack") && isPackFileArg("B.MvrPack") && !isPackFileArg("x.pak") && !isPackFileArg("x.txt"),
                  "isPackFileArg: .mvrpack any case; a .pak only when it is a theme pack");
        }

        // A downloaded pack with that id: asked BEFORE copying (nothing written at all), and a waiting update's mark
        // belongs to its .new until it goes live.
        {
            const fs::path tpQ = dir / "inst_ask";
            fs::create_directories(tpQ, ec);
            writePak(tpQ / "SMWX.mvrpack", {{"ThemePacks/SMWX/pack.json", R"({"format":1,"id":"SMWX","version":"0.5"})"}});
            r = installPackFile(good, {tpQ}, {}, o);
            size_t files = 0;
            for (fs::directory_iterator it(tpQ, ec), end; !ec && it != end; it.increment(ec)) ++files;
            CHECK(r.needsConfirm && r.id == "SMWX" && r.name == "SMW X" && files == 1, "install: needsConfirm before any copy");
            r = installPackFile(good, {tpQ}, {"SMWX"}, o, /*replaceOk*/ true);  // the player said yes; that pack is open
            CHECK(r.ok && r.waiting && fs::exists(tpQ / "SMWX.mvrpack.new.local") && !installedFromFile(tpQ / "SMWX.mvrpack"),
                  "install: a waiting update is not marked as the live pack");
            clearInstalledFromFile(tpQ / "SMWX.mvrpack");  // a download replaces it: the waiting mark goes too
            CHECK(!fs::exists(tpQ / "SMWX.mvrpack.new.local"), "clearInstalledFromFile: also the waiting mark");
        }

        // The pack's "requires" comes back, so the game can offer what is missing (a style without MarioCore).
        {
            writePak(src / "style.mvrpack", {{"ThemePacks/Sty/pack.json", R"({"format":1,"id":"Sty","requires":["MarioCore"]})"}});
            r = installPackFile(src / "style.mvrpack", {dir / "inst_needs"}, {}, o);
            CHECK(r.ok && r.needs.size() == 1 && r.needs[0] == "MarioCore", "install: the pack's needs are returned");
        }

        // A stale mark (its pack deleted by hand) reads false and is removed.
        {
            const fs::path tpS = dir / "inst_stale";
            writeFile(tpS / "Gone.mvrpack.local", "x.mvrpack\n");
            CHECK(!installedFromFile(tpS / "Gone.mvrpack") && !fs::exists(tpS / "Gone.mvrpack.local"), "stale .local removed");
        }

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
