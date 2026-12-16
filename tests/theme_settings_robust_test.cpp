// A-86: a style folder with a missing or damaged ThemeSettings never throws (json type_error.306 "cannot use value()
// with null" / 302 wrong type). Each case is a temp style folder; ThemeSettings::load, resolve, themeNames and the
// StyleCatalog lookups that read the raw settings (settings(), real(), styles()) must all return defaults.
// Run: build/mvr_theme_settings_tests (no data needed).
#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include "engine/assets/StyleCatalog.h"
#include "engine/assets/Theme.h"

namespace fs = std::filesystem;
using namespace mvr;

static int failures = 0;
#define CHECK(cond, what)                                                                    \
    do {                                                                                     \
        if (cond) std::printf("ok:   %s\n", std::string(what).c_str());                      \
        else { std::printf("FAIL: %s (%s:%d)\n", std::string(what).c_str(), __FILE__, __LINE__); ++failures; } \
    } while (0)

struct Case { const char* style; const char* file; const char* text; };

int main() {
    const fs::path root = fs::temp_directory_path() / "mvr_theme_settings_robust";
    std::error_code ec;
    fs::remove_all(root, ec);
    const fs::path games = root / "Resources" / "GameThemes";
    const std::vector<Case> cases = {
        {"NoFile", nullptr, nullptr},                       // folder with no ThemeSettings at all
        {"EmptyFile", "ThemeSettings.json", ""},            // 0 bytes (a cut-off download)
        {"NullFile", "ThemeSettings.json", "null"},
        {"ArrayFile", "ThemeSettings.json", "[1, 2, 3]"},
        {"StringFile", "ThemeSettings.json", "\"SMB\""},
        {"CutOff", "ThemeSettings.json", "{\"ThemeVersion\": 2, \"GameThemeDefinitions\": {\"ThemeDef"},
        {"BadTheme", "ThemeSettings.sfmb_theme", "\x01\x02 not a theme file \xff"},
        // Wrong types everywhere the code reads a key.
        {"WrongTypes", "ThemeSettings.json",
         R"({"ThemeVersion": "two", "DefaultTheme": 5, "BaseTheme": 7, "MvrThemeDefault": true, "PhysicsMode": [],
             "MvrBlocksVanish": "yes", "MvrWalkStridePx": "far", "EnemySpriteVersion": "v3", "MvrHdUi": "yes",
             "MvrThemeMap": "nope", "MvrExperimental": 1, "ClassicWaterAnimationStyle": "x",
             "GameThemeDefinitions": {"ThemeDefinition": [{"Name": "Castle", "MvrLegacy": "yes", "BgColor": 4}, 5, null]}})"},
        {"WrongTypes2", "ThemeSettings.json",
         R"({"ThemeVersion": 2, "GameThemeDefinitions": {"ThemeDefinition": [{"Name": "Castle", "MvrLegacy": 1}],
             "BgColorDefinition": "none"}})"},
        {"DefsNotObject", "ThemeSettings.json", R"({"ThemeVersion": 2, "GameThemeDefinitions": [1, 2]})"},
    };
    for (const Case& c : cases) {
        fs::create_directories(games / c.style / "Sprite");
        if (c.file) std::ofstream(games / c.style / c.file, std::ios::binary) << c.text;
    }
    // One good style so the catalog has something real next to the broken ones.
    fs::create_directories(games / "Good" / "Sprite");
    std::ofstream(games / "Good" / "ThemeSettings.json")
        << R"({"ThemeVersion": 2, "DefaultTheme": "Castle", "GameThemeDefinitions": {"ThemeDefinition": [{"Name": "Castle"}]}})";

    for (const Case& c : cases) {
        const std::string name = c.style;
        bool threw = false;
        try {
            ThemeSettings ts;
            ts.load((games / c.style).string());
            (void)ts.resolve("");
            (void)ts.resolve("Castle");
            (void)ts.themeNames({});
            (void)ts.rawValue("BaseTheme", std::string());
            (void)ts.rawValue("EnemySpriteVersion", 2);
            CHECK(ts.raw().is_null() || ts.raw().is_object(), name + ": settings are an object or none, never an array / string");
        } catch (const std::exception& e) {
            threw = true;
            std::printf("      threw: %s\n", e.what());
        }
        CHECK(!threw, name + ": ThemeSettings load + resolve do not throw");
    }

    // The damaged files count as no file: a broken .sfmb_theme falls through to a good .json next to it.
    fs::create_directories(games / "Fallthrough" / "Sprite");
    std::ofstream(games / "Fallthrough" / "ThemeSettings.sfmb_theme", std::ios::binary) << "{ broken";
    std::ofstream(games / "Fallthrough" / "ThemeSettings.json") << R"({"DefaultTheme": "Snow"})";
    {
        ThemeSettings ts;
        bool threw = false;
        try { ts.load((games / "Fallthrough").string()); } catch (const std::exception&) { threw = true; }
        CHECK(!threw && ts.defaultTheme() == "Snow", "a broken .sfmb_theme falls through to the .json next to it");
    }
    {  // wrong-typed MvrLegacy / ThemeVersion read as off / 0
        ThemeSettings ts;
        ts.load((games / "WrongTypes").string());
        CHECK(ts.legacy(), "ThemeVersion \"two\" counts as below 2 (legacy builder)");
        ThemeSettings t2;
        t2.load((games / "WrongTypes2").string());
        CHECK(!t2.legacy() && t2.resolve("Castle").known, "MvrLegacy 1 (not a bool) leaves the theme on its own definitions");
    }

    bool threw = false;
    try {
        StyleCatalog cat;
        cat.setDataDirs({root.string()});
        (void)cat.styles();
        for (const Case& c : cases) {
            (void)cat.settings(c.style);
            (void)cat.real(c.style, "Castle");
            (void)cat.real(c.style, "");
        }
    } catch (const std::exception& e) {
        threw = true;
        std::printf("      threw: %s\n", e.what());
    }
    CHECK(!threw, "StyleCatalog styles / settings / real over every broken style do not throw");

    fs::remove_all(root, ec);
    std::printf("%s (%d failed)\n", failures ? "FAILED" : "all passed", failures);
    return failures ? 1 : 0;
}
