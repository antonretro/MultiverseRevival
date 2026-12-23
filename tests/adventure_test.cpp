// Beta 4 player experience, logic only (no data folders, temp folder only):
//   Classic Adventure: path from a pack (worlds 1-8, sub-areas left out), clearing courses, unlocked worlds,
//   save / load / backup round trip, a damaged main file falls back to the backup, slot delete, version 1 -> 2 migration.
//   Changelog: version order, welcome / what's new / nothing decisions, shown once after a version bump, the real file.
//   Tutorial tips: parse, tip per column, each tip once, key names, the real tutorial.json, editor tips.
// Run: build/mvr_adventure_tests [repo data/ours folder] [game Resources/Sprite folder, for the font]
#include <SDL.h>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <cstdlib>
#include <iterator>
#include <string>
#include "engine/assets/AbilityFlag.h"
#include "game/levels/Adventure.h"
#include "game/levels/MapShop.h"
#include "game/levels/Tutorial.h"
#include "game/levels/WorldMap.h"
#include "game/states/AdventureScreens.h"
#include "game/states/AvatarScreens.h"
#include "game/states/PlayModeScreens.h"
#include "game/states/GameConfig.h"
#include "game/ui/Changelog.h"

using namespace mvr;
namespace fs = std::filesystem;

static int failures = 0;
static void check(bool ok, const std::string& what) {
    if (!ok) {
        ++failures;
        std::printf("FAIL %s\n", what.c_str());
    }
}

static StagePackInfo classicPack() {
    StagePackInfo p;
    p.name = "Classic";
    p.dir = "Map/Classic";
    p.hasPackFile = true;
    p.initialStage = "1-1";
    for (int w = 8; w >= 1; --w)
        for (int l = 4; l >= 1; --l) p.stages.push_back("Map/Classic/" + std::to_string(w) + "-" + std::to_string(l) + ".map");
    p.stages.push_back("Map/Classic/4-2Sky.map");
    p.stages.push_back("Map/Classic/Bonus1.map");
    p.stages.push_back("Map/Classic/8-4Underwater.map");
    return p;
}

