// Doors 6023 / keys 2025 / P-switches 6020: parsing, pairing and sub-stage names, plus the play behaviour against
// the decomp numbers quoted in game/objects/Door.h and game/states/LevelViewerDoors.cpp.
// Run: build/mvr_door_tests [game data folder ...]   (exit code 0 = all passed; the folders add the in-game checks)
#include <SDL.h>
#include <SDL_image.h>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include "engine/assets/LevelWriter.h"
#include "game/objects/Door.h"
#include "game/objects/Item.h"
#include "game/states/LevelViewer.h"

using namespace mvr;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

static bool nearf(float a, float b, float eps = 0.01f) { return std::fabs(a - b) < eps; }

static nlohmann::json stageWith(std::initializer_list<nlohmann::json> objects) {
    return nlohmann::json{{"EventObject", nlohmann::json(objects)}};
}

static void parsing() {
    const nlohmann::json stage = stageWith({
        {{"Type", 6023}, {"X", 100.0}, {"Y", 200.0}, {"Locked", true}, {"PairIndex", 3}, {"StageName", "Sub1"}, {"ResetStage", true}},
        {{"Type", 6020}, {"X", 50.0}, {"Y", 60.0}},
        {{"Type", 6023}, {"X", 300.0}, {"Y", 400.0}, {"PairIndex", 3}},
        {{"Type", 6023}, {"X", 500.0}, {"Y", 600.0}, {"PairIndex", -7}},
        {{"Type", 6023}, {"X", 700.0}, {"Y", 800.0}, {"PairIndex", -7}},
        {{"Type", 6023}, {"X", 900.0}, {"Y", 1000.0}, {"PairIndex", 9}},
        {{"Type", 1}, {"X", 1.0}, {"Y", 2.0}},
    });
    const std::vector<DoorInfo> doors = parseDoors(stage);
    CHECK(doors.size() == 5, "Doors: only EventObject 6023 are read");
    CHECK(nearf(doors[0].x, 100) && nearf(doors[0].y, 200), "Door: X/Y are pixels");
    CHECK(doors[0].pair == 3 && doors[0].locked && doors[0].resetStage && !doors[0].pSwitchDoor,
          "Door: PairIndex / Locked / ResetStage / PSwitchDoor");
    CHECK(doors[0].stage == "Sub1", "Door: StageName");
    CHECK(!doors[1].locked && doors[1].stage.empty(), "Door: missing properties default to off / empty");
    CHECK(doors[3].pair == -7, "Door: a negative PairIndex is kept (the data uses them)");

    CHECK(findDoorPair(doors, 0) == 1, "Pairing: the first other door with the same PairIndex");
    CHECK(findDoorPair(doors, 1) == 0, "Pairing: pairing is mutual");
    CHECK(findDoorPair(doors, 2) == 3, "Pairing: negative PairIndex values pair too");
    CHECK(findDoorPair(doors, 3) == 2, "Pairing: negative pairing is mutual");
    CHECK(findDoorPair(doors, 4) == -1, "Pairing: a lone door has no pair");
    CHECK(findDoorPair(doors, 9) == -1, "Pairing: out-of-range index has no pair");

    const std::vector<PSwitchInfo> switches = parsePSwitches(stage);
    CHECK(switches.size() == 1 && nearf(switches[0].x, 50) && nearf(switches[0].y, 60), "P-switch: 6020 X/Y");
    CHECK(parseDoors(nlohmann::json::object()).empty(), "Doors: a stage without EventObject has none");
    CHECK(parsePSwitches(nlohmann::json{{"EventObject", nullptr}}).empty(), "P-switch: a null list has none");

    CHECK(ownStageNumber("Main") == 0, "StageName: Main is stage 0");
    CHECK(ownStageNumber("Sub1") == 1 && ownStageNumber("Sub4") == 4, "StageName: Sub1..Sub4 are 1..4");
    CHECK(ownStageNumber("Sub5") == -1 && ownStageNumber("sub1") == -1 && ownStageNumber("") == -1,
          "StageName: anything else is no sub-stage");

    CHECK(isDoorObject("EventObject", 6023) && isDoorObject("EventObject", 6020), "Door layer: draws 6023 and 6020");
    CHECK(!isDoorObject("MapObject", 6023) && !isDoorObject("EventObject", 6021), "Door layer: nothing else");
}

