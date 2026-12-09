// Verified levels list (game/levels/VerifiedLevels.h + the LEVELS hub): the verdict file, SHA-1 of the level bytes, the
// badges, Verified-first order, the default hide / "Show unverified" button and its config setting, the broken-level
// question, the Revival path and the player's own levels (never filtered). No window.
// Run: build/mvr_verified_levels_tests   (exit code 0 = all passed)
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <algorithm>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <memory>
#include <nlohmann/json.hpp>
#include "engine/platform/GamePad.h"
#include "game/levels/LevelLibrary.h"
#include "game/levels/StageService.h"
#include "game/levels/VerifiedLevels.h"
#include "game/states/GameConfig.h"
#include "game/states/LevelsHub.h"

using namespace mvr;
namespace fs = std::filesystem;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

static std::string readAll(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}

static std::string shaOf(const fs::path& p) { return verified::sha1Hex(readAll(p)); }

static UiInput press(bool UiInput::*key) {
    UiInput in;
    in.*key = true;
    return in;
}

// The rows the hub shows now, by file name (focus walks every row).
static std::vector<std::string> shownNames(LevelsHub& hub) {
    std::vector<std::string> out;
    const int extra = hub.tab() == LevelsHub::Tab::Mine ? 1 : 0;
    for (int row = 0; row < static_cast<int>(hub.shownCount()); ++row) {
        hub.setFocusRow(row + extra);
        if (const LevelInfo* lv = hub.focusedLevel()) out.push_back(fs::path(lv->path).filename().string());
        else if (const StageMeta* s = hub.focusedStage()) out.push_back(s->title);
    }
    return out;
}

static bool has(const std::vector<std::string>& v, const std::string& s) { return std::find(v.begin(), v.end(), s) != v.end(); }

