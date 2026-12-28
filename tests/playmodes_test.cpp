// Stage Pack + Challenge checks (game/levels/PlayModes.h, game/states/PlayModeScreens.h).
// Run: build/mvr_playmodes_tests [game data folder ...]   Without folders only the data-free checks run.
// With the 2019 / v7.8 folder: the Classic pack's order (StagePack.json + NextStageName) and lives carried by the viewer.
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include "game/levels/PlayModes.h"
#include "game/net/LanRace.h"
#include "game/levels/ChallengePool.h"
#include "game/states/LevelViewer.h"
#include "game/states/PlayModeScreens.h"

namespace fs = std::filesystem;
using namespace mvr;

static int failures = 0;
#define CHECK(cond, msg) do { if (!(cond)) { std::printf("FAIL: %s\n", msg); ++failures; } else std::printf("ok: %s\n", msg); } while (0)

static void touch(const fs::path& p, const std::string& text = "x") { std::ofstream(p) << text; }

int main(int argc, char** argv) {
    // --- Pack order without data: a pack file with InitialStage, and a plain MY LEVELS folder ---
    const fs::path tmp = fs::temp_directory_path() / "mvr_playmodes_test";
    fs::remove_all(tmp);
    fs::create_directories(tmp / "Map" / "Pack");
    fs::create_directories(tmp / "My" / "Folder");
    fs::create_directories(tmp / "My" / "Downloaded");
    for (const char* n : {"1-1", "1-2", "Bonus", "Start"}) touch(tmp / "Map" / "Pack" / (std::string(n) + ".map"));
    touch(tmp / "Map" / "Pack" / "StagePack.json", R"({"Name": "Test Pack", "Creator": "Me", "InitialStage": "Start"})");
    for (const char* n : {"b", "a", "c"}) touch(tmp / "My" / "Folder" / (std::string(n) + ".sfmb_map"));
    touch(tmp / "My" / "Downloaded" / "d.sfmb_map");
    {
        const StagePackInfo p = loadStagePack((tmp / "Map" / "Pack").string(), "test", LevelSource::Game);
        CHECK(p.hasPackFile && p.name == "Test Pack" && p.creator == "Me", "StagePack.json Name / Creator read");
        CHECK(fs::path(firstStage(p)).stem() == "Start", "The run starts on InitialStage");
        CHECK(fs::path(nextStage(p, firstStage(p), "1-1")).stem() == "1-1", "NextStageName picks the next stage");
        CHECK(nextStage(p, firstStage(p), "").empty(), "An empty NextStageName ends a pack with a pack file");
        CHECK(nextStage(p, firstStage(p), "Nope").empty(), "A missing NextStageName file ends the pack");
        const StagePackInfo m = loadStagePack((tmp / "My" / "Folder").string(), "My levels", LevelSource::Mine);
        CHECK(!m.hasPackFile && m.name == "Folder", "A folder without a pack file is named after the folder");
        CHECK(fs::path(firstStage(m)).stem() == "a", "...starts on its first file by name");
        CHECK(fs::path(nextStage(m, firstStage(m), "")).stem() == "b", "...and goes on in file-name order");
        CHECK(nextStage(m, m.stages.back(), "").empty(), "...ending after the last file");
    }
    // --- Challenge rules ---
    {
        const ChallengeRules easy = challengeRules(ChallengeDifficulty::Easy, ChallengeLifeMode::Lives);
        const ChallengeRules hell = challengeRules(ChallengeDifficulty::Hell, ChallengeLifeMode::Lives);
        const ChallengeRules one = challengeRules(ChallengeDifficulty::Normal, ChallengeLifeMode::OneLife);
        CHECK(easy.startLives > hell.startLives && easy.skips > hell.skips, "EASY gives more lives and skips than HELL");
        CHECK(hell.skips == 0 && !hell.keepPower && challengeTime(300, hell) == 150, "HELL: no skips, no power carry, half time");
        CHECK(challengeTime(300, easy) == 300 && challengeTime(1, hell) == 1, "Time rule keeps at least 1");
        CHECK(one.startLives == 0, "One life: the first miss is game over");
        CHECK(std::string(challengeBgm(ChallengeDifficulty::Hard)) == "ChallengeHard", "Per-difficulty BGM names");
        ChallengeRun run;
        run.start({"a", "b", "c", "d"}, ChallengeDifficulty::Hard, ChallengeLifeMode::Lives, 7);
        const std::string first = run.current();
        CHECK(run.active() && run.planet() == 1 && !first.empty(), "A run starts on planet 1");
        run.cleared();
        CHECK(run.clearedCount() == 1 && run.planet() == 2 && run.current() != first, "Clearing counts and moves on");
        CHECK(run.skip() && run.skipsLeft() == 0 && run.clearedCount() == 1, "HARD has one skip; a skip does not count");
        CHECK(!run.skip(), "No skips left");
        run.cleared();
        run.cleared();
        CHECK(run.finished() && run.clearedCount() == 3 && run.current().empty(), "The list runs out (To be continued...)");
        ChallengeRecords rec;
        rec.load((tmp / "challenge.json").string());
        CHECK(rec.submit(ChallengeDifficulty::Hard, ChallengeLifeMode::Lives, 3, "2026-10-21"), "A first score is a best");
        CHECK(!rec.submit(ChallengeDifficulty::Hard, ChallengeLifeMode::Lives, 2, "2026-10-22"), "A lower one is not");
        CHECK(rec.save(), "Records save");
        ChallengeRecords again;
        again.load((tmp / "challenge.json").string());
        CHECK(again.best(ChallengeDifficulty::Hard, ChallengeLifeMode::Lives).cleared == 3 &&
              again.best(ChallengeDifficulty::Easy, ChallengeLifeMode::Lives).cleared == 0, "Records load back per difficulty");
    }
    // LAN races consume the same ordered room frames on every device.
    {
        using R = LanRace;
        R race;
        race.start(LanMode::Royale, 2, 1);
        race.advance({R::Death});
        race.advance({R::Death});
        CHECK(!race.complete && race.runners[0].lives == 1, "Royale always starts with three lives");
        race.advance({R::Death});
        CHECK(race.final && race.winner() == 1 && race.rank(0) == 0, "Last standing wins Royale");
        race.restart(true);
        race.advance({R::Goal, R::Goal});
        CHECK(race.final && race.winner() == -1 && race.runners[0].lives == 3, "Same tick is a draw on replay");
        race.restart(true);
        race.advance({R::Nothing, R::Goal});
        CHECK(race.final && race.winner() == 1, "Guest can win Royale immediately");
        race.start(LanMode::Challenge, 4, 2);
        race.advance({R::Goal, R::Death, R::Death, R::Leave});
        CHECK(!race.complete && race.runners[0].split == 1, "Challenge waits for other racers");
        race.advance({R::Nothing, R::Goal, R::Death});
        CHECK(race.complete && !race.final && race.rank(0) == 1 && !race.rank(2) && !race.rank(3),
              "Out and disconnected racers do not block the next planet");
        race.restart(false);
        CHECK(race.runners[1].lives == 1 && !race.runners[2].active() && race.clock == 0, "Lives carry between planets");
        race.advance({R::Nothing, R::Goal});
        race.advance({});
        race.advance({R::Goal});
        CHECK(race.complete && !race.final && race.winner() == 1, "Fastest total can change");
        race.restart(false);
        race.advance({R::Goal, R::Goal});
        CHECK(race.final && race.winner() == 1 && race.runners[1].total == 4, "Three planets decide the winner");
        race.restart(true);
        CHECK(race.planet == 0 && race.runners[1].total == 0 && race.runners[2].active() && !race.runners[3].active(),
              "Replay resets the course and restores eliminated racers");
        race.start(LanMode::Challenge, 2, 1);
        race.advance({R::Death, R::Death});
        CHECK(race.final && race.winner() == -1, "No survivors is a draw");
        CHECK(R::time(3661) == "1:01.01", "The timer counts game ticks");
    }
    {
        RaceCourse course, copy;
        course.difficulty = 3;
        course.oneLife = true;
        for (unsigned i = 0; i < 3; ++i) course.stages[i] = {{uint8_t(i), 7}, i};
        const auto bytes = course.pack(26);
        CHECK(bytes.size() == 26 && copy.unpack(bytes, 26) && copy.oneLife && copy.difficulty == 3 &&
              copy.stages[2].flags == 2 && copy.stages[1].bytes == course.stages[1].bytes, "Challenge course round trip");
        CHECK(course.pack(25).empty() && !copy.unpack(bytes, 25), "Whole course respects the transfer cap");
        auto bad = bytes;
        bad.pop_back();
        CHECK(!copy.unpack(bad, 26), "Reject truncated course");
        bad = bytes;
        bad.push_back(0);
        CHECK(!copy.unpack(bad, 27), "Reject trailing data");
        bad = bytes;
        bad[5] = 4;
        CHECK(!copy.unpack(bad, 26), "Reject invalid stage flags");
        course.stages[0].bytes.clear();
        CHECK(course.pack(26).empty(), "Reject missing planet");
    }
    {
        ChallengeScreen c;
        UiInput left, ok;
        left.left = ok.confirm = true;
        c.open(nullptr, false, true);
        c.update(left);
        CHECK(c.update(ok) == ChallengeScreen::Action::Lan, "LAN races are accessible beside Play");
    }
    // --- Screens (input only) ---
    {
        ChallengeScreen c;
        c.open(nullptr);
        UiInput up; up.up = true;
        UiInput right; right.right = true;
        c.update(up);
        CHECK(!c.noHd(), "No HD styles is off at first");
        c.update(right);
        CHECK(c.noHd() && c.difficulty() == ChallengeDifficulty::Normal, "Right on No HD styles switches only that");
        c.update(up); c.update(up);
        c.update(right);
        CHECK(c.difficulty() == ChallengeDifficulty::Hard, "Right on Difficulty steps NORMAL -> HARD");
        UiInput down; down.down = true;
        c.update(down); c.update(down); c.update(down);
        UiInput ok; ok.confirm = true;
        CHECK(c.update(ok) == ChallengeScreen::Action::Start, "Start starts");
        {
            const auto hd = [](const std::string& s) { return s == "NSMBU"; };
            LevelInfo a, b, sub, bad;
            a.style = "SMB3"; b.style = "NSMBU"; sub.style = "SMW"; sub.subStyles = {"NSMBU"}; bad.style = "SMB"; bad.tags = {"Buggy"};
            CHECK(challengeAllows(a, true, hd) && !challengeAllows(b, true, hd) && !challengeAllows(sub, true, hd), "No HD styles leaves HD levels out");
            CHECK(challengeAllows(b, false, hd) && challengeAllows(sub, false, hd), "with the switch off they are in");
            CHECK(!challengeAllows(bad, false, hd), "a level tagged Buggy never comes up");
        }
        CHECK(challengeCourse("Ours / Single stages", "StickmanMeadow"), "Standalone courses still qualify");
        for (const char* n : {"1-1", "3-4", "Classic1-1", "Classic3-4"})
            CHECK(challengeCourse("Base / CandyNights", n), "Numbered Candy Nights course qualifies");
        for (const char* n : {"HubWorld", "PlaceError", "PlacePrincess", "PlaceVictory"})
            CHECK(!challengeCourse("Base / CandyNights", n), "Special rooms stay out of the shuffle");
        CHECK(!challengeCourse("Demo / Custom pack", "1-1"), "Other packs stay separate");
        ChallengeRun trip;
        trip.start({"one", "two", "three"}, ChallengeDifficulty::Hard, ChallengeLifeMode::Lives, 42);
        ChallengePlanetScreen planet;
        planet.open(trip);
        auto action = planet.update({});
        if (action == ChallengePlanetScreen::Action::None) action = planet.update({});
        CHECK(action == ChallengePlanetScreen::Action::Go, "A run starts without a second confirmation");
        trip.cleared();
        planet.open(trip, true);
        CHECK(planet.heading() == "Level Clear!", "Challenge celebrates a level, not a pack");
        planet.update(down);
        CHECK(planet.update(ok) == ChallengePlanetScreen::Action::Skip && trip.skip(), "Skip advances a planet");
        planet.open(trip);
        CHECK(planet.heading() == "Planet 3", "Skipping does not show a win");
        CHECK(trip.planet() == 3 && trip.clearedCount() == 1 && trip.skipsLeft() == 0, "Skipped planets never add points");
        CHECK(planet.update(ok) == ChallengePlanetScreen::Action::Go, "Play is focused again after a skip");
        planet.update(down);
        CHECK(planet.update(ok) != ChallengePlanetScreen::Action::Skip, "An exhausted skip cannot be used");
        CHECK(planet.warning(), "Quit asks first");
        CHECK(planet.update(ok) == ChallengePlanetScreen::Action::None && !planet.warning(), "Keep playing is the safe default");
        StagePackScreen s;
        std::vector<StagePackInfo> packs(3);
        for (int i = 0; i < 3; ++i) packs[i].name = "P" + std::to_string(i);
        s.open(packs, 0);
        const kit::FRect row2 = s.rowRect(2);
        s.pointer(static_cast<int>(row2.cx()), static_cast<int>(row2.cy()), true);
        CHECK(s.update({}) == StagePackScreen::Action::Play && s.selected() == 2, "Clicking a pack row plays it");
    }
    fs::remove_all(tmp);

    // --- With data: the real Classic pack and the viewer's lives carry-over ---
    if (argc > 1) {
        std::vector<std::string> dirs(argv + 1, argv + argc);
        const auto packs = scanStagePacks(dirs, "");
        CHECK(!packs.empty(), "Stage packs found in the data folders");
        const StagePackInfo& def = packs[defaultStagePack(packs)];
        std::printf("   default pack: %s (%s, %zu stages)\n", def.name.c_str(), def.group.c_str(), def.stages.size());
        CHECK(def.hasPackFile && fs::path(def.dir).filename() == "Classic", "NEW GAME's pack is Classic");
        CHECK(fs::path(firstStage(def)).stem() == "1-1", "Classic starts on 1-1");

        SDL_Init(SDL_INIT_VIDEO);
        IMG_Init(IMG_INIT_PNG);
        SDL_Window* win = SDL_CreateWindow("playmodes test", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
        SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
        {
            LevelViewer v(r, dirs);
            v.setStopAtGoal(true);
            v.newGame();
            v.openLevel(v.addLevelFile(firstStage(def)));
            const std::string next = v.levelData().value("NextStageName", std::string());
            const std::string second = nextStage(def, firstStage(def), next);
            CHECK(fs::path(second).stem() == "1-2", "Classic 1-1 -> 1-2 by NextStageName");
            v.setRunStats(5, 42, 12345);
            v.openNextStage(v.addLevelFile(second));
            CHECK(v.lives() == 5 && v.coins() == 42 && v.score() == 12345, "Lives, coins and score carry to the next stage");
            CHECK(fs::path(v.currentFile()).stem() == "1-2", "The next stage is open");
            v.setTimePercent(50);
            const int full = stageTimeLimit(v.levelData());
            v.openNextStage(v.currentLevel());
            CHECK(v.timeLeft() == std::max(1, full / 2), "The Challenge time rule halves the stage time");
            // Walk the chain to the end: it must end (no loop) on an empty NextStageName.
            std::string at = firstStage(def);
            int steps = 0;
            while (!at.empty() && steps < 64) {
                v.openLevel(v.addLevelFile(at));
                at = nextStage(def, at, v.levelData().value("NextStageName", std::string()));
                ++steps;
            }
            std::printf("   Classic chain: %d stages\n", steps);
            CHECK(at.empty() && steps >= 8, "The Classic chain reaches its last stage");
        }
        SDL_DestroyRenderer(r);
        SDL_DestroyWindow(win);
        SDL_Quit();
    }
    std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
