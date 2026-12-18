// Style / theme picker list checks (ours): the editor's Style and theme picker lists StyleCatalog::styles() and, per style,
// StyleCatalog::themes(). Anthony (Beta 6): "Why are there multiple Super Mario Land 1 themes?" and "there's a bunch of demo
// themes ... remove those". Each real style and theme shows once.
// Run: build/mvr_style_picker_tests <game data folders...>   (--list prints the whole picker list)
#include <SDL.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <set>
#include <string>
#include <vector>
#include "engine/assets/StyleCatalog.h"
#include "engine/platform/Vfs.h"

using namespace mvr;

static int failures = 0;
#define CHECK(cond, what)                                                        \
    do {                                                                         \
        if (cond) std::printf("ok:   %s\n", what);                               \
        else { std::printf("FAIL: %s (%s:%d)\n", what, __FILE__, __LINE__); ++failures; } \
    } while (0)

static std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

int main(int argc, char** argv) {
    std::vector<std::string> dirs;
    bool list = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--list") == 0) list = true;
        else dirs.push_back(argv[i]);
    }
    if (dirs.empty()) { std::printf("(no game data folder given: checks skipped)\n"); return 0; }
    StyleCatalog cat;
    cat.setDataDirs(dirs);
    const std::vector<std::string> styles = cat.styles();
    if (list) {
        for (const std::string& s : styles) {
            const StyleCatalog::PackInfo* p = StyleCatalog::packFor(s);
            const auto folders = StyleCatalog::styleFolders(cat.dataDirs(), s);
            std::printf("%-26s %-34s %3zu themes  %s\n", s.c_str(), p ? ("pack: " + p->name).c_str() : "", cat.themes(s).size(),
                        folders.empty() ? "" : folders.front().string().c_str());
            std::string th;
            for (const std::string& t : cat.themes(s)) th += t + ", ";
            std::printf("    %s\n", th.c_str());
        }
        for (const StyleCatalog::PackInfo& p : StyleCatalog::packs())
            if (std::find(styles.begin(), styles.end(), p.style) == styles.end()) std::printf("(not listed) pack %s -> %s\n", p.id.c_str(), p.style.c_str());
    }

    std::set<std::string> seen;
    bool dupStyle = false;
    for (const std::string& s : styles)
        if (!seen.insert(lower(s)).second) { dupStyle = true; std::printf("  duplicate style: %s\n", s.c_str()); }
    CHECK(!styles.empty() && !dupStyle, "The picker lists each style once (no two entries with the same name, any case)");

    bool dupTheme = false;
    for (const std::string& s : styles) {
        std::set<std::string> th;
        for (const std::string& t : cat.themes(s))
            if (!th.insert(lower(t)).second) { dupTheme = true; std::printf("  duplicate theme: %s / %s\n", s.c_str(), t.c_str()); }
    }
    CHECK(!dupTheme, "Each style lists each theme once");

    // A community "<Style> DEMO2" pack (YH2014_FR's Demo 2.1 ports of the official styles) is the same style as the official
    // one: it is not listed beside it (its themes stay reachable through the official style; nothing is deleted).
    bool demoTwin = false;
    for (const std::string& s : styles) {
        const std::string l = lower(s);
        if (l.size() > 6 && l.compare(l.size() - 6, 6, " demo2") == 0) {
            const std::string base = l.substr(0, l.size() - 6);
            if (std::any_of(styles.begin(), styles.end(), [&](const std::string& o) { return lower(o) == base; })) {
                demoTwin = true;
                std::printf("  demo twin listed: %s\n", s.c_str());
            }
        }
    }
    CHECK(!demoTwin, "No \"<Style> DEMO2\" pack is listed next to its official style");

    // Super Mario Land (Anthony: "multiple Super Mario Land 1 themes"): SML1 and its Game Boy green copy SML1GB are one entry.
    // (The community "Super Mario Land v1.2" pack, style "Gameboy sml", is its own art and physics: a custom style, kept.)
    int sml = 0;
    for (const std::string& s : styles) sml += lower(s) == "sml1" || lower(s) == "sml1gb";
    CHECK(sml <= 1, "Super Mario Land (SML1 / SML1GB) shows as one style in the picker");
    if (sml == 1 && !cat.twinOf("SML1GB").empty()) {
        auto has = [](const std::vector<std::string>& v, const std::string& s) { return std::find(v.begin(), v.end(), s) != v.end(); };
        const auto th = cat.themes("SML1");
        const auto c = cat.canonical("SML1GB", "Overworld");
        CHECK(has(th, "Overworld") && has(th, "Overworld (Game Boy)") && cat.real("SML1", "Overworld (Game Boy)").style == "SML1GB" &&
                  cat.real("SML1", "Overworld").style == "SML1" && c.style == "SML1" && c.theme == "Overworld (Game Boy)",
              "SML1GB's themes are in SML1's entry as \"<Theme> (Game Boy)\", still drawn from SML1GB; SML1GB levels open there");
    }

    // Never lose a theme: every theme of a hidden twin is reachable from the style it joined (same name, its new name, or
    // "<Theme> (Game Boy)").
    bool lost = false;
    std::vector<std::string> twins;
    for (const StyleCatalog::PackInfo& p : StyleCatalog::packs()) twins.push_back(p.style);
    twins.push_back("SML1GB");
    for (const std::string& tw : twins) {
        const std::string base = cat.twinOf(tw);
        if (base.empty()) continue;
        const auto th = cat.themes(base);
        auto in = [&](const std::string& n) {
            return std::any_of(th.begin(), th.end(), [&](const std::string& x) { return lower(x) == lower(n); });
        };
        const StyleCatalog::PackInfo* p = StyleCatalog::packFor(tw);
        // The pack's own list (themes(tw) is now its entry's list: a twin opens as its entry, b6-styledupe).
        const auto own = p ? cat.settings(tw).themeNames(cat.spriteDirs(tw)) : cat.themes(base);
        for (const std::string& t : own) {
            if (!p) break;
            if (!cat.hasOwnArt(tw, t)) continue;  // no picture of its own (or SMB's copied in): the no-art hide rule's, not a loss
            const std::string to = StyleCatalog::rename(base, t);
            // listed under the same name, its new name, or its old name (the same theme, listed once: extras' rename dedupe)
            const bool oldName = std::any_of(th.begin(), th.end(), [&](const std::string& x) { return lower(StyleCatalog::rename(base, x)) == lower(t); });
            if (!in(t) && !(to.size() && in(to)) && !oldName) { lost = true; std::printf("  lost theme: %s / %s\n", tw.c_str(), t.c_str()); }
            const StyleCatalog::Pair c = cat.canonical(tw, t);
            if (lower(c.style) != lower(base) || !in(c.theme)) {
                lost = true;
                std::printf("  twin level does not open in its entry: %s / %s -> %s / %s\n", tw.c_str(), t.c_str(), c.style.c_str(), c.theme.c_str());
            }
        }
        if (!p)
            for (const std::string& t : std::vector<std::string>{"Overworld", "Underground", "Castle"})
                if (!in(t + " (Game Boy)")) { lost = true; std::printf("  lost theme: SML1GB / %s\n", t.c_str()); }
    }
    CHECK(!lost, "Every theme of a style folded into another stays reachable from that style's entry");

    // b6-styledupe: the content-judged copies ("SML2 Up-To-Date" = SML2, "SMM" = MegaSMM) are not listed beside their official
    // style, levels naming them (by style or by pack folder) open in that entry, and every entry with twins has a logged pick.
    bool copyListed = false, pickMissing = false, gameplay = false;
    for (const StyleCatalog::PackInfo& p : StyleCatalog::packs()) {
        const std::string base = cat.twinOf(p.style);
        if (base.empty()) continue;
        if (std::find(styles.begin(), styles.end(), p.style) != styles.end()) { copyListed = true; std::printf("  copy listed: %s\n", p.style.c_str()); }
        if (lower(cat.canonical(p.id, "").style) != lower(base)) { copyListed = true; std::printf("  pack folder name %s does not open as %s\n", p.id.c_str(), base.c_str()); }
        if (cat.pickReason(base).empty()) pickMissing = true;
        // Content twins retain their own gameplay. Explicit mergedInto packs adopt the
        // destination's gameplay, including when a stage still names the old pack.
        ThemeSettings file;
        file.load(p.folder);
        const auto& expected = p.mergedInto.empty() ? file.raw() : cat.settings(base).raw();
        if (!p.mergedInto.empty() && (lower(p.mergedInto) != lower(base) || !expected.is_object())) {
            gameplay = true;
            std::printf("  invalid merge target for %s: %s\n", p.style.c_str(), base.c_str());
        }
        for (const std::string& t : file.themeNames(cat.spriteDirs(p.style))) {
            const StyleCatalog::Pair c = cat.canonical(p.style, t);
            const std::string drawn = cat.real(c.style, c.theme).style;
            ThemeSettings s = cat.settings(drawn);
            const std::string play = cat.playStyle(p.style, c.style, c.theme);
            if (play != drawn) s.takeGameplay(cat.settings(play));
            const nlohmann::json& a = s.raw();
            const nlohmann::json& b = expected;
            std::string bad = lower(play) == lower(p.mergedInto.empty() ? p.style : base) ? "" : "gameplay source";
            for (auto it = b.begin(); b.is_object() && it != b.end(); ++it)
                if (!ThemeSettings::isArtKey(it.key()) && (!a.contains(it.key()) || a[it.key()] != *it)) bad = it.key();
            for (auto it = a.begin(); a.is_object() && it != a.end(); ++it)
                if (!ThemeSettings::isArtKey(it.key()) && !b.contains(it.key())) bad = it.key();
            if (!bad.empty()) {
                gameplay = true;
                std::printf("  %s / %s (drawn by %s) plays with a different %s\n", p.style.c_str(), t.c_str(), drawn.c_str(), bad.c_str());
                break;
            }
        }
        if (list) std::printf("pick: %s -> %s (%s)\n", base.c_str(), cat.winnerOf(base).c_str(), cat.pickReason(base).c_str());
    }
    CHECK(!copyListed, "No pack that is a copy of an official style is listed beside it; its saved names open that style");
    CHECK(!pickMissing, "Every merged style has a pick reason");
    CHECK(!gameplay, "Every theme uses the saved pack's gameplay for content twins and the destination's for explicit merges");
    if (StyleCatalog::packFor("SMM") && cat.settings("MegaSMM").raw().is_object())
        CHECK(cat.winnerOf("MegaSMM") == "MegaSMM", "MegaSMM stays official (SMM's Yoshi and tiles are SMB's art copied in)");
    std::printf("%d styles listed\n", static_cast<int>(styles.size()));
    // Two versions of a style. The first has SMB's exact definitions, so the second
    // provides both gameplay and item sprites until a pack update changes SMB.
    {
        namespace fs = std::filesystem;
        const auto tmp = fs::temp_directory_path() / ("mvr-picker-" + std::to_string(SDL_GetPerformanceCounter()));
        if (!fs::create_directory(tmp)) return 1;
        const auto newest = tmp / "new", older = tmp / "old";
        auto write = [](const fs::path& root, const char* name, const char* theme) {
            const auto path = root / "Resources" / "GameThemes" / name;
            fs::create_directories(path / "Sprite");
            std::ofstream(path / "ThemeSettings.json")
                << R"({"ThemeVersion":2,"DefaultTheme":")" << theme
                << R"(","GameThemeDefinitions":{"ThemeDefinition":[{"Name":")" << theme << R"("}]}})";
            return (path / "Sprite").string();
        };
        write(newest, "SMB", "Valley");
        const auto a = write(newest, "Fixture", "Valley");
        const auto b = write(older, "Fixture", "Lake");
        StyleCatalog fixture;
        fixture.setDataDirs({newest.string(), older.string()});
        auto matches = [&](const std::string& dir, const char* theme) {
            return fixture.settingsSpriteDirs("Fixture") == std::vector<std::string>{dir} &&
                fixture.settings("Fixture").raw().value("DefaultTheme", "") == theme;
        };
        CHECK(matches(b, "Lake"), "Item art follows the non-clone gameplay version");
        write(newest, "SMB", "Snow");
        CHECK(matches(b, "Lake"), "Cached gameplay and sprites stay together until a rescan");
        fixture.rescan();
        CHECK(matches(a, "Valley"), "Rescan invalidates both the SMB reference and the selected sprite folder");
        fs::remove_all(tmp);
    }
    return failures ? 1 : 0;
}