// DoorKey::vfunction223 @ 0x00558260: frames 0x16..0x19; the key stays where it comes out (Item.h).
static void keyItem() {
    Item k(Item::Kind::Key, 5, 9);
    const auto room = [](int, int) { return TileCollision::None; };
    for (int i = 0; i < 40 && k.state() != Item::State::Active; ++i) k.tick(room, 0.3f);
    CHECK(k.state() == Item::State::Active, "Key: rises out of its block");
    CHECK(k.collectable(), "Key: a key is a pickup");
    CHECK(nearf(k.x(), 88), "Key: stays over the block it came out of");
    for (uint64_t t = 0; t < 16; t += 4) {
        const int f = k.frame(t);
        CHECK(f >= 0x16 && f <= 0x19, "Key: frames 22-25");
    }
    CHECK(k.frame(0) != k.frame(4) && k.frame(16) == k.frame(0), "Key: the 4 frames cycle");
    CHECK(!k.harmful(), "Key: collecting a key never hurts");
}

// --- Inside the game: a blank level (ground top at y = 208) ---
static void put(LevelViewer& v, const char* group, nlohmann::json o) {
    nlohmann::json& list = v.levelData()[group];
    if (!list.is_array()) list = nlohmann::json::array();
    list.push_back(std::move(o));
    v.objectsChanged();
}

