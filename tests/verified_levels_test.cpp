// Verified levels list (game/levels/VerifiedLevels.h + the LEVELS hub): the verdict file, SHA-1 of the level bytes, the
// load + draw verdicts, the badges (Looks right / Revival / Differs from 2.1 / Not checked yet / Broken), Looks-right-first
// order, broken levels hidden (a search still finds them), the "Only show ready levels" button and its config setting, the
// broken-level question, the Revival path and the player's own levels (never filtered). No window.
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
        CHECK(verified::classify(nullptr) == VerifyMark::Unchecked, "Not in the file: Not checked yet");
        CHECK(verified::classify(nullptr, false) == VerifyMark::Broken, "Not in the file and our loader cannot read it: broken");
        e.load = Verdict::Pass;
        CHECK(verified::classify(&e) == VerifyMark::Unchecked, "Load PASS, draw untested: Not checked yet");
        e.draw = Verdict::Fail;
        CHECK(verified::classify(&e) == VerifyMark::Differs, "Load PASS, draw FAIL: Differs from 2.1");
        e.draw = Verdict::Pass;
        CHECK(verified::classify(&e) == VerifyMark::Verified, "Load and draw PASS (play not run yet): Looks right");
        CHECK(verified::classify(&e, false) == VerifyMark::Broken, "PASS but our loader cannot read the file: broken");
        e.load = Verdict::NotComparable;
        e.draw = Verdict::NotComparable;
        e.reason = "needs 7.8 (Demo 2.1 refused: Mario.exe exited before Stage::LoadJsonMap)";
        CHECK(verified::classify(&e) == VerifyMark::Unchecked, "A 7.8 level Demo 2.1 refuses: Not checked yet");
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
        CHECK(verified::classify(&e) == VerifyMark::Unchecked, "A stage pack container is not a Revival level");
        CHECK(std::string(verified::badgeText(VerifyMark::Verified)) == "Looks right" && std::string(verified::badgeText(VerifyMark::Revival)) == "Revival" &&
                  std::string(verified::badgeText(VerifyMark::Differs)) == "Differs from 2.1" &&
                  std::string(verified::badgeText(VerifyMark::Unchecked)) == "Not checked yet" &&
                  std::string(verified::badgeText(VerifyMark::Broken)) == "Broken" && !*verified::badgeText(VerifyMark::Listed),
              "Badge texts (Listed, the player's own, has none)");
        CHECK(verified::sortRank(VerifyMark::Verified) < verified::sortRank(VerifyMark::Revival) &&
                  verified::sortRank(VerifyMark::Revival) < verified::sortRank(VerifyMark::Differs) &&
                  verified::sortRank(VerifyMark::Differs) < verified::sortRank(VerifyMark::Unchecked) &&
                  verified::sortRank(VerifyMark::Unchecked) < verified::sortRank(VerifyMark::Broken),
              "Order: Looks right, Revival, Differs, Not checked yet, Broken");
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
    levels[shaOf(map / "Verified.sfmb_map")] = entry("PASS", "UNTESTED", "PASS", "");
    levels[shaOf(map / "LoadOnly.sfmb_map")] = entry("PASS", "UNTESTED", "FAIL", "");  // draw differs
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
        hub.setOnlyReady(false);  // the default is On; these blocks test the full list
        bool saved = false, savedValue = false;
        hub.setOnlyReadyHook([&](bool on) { saved = true; savedValue = on; });
        hub.open();
        hub.setTab(LevelsHub::Tab::Game);
        CHECK(hub.totalCount() == 6, "GAME tab scans all six levels");
        const size_t reads = hub.hashReads();
        CHECK(reads == 6, "Each level file is read once for its hash");
        std::vector<std::string> names = shownNames(hub);
        CHECK(names.size() == 4 && has(names, "Verified.sfmb_map") && has(names, "LoadOnly.sfmb_map") && has(names, "RevivalOnly.sfmb_map") &&
                  has(names, "Unknown.sfmb_map"),
              "Default list: every level but the broken ones");
        CHECK(!has(names, "LoadFail.sfmb_map") && !has(names, "Crashes.sfmb_map"), "Broken levels (load FAIL, crash) stay hidden");
        CHECK(names.size() == 4 && names[0] == "Verified.sfmb_map" && names[1] == "RevivalOnly.sfmb_map" && names[2] == "LoadOnly.sfmb_map" &&
                  names[3] == "Unknown.sfmb_map",
              "Order: Looks right, Revival, Differs from 2.1, Not checked yet");
        for (size_t i = 0; i < hub.gameLevels().size(); ++i) {
            const std::string f = fs::path(hub.gameLevels()[i].path).filename().string();
            if (f == "Verified.sfmb_map") CHECK(hub.gameMark(i) == VerifyMark::Verified, "Looks right on the load + draw PASS level");
            if (f == "LoadOnly.sfmb_map") CHECK(hub.gameMark(i) == VerifyMark::Differs, "Differs from 2.1 on the draw FAIL level");
            if (f == "Unknown.sfmb_map") CHECK(hub.gameMark(i) == VerifyMark::Unchecked, "Not checked yet on a level with no data");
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

        // The "Only show ready levels" button: Off by default, on lists the Looks right levels only.
        CHECK(!hub.onlyReady(), "Switched off for this block");
        hub.pressReadyButton();
        CHECK(hub.onlyReady() && saved && savedValue, "The button turns it on and hands the setting to config");
        names = shownNames(hub);
        CHECK(names.size() == 1 && names[0] == "Verified.sfmb_map", "Only show ready levels: just the Looks right level");
        hub.filter().title = "Crashes";
        hub.applyFilter();
        CHECK(hub.shownCount() == 0, "With it on, a search does not bring a broken level back");
        hub.filter() = {};
        hub.pressReadyButton();
        CHECK(!hub.onlyReady() && saved && !savedValue && hub.shownCount() == 4, "The button turns it off again");

        // A differing level plays without a question.
        for (int row = 0; row < static_cast<int>(hub.shownCount()); ++row) {
            hub.setFocusRow(row);
            if (fs::path(hub.focusedLevel()->path).filename() == "LoadOnly.sfmb_map") break;
        }
        hub.update(press(&UiInput::confirm));
        CHECK(hub.runAction("Play") == LevelsHub::Action::Play, "A Differs from 2.1 level plays without a question");

        // A search finds a hidden broken level, marked; playing it asks first.
        hub.filter().title = "Crashes";
        hub.applyFilter();
        CHECK(hub.shownCount() == 1, "A search names a broken level: it is listed");
        hub.setFocusRow(0);
        const std::string brokenPath = hub.focusedLevel()->path;
        hub.update(press(&UiInput::confirm));
        CHECK(hub.popupOpen(), "Confirm on the broken row opens its actions");
        CHECK(hub.runAction("Play") == LevelsHub::Action::None && hub.popupOpen(), "Play on a broken level asks first");
        CHECK(hub.update(press(&UiInput::confirm)) == LevelsHub::Action::None && !hub.popupOpen(), "The default answer (Back) plays nothing");
        hub.update(press(&UiInput::confirm));
        hub.runAction("Play");
        CHECK(hub.runAction("Play anyway") == LevelsHub::Action::Play && hub.chosenPath() == brokenPath, "Play anyway plays the broken level");
        CHECK(!hub.popupOpen(), "and the question is gone");
        hub.filter() = {};
        hub.applyFilter();

        CHECK(hub.padButton(PadButton::RightStick) && hub.onlyReady() && savedValue && hub.shownCount() == 1,
              "The pad shortcut (right stick click) toggles it too");
        hub.padButton(PadButton::RightStick);
        CHECK(!hub.onlyReady() && hub.shownCount() == 4, "and back off");
    }

    // --- a data folder with no parity reference (SM64, SML, Ours, v5.22 .map sets): listed, Not checked yet ---
    {
        const fs::path other = root / "SM64 Data", otherMap = other / "Resources" / "Map" / "Bob-omb";
        fs::create_directories(otherMap);
        fs::copy_file(mock / "Koopa Keep.sfmb_map", otherMap / "Unreferenced.sfmb_map");
        LevelsHub hub(my.string(), {data.string(), other.string()}, std::make_shared<MockStageService>(mock.string()));
        hub.setVerifiedTable(table());
        hub.setOnlyReady(false);  // the default is On; these blocks test the full list
        hub.open();
        hub.setTab(LevelsHub::Tab::Game);
        const std::vector<std::string> names = shownNames(hub);
        CHECK(has(names, "Unreferenced.sfmb_map"), "A level from a folder with no parity reference is listed by default");
        for (size_t i = 0; i < hub.gameLevels().size(); ++i)
            if (fs::path(hub.gameLevels()[i].path).filename() == "Unreferenced.sfmb_map")
                CHECK(hub.gameMark(i) == VerifyMark::Unchecked, "and marked Not checked yet");
        hub.setOnlyReady(true);
        CHECK(!has(shownNames(hub), "Unreferenced.sfmb_map"), "Only show ready levels leaves it out");
        fs::remove_all(other);
    }

    // --- the setting is remembered in config.json ---
    {
        GameConfig c;
        CHECK(c.onlyReadyLevels, "Config default: Only show ready levels On");
        c.onlyReadyLevels = true;
        const std::string cfg = (root / "config.json").string();
        CHECK(c.save(cfg), "Config saves");
        GameConfig back;
        CHECK(back.load(cfg) && back.onlyReadyLevels, "OnlyReadyLevels comes back from config.json");
        CHECK(readAll(cfg).find("\"OnlyReadyLevels\"") != std::string::npos, "Saved as \"OnlyReadyLevels\"");
        LevelsHub hub(my.string(), {data.string()}, std::make_shared<MockStageService>(mock.string()));
        hub.setVerifiedTable(table());
        hub.setOnlyReady(false);  // the default is On; these blocks test the full list
        hub.setOnlyReady(back.onlyReadyLevels);
        hub.open();
        hub.setTab(LevelsHub::Tab::Game);
        CHECK(hub.onlyReady() && hub.shownCount() == 1, "A hub given the saved setting lists the ready level only");
    }

    // --- On by default; approved_levels.json makes a level ready whatever the verdict file says ---
    {
        LevelsHub hub(my.string(), {data.string()}, std::make_shared<MockStageService>(mock.string()));
        verified::Table t = table();
        hub.setVerifiedTable(t);
        hub.open();
        hub.setTab(LevelsHub::Tab::Game);
        CHECK(hub.onlyReady(), "Only show ready levels is On by default");
        CHECK(shownNames(hub).size() == 1, "and lists just the Looks right level");
        nlohmann::json ap = nlohmann::json::object();
        ap[shaOf(map / "Unknown.sfmb_map")] = {{"id", "x"}, {"name", "Unknown"}};
        verified::Table t2 = table();
        CHECK(t2.loadApprovedText(nlohmann::json{{"version", 1}, {"levels", ap}}.dump()) && t2.approvedCount() == 1, "approved_levels.json loads");
        hub.setVerifiedTable(t2);
        CHECK(has(shownNames(hub), "Unknown.sfmb_map") && shownNames(hub).size() == 2, "An approved level with no verdict entry is ready");
    }

    // --- MY LEVELS: never filtered, never badged ---
    {
        LevelsHub hub(my.string(), {data.string()}, std::make_shared<MockStageService>(mock.string()));
        hub.setVerifiedTable(table());
        hub.setOnlyReady(false);  // the default is On; these blocks test the full list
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

    // --- ONLINE: unknown stages listed as Not checked yet, a downloaded copy matched by its bytes ---
    {
        LevelsHub hub(my.string(), {data.string()}, std::make_shared<MockStageService>(mock.string()));
        hub.setVerifiedTable(table());
        hub.setOnlyReady(false);  // the default is On; these blocks test the full list
        hub.open();
        hub.setTab(LevelsHub::Tab::Online);
        hub.update({});
        hub.update({});
        CHECK(hub.totalCount() == 8 && hub.shownCount() == 8, "ONLINE: stages with no verdict are listed by default");
        CHECK(hub.onlineMark(0) == VerifyMark::Unchecked, "marked Not checked yet");
        hub.setOnlyReady(true);
        CHECK(hub.shownCount() == 0, "Only show ready levels hides them");
        hub.setOnlyReady(false);
        int coin = -1;
        for (int row = 0; row < static_cast<int>(hub.shownCount()); ++row) {
            hub.setFocusRow(row);
            if (hub.focusedStage()->title == "Coin Heaven") coin = row;
        }
        hub.setFocusRow(coin);
        hub.update(press(&UiInput::confirm));
        CHECK(hub.runAction("Download & Play stage") == LevelsHub::Action::Play, "Download & Play a stage");
        hub.setOnlyReady(true);
        const std::vector<std::string> names = shownNames(hub);
        CHECK(names.size() == 1 && names[0] == "Coin Heaven", "Its downloaded copy hashes to a Looks right entry: listed when ready-only");
        size_t ci = 0;
        for (size_t i = 0; i < hub.onlineStages().size(); ++i)
            if (hub.onlineStages()[i].title == "Coin Heaven") ci = i;
        CHECK(hub.onlineMark(ci) == VerifyMark::Verified, "and badged Looks right");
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