int main() {
    // --- the pieces ---
    CHECK(verified::sha1Hex("") == "da39a3ee5e6b4b0d3255bfef95601890afd80709", "SHA-1 of nothing");
    CHECK(verified::sha1Hex("abc") == "a9993e364706816aba3e25717850c26c9cd0d89d", "SHA-1 of abc");
    CHECK(verified::sha1Hex(std::string(56, 'b')) == "049adea016c8a8e3b7a9054aeeaa8643453bebd9", "SHA-1 across the padding block");
    CHECK(verified::sha1Hex(std::string(1000, 'a')) == "291e9a6c66994949b57ba5e650361e98fc36b1ba", "SHA-1 of many blocks");
    {
        using verified::Verdict;
        verified::Entry e;
        CHECK(verified::classify(nullptr) == VerifyMark::Hidden, "Not in the file: hidden");
        e.load = Verdict::Pass;
        CHECK(verified::classify(&e) == VerifyMark::Listed, "Load PASS, play / draw untested: listed, no badge");
        e.play = e.draw = Verdict::Pass;
        CHECK(verified::classify(&e) == VerifyMark::Verified, "Load, play and draw PASS: Verified");
        CHECK(verified::classify(&e, false) == VerifyMark::Broken, "PASS but our loader cannot read the file: broken");
        e = {};
        e.load = Verdict::Fail;
        CHECK(verified::classify(&e) == VerifyMark::Broken, "Load FAIL: broken");
        e = {};
        e.load = Verdict::Pass;
        e.reason = "Crashes the original at the second pipe";
        CHECK(verified::classify(&e) == VerifyMark::Broken, "Reason says crash: broken");
        e.reason = "no goal";
        CHECK(verified::classify(&e) == VerifyMark::Broken, "Reason says no goal: broken");
        e.reason = "Unfinishable";
        CHECK(verified::classify(&e) == VerifyMark::Broken, "Reason says unfinishable: broken");
        e = {};
        e.load = Verdict::NotComparable;
        e.reason = "uses Revival-only objects";
        CHECK(verified::classify(&e) == VerifyMark::Revival, "NOT-COMPARABLE and it loads here: Revival");
        CHECK(verified::classify(&e, false) == VerifyMark::Broken, "NOT-COMPARABLE but it does not load here: broken");
        e.bot = 0;
        CHECK(verified::classify(&e) == VerifyMark::Broken, "Revival level the Level bot could not finish: broken");
        e.bot = 1;
        CHECK(verified::classify(&e) == VerifyMark::Revival, "Revival level the Level bot finished: Revival");
        e = {};
        e.load = Verdict::Untested;
        e.revivalOnly = true;
        CHECK(verified::classify(&e) == VerifyMark::Revival, "revival_only marker: Revival");
        e = {};
        e.load = Verdict::Pass;
        e.reason = "needs-revival";
        CHECK(verified::classify(&e) == VerifyMark::Revival, "Reason needs-revival: Revival");
        e = {};
        e.load = Verdict::NotComparable;
        e.reason = "stage pack (container, not a stage)";
        CHECK(verified::classify(&e) == VerifyMark::Hidden, "A stage pack container is not a Revival level");
        CHECK(std::string(verified::badgeText(VerifyMark::Verified)) == "Verified" && std::string(verified::badgeText(VerifyMark::Revival)) == "Revival" &&
                  std::string(verified::badgeText(VerifyMark::Broken)) == "Broken" && !*verified::badgeText(VerifyMark::Listed),
              "Badge texts (Listed has none)");
        verified::Table t;
        CHECK(!t.loadText("{}") && !t.loadText("not json"), "A file without levels is refused");
        CHECK(t.loadText(R"({"version":1,"levels":{"D35D4E5805CC278A8E3B05A4FD75A7056C730C83":{"name":"+Let's Go!+ [1534160356270936115].sfmb_map",
              "load":"PASS","play":"UNTESTED","draw":"UNTESTED","reason":""}}})"),
              "The verdict file format loads");
        CHECK(t.find("d35d4e5805cc278a8e3b05a4fd75a7056c730c83") != nullptr, "Lookup by hash (upper-case keys folded)");
        CHECK(t.findByOnlineId("1534160356270936115") != nullptr && t.findByOnlineId("999") == nullptr, "Lookup by the Discord id in the name");
    }

    // --- a game data folder, MyLevels and a mock online service ---
    const fs::path root = fs::temp_directory_path() / ("mvr_verified_test_" + std::to_string(SDL_GetTicks64() ^ static_cast<uint64_t>(std::time(nullptr))));
    fs::remove_all(root);
    const fs::path my = root / "MyLevels", mock = root / "mock", data = root / "Fake Data", map = data / "Resources" / "Map" / "Pack";
    CHECK(MockStageService::seed(mock.string()), "Mock service seeds its folder");
    fs::create_directories(map);
    fs::create_directories(my);
    fs::create_directories(data / "Resources" / "GameThemes" / "SMB");  // SMB "installed" (Download & Play needs the style)
    fs::create_directories(data / "Resources" / "GameThemes" / "SMW");
    struct Lv { const char* src; const char* file; };
    const Lv lvs[] = {{"Goomba Gardens", "Verified.sfmb_map"}, {"Pipe Maze Mini", "LoadOnly.sfmb_map"}, {"Brick Bridge Dash", "LoadFail.sfmb_map"},
                      {"Koopa Keep", "Unknown.sfmb_map"}, {"Snowy Steps", "RevivalOnly.sfmb_map"}, {"Night Run", "Crashes.sfmb_map"}};
    for (const Lv& l : lvs) fs::copy_file(mock / (std::string(l.src) + ".sfmb_map"), map / l.file);
    fs::copy_file(mock / "Tiny Trial.sfmb_map", my / "My own level.sfmb_map");  // the player's own, not in the verdict file
    fs::copy_file(mock / "Brick Bridge Dash.sfmb_map", my / "My copy of a failing level.sfmb_map");  // own, even though it hashes as FAIL
    auto entry = [](const char* load, const char* play, const char* draw, const char* reason) {
        return nlohmann::json{{"name", "x"}, {"load", load}, {"play", play}, {"draw", draw}, {"reason", reason}};
    };
    nlohmann::json levels = nlohmann::json::object();
    levels[shaOf(map / "Verified.sfmb_map")] = entry("PASS", "PASS", "PASS", "");
    levels[shaOf(map / "LoadOnly.sfmb_map")] = entry("PASS", "UNTESTED", "UNTESTED", "");
    levels[shaOf(map / "LoadFail.sfmb_map")] = entry("FAIL", "UNTESTED", "UNTESTED", "tile 12,4 differs");
    levels[shaOf(map / "RevivalOnly.sfmb_map")] = entry("NOT-COMPARABLE", "UNTESTED", "UNTESTED", "needs-revival: Revival-only objects");
    levels[shaOf(map / "Crashes.sfmb_map")] = entry("PASS", "UNTESTED", "UNTESTED", "crash in the original at x=300");
    levels[shaOf(mock / "Coin Heaven.sfmb_map")] = entry("PASS", "PASS", "PASS", "");  // an online stage, matched once downloaded
    const std::string verdicts = nlohmann::json{{"version", 1}, {"levels", levels}}.dump();
    auto table = [&] { verified::Table t; t.loadText(verdicts); return t; };

    // --- GAME tab: default list, badges, order, hashing once ---
    {
        LevelsHub hub(my.string(), {data.string()}, std::make_shared<MockStageService>(mock.string()));
        hub.setVerifiedTable(table());
        bool saved = false, savedValue = false;
        hub.setShowUnverifiedHook([&](bool on) { saved = true; savedValue = on; });
        hub.open();
        hub.setTab(LevelsHub::Tab::Game);
        CHECK(hub.totalCount() == 6, "GAME tab scans all six levels");
        const size_t reads = hub.hashReads();
        CHECK(reads == 6, "Each level file is read once for its hash");
        std::vector<std::string> names = shownNames(hub);
        CHECK(names.size() == 3 && has(names, "Verified.sfmb_map") && has(names, "LoadOnly.sfmb_map") && has(names, "RevivalOnly.sfmb_map"),
              "Default list: Verified, load PASS and Revival levels only");
        CHECK(!has(names, "Unknown.sfmb_map"), "A level not in the verdict file is hidden by default");
        CHECK(!has(names, "LoadFail.sfmb_map") && !has(names, "Crashes.sfmb_map"), "Broken levels (load FAIL, crash) are hidden by default");
        CHECK(!names.empty() && names.front() == "Verified.sfmb_map", "Verified levels sort first");
        CHECK(names.size() == 3 && names[1] == "RevivalOnly.sfmb_map", "Revival levels sort right after Verified");
        for (size_t i = 0; i < hub.gameLevels().size(); ++i) {
            const std::string f = fs::path(hub.gameLevels()[i].path).filename().string();
            if (f == "Verified.sfmb_map") CHECK(hub.gameMark(i) == VerifyMark::Verified, "Verified badge on the all-PASS level");
            if (f == "LoadOnly.sfmb_map") CHECK(hub.gameMark(i) == VerifyMark::Listed, "No badge on a load-only PASS level");
            if (f == "RevivalOnly.sfmb_map") CHECK(hub.gameMark(i) == VerifyMark::Revival, "Revival badge on the Revival-only level");
            if (f == "LoadFail.sfmb_map" || f == "Crashes.sfmb_map") CHECK(hub.gameMark(i) == VerifyMark::Broken, "Broken mark on a broken level");
        }
        hub.filter().title = "o";
        hub.applyFilter();
        hub.filter() = {};
        hub.applyFilter();
        hub.update({});
        hub.update({});
        CHECK(hub.hashReads() == reads, "Re-filtering and frames read no files (hash cache by path + time + size)");

        // The "Show unverified" button: Off by default, on shows everything, broken last.
        CHECK(!hub.showUnverified(), "Show unverified is Off by default");
        hub.pressUnverifiedButton();
        CHECK(hub.showUnverified() && saved && savedValue, "The button turns it on and hands the setting to config");
        names = shownNames(hub);
        CHECK(names.size() == 6, "Show unverified: every level is listed");
        CHECK(names.size() == 6 && names.front() == "Verified.sfmb_map", "Verified still first");
        CHECK(names.size() == 6 && (names[4] == "LoadFail.sfmb_map" || names[4] == "Crashes.sfmb_map") &&
                  (names[5] == "LoadFail.sfmb_map" || names[5] == "Crashes.sfmb_map"),
              "Broken levels are listed last (under the red Broken label)");

        // The broken-level question.
        int brokenRow = -1, fineRow = -1;
        for (int row = 0; row < static_cast<int>(hub.shownCount()); ++row) {
            hub.setFocusRow(row);
            const std::string f = fs::path(hub.focusedLevel()->path).filename().string();
            if (f == "Crashes.sfmb_map") brokenRow = row;
            if (f == "LoadOnly.sfmb_map") fineRow = row;
        }
        hub.setFocusRow(fineRow);
        hub.update(press(&UiInput::confirm));
        CHECK(hub.runAction("Play") == LevelsHub::Action::Play, "A listed level plays without a question");
        hub.setFocusRow(brokenRow);
        const std::string brokenPath = hub.focusedLevel()->path;
        hub.update(press(&UiInput::confirm));
        CHECK(hub.popupOpen(), "Confirm on the broken row opens its actions");
        CHECK(hub.runAction("Play") == LevelsHub::Action::None && hub.popupOpen(), "Play on a broken level asks first");
        CHECK(hub.update(press(&UiInput::confirm)) == LevelsHub::Action::None && !hub.popupOpen(), "The default answer (Back) plays nothing");
        hub.update(press(&UiInput::confirm));
        hub.runAction("Play");
        CHECK(hub.runAction("Play anyway") == LevelsHub::Action::Play && hub.chosenPath() == brokenPath, "Play anyway plays the broken level");
        CHECK(!hub.popupOpen(), "and the question is gone");

        hub.pressUnverifiedButton();
        CHECK(!hub.showUnverified() && saved && !savedValue && hub.shownCount() == 3, "The button turns it off again");
        CHECK(hub.padButton(PadButton::RightStick) && hub.showUnverified() && savedValue && hub.shownCount() == 6,
              "The pad shortcut (right stick click) toggles it too");
        hub.padButton(PadButton::RightStick);
        CHECK(!hub.showUnverified() && hub.shownCount() == 3, "and back off");
    }

    // --- a data folder with no parity reference (SM64, SML, Ours, v5.22 .map sets): listed normally, no badge ---
    {
        const fs::path other = root / "SM64 Data", otherMap = other / "Resources" / "Map" / "Bob-omb";
        fs::create_directories(otherMap);
        fs::copy_file(mock / "Koopa Keep.sfmb_map", otherMap / "Unreferenced.sfmb_map");
        LevelsHub hub(my.string(), {data.string(), other.string()}, std::make_shared<MockStageService>(mock.string()));
        hub.setVerifiedTable(table());
        hub.open();
        hub.setTab(LevelsHub::Tab::Game);
        const std::vector<std::string> names = shownNames(hub);
        CHECK(has(names, "Unreferenced.sfmb_map"), "A level from a folder with no parity reference is listed by default");
        CHECK(!has(names, "Unknown.sfmb_map"), "An unknown level in a referenced folder (Demo 2.1) stays hidden");
        for (size_t i = 0; i < hub.gameLevels().size(); ++i)
            if (fs::path(hub.gameLevels()[i].path).filename() == "Unreferenced.sfmb_map")
                CHECK(hub.gameMark(i) == VerifyMark::Listed, "and it has no badge");
        fs::remove_all(other);
    }

    // --- the setting is remembered in config.json ---
    {
        GameConfig c;
        CHECK(!c.showUnverified, "Config default: Show unverified Off");
        c.showUnverified = true;
        const std::string cfg = (root / "config.json").string();
        CHECK(c.save(cfg), "Config saves");
        GameConfig back;
        CHECK(back.load(cfg) && back.showUnverified, "ShowUnverified comes back from config.json");
        CHECK(readAll(cfg).find("\"ShowUnverified\"") != std::string::npos, "Saved as \"ShowUnverified\"");
        LevelsHub hub(my.string(), {data.string()}, std::make_shared<MockStageService>(mock.string()));
        hub.setVerifiedTable(table());
        hub.setShowUnverified(back.showUnverified);
        hub.open();
        hub.setTab(LevelsHub::Tab::Game);
        CHECK(hub.showUnverified() && hub.shownCount() == 6, "A hub given the saved setting lists everything");
    }

    // --- MY LEVELS: never filtered, never badged ---
    {
        LevelsHub hub(my.string(), {data.string()}, std::make_shared<MockStageService>(mock.string()));
        hub.setVerifiedTable(table());
        hub.open();
        hub.setTab(LevelsHub::Tab::Mine);
        const std::vector<std::string> names = shownNames(hub);
        CHECK(hub.shownCount() == hub.totalCount() && has(names, "My own level.sfmb_map") && has(names, "My copy of a failing level.sfmb_map"),
              "MY LEVELS lists the player's levels, unknown and failing ones too");
        hub.setFocusRow(1);
        for (int row = 1; row <= static_cast<int>(hub.shownCount()); ++row) {
            hub.setFocusRow(row);
            if (hub.focusedLevel() && fs::path(hub.focusedLevel()->path).filename() == "My copy of a failing level.sfmb_map") break;
        }
        hub.update(press(&UiInput::confirm));
        CHECK(hub.runAction("Play") == LevelsHub::Action::Play, "Own level plays without the broken question");
        CHECK(hub.hashReads() == 0, "MY LEVELS reads no files for hashes");
    }

    // --- ONLINE: unknown stages hidden, a downloaded copy matched by its bytes ---
    {
        LevelsHub hub(my.string(), {data.string()}, std::make_shared<MockStageService>(mock.string()));
        hub.setVerifiedTable(table());
        hub.open();
        hub.setTab(LevelsHub::Tab::Online);
        hub.update({});
        hub.update({});
        CHECK(hub.totalCount() == 8 && hub.shownCount() == 0, "ONLINE: stages with no verdict are hidden by default");
        hub.setShowUnverified(true);
        CHECK(hub.shownCount() == 8, "Show unverified lists them");
        int coin = -1;
        for (int row = 0; row < static_cast<int>(hub.shownCount()); ++row) {
            hub.setFocusRow(row);
            if (hub.focusedStage()->title == "Coin Heaven") coin = row;
        }
        hub.setFocusRow(coin);
        hub.update(press(&UiInput::confirm));
        CHECK(hub.runAction("Download & Play stage") == LevelsHub::Action::Play, "Download & Play a stage");
        hub.setShowUnverified(false);
        const std::vector<std::string> names = shownNames(hub);
        CHECK(names.size() == 1 && names[0] == "Coin Heaven", "Its downloaded copy hashes to a Verified entry: listed by default");
        size_t ci = 0;
        for (size_t i = 0; i < hub.onlineStages().size(); ++i)
            if (hub.onlineStages()[i].title == "Coin Heaven") ci = i;
        CHECK(hub.onlineMark(ci) == VerifyMark::Verified, "and badged Verified");
    }

    // --- no verdict file: nothing filtered or badged ---
    {
        LevelsHub hub(my.string(), {data.string()}, std::make_shared<MockStageService>(mock.string()));
        hub.setVerifiedTable({});
        hub.open();
        hub.setTab(LevelsHub::Tab::Game);
        CHECK(hub.shownCount() == 6 && hub.hashReads() == 0, "Without a verdict file every level shows and nothing is hashed");
    }

    fs::remove_all(root);
    std::printf(failures ? "\n%d check(s) FAILED\n" : "\nall checks passed\n", failures);
    return failures ? 1 : 0;
}
