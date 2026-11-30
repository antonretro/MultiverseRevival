// Level text (Message Block / NPC / Speech Point): "\n" escapes become line breaks (as GameStateMessageBlock does) and
// wrapped lines fit the banner. With a game data folder: every message in Demo 2.1's BeginnerBrothers/1 ("Brothers
// Super", the "...do\nwith Mario Multiverse!\nToads will be..." banner) shows no literal "\n" and fits the screen.
// Run: build/mvr_level_text_tests [game data folder (Demo 2.1)]
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <string>
#include "engine/assets/Level.h"
#include "engine/ui/BitmapFont.h"
#include "game/ui/LevelText.h"

using namespace mvr;
namespace fs = std::filesystem;

static int failures = 0;
static void check(bool ok, const std::string& what) {
    if (!ok) {
        ++failures;
        std::printf("FAIL %s\n", what.c_str());
    }
}

int main(int argc, char** argv) {
    check(unescapeLevelText("a\\nb") == "a\nb", "\\n -> line break");
    check(unescapeLevelText("a\\r\\nb") == "a\nb", "\\r\\n -> one line break");
    check(unescapeLevelText("a\\tb") == "a b", "\\t -> space");
    check(unescapeLevelText("a\r\nb\rc\td") == "a\nb\nc d", "real CR LF / CR / tab");
    check(unescapeLevelText("C:\\\\path") == "C:\\\\path", "other backslashes stay");
    check(unescapeLevelText("end\\") == "end\\", "a trailing backslash stays");

    // A speech bubble next to the window edge stays inside it.
    check(clampBubbleLeft(-30, 120, 416) == 2, "a bubble over a speaker at the left edge starts at the margin");
    check(clampBubbleLeft(380, 120, 416) == 416 - 120 - 2, "...and one at the right edge ends at the margin");
    check(clampBubbleLeft(100, 120, 416) == 100, "...and one in the middle stays where it is");
    check(clampBubbleLeft(5, 500, 416) == 2, "...and one wider than the view sits at the left margin");

    std::vector<BitmapFont> fonts{BitmapFont::fixedGrid()};
    if (argc > 1) {
        try { fonts.push_back(BitmapFont::load((fs::path(argv[1]) / "Resources" / "Sprite").string(), true)); }
        catch (...) { check(false, "game font loads"); }
    }
    const std::string longMsg = unescapeLevelText(
        "Welcome to the longest message block anyone ever placed in a level, it just keeps going and going\\n"
        "Second line\\nAVeryLongWordWithoutAnySpacesThatIsWiderThanTheWholeBannerItselfForSure\\n\\nafter a blank line");
    for (const BitmapFont& f : fonts) {
        const auto lines = wrapLevelText(f, longMsg, 200);
        bool fits = lines.size() >= 6;
        for (const auto& l : lines) fits = fits && f.textWidth(l) <= 200 && l.find('\\') == std::string::npos;
        check(fits, "a long multi-line message wraps inside 200 px (" + std::to_string(lines.size()) + " lines)");
        check(std::find(lines.begin(), lines.end(), std::string("Second line")) != lines.end(), "hard breaks are kept");
        check(std::find(lines.begin(), lines.end(), std::string()) != lines.end(), "a blank line is kept");
    }
    check(wrapLevelText(fonts[0], "", 100).size() == 1, "empty text is one empty line");
    for (const BitmapFont& f : fonts) {  // fitText: one line that never runs out of its box
        const std::string cut = fitText(f, "A very long player name that does not fit", 60);
        check(f.textWidth(cut) <= 60 && cut.size() >= 3 && cut.substr(cut.size() - 3) == "...", "fitText cuts with ... inside the width");
        check(fitText(f, "Short", 200) == "Short", "fitText keeps text that fits");
    }

    if (argc > 1) {
        const fs::path lvl = fs::path(argv[1]) / "Resources" / "Map" / "BeginnerBrothers" / "1.sfmb_map";
        int messages = 0;
        try {
            const Level level = loadLevel(lvl.string());
            std::function<void(const nlohmann::json&)> scan = [&](const nlohmann::json& j) {
                if (j.is_object()) {
                    if (j.contains("Message") && j["Message"].is_string()) {
                        ++messages;
                        const std::string t = unescapeLevelText(j["Message"].get<std::string>());
                        check(t.find("\\n") == std::string::npos, "no literal \\n left: " + t.substr(0, 40));
                        for (const BitmapFont& f : fonts)
                            for (const auto& l : wrapLevelText(f, t, 416 - 48)) check(f.textWidth(l) <= 416 - 48, "banner line fits: " + l);
                    }
                    for (const auto& kv : j.items()) scan(kv.value());
                } else if (j.is_array()) {
                    for (const auto& v : j) scan(v);
                }
            };
            scan(level.raw);
        } catch (const std::exception& e) {
            check(false, std::string("load ") + lvl.string() + ": " + e.what());
        }
        check(messages > 0, "Brothers Super has messages");
    }
    std::printf(failures ? "level text tests: %d FAILED\n" : "level text tests passed\n", failures);
    return failures ? 1 : 0;
}