static void inGame(const std::vector<std::string>& dirs) {
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("door test", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    {
        LevelViewer v(r, dirs);
        v.setStopAtGoal(true);
        PlayerInput up;
        up.up = true;

        // Two plain doors, same PairIndex: Up at one puts Mario at the other.
        v.newLevel("doormove");
        put(v, "EventObject", {{"Type", 6023}, {"X", 100.0}, {"Y", 208.0}, {"PairIndex", 1}});
        put(v, "EventObject", {{"Type", 6023}, {"X", 300.0}, {"Y", 208.0}, {"PairIndex", 1}});
        v.startPlaytest(100, 208);
        CHECK(v.doorCount() == 2 && v.doorPair(0) == 1 && v.doorPair(1) == 1, "Door: read from the level");
        CHECK(!v.doorLocked(0), "Door: a plain door is open");
        v.setTestInput(up);
        v.tick();
        CHECK(nearf(v.playerX(), 300), "Door: Up on one end moves Mario to its pair");

        // A locked pair: no key, no travel; one key opens both ends for good.
        v.newLevel("doorlock");
        put(v, "EventObject", {{"Type", 6023}, {"X", 100.0}, {"Y", 208.0}, {"PairIndex", 7}, {"Locked", true}});
        put(v, "EventObject", {{"Type", 6023}, {"X", 300.0}, {"Y", 208.0}, {"PairIndex", 7}, {"Locked", true}});
        v.startPlaytest(100, 208);
        CHECK(v.doorLocked(0) && v.doorLocked(1), "Door: Locked doors start closed");
        v.setTestInput(up);
        v.tick();
        CHECK(nearf(v.playerX(), 100), "Door: a locked door does not move Mario without a key");
        v.giveKeys(1);
        v.setTestInput({});
        for (int i = 0; i < 22; ++i) v.tick();  // the locked-door attempt added a 20-tick door cooldown
        v.setTestInput(up);
        v.tick();
        // B6, Demo 2.1 FUN_005e8980: the key is used at once, the pair opens and the same press takes Mario through.
        CHECK(v.keyCount() == 0 && v.keysFlying() == 0, "B6 Door: Up with a key uses the key up (no v7.8 flight)");
        CHECK(!v.doorLocked(0) && !v.doorLocked(1), "B6 Door: the key opens both ends at once (Door state 0x70)");
        CHECK(nearf(v.playerX(), 300), "B6 Door: and Mario goes through in the same press");
        v.setTestInput({});
        for (int i = 0; i < 22; ++i) v.tick();
        v.setTestInput(up);
        v.tick();
        CHECK(nearf(v.playerX(), 100) && v.keyCount() == 0, "B6 Door: the opened pair stays open, no second key needed");

        // Two keys, two pairs: each key opens only the pair of the door it flew to.
        v.newLevel("doortwo");
        put(v, "EventObject", {{"Type", 6023}, {"X", 100.0}, {"Y", 208.0}, {"PairIndex", 1}, {"Locked", true}});
        put(v, "EventObject", {{"Type", 6023}, {"X", 200.0}, {"Y", 208.0}, {"PairIndex", 1}, {"Locked", true}});
        put(v, "EventObject", {{"Type", 6023}, {"X", 300.0}, {"Y", 208.0}, {"PairIndex", 2}, {"Locked", true}});
        put(v, "EventObject", {{"Type", 6023}, {"X", 380.0}, {"Y", 208.0}, {"PairIndex", 2}, {"Locked", true}});
        v.startPlaytest(100, 208);
        v.giveKeys(2);
        v.setTestInput(up);
        v.tick();
        v.setTestInput({});
        for (int i = 0; i < 80; ++i) v.tick();
        CHECK(!v.doorLocked(0) && !v.doorLocked(1) && v.doorLocked(2) && v.doorLocked(3), "Two keys: the first key opens pair 1 only");
        CHECK(v.keyCount() == 1, "Two keys: the second key is still held");

        // KeyCoins: two in the level, collecting one reads 1 / 2.
        v.newLevel("keycoins");
        v.startPlaytest(100, 208);
        v.testPlaceBlock(5, 8, 2, 2024);
        v.testPlaceBlock(8, 8, 2, 2024);
        CHECK(v.keyCoinMax() == 2 && v.keyCoinCount() == 0, "KeyCoin: 0 / 2 at the start");
        v.testHitBlock(5, 8);
        v.setTestInput({});
        v.tick();
        CHECK(v.keyCoinCount() == 1 && v.keyCoinMax() == 2, "KeyCoin: collecting one reads 1 / 2");
        v.testHitBlock(8, 8);
        CHECK(v.keysFlying() == 1 && v.keyCount() == 0, "KeyCoin: the last one makes a key (Demo 2.1 FUN_004be330)");
        float kx0 = 0, ky0 = 0;
        CHECK(v.keyFlightAt(0, kx0, ky0) && std::fabs(kx0 - (8 * 16 + 8)) < 0.01f, "KeyCoin: the key appears on the last coin");
        for (int i = 0; i < 10; ++i) v.tick();
        CHECK(v.keyCoinCount() == 2 && v.keyCoinMax() == 2, "KeyCoin: the max stays 2 after the blocks are emptied (2 / 2)");
        for (int i = 0; i < 2 + 16 + 60; ++i) v.tick();  // 2 standing + 16 hop + 60 travel (FUN_004bf130 / 004bf2a0)
        CHECK(v.keysFlying() == 0 && v.keyCount() == 1, "KeyCoin key: flies to Mario and he holds it");
        float hx = 0, hy = 0;
        CHECK(v.heldKeyAt(0, hx, hy) && std::fabs(hx - v.playerX()) <= 1.0f, "Held key: follows Mario (standing: on his spot)");

        // Review B65 #1: a placed KeyCoin resting on a block that is bumped from below counts (it used to vanish uncounted).
        {
            v.newLevel("keyonblock");
            const int w = v.level().widthTiles;
            put(v, "Item", {{"Index", 7 * w + 5}, {"Type", 2024}});  // on top of the block at (5, 8)
            v.startPlaytest(100, 208);
            CHECK(v.keyCoinMax() == 1 && v.keyCoinCount() == 0, "KeyCoin on a block: 0 / 1 at the start");
            v.testPlaceBlock(5, 8, 1, 2001);  // a brick with a coin, hit from below
            v.testHitBlock(5, 8);
            CHECK(v.keyCoinCount() == 1 && v.keysFlying() == 1, "KeyCoin on a bumped block: counts (1 / 1) and makes the key");
            for (int i = 0; i < 4; ++i) v.tick();
            CHECK(v.keyCoinCount() == 1, "KeyCoin on a bumped block: counted once");
        }
        // Review B65 #2: a winged KeyCoin in a block counts once, when it is touched, not on the hit as well.
        {
            v.newLevel("wingedkey");
            v.startPlaytest(100, 208);
            v.testPlaceBlock(5, 8, 2, 2024);
            v.testPlaceBlock(9, 8, 2, 2024);
            v.testWingBlockItem(5, 8);
            v.testHitBlock(5, 8);
            CHECK(v.keyCoinCount() == 0 && v.keysFlying() == 0, "Winged KeyCoin out of a block: not counted on the hit (0 / 2)");
            v.testHitBlock(9, 8);
            CHECK(v.keyCoinCount() == 1 && v.keysFlying() == 0, "Winged KeyCoin: the plain one counts, no key yet (1 / 2)");
        }
        // Review B65 #5: KeyCoins are one-shot per level [I]: a trip to a sub-area and back does not bring them (or a 2nd key) back.
        {
            v.newLevel("keyfarm");
            const int w = v.level().widthTiles;
            put(v, "Item", {{"Index", 7 * w + 5}, {"Type", 2024}});
            v.startPlaytest(100, 208);
            v.testPlaceBlock(5, 8, 1, 2001);
            v.testHitBlock(5, 8);
            for (int i = 0; i < 2 + 16 + 60 + 4; ++i) v.tick();
            CHECK(v.keyCount() == 1, "Key farm: the KeyCoin's key is held");
            v.switchStage(1);
            v.switchStage(0);
            CHECK(v.keyCoinCount() == 1 && v.keyCoinMax() == 1, "Key farm: back in the stage the count stays 1 / 1");
            v.testPlaceBlock(5, 8, 1, 2001);
            v.testHitBlock(5, 8);
            for (int i = 0; i < 2 + 16 + 60 + 4; ++i) v.tick();
            CHECK(v.keyCount() == 1 && v.keysFlying() == 0, "Key farm: no second key");
        }

        // A Main door with no StageName, paired with a locked Sub1 door that names Main: the key opens both ends.
        v.newLevel("doorsub");
        put(v, "EventObject", {{"Type", 6023}, {"X", 100.0}, {"Y", 208.0}, {"PairIndex", 3}, {"Locked", true}});
        v.switchStage(1);
        put(v, "EventObject", {{"Type", 6023}, {"X", 200.0}, {"Y", 208.0}, {"PairIndex", 3}, {"Locked", true}, {"StageName", "Main"}});
        v.switchStage(0);
        v.startPlaytest(100, 208);
        v.giveKeys(1);
        v.setTestInput(up);
        v.tick();
        v.setTestInput({});
        for (int i = 0; i < 80; ++i) v.tick();
        CHECK(v.pairUnlockedForTest(0, 3) && v.pairUnlockedForTest(1, 3), "Door: a key opens a StageName-less Main door and its locked Sub1 return door");

        // HP mode: the hearts he has, and the second one he found, go along through a door to another area (HealthPoint.h carryOver);
        // starting the level again starts with InitialHP.
        {
            const auto hearts = [&] { v.levelData()["AbilityFlag"] = 0x1000; v.levelData()["InitialHP"] = 1; v.levelData()["MaxHP"] = 2; };
            v.newLevel("hearts");
            hearts();
            const int w = v.level().widthTiles;
            put(v, "Item", {{"Type", 2041}, {"Index", 12 * w + 9}});
            put(v, "EventObject", {{"Type", 6023}, {"X", 200.0}, {"Y", 208.0}, {"PairIndex", 5}, {"StageName", "Sub1"}});
            v.switchStage(1);
            hearts();
            put(v, "EventObject", {{"Type", 6023}, {"X", 200.0}, {"Y", 208.0}, {"PairIndex", 5}, {"StageName", "Main"}});
            v.switchStage(0);
            v.startPlaytest(100, 208);
            CHECK(v.health().enabled && v.health().hp == 1 && v.health().max == 1, "Hearts: the level starts with one");
            PlayerInput right;
            right.right = true;
            v.setTestInput(right);
            for (int i = 0; i < 240 && v.playerX() < 200; ++i) v.tick();
            v.setTestInput({});
            for (int i = 0; i < 60; ++i) v.tick();
            CHECK(v.health().hp == 2 && v.health().max == 2, "Hearts: the Heart Container gives the second one");
            v.setTestInput(up);
            v.tick();
            v.setTestInput({});
            for (int i = 0; i < 80; ++i) v.tick();
            CHECK(v.stage() == 1 && v.health().hp == 2 && v.health().max == 2, "Hearts: both go along through the door");
            v.switchStage(0);
            v.startPlaytest(100, 208);
            CHECK(v.health().hp == 1 && v.health().max == 1, "Hearts: a new start has one again");
        }

        // A sub-stage with a value of the wrong kind (a damaged or hand-edited file): the player stays in the stage that works,
        // with a message, and the sub-stage's data is kept. It used to end the game (an uncaught json type error).
        {
            v.newLevel("damagedsub");
            v.switchStage(1);
            v.switchStage(2);
            v.switchStage(0);
            nlohmann::json doc = v.documentJson();
            CHECK(doc["SubStage"].size() == 2, "Damaged sub-stage: the level has two");
            doc["SubStage"][0]["Enemy"] = nlohmann::json::array({{{"Type", "abc"}, {"X", 100}, {"Y", 100}}});
            nlohmann::json odd = doc["SubStage"][1];
            odd["Name"] = 7;
            doc["SubStage"].insert(doc["SubStage"].begin(), odd);
            const std::string file = (std::filesystem::temp_directory_path() / "mvr_damaged_sub.sfmb_map").string();
            const auto bytes = encodeLevelFile(doc, file);
            std::ofstream(file, std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
            bool threw = false, stayed = false, fromSub = false, kept = false, noticed = false;
            try {
                stayed = v.openLevel(v.addLevelFile(file));
                v.takeHopNotice();
                stayed = !v.switchStage(1) && stayed && v.stage() == 0 && !v.loadFailed();
                noticed = !v.takeHopNotice().empty();
                fromSub = v.switchStage(2) && !v.switchStage(1) && v.stage() == 2;
                v.switchStage(0);
                v.startPlaytest(100, 208);
                for (int i = 0; i < 5; ++i) v.tick();
                v.render(1.0);
                v.stopPlaytest();
                const nlohmann::json back = v.documentJson();
                for (const auto& s : back["SubStage"])
                    kept |= s.contains("Enemy") && s["Enemy"].is_array() && !s["Enemy"].empty() && s["Enemy"][0]["Type"] == "abc";
            } catch (const std::exception&) { threw = true; }
            CHECK(!threw, "Damaged sub-stage: no uncaught error");
            CHECK(stayed && noticed, "Damaged sub-stage: the player stays in the main stage, with a message");
            CHECK(fromSub, "Damaged sub-stage: from another sub-stage too");
            CHECK(kept, "Damaged sub-stage: its data is still in the level");
            std::filesystem::remove(file);
        }

        // P door + P switch: the switch arms the stage timer (0x2d0 = 720 ticks), then the P door opens.
        v.newLevel("doorp");
        put(v, "EventObject", {{"Type", 6020}, {"X", 100.0}, {"Y", 208.0}});
        put(v, "EventObject", {{"Type", 6023}, {"X", 100.0}, {"Y", 208.0}, {"PairIndex", 5}, {"PSwitchDoor", true}});
        put(v, "EventObject", {{"Type", 6023}, {"X", 300.0}, {"Y", 208.0}, {"PairIndex", 5}, {"PSwitchDoor", true}});
        v.startPlaytest(100, 208);
        CHECK(v.pSwitchCount() == 1, "P-switch: read from the level");
        CHECK(v.pSwitchTicks() == 0, "P-switch: the timer starts off");
        v.setTestInput({});
        v.tick();
        CHECK(v.pSwitchTicks() == 0, "P-switch: standing in it is not a press (0x38 is the stomp) [I]");
        v.startPlaytest(100, 150);  // drop onto it from above
        v.setTestInput({});
        for (int i = 0; i < 60 && v.pSwitchTicks() == 0; ++i) v.tick();
        CHECK(v.pSwitchTicks() == 720, "P-switch: stomping it sets 720 ticks");
        CHECK(!v.pSwitches().empty() && v.pSwitches()[0].pressed, "P-switch: it stays pressed");
        for (int i = 0; i < 40; ++i) v.tick();  // land beside the door
        CHECK(v.pSwitchTicks() > 600, "P-switch: pressed once only (no second 720 on landing)");
        v.setTestInput(up);
        v.tick();
        CHECK(nearf(v.playerX(), 300), "P door: with the switch timer running Mario travels");
        v.setTestInput({});
        v.tick();
        CHECK(v.pSwitchTicks() > 0 && v.pSwitchTicks() < 720, "P-switch: the timer counts down");

        // A lost life takes the keys and the opened doors with it.
        v.newLevel("doorreset");
        put(v, "EventObject", {{"Type", 6023}, {"X", 100.0}, {"Y", 208.0}, {"PairIndex", 2}, {"Locked", true}});
        put(v, "EventObject", {{"Type", 6023}, {"X", 300.0}, {"Y", 208.0}, {"PairIndex", 2}, {"Locked", true}});
        v.startPlaytest(100, 208);
        v.giveKeys(1);
        v.setTestInput(up);
        v.tick();
        v.setTestInput({});
        for (int i = 0; i < 80; ++i) v.tick();
        CHECK(!v.doorLocked(0), "Door: opened by the key in play");
        v.continueAfterDeath();
        CHECK(v.keyCount() == 0 && v.doorLocked(0), "Door: a new life closes the doors and drops the keys");

        // Warp camera (Anthony b6: "it panned to me instead of just going to that room. Make it go instant"): after a door / pipe
        // warp the view drawn on the very first frame (alpha 0, the tick's start) is already the destination; Options > Pan camera
        // after warps (on) keeps the old slide from the old spot.
        for (const bool pan : {false, true}) {
            v.setPanAfterWarps(pan);
            v.newLevel(pan ? "warpcam_pan" : "warpcam");
            put(v, "EventObject", {{"Type", 6023}, {"X", 100.0}, {"Y", 208.0}, {"PairIndex", 4}});
            put(v, "EventObject", {{"Type", 6023}, {"X", 2400.0}, {"Y", 208.0}, {"PairIndex", 4}});
            put(v, "MapObject", {{"Type", 1001}, {"X", 20}, {"Y", 11}, {"UseAsExitIndex", 6}});
            v.startPlaytest(100, 208);
            v.setTestInput({});
            for (int i = 0; i < 30; ++i) v.tick();
            const double before = v.cameraX();
            v.setTestInput(up);
            v.tick();
            v.setTestInput({});
            const bool moved = nearf(v.playerX(), 2400) && v.cameraX() > before + 1000;
            const bool cut = std::fabs(v.drawnCameraX(0.0) - v.cameraX()) < 0.5 && std::fabs(v.drawnCameraY(0.0) - v.cameraY()) < 0.5;
            CHECK(moved, pan ? "Warp camera (pan on): the door takes Mario and the view far right" : "Warp camera: the door takes Mario and the view far right");
            CHECK(pan ? !cut : cut, pan ? "Warp camera (pan on): the first frame still slides from the old spot (old look kept)"
                                        : "Warp camera: door: the first drawn frame is already on Mario (no pan from the old spot)");
            for (int i = 0; i < 30; ++i) v.tick();
            const double atDoor = v.cameraX();
            v.testExitPipe(6, true);  // a same-stage pipe: out at tile 20, far back left
            const bool pipeMoved = v.cameraX() < atDoor - 1000;
            const bool pipeCut = std::fabs(v.drawnCameraX(0.0) - v.cameraX()) < 0.5;
            CHECK(pipeMoved, pan ? "Warp camera (pan on): the pipe exit frames the pipe far left" : "Warp camera: the pipe exit frames the pipe far left");
            CHECK(pan ? !pipeCut : pipeCut, pan ? "Warp camera (pan on): pipe: the first frame slides (old look kept)"
                                                : "Warp camera: pipe: the first drawn frame is already at the pipe (no pan)");
        }
        v.setPanAfterWarps(false);
    }
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
}

int main(int argc, char** argv) {
    parsing();
    keyItem();
    if (argc > 1) inGame(std::vector<std::string>(argv + 1, argv + argc));
    std::printf("\n%s (%d failures)\n", failures ? "FAILED" : "all passed", failures);
    return failures ? 1 : 0;
}