int main(int argc, char** argv) {
    // --- path ---
    const adventure::Path path = adventure::buildPath(classicPack());
    check(path.courses.size() == 32, "Classic: 32 courses (sub-areas and bonus rooms left out), got " + std::to_string(path.courses.size()));
    check(path.worlds.size() == 8, "Classic: 8 worlds");
    check(!path.courses.empty() && path.courses.front().stem == "1-1" && path.courses.back().stem == "8-4", "Classic: 1-1 first, 8-4 last");
    check(path.worlds.size() == 8 && path.worlds[2].courses.size() == 4 && path.courses[path.worlds[2].courses[0]].stem == "3-1",
          "World 3 holds 3-1..3-4");
    check(path.courses.size() > 5 && path.courses[5].mapX == -1, "map nodes start unplaced (world map later)");
    {
        int w = 0, l = 0;
        check(adventure::parseCourseStem("8-4", w, l) && w == 8 && l == 4, "parse 8-4");
        check(!adventure::parseCourseStem("4-2Sky", w, l) && !adventure::parseCourseStem("Bonus1", w, l) &&
                  !adventure::parseCourseStem("-1", w, l),
              "sub-areas are not courses");
    }
    {
        StagePackInfo loose;
        loose.name = "Mine";
        loose.stages = {"a/Alpha.map", "a/Beta.map", "a/Gamma.map"};
        const adventure::Path lp = adventure::buildPath(loose);
        check(lp.courses.size() == 3 && lp.worlds.size() == 1, "a pack without numbered stages is one world");
    }

    // --- progress ---
    profile::Profile who;
    who.name = "Anton";
    who.avatar.set(3, 4, 0xFF0000FF);
    adventure::Slot s = adventure::newSlot(who, path);
    check(s.used && s.course == "1-1" && s.name == "Anton" && s.lives == adventure::kStartLives, "new slot at 1-1");
    check(adventure::unlockedWorlds(s, path) == 1, "new slot: world 1 only");
    for (int i = 0; i < 4; ++i) adventure::clearCourse(s, path, i);
    check(s.course == "2-1" && adventure::unlockedWorlds(s, path) == 2, "after 1-4: next 2-1, world 2 open");
    adventure::clearCourse(s, path, 0);  // replaying 1-1 does not move progress back
    check(s.course == "2-1", "replaying an old course keeps the furthest course");
    check(s.hasCleared("1-3") && !s.hasCleared("2-1"), "cleared list");
    adventure::clearCourse(s, path, 31);
    check(s.finished && adventure::unlockedWorlds(s, path) == 8, "clearing 8-4 finishes the adventure");
    check(adventure::formatPlayTime(3725) == "1:02:05" && adventure::formatPlayTime(65) == "1:05", "play time text");

    // --- save / load / backup ---
    const fs::path dir = fs::temp_directory_path() / "mvr_adventure_test";
    std::error_code ec;
    fs::remove_all(dir, ec);
    adventure::SaveStore store(dir.string());
    check(!store.load(), "no file yet: load reports nothing");
    adventure::Slot a = adventure::newSlot(who, path);
    a.lives = 7;
    a.coins = 42;
    a.score = 12345;
    a.big = true;
    a.form = 1;  // Fire
    a.playSeconds = 600;
    a.lastPlayed = 1764000000;
    adventure::clearCourse(a, path, 0);
    store.slot(1) = a;
    check(store.save(), "first save");
    check(!fs::exists(store.backupFile()), "no backup before there was a file");
    adventure::SaveStore again(dir.string());
    check(again.load() && !again.fromBackup(), "load the saved file");
    {
        const adventure::Slot& b = again.slot(1);
        check(b.used && b.name == "Anton" && b.course == "1-2" && b.lives == 7 && b.coins == 42 && b.score == 12345 && b.big && b.form == 1 &&
                  b.playSeconds == 600 && b.lastPlayed == 1764000000 && b.hasCleared("1-1") && b.avatar.get(3, 4) == 0xFF0000FFu,
              "round trip keeps every field (name, avatar, progress, lives, coins, score, power-up, time)");
        check(!again.slot(0).used && !again.slot(2).used, "other slots stay empty");
        check(again.lastPlayedSlot() == 1, "last played slot");
    }
    again.slot(1).score = 99999;
    check(again.save() && fs::exists(again.backupFile()), "second save writes a backup first");
    {
        adventure::SaveStore bak(dir.string());
        std::ifstream in(bak.backupFile());
        std::string text((std::istreambuf_iterator<char>(in)), {});
        check(text.find("12345") != std::string::npos && text.find("99999") == std::string::npos, "backup holds the previous save");
    }
    {  // damaged main file: the backup loads
        std::ofstream(again.file(), std::ios::trunc) << "{ broken";
        adventure::SaveStore b(dir.string());
        check(b.load() && b.fromBackup() && b.slot(1).score == 12345, "a damaged main file falls back to the backup");
        check(b.save(), "save after a backup load");
        adventure::SaveStore c(dir.string());
        std::ifstream in(c.backupFile());
        std::string text((std::istreambuf_iterator<char>(in)), {});
        check(text.find("12345") != std::string::npos, "a damaged main file never replaces the good backup");
    }
    {  // delete
        adventure::SaveStore d(dir.string());
        d.load();
        check(d.erase(1) && !d.slot(1).used, "delete empties the slot");
        adventure::SaveStore e(dir.string());
        e.load();
        check(!e.slot(1).used && e.lastPlayedSlot() == -1, "the delete is saved");
        check(!e.erase(5), "deleting a slot that does not exist fails");
    }
    {  // migration: version 1 (World / Level numbers, flat Big)
        const nlohmann::json v1 = nlohmann::json::parse(
            R"({"Version": 1, "Slots": [{"Name": "Old", "World": 3, "Level": 2, "Life": 5, "Coin": 10, "Score": 800, "Big": true}, null, null]})");
        int from = -1;
        const auto slots = adventure::fromJson(v1, &from);
        check(from == 1 && slots.size() == 3 && slots[0].used && slots[0].course == "3-2" && slots[0].lives == 5 && slots[0].big &&
                  slots[0].form == 0,
              "version 1 save moves to version 2 (World/Level -> LastStage)");
        const nlohmann::json v2 = adventure::toJson(slots);
        check(v2.value("Version", 0) == adventure::kSaveVersion && v2["Slots"][0]["LastStage"] == "3-2", "migrated save writes version 2");
        std::ofstream(dir / "adventure_saves.json", std::ios::trunc) << v1.dump();
        adventure::SaveStore m(dir.string());
        check(m.load() && m.loadedVersion() == 1 && m.slot(0).course == "3-2", "store loads a version 1 file");
        m.save();
        adventure::SaveStore m2(dir.string());
        check(m2.load() && m2.loadedVersion() == adventure::kSaveVersion, "after a save it is version 2 on disk");
        const auto bad = adventure::fromJson(nlohmann::json::parse(R"({"Version": 2, "Slots": [{"Life": "x", "Coin": 500}]})"));
        check(bad[0].used && bad[0].lives == adventure::kStartLives && bad[0].coins == 99, "bad fields keep defaults / clamp");
    }
    fs::remove_all(dir, ec);

    // --- changelog ---
    using changelog::compareVersions;
    check(compareVersions("1.0 Beta", "1.0 Beta 2") < 0 && compareVersions("1.0 Beta 2", "1.0 Beta 10") < 0 &&
              compareVersions("1.0 Beta 10", "1.0") < 0 && compareVersions("1.0", "1.0.1") < 0 && compareVersions("1.0.1", "1.1 Beta") < 0 &&
              compareVersions("1.0 Beta 4", "1.0 Beta 4") == 0,
          "version order");
    using changelog::Show;
    check(changelog::decide("", false, "1.0 Beta 4") == Show::Welcome, "first launch: welcome");
    check(changelog::decide("", true, "1.0 Beta 4") == Show::WhatsNew, "a Beta 1-3 config: what's new");
    check(changelog::decide("1.0 Beta 3", true, "1.0 Beta 4") == Show::WhatsNew, "older version seen: what's new");
    check(changelog::decide("1.0 Beta 9.1", true, "1.0 Beta 9.2") == Show::WhatsNew && compareVersions("1.0 Beta 9", "1.0 Beta 9.1") < 0 &&
              compareVersions("1.0 Beta 9.2", "1.0 Beta 10") < 0 && compareVersions("1.0 Beta 9.2", "1.0 Beta 9.10") < 0,
          "a point release (Beta 9.2) is newer: what's new");
    check(changelog::decide("1.0 Beta 4", true, "1.0 Beta 4") == Show::None, "same version: nothing");
    check(changelog::decide("1.0 Beta 5", true, "1.0 Beta 4") == Show::None, "newer seen (downgrade): nothing");
    {  // shown once after a version bump, through the config file
        GameConfig cfg;
        std::string current = "1.0 Beta 3";
        int shows = 0;
        auto run = [&](bool hadConfig) {
            if (changelog::decide(cfg.lastVersionSeen, hadConfig, current) != Show::None) {
                ++shows;
                cfg.lastVersionSeen = current;
            }
            GameConfig back;
            back.fromJson(cfg.toJson());
            cfg = back;
        };
        run(false);
        check(shows == 1 && cfg.lastVersionSeen == "1.0 Beta 3", "first run shows once and remembers the version");
        run(true);
        run(true);
        check(shows == 1, "no more shows on the same version");
        current = "1.0 Beta 4";
        run(true);
        check(shows == 2, "a version bump shows What's new");
        run(true);
        check(shows == 2, "...once");
    }
    const std::string sample = R"({"Versions": [
        {"Version": "1.0 Beta 4", "Title": "B4", "Changes": ["four", "More"]},
        {"Version": "1.0 Beta 3", "Title": "B3", "Changes": ["three"]},
        {"Version": "1.0 Beta", "Title": "B1", "Changes": ["one"]}]})";
    const auto entries = changelog::parse(sample);
    check(entries.size() == 3 && entries[0].changes.size() == 2, "parse changelog");
    check(changelog::since(entries, "1.0 Beta 3", "1.0 Beta 4").size() == 1, "since Beta 3: only Beta 4");
    check(changelog::since(entries, "", "1.0 Beta 3").size() == 2, "nothing seen, current Beta 3: Beta 3 and Beta 1");
    check(changelog::parse("{oops").empty(), "bad changelog: empty");
    check(!changelog::toLines(entries).empty() && changelog::toLines(entries)[0] == "1.0 Beta 4 - B4", "changelog lines");
    {
        changelog::Entry longOne{"1.0", "", "", {"one two three four five six seven eight nine ten"}};
        const auto wrapped = changelog::toLines({longOne}, 20);
        bool fits = wrapped.size() >= 3 && wrapped[1].rfind("- one", 0) == 0 && wrapped[2].rfind("  ", 0) == 0;
        for (const auto& l : wrapped) fits = fits && l.size() <= 20;
        check(fits, "long changes wrap with a 2-space indent");
    }

    // --- tutorial tips ---
    const auto script = tutorial::parse(
        R"({"Level": "T.map", "Tips": [{"From": 0, "To": 10, "Title": "Walk", "Text": "Press {Left}"}, {"From": 10, "To": 20, "Title": "Jump", "Text": "{Jump}!"}]})");
    check(script.level == "T.map" && script.tips.size() == 2, "parse tutorial");
    tutorial::Tracker tr;
    check(tr.update(script, 2) == 0 && tr.update(script, 5) == 0 && tr.update(script, 12) == 1, "tips by column");
    check(tr.update(script, 5) == -1, "walking back does not repeat a tip");
    check(tr.seen().size() == 2, "both tips seen");
    check(tutorial::fillKeys("Press {Jump} and {Fly}", [](const std::string& a) { return a == "Jump" ? std::string("Z") : std::string(); }) ==
              "Press Z and Fly",
          "key names in tips");
    check(tutorial::editorTips().size() == 6, "six editor tips: place, erase, tools, themes, play-test, save");

    // --- world map: events, walking, secret exits, save ---
    {
        const auto wm = worldmap::parse(R"({"Areas": [{"World": 1, "Terrain": ["ggggggg", "ggggggg", "ggggggg"],
            "Nodes": [{"Id": "start", "Type": "Start", "X": 0, "Y": 1}, {"Id": "1-1", "Type": "Level", "Course": "1-1", "X": 2, "Y": 1, "Secret": true},
                      {"Id": "1-2", "Type": "Level", "Course": "1-2", "X": 4, "Y": 1}, {"Id": "star", "Type": "Pipe", "X": 2, "Y": 0, "To": "1:start"},
                      {"Id": "1-4", "Type": "Castle", "Course": "1-4", "X": 6, "Y": 1}],
            "Paths": [{"Id": "p1", "From": "start", "To": "1-1", "Cells": [[1, 1]]},
                      {"Id": "p2", "From": "1-1", "To": "1-2", "Cells": [[3, 1]], "Unlock": {"Node": "1-1", "Exit": "Normal"}},
                      {"Id": "ps", "From": "1-1", "To": "star", "Cells": [], "Unlock": {"Node": "1-1", "Exit": "Secret"}},
                      {"Id": "p3", "From": "1-2", "To": "1-4", "Cells": [[5, 1]], "Unlock": {"Node": "1-2", "Exit": "Normal"}}]},
            {"World": 2, "Terrain": ["ggg"], "Nodes": [{"Id": "start", "Type": "Start", "X": 1, "Y": 0}], "Paths": []}]})");
        check(wm.areas.size() == 2 && wm.areas[0].paths.size() == 4, "parse a world map");
        worldmap::Progress pr;
        bool rev = false;
        check(worldmap::pathFrom(wm.areas[0], pr, "start", 1, rev) == 0 && !rev, "start: the open path goes right");
        check(worldmap::pathFrom(wm.areas[0], pr, "1-1", 1, rev) < 0, "an uncleared level blocks the way on");
        check(worldmap::pathFrom(wm.areas[0], pr, "1-1", 3, rev) == 0 && rev, "...but Mario can walk back");
        const auto r = worldmap::route(wm.areas[0], wm.areas[0].paths[0], false);
        check(r.size() == 3 && r[0][0] == 0 && r[2][0] == 2, "route: node, cells, node");
        auto opened = worldmap::clearNode(wm, 0, "1-1", "Normal", pr);
        check(opened.size() == 1 && opened[0] == "p2" && pr.done.count("1-1"), "clearing 1-1 reveals p2 (event)");
        check(worldmap::clearNode(wm, 0, "1-1", "Normal", pr).empty(), "clearing it again reveals nothing new");
        check(worldmap::pathFrom(wm.areas[0], pr, "1-1", 0, rev) < 0, "the secret path stays hidden after a normal clear");
        opened = worldmap::clearNode(wm, 0, "1-1", "Secret", pr);
        check(opened.size() == 1 && opened[0] == "ps", "the secret exit reveals the secret path (red dot)");
        check(worldmap::pathFrom(wm.areas[0], pr, "1-1", 0, rev) == 2, "the secret path leads up to the warp pipe");
        worldmap::clearNode(wm, 0, "1-2", "Normal", pr);
        worldmap::clearNode(wm, 0, "1-4", "Normal", pr);
        check(pr.done.count("1-4") == 1, "a cleared castle stays destroyed (done)");
        int area = -1;
        std::string node;
        check(worldmap::parseLink("1:start", area, node) && area == 1 && node == "start" && !worldmap::parseLink("x", area, node), "pipe links");
        {  // a data-driven picture map (WorldMaps/<id>/map.json): one picture per area instead of terrain, hidden exit nodes
            const auto pm = worldmap::parse(R"({"MapId": "test", "Name": "Test map", "Areas": [{"World": 1, "Image": "world1.png",
                "DoneImage": "world1_done.png", "ImageX": 3, "ImageY": 3, "ImageScale": 2, "Cols": 26, "Rows": 13,
                "Nodes": [{"Id": "1-1", "Type": "Level", "Course": "1-1", "X": 4, "Y": 7},
                          {"Id": "next", "Type": "Pipe", "X": 5, "Y": 7, "To": "1:2-1", "Hidden": true}],
                "Paths": [{"Id": "pn", "From": "1-1", "To": "next", "Cells": [], "Unlock": {"Node": "1-1", "Exit": "Normal"}}]}]})");
            check(pm.id == "test" && pm.name == "Test map" && pm.areas.size() == 1, "picture map: id and name");
            const worldmap::Area& pa = pm.areas[0];
            check(pa.picture() && pa.image == "world1.png" && pa.doneImage == "world1_done.png" && pa.imageX == 3 && pa.imageScale == 2,
                  "picture map: the area picture");
            check(pa.width() == 26 && pa.height() == 13, "picture map: its size in cells without terrain");
            check(pa.nodes.size() == 2 && pa.nodes[1].hidden && !pa.nodes[0].hidden, "picture map: a hidden exit node");
            worldmap::Progress pp;
            pp.node = "1-1";
            worldmap::clearNode(pm, 0, "1-1", "Normal", pp);
            bool rev = false;
            check(worldmap::pathFrom(pa, pp, "1-1", 1, rev) == 0 && !rev, "picture map: an exit right next to its node is walkable");
            const auto back = worldmap::parse(worldmap::toJson(pm).dump());
            check(back.id == "test" && back.areas[0].picture() && back.areas[0].nodes[1].hidden, "picture map: JSON round trip");
        }
        {  // the world map Shop (game/levels/MapShop.h)
            const auto& items = mapshop::catalog();
            check(!items.empty() && items[0].kind == mapshop::Kind::Life, "shop: the extra life comes first");
            const mapshop::Item* wall = nullptr;
            for (const auto& it : items)
                if (it.bit == ability::WallJump) wall = &it;
            check(wall != nullptr && wall->kind == mapshop::Kind::Card, "shop: sells the wall jump card");
            for (const auto& it : items) check(it.bit != ability::NoJump && it.bit != ability::NoAccel, "shop: no rule cards on the shelf");
            check(mapshop::price(items[0], 1) == 30 && mapshop::price(items[0], 2) == 45 && mapshop::price(items[0], 8) > mapshop::price(items[0], 7),
                  "shop: prices go up per world");
            adventure::Slot s;
            s.lives = 3;
            check(!mapshop::buy(s, items[0], 1) && mapshop::whyNot(s, items[0], 1) == "Not enough coins", "shop: no coins, no sale");
            mapshop::bankCoins(s, 100);
            check(s.bank == 100, "shop: cleared-course coins are banked");
            check(mapshop::buy(s, items[0], 1) && s.lives == 4 && s.bank == 70, "shop: an extra life costs its price");
            check(mapshop::buy(s, *wall, 1) && mapshop::cardCount(s, ability::WallJump) == 1 && s.bank == 70 - mapshop::price(*wall, 1), "shop: a card goes in the inventory");
            check(!mapshop::arm(s, ability::SpinJump) && s.armedCard == 0, "shop: can't pick a card you don't have");
            check(mapshop::arm(s, ability::WallJump) && s.armedCard == ability::WallJump, "shop: pick a card for the next course");
            check(!mapshop::cardUsable(ability::WallJump, true, false, 0), "shop: no card on a level with its own ability rules");
            check(!mapshop::cardUsable(ability::WallJump, false, true, 0), "shop: no card on a level with clear conditions");
            check(!mapshop::cardUsable(ability::WallJump, false, false, ability::WallJump), "shop: no card for a move the level already has");
            check(mapshop::cardUsable(ability::WallJump, false, false, 0), "shop: a card works on a plain level");
            const auto saved = adventure::fromJson(adventure::toJson(std::vector<adventure::Slot>{[&] { auto c = s; c.used = true; return c; }()}));
            check(saved[0].bank == s.bank && mapshop::cardCount(saved[0], ability::WallJump) == 1 && saved[0].armedCard == ability::WallJump,
                  "shop: bank, cards and the picked card are saved in the slot");
            check(mapshop::useArmed(s) == ability::WallJump && mapshop::cardCount(s, ability::WallJump) == 0 && s.armedCard == 0,
                  "shop: a card is used up when its course starts");
            s.lives = mapshop::kMaxLives;
            s.bank = 1000;
            check(!mapshop::buy(s, items[0], 1) && mapshop::whyNot(s, items[0], 1) == "Lives are full", "shop: lives can't go past 99");
        }
        worldmap::Progress synced;
        worldmap::syncFromCleared(wm, {"1-1", "1-2"}, synced);
        check(synced.revealed.count("p2") && synced.revealed.count("p3") && !synced.revealed.count("ps"), "re-sync from cleared courses");
        // The map state rides in the save slot.
        adventure::Slot ms = adventure::newSlot(who, path);
        ms.map = pr;
        ms.map.area = 1;
        ms.map.node = "start";
        const auto back = adventure::fromJson(adventure::toJson({ms}));
        check(back[0].map.area == 1 && back[0].map.node == "start" && back[0].map.revealed == pr.revealed && back[0].map.done == pr.done,
              "map position, revealed paths and done nodes are saved in the slot");
    }

    // --- menu sounds play once per change, never again on the frames after (Beta 4 hotfix: the icon grid repeated its
    // click every frame) ---
    {
        UiInput none, right, down;
        right.right = true;
        down.down = true;
        AvatarPickScreen pick;
        std::vector<std::pair<std::string, pixelart::Bitmap>> icons(12, {"x", pixelart::Bitmap(16, 16)});
        pick.open(icons, pixelart::Bitmap(16, 16));
        pick.update(right);
        check(pick.sound() == MenuSound::Move, "icon grid: a move clicks");
        pick.update(none);
        check(pick.sound().empty(), "icon grid: no sound on the next frame");
        pick.pointer(10, 40, false);
        pick.pointer(60, 40, false);
        pick.update(none);
        const bool hovered = !pick.sound().empty();
        pick.update(none);
        check(pick.sound().empty() && (hovered || true), "icon grid: a hover clicks at most once");
        adventure::SaveStore st;
        AdventureSlotScreen slots;
        slots.open(st, path, 0);
        slots.update(down);
        check(slots.sound() == MenuSound::Move, "save files: a move clicks");
        for (int i = 0; i < 3; ++i) {
            slots.update(none);
            check(slots.sound().empty(), "save files: silent while nothing changes");
        }
        adventure::Slot ws = adventure::newSlot(who, path);
        WorldSelectScreen worlds;
        worlds.open(ws, path);
        worlds.update(down);
        worlds.update(none);
        check(worlds.sound().empty(), "world list: silent while nothing changes");
        NamePromptScreen names;
        names.open("Player", true);
        names.update(right);
        names.update(none);
        check(names.sound().empty(), "name screen: silent while nothing changes");
        // One key press = exactly one sound over 2 s of 60 Hz logic ticks (menus update once per tick whatever the frame rate:
        // 60, a 144 Hz monitor or unlimited only change how often the screen is drawn).
        auto oneSound = [&](const char* what, auto& screen, const UiInput& press) {
            int sounds = 0;
            screen.update(press);
            sounds += screen.sound().empty() ? 0 : 1;
            for (int t = 0; t < 120; ++t) {
                screen.update(none);
                sounds += screen.sound().empty() ? 0 : 1;
            }
            check(sounds == 1, std::string(what) + ": one key press makes one sound in 2 s (got " + std::to_string(sounds) + ")");
        };
        pick.open(icons, pixelart::Bitmap(16, 16));
        oneSound("icon grid", pick, right);
        slots.open(st, path, 0);
        oneSound("save files", slots, down);
        worlds.open(ws, path);
        oneSound("world list", worlds, down);
        names.open("Player", true);
        oneSound("name screen", names, right);
        StagePackScreen packs;
        packs.open(std::vector<StagePackInfo>(3), 0);
        oneSound("stage packs", packs, down);
        ChallengeScreen ch;
        ch.open(nullptr);
        oneSound("challenge", ch, down);
    }

    // --- the real files ---
    if (argc > 1) {
        const fs::path ours = argv[1];
        std::ifstream in(ours / "changelog.json");
        std::string text((std::istreambuf_iterator<char>(in)), {});
        const auto real = changelog::parse(text);
        check(real.size() >= 4, "data/ours/changelog.json has Beta 1..4");
        check(!real.empty() && compareVersions(real.front().version, "1.0 Beta 4") >= 0, "the newest entry is Beta 4 or later");
        for (size_t i = 1; i < real.size(); ++i)
            check(compareVersions(real[i - 1].version, real[i].version) > 0, "changelog newest first: " + real[i].version);
        // Every changelog line wraps inside the What's new window's text box (game font when a sprite folder is given).
        {
            std::vector<BitmapFont> fonts{BitmapFont::fixedGrid()};
            if (argc > 2) {
                try { fonts.push_back(BitmapFont::load(argv[2])); } catch (...) { check(false, "game font loads from " + std::string(argv[2])); }
            }
            ChangelogScreen cs;
            const int w = cs.textArea().w;
            for (const BitmapFont& f : fonts)
                for (const std::string& raw : changelog::toLines(real, 100000))
                    for (const std::string& l : ChangelogScreen::wrapToWidth(f, raw, w))
                        check(f.textWidth(l) <= w, "wrapped changelog line fits the window: " + l);
            const auto bullet = ChangelogScreen::wrapToWidth(fonts.back(), "- " + std::string(30, 'x') + " " + std::string(30, 'y') + " tail words here", w);
            check(bullet.size() >= 2 && bullet[1].rfind("  ", 0) == 0, "a wrapped bullet continues with a hanging indent");
        }
        std::ifstream tin(ours / "Tutorial" / "tutorial.json");
        std::string ttext((std::istreambuf_iterator<char>(tin)), {});
        const auto ts = tutorial::parse(ttext);
        check(ts.level == "Tutorial.map" && ts.tips.size() >= 9, "tutorial.json: level + tips");
        for (size_t i = 1; i < ts.tips.size(); ++i) check(ts.tips[i].from == ts.tips[i - 1].to, "tutorial tips are back to back");
        check(fs::exists(ours / "Tutorial" / "Tutorial.map"), "tutorial level file exists");
        // The Classic world map: 8 islands, every course 1-1 .. 8-4 once, paths that walk cell by cell.
        std::ifstream min(ours / "WorldMap" / "classic.json");
        const auto cm = worldmap::parse(std::string((std::istreambuf_iterator<char>(min)), {}));
        check(cm.areas.size() == 8, "classic.json: 8 worlds");
        for (const auto& c : path.courses) {
            int a = 0, n = 0;
            check(cm.findCourse(c.stem, a, n) && a == c.world - 1, "map has course " + c.stem + " on its world's island");
        }
        for (const auto& a : cm.areas) {
            for (const auto& p : a.paths) {
                const auto rt = worldmap::route(a, p, false);
                bool step = rt.size() >= 2;
                for (size_t i = 1; i < rt.size(); ++i) step = step && std::abs(rt[i][0] - rt[i - 1][0]) + std::abs(rt[i][1] - rt[i - 1][1]) == 1;
                check(step, a.name + " path " + p.id + " moves one cell at a time");
            }
            for (const auto& n : a.nodes) check(a.cell(n.x, n.y) == 'g', a.name + " node " + n.id + " stands on grass");
            // From the start, clearing every level in order reaches the castle (and the pipe on worlds 1-7).
            worldmap::Progress p;
            for (const char* id : {"-1", "-2", "-3", "-4"}) worldmap::clearNode(cm, a.world - 1, std::to_string(a.world) + id, "Normal", p);
            size_t open = 0;
            for (const auto& pth : a.paths) open += worldmap::pathOpen(pth, p) ? 1 : 0;
            check(open == a.paths.size(), a.name + ": clearing x-1..x-4 opens every path");
        }
    }

    std::printf(failures ? "adventure tests: %d FAILED\n" : "adventure tests passed\n", failures);
    return failures ? 1 : 0;
}
