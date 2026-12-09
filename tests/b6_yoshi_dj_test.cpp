// Beta 6 playtest bugs in the real play loop (LevelViewer, hidden window):
//  A. "double jump seems to be a default": a stage without "AbilityFlag" has no card (0, as Demo 2.1 / v7.8), and the Bubble
//     Flower gives no second jump; a jump pressed in the air does nothing.
//  B. Bubble Flower: Run blows a bubble that catches a Goomba, turns it into a coin, and the coin is Mario's when it pops.
//  C. Yoshi and shells: a tongued shell stays in his mouth (mouth-full), Run spits it out as a sliding shell that knocks out
//     an enemy; a red shell comes out as Yoshi fire (three in a spread with a Fire Mario rider, Demo 2.1); Blue flutters, Yellow quakes.
// Shots (--shots <dir>) are the renderer's own frames, for frame strips.
// Run: build/mvr_b6_yoshi_dj_tests [game data folder ...] [--shots <dir>]   (exit code 0 = all passed)
#include <SDL.h>
#include <SDL_image.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include "engine/assets/AbilityFlag.h"
#include "engine/assets/Level.h"
#include "game/levels/LevelCode.h"
#include "game/objects/Bubble.h"
#include "game/objects/Enemy.h"
#include "game/objects/Vehicles.h"
#include "game/player/PowerUp.h"
#include "game/states/LevelViewer.h"

using namespace mvr;
namespace fs = std::filesystem;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

static void put(LevelViewer& v, const char* group, nlohmann::json o) {
    nlohmann::json& list = v.levelData()[group];
    if (!list.is_array()) list = nlohmann::json::array();
    list.push_back(std::move(o));
    v.objectsChanged();
}

static SDL_Renderer* gR = nullptr;
static SDL_Texture* gT = nullptr;
static std::string gShots;
static void shot(LevelViewer& v, const std::string& sub, const std::string& name) {
    if (gShots.empty()) return;
    const std::filesystem::path dir = std::filesystem::path(gShots) / sub;
    std::filesystem::create_directories(dir);
    SDL_SetRenderTarget(gR, gT);
    v.render(1.0);
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, 416, 240, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_RenderReadPixels(gR, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
    IMG_SavePNG(s, (dir / (name + ".png")).string().c_str());
    SDL_FreeSurface(s);
    SDL_SetRenderTarget(gR, nullptr);
}

static void mount(LevelViewer& v) {
    for (int i = 0; i < 90 && v.batch3().yoshiRider < 0; ++i) v.tick();
}

static int countState(const LevelViewer& v, Enemy::State st) {
    int n = 0;
    for (const Enemy& e : v.enemies()) n += e.state() == st;
    return n;
}

// A jump, then Jump pressed again at the top: returns the lowest vy seen after the second press (a second jump makes it
// strongly negative again). Shots every 3 ticks into `sub`.
static float jumpTwice(LevelViewer& v, const std::string& sub, bool useSpin = false) {
    PlayerInput in;
    for (int i = 0; i < 20; ++i) v.tick();  // land
    in.jump = true;
    v.setTestInput(in);
    int f = 0;
    for (int i = 0; i < 6; ++i) { v.tick(); if (i % 3 == 0) shot(v, sub, "f" + std::to_string(f++)); }
    in.jump = false;
    v.setTestInput(in);
    for (int i = 0; i < 40 && v.playerVy() < 0; ++i) { v.tick(); if (i % 3 == 0) shot(v, sub, "f" + std::to_string(f++)); }
    // at the top of the jump: press again
    if (useSpin) in.spin = true; else in.jump = true;
    v.setTestInput(in);
    v.tick();
    float minVy = v.playerVy();
    shot(v, sub, "f" + std::to_string(f++));
    in.jump = in.spin = false;
    v.setTestInput(in);
    for (int i = 0; i < 40; ++i) {
        v.tick();
        minVy = std::min(minVy, v.playerVy());
        if (i % 3 == 0) shot(v, sub, "f" + std::to_string(f++));
    }
    return minVy;
}

static void inGame(const std::vector<std::string>& dirs) {
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("b6 yoshi dj test", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    gR = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    gT = SDL_CreateTexture(gR, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 416, 240);
    LevelViewer v(gR, dirs);

    // ---- A0. our own key-less levels keep the pre-Beta 6 default; every save writes the key ----
    CHECK(ability::ourLevelFile("C:/x/MyLevels/Bro Trains.sfmb_map") && ability::ourLevelFile("Ours\\Tutorial\\Tutorial.map") &&
              ability::ourLevelFile("E:/r/data/ours/Resources/Map/StickmanCave.map") &&
              !ability::ourLevelFile("C:/D/Data/Demo 2.1/Resources/Map/1-1.map") && !ability::ourLevelFile("C:/D/Data/v7.8/Classic/W1.map") &&
              !ability::ourLevelFile("C:/x/Hours/Resources/Map/a.map") && !ability::ourLevelFile("C:/x/stuff/ours/levels/a.map") &&
              ability::ourLevelFile("C:/x/MyLevels/Downloaded/a [1].sfmb_map") &&
              !ability::ourLevelFile("C:/D/Data/Demo 2.1/Resources/Map/[DEMO] Desert Temples.sfmb_map"),
          "ourLevelFile: MyLevels and the Ours data root are ours; original levels (Demo 2.1 .sfmb_map too) and other 'ours' folders are not");
    {
        // Every Demo 2.1 level in the data folder (all .sfmb_map files, 54 of them key-less: Classic 1-1..8-4, Welcome to
        // SFMB...) is an original: none is treated as ours, so the key-less ones play with 0.
        int checked = 0, wrong = 0, classicZero = 0;
        for (const std::string& d : dirs) {
            const fs::path m = fs::path(d) / "Resources" / "Map";
            std::error_code ec;
            if (!fs::is_directory(m, ec)) continue;
            for (const auto& e : fs::recursive_directory_iterator(m, ec)) {
                if (e.path().extension() != ".sfmb_map") continue;
                Level lv;
                try { lv = loadLevel(e.path().string()); } catch (...) { continue; }
                ++checked;
                if (lv.legacyAbilityDefault) ++wrong;
                if (e.path().parent_path().filename() == "Classic" && lv.abilityFlag == 0) ++classicZero;
            }
        }
        std::printf("      Demo data levels checked: %d, treated as ours: %d, Classic levels at 0: %d\n", checked, wrong, classicZero);
        CHECK(wrong == 0, "no original Demo 2.1 level is treated as ours");
        CHECK(checked == 0 || classicZero >= 40, "the key-less Demo 2.1 Classic levels (1-1..8-4) play with 0");
    }
    {
        v.newLevel("ours new");  // the editor's / Levels hub's new level
        v.applyAbilities();
        CHECK(!v.levelData().contains("AbilityFlag") && v.abilityFlags() == ability::legacyDefaultFlags(false) &&
                  v.hasAbility(ability::CarryObject) && v.hasAbility(ability::SpinJump),
              "a new level made here keeps Carry, Spin... (0x693 for SMB, as before Beta 6)");
        std::error_code mkEc;
        fs::create_directories(fs::temp_directory_path() / "mvr_b6_my" / "MyLevels", mkEc);
        const fs::path tmp = fs::temp_directory_path() / "mvr_b6_my" / "MyLevels" / "mvr_b6_ours.sfmb_map";
        v.saveLevelAs(tmp.string());
        Level back = loadLevel(tmp.string());
        CHECK(back.abilityFlag == ability::legacyDefaultFlags(false), "saving a new level writes the key with that value");
        // A key-less .sfmb_map (made by our editor before this fix) loads with the old default.
        back.raw.erase("AbilityFlag");
        { std::ofstream o(tmp, std::ios::binary); o << back.raw.dump(); }
        const Level old = loadLevel(tmp.string());
        CHECK(old.abilityFlag == ability::legacyDefaultFlags(false) && old.raw.value("AbilityFlag", -1) == ability::legacyDefaultFlags(false),
              "a key-less .sfmb_map is ours: loads with the legacy default, stamped into raw");
        v.newLevel("orig", false);
        v.applyAbilities();
        CHECK(v.abilityFlags() == 0 && !v.hasAbility(ability::CarryObject), "a key-less original level: no card");
        v.saveLevelAs(tmp.string());
        CHECK(loadLevel(tmp.string()).abilityFlag == 0, "saving a key-less original writes 0, the value it played with");

        // A key-less ORIGINAL .map (not ours): loads as 0, and every copy path keeps 0 (review F1).
        const fs::path dir = fs::temp_directory_path() / "mvr_b6_keyless";
        std::error_code ec;
        fs::remove_all(dir, ec);
        fs::create_directories(dir / "Data" / "Demo 2.1" / "Resources" / "Map", ec);
        const fs::path origMap = dir / "Data" / "Demo 2.1" / "Resources" / "Map" / "keyless.map";
        back.raw.erase("AbilityFlag");
        back.raw["GameTheme"] = "SMB";
        { std::ofstream o(origMap, std::ios::binary); o << back.raw.dump(); }
        CHECK(loadLevel(origMap.string()).abilityFlag == 0, "key-less original .map loads as 0 (stamped)");
        const std::string my = (dir / "MyLevels").string();
        const FileResult c1 = copyToMyLevels(origMap.string(), my);
        CHECK(c1.ok && loadLevel(c1.path).abilityFlag == 0, "copyToMyLevels: the .sfmb_map copy keeps 0 (not the legacy default)");
        const FileResult c2 = copyForEditing(origMap.string(), my, "test");
        CHECK(c2.ok && loadLevel(c2.path).abilityFlag == 0, "copyForEditing: the copy keeps 0");
        const FileResult c3 = importLevelFile(origMap.string(), my);
        CHECK(c3.ok && loadLevel(c3.path).abilityFlag == 0, "importLevelFile: the import keeps 0");
        std::string code, err;
        const bool coded = levelFileToCode(origMap.string(), code, err);
        const DecodedLevelCode d = coded ? decodeLevelCode(code) : DecodedLevelCode{};
        const FileResult c4 = d.ok ? saveDecodedLevel(d, my) : FileResult{};
        CHECK(coded && d.ok && c4.ok && loadLevel(c4.path).abilityFlag == 0, "level code export + import keeps 0");
        fs::remove_all(dir, ec);
        fs::remove(tmp, ec);
        fs::remove(tmp.string() + ".bak", ec);
    }

    // ---- A. default cards and the Bubble Flower's jump ----
    CHECK(ability::defaultFlags(false) == 0, "default: a stage without AbilityFlag has no card (Demo 2.1 / v7.8 Stage reset = 0)");
    CHECK(!ability::has(ability::defaultFlags(false), ability::AirSpin) && !ability::has(ability::defaultFlags(true), ability::AirSpin),
          "default: no Air Spin in any style");
    {
        v.newLevel("dj default", false);
        v.startPlaytest(120, 208);
        CHECK(!v.levelData().contains("AbilityFlag") && v.abilityFlags() == 0, "stage without the key plays with flags 0");
        const float vy = jumpTwice(v, "b6_doublejump/after_spin_button_default", true);
        std::printf("      default stage, Spin pressed in the air: lowest vy after it %.2f\n", vy);
        CHECK(vy >= -0.01f, "default stage: Spin in the air does nothing (no Air Spin card)");
        v.startPlaytest(120, 208);
        const float vy2 = jumpTwice(v, "b6_doublejump/after_jump_default");
        CHECK(vy2 >= -0.01f, "default stage: Jump in the air does nothing");
    }
    {
        // The old default (0x6d3) still works when a stage asks for it: Air Spin = vy -0.5 (Demo state 0x11 entry) on Spin.
        v.newLevel("dj old default", false);
        v.levelData()["AbilityFlag"] = 0x6d3;
        v.applyAbilities();
        v.startPlaytest(120, 208);
        const float vy = jumpTwice(v, "b6_doublejump/before_old_default_0x6d3_spin", true);
        std::printf("      AbilityFlag 0x6d3 stage, Spin in the air: lowest vy %.2f (Air Spin sets -0.5)\n", vy);
        CHECK(vy < -0.4f && vy > -0.6f, "AirSpin card (asked for by the stage): a small hop, vy -0.5, not a jump");
    }
    {
        v.newLevel("dj bubble", false);
        v.startPlaytest(120, 208);
        for (int i = 0; i < 5; ++i) v.tick();
        v.giveForm(powerup::Form::Bubble);
        // Before: what Beta 6 did (the Bubble form had one extra air jump). Same frames with that one line put back.
        const_cast<Player&>(v.player()).setExtraJumps(1);
        const float before = jumpTwice(v, "b6_doublejump/before_bubble");
        std::printf("      Bubble form, Beta 6 rule (extra jump 1): lowest vy after the 2nd press %.2f\n", before);
        CHECK(before < -1.0f, "before (Beta 6 rule put back): the 2nd press was a full second jump");
        v.newLevel("dj bubble 2", false);
        v.startPlaytest(120, 208);
        for (int i = 0; i < 5; ++i) v.tick();
        v.giveForm(powerup::Form::Bubble);
        const float after = jumpTwice(v, "b6_doublejump/after_bubble");
        std::printf("      Bubble form now: lowest vy after the 2nd press %.2f\n", after);
        CHECK(after >= -0.01f, "Bubble Flower: no double jump");
    }

    // ---- B. Bubble Flower bubbles ----
    {
        Bubble b(100, 100, 1, 0.0f);
        CHECK(std::fabs(b.vx() - 1.5f) < 1e-4f && std::fabs(b.vy() - 0.5f) < 1e-4f, "bubble: starts at vx 1.5 forward, vy 0.5");
        Bubble m(100, 100, -1, -2.0f);
        CHECK(std::fabs(m.vx() + 2.5f) < 1e-4f, "bubble: running the way he faces adds half his speed (-2 * 0.5 - 1.5)");
        Bubble back(100, 100, 1, -2.0f);
        CHECK(std::fabs(back.vx() - 1.5f) < 1e-4f, "bubble: moving backwards adds nothing");
        int armedAt = -1, poppedAt = -1;
        for (int i = 0; i < 300 && poppedAt < 0; ++i) {
            b.tick(12345u + i, 777u * i, nullptr);
            if (armedAt < 0 && b.armed()) armedAt = i;
            if (b.popping()) poppedAt = i;
        }
        CHECK(armedAt == 30, "bubble: armed at tick 30");
        CHECK(poppedAt == 241, "bubble: pops after tick 240");
    }
    {
        v.newLevel("bubble goomba", false);
        put(v, "Enemy", {{"Type", 3001}, {"X", 220.0}, {"Y", 208.0}});
        v.startPlaytest(120, 208);
        for (int i = 0; i < 10; ++i) v.tick();
        v.giveForm(powerup::Form::Bubble);
        for (int i = 0; i < 70; ++i) v.tick();  // the shape change
        const int coins0 = v.coins();
        PlayerInput run;
        run.run = true;
        v.setTestInput(run);
        v.tick();
        v.setTestInput({});
        CHECK(v.bubbles().size() == 1, "Bubble Flower: Run blows one bubble");
        v.setTestInput(run); v.tick(); v.setTestInput({}); v.tick();
        CHECK(v.bubbles().size() == 1, "Bubble Flower: a second Run at once is refused (heat over 20)");
        bool caught = false, coin = false;
        int f = 0;
        for (int i = 0; i < 260; ++i) {
            v.tick();
            if (i % 4 == 0 && i < 120) shot(v, "b6_bubble", "f" + std::to_string(f++));
            for (const auto& s : v.bubbles()) {
                if (s.enemy >= 0) caught = true;
                if (s.b.content() == Bubble::Content::Coin) coin = true;
            }
        }
        CHECK(caught, "bubble: the Goomba goes inside");
        CHECK(coin, "bubble: 20 ticks later a coin is inside instead");
        CHECK(v.coins() == coins0 + 1, "bubble: the pop gives Mario the coin");
        int goombas = 0;
        for (const Enemy& e : v.enemies()) goombas += e.type() == 3001 && e.state() != Enemy::State::Gone;
        CHECK(goombas == 0, "bubble: the Goomba is gone");
    }
    {
        v.newLevel("bubble spiny", false);
        put(v, "Enemy", {{"Type", 3018}, {"X", 190.0}, {"Y", 208.0}});
        v.startPlaytest(120, 208);
        for (int i = 0; i < 10; ++i) v.tick();
        v.giveForm(powerup::Form::Bubble);
        for (int i = 0; i < 70; ++i) v.tick();
        PlayerInput run;
        run.run = true;
        v.setTestInput(run); v.tick(); v.setTestInput({});
        bool caught = false;
        for (int i = 0; i < 60; ++i) { v.tick(); for (const auto& s : v.bubbles()) caught |= s.enemy >= 0; }
        int spinies = 0;
        for (const Enemy& e : v.enemies()) spinies += e.type() == 3018 && e.state() == Enemy::State::Walk;
        CHECK(!caught && spinies == 1, "bubble: a Spiny is not caught (Demo Spiny +0x46c = no), the bubble pops on it");
    }

    // ---- C. Yoshi and shells ----
    PlayerInput run;
    run.run = true;
    auto press = [&](PlayerInput in) { v.setTestInput(in); v.tick(); v.setTestInput({}); };
    {
        v.newLevel("yoshi shell", false);
        put(v, "Vehicle", {{"Type", 8001}, {"X", 120.0}, {"Y", 208.0}});
        put(v, "Enemy", {{"Type", 3002}, {"X", 160.0}, {"Y", 208.0}});
        put(v, "Enemy", {{"Type", 3001}, {"X", 330.0}, {"Y", 208.0}});
        v.startPlaytest(120, 150);
        mount(v);
        CHECK(v.batch3().yoshiRider == 0, "shell: Mario rides Yoshi");
        v.testMakeShell(0);
        for (int i = 0; i < 4; ++i) v.tick();
        int f = 0;
        press(run);  // tongue
        for (int i = 0; i < 30; ++i) { v.tick(); if (i % 3 == 0) shot(v, "b6_yoshi_shell", "f" + std::to_string(f++)); }
        const YoshiVehicle& y = v.batch3().yoshis[0];
        std::printf("      after the tongue: mouth item %d, timer %d, shell state %d\n", y.mouthItem(), y.mouthTimer(),
                    static_cast<int>(v.enemies()[0].state()));
        CHECK(y.hasMouthItem() && y.mouthItem() == 3002, "shell: the tongued shell is held in Yoshi's mouth (not swallowed)");
        CHECK(std::string(y.swallowSuffix()) == "Swallow1", "shell: mouth-full pose (Swallow1) while holding it");
        for (int i = 0; i < 30; ++i) { v.tick(); if (i % 6 == 0) shot(v, "b6_yoshi_shell", "f" + std::to_string(f++)); }
        CHECK(v.batch3().yoshis[0].hasMouthItem(), "shell: still held a second later");
        press(run);  // spit
        bool sliding = false, goombaHit = false;
        for (int i = 0; i < 80; ++i) {
            v.tick();
            if (i % 3 == 0) shot(v, "b6_yoshi_shell", "f" + std::to_string(f++));
            for (const Enemy& e : v.enemies()) {
                if (e.type() == 3002 && e.state() == Enemy::State::ShellSliding) sliding = true;
                if (e.type() == 3001 && e.state() == Enemy::State::KnockedAway) goombaHit = true;
            }
        }
        CHECK(!v.batch3().yoshis[0].hasMouthItem(), "shell: Run empties the mouth");
        CHECK(sliding, "shell: it comes out as a sliding (kicked) shell");
        CHECK(goombaHit, "shell: the spat shell knocks out the Goomba ahead");
    }
    {
        // Held too long: swallowed after 362 ticks (FUN_00506110 [C]).
        v.newLevel("yoshi shell swallow", false);
        put(v, "Vehicle", {{"Type", 8001}, {"X", 120.0}, {"Y", 208.0}});
        put(v, "Enemy", {{"Type", 3002}, {"X", 160.0}, {"Y", 208.0}});
        v.startPlaytest(120, 150);
        mount(v);
        v.testMakeShell(0);
        press(run);
        for (int i = 0; i < 30; ++i) v.tick();
        const bool held = v.batch3().yoshis[0].hasMouthItem();
        for (int i = 0; i < 370; ++i) v.tick();
        CHECK(held && !v.batch3().yoshis[0].hasMouthItem(), "shell: swallowed after about 6 s (362 ticks) if not spat");
    }
    for (bool fireRider : {false, true}) {
        // Red shell (RedTurtle 3004 = Demo 0xbbc, in Yoshi's fire list FUN_005091f0): spat as YoshiFire, one, or three in a
        // spread with a Fire Mario rider (Demo 2.1 wins; v7.8 makes one always). Plain rider: two Goombas in a row (the fire
        // flies on through the first); Fire rider: one on the ground, one on a ledge in the upper fireball's path.
        v.newLevel("yoshi red shell", false);
        put(v, "Vehicle", {{"Type", 8001}, {"X", 120.0}, {"Y", 208.0}});
        put(v, "Enemy", {{"Type", 3004}, {"X", 160.0}, {"Y", 208.0}});
        if (fireRider) {
            put(v, "Enemy", {{"Type", 3001}, {"X", 360.0}, {"Y", 208.0}});
            put(v, "Enemy", {{"Type", 3001}, {"X", 388.0}, {"Y", 160.0}});
            for (int tx = 16; tx <= 25; ++tx) v.editTile(tx, 10, 1);
        } else {
            put(v, "Enemy", {{"Type", 3001}, {"X", 300.0}, {"Y", 208.0}});
            put(v, "Enemy", {{"Type", 3001}, {"X", 380.0}, {"Y", 208.0}});
        }
        v.startPlaytest(120, 150);
        v.testMakeShell(0);  // a resting shell from the start (a walking Koopa would reach Yoshi during the power-up)
        if (fireRider) v.giveForm(powerup::Form::Fire);
        mount(v);
        for (int i = 0; i < 70; ++i) v.tick();
        press(run);
        for (int i = 0; i < 30; ++i) v.tick();
        CHECK(v.batch3().yoshis[0].mouthItem() == 3004, "red shell: held");
        const std::string sub = fireRider ? "b6_yoshi_shell/red_fire_mario" : "b6_yoshi_shell/red_small";
        int f = 0;
        shot(v, sub, "f" + std::to_string(f++));
        press(run);
        const size_t n = v.yoshiFires().size();
        std::printf("      red shell spat (%s rider): %zu fire\n", fireRider ? "Fire Mario" : "plain", n);
        CHECK(n == (fireRider ? 3u : 1u), fireRider ? "red shell + Fire Mario rider: three fireballs in a spread (Demo 2.1)" : "red shell: one Yoshi fireball");
        if (n >= 1) CHECK(v.yoshiFires()[0].vx == 1.5f && v.yoshiFires()[0].vy == 0.0f, "Yoshi fireball: vx 1.5 forward, flies straight (Demo FUN_00454690)");
        if (n == 3) CHECK(v.yoshiFires()[1].vy > 0 && v.yoshiFires()[2].vy < 0 && v.yoshiFires()[1].vx == 1.25f, "spread: 1.25 forward, one up, one down");
        int knocked = 0;
        std::vector<bool> hit(v.enemies().size(), false);  // a knocked Goomba falls off screen and is Gone later: count it once
        for (int i = 0; i < 130; ++i) {
            v.tick();
            for (size_t k = 0; k < v.enemies().size() && k < hit.size(); ++k)
                if (v.enemies()[k].kind() == Enemy::Kind::Goomba && v.enemies()[k].state() == Enemy::State::KnockedAway) hit[k] = true;
            if (i % 3 == 0) shot(v, sub, "f" + std::to_string(f++));
        }
        knocked = static_cast<int>(std::count(hit.begin(), hit.end(), true));
        std::printf("      Goombas knocked out by the fire: %d\n", knocked);
        CHECK(knocked >= 1, "red shell fire knocks out the Goomba ahead");
        CHECK(knocked >= 2, fireRider ? "spread: the upper fireball knocks out the Goomba on the ledge too"
                                      : "the fire flies on through the first Goomba and knocks out the second");
    }
    {
        // Red Yoshi (8005): any shell comes out as fire [C 0x1f45 test].
        v.newLevel("red yoshi", false);
        put(v, "Vehicle", {{"Type", 8005}, {"X", 120.0}, {"Y", 208.0}});
        put(v, "Enemy", {{"Type", 3002}, {"X", 160.0}, {"Y", 208.0}});
        v.startPlaytest(120, 150);
        mount(v);
        v.testMakeShell(0);
        press(run);
        for (int i = 0; i < 30; ++i) v.tick();
        press(run);
        CHECK(v.yoshiFires().size() == 1, "Red Yoshi: a green shell comes out as fire");
    }
    {
        // Blue Yoshi (8007) holding a shell: Jump flutters (state 0x58) [C].
        v.newLevel("blue yoshi", false);
        put(v, "Vehicle", {{"Type", 8007}, {"X", 120.0}, {"Y", 208.0}});
        put(v, "Enemy", {{"Type", 3002}, {"X", 160.0}, {"Y", 208.0}});
        v.startPlaytest(120, 150);
        mount(v);
        v.testMakeShell(0);
        press(run);
        for (int i = 0; i < 30; ++i) v.tick();
        PlayerInput jump;
        jump.jump = true;
        press(jump);
        bool flutter = false;
        int f = 0;
        for (int i = 0; i < 40; ++i) {
            v.tick();
            flutter |= v.batch3().yoshis[0].fluttering();
            if (i % 4 == 0) shot(v, "b6_yoshi_shell/blue_flutter", "f" + std::to_string(f++));
        }
        CHECK(flutter, "Blue Yoshi holding a shell: a jump flutters");
    }
    {
        // Yellow Yoshi (8006) holding a shell: landing sends shock waves that knock out a nearby enemy [C].
        v.newLevel("yellow yoshi", false);
        put(v, "Vehicle", {{"Type", 8006}, {"X", 120.0}, {"Y", 208.0}});
        put(v, "Enemy", {{"Type", 3002}, {"X", 160.0}, {"Y", 208.0}});
        put(v, "Enemy", {{"Type", 3001}, {"X", 175.0}, {"Y", 208.0}});
        v.startPlaytest(120, 150);
        mount(v);
        v.testMakeShell(0);
        press(run);
        for (int i = 0; i < 30; ++i) v.tick();
        PlayerInput jump;
        jump.jump = true;
        v.setTestInput(jump);
        for (int i = 0; i < 6; ++i) v.tick();
        v.setTestInput({});
        int f = 0;
        for (int i = 0; i < 60; ++i) { v.tick(); if (i % 4 == 0) shot(v, "b6_yoshi_shell/yellow_quake", "f" + std::to_string(f++)); }
        int goombaOut = 0;
        for (const Enemy& e : v.enemies()) goombaOut += e.type() == 3001 && e.state() == Enemy::State::KnockedAway;
        CHECK(goombaOut == 1, "Yellow Yoshi holding a shell: the landing quake knocks out the Goomba");
    }
    // Yoshi's tongue eats every Piranha Plant but the Muncher (Demo 2.1 FUN_0046cd50: catchable = type != 0xbcc [C]): the plain
    // 3003 and Fire 3026 (Enemy) and the Aggressive 3051 / Jumping 3084 (VariantEnemy), once each is out of its pipe. Before
    // (installed-build shot), the tongue went through 3051 / 3084: their box sat 24 px above the drawn plant.
    for (const int type : {3003, 3026, 3051, 3084}) {
        v.newLevel("yoshi piranha", false);
        put(v, "Vehicle", {{"Type", 8001}, {"X", 120.0}, {"Y", 208.0}});
        put(v, "Enemy", {{"Type", type}, {"X", 158.0}, {"Y", 208.0}});
        v.startPlaytest(120, 150);
        mount(v);
        const bool variant = type == 3051 || type == 3084;
        auto out = [&]() {  // the plant's drawn feet at most 8 px under the pipe mouth (16 of its 24 px out)
            if (variant) return !v.batch3().variants.empty() && v.batch3().variants[0].drawY() <= 216.0f;
            for (const Enemy& e : v.enemies())
                if (e.type() == type && e.state() != Enemy::State::Gone) return e.y() <= 216.0f;
            return false;
        };
        auto there = [&]() {
            if (variant) return !v.batch3().variants.empty() && !v.batch3().variants[0].gone();
            for (const Enemy& e : v.enemies())
                if (e.type() == type && e.state() != Enemy::State::Gone) return true;
            return false;
        };
        int waited = 0;
        while (!out() && waited < 400) { v.tick(); ++waited; }
        CHECK(out(), (std::to_string(type) + " Piranha: comes out of its pipe").c_str());
        press(run);
        int f = 0;
        for (int i = 0; i < 30; ++i) { v.tick(); if (i % 3 == 0) shot(v, "b6_yoshi_piranha/" + std::to_string(type), "f" + std::to_string(f++)); }
        CHECK(!there(), (std::to_string(type) + " Piranha: Yoshi's tongue eats it").c_str());
    }
    {
        // An Aggressive Piranha still down in its pipe (its first 120 ticks) is under the tongue: not caught.
        v.newLevel("yoshi piranha hidden", false);
        put(v, "Vehicle", {{"Type", 8001}, {"X", 120.0}, {"Y", 208.0}});
        put(v, "Enemy", {{"Type", 3051}, {"X", 158.0}, {"Y", 208.0}});
        v.startPlaytest(120, 150);
        mount(v);
        CHECK(!v.batch3().variants.empty() && v.batch3().variants[0].rise() <= 0.0f, "3051 hidden: still in its pipe");
        press(run);
        for (int i = 0; i < 25; ++i) v.tick();
        CHECK(!v.batch3().variants.empty() && !v.batch3().variants[0].gone(), "3051 hidden: the tongue passes over it");
    }
    // A real 2-tile pipe (columns 9-10, head on row 11, body on row 12: mouth at y 176, x 144-176) with the plant in it.
    // Yoshi on the ground beside it: his tongue (y 198) is at the height of the pipe body, so a plant hidden in the pipe is
    // not eaten through the pipe wall. Yoshi on a 2-tile ledge level with the mouth: a plant that is out is eaten.
    auto pipeLevel = [&](const char* name, int type, float yoshiX, bool ledge) {
        v.newLevel(name, false);
        v.editTile(9, 11, 14); v.editTile(10, 11, 15);
        v.editTile(9, 12, 30); v.editTile(10, 12, 31);
        if (ledge) for (int tx = 5; tx <= 8; ++tx) { v.editTile(tx, 11, 1); v.editTile(tx, 12, 1); }
        const float yoshiY = ledge ? 176.0f : 208.0f;
        put(v, "Vehicle", {{"Type", 8001}, {"X", yoshiX}, {"Y", yoshiY}});
        put(v, "Enemy", {{"Type", type}, {"X", 160.0}, {"Y", 176.0}});
        v.startPlaytest(yoshiX, yoshiY - 50.0f);
        mount(v);
    };
    auto plantThere = [&](int type) {
        if (type == 3051) return !v.batch3().variants.empty() && !v.batch3().variants[0].gone();
        for (const Enemy& e : v.enemies())
            if (e.type() == type && e.state() != Enemy::State::Gone) return true;
        return false;
    };
    auto plainSink = [&](int type) {
        for (const Enemy& e : v.enemies())
            if (e.type() == type) return e.piranhaSink();
        return -1.0f;
    };
    for (const int type : {3003, 3051}) {
        // Ground, Yoshi's 12 px ride box against the pipe's left side (x 144) and Mario 23 px from the plant: the plain plant
        // stays down (Mario beside the pipe, < 24 px), 3051 waits 120 ticks.
        pipeLevel("yoshi pipe hidden", type, 138.0f, false);
        const bool hidden = type == 3051 ? (!v.batch3().variants.empty() && v.batch3().variants[0].rise() <= 0.0f)
                                         : plainSink(type) >= 24.0f;
        CHECK(hidden, (std::to_string(type) + " in a pipe: still hidden when the tongue comes out").c_str());
        press(run);
        for (int i = 0; i < 25; ++i) v.tick();
        CHECK(plantThere(type), (std::to_string(type) + " in a pipe: Yoshi on the ground cannot eat it through the pipe").c_str());

        // On the ledge, level with the mouth: wait until the plant is out (16 of its 24 px), then the tongue takes it.
        pipeLevel("yoshi pipe out", type, 128.0f, true);
        auto outNow = [&]() {
            if (type == 3051) return !v.batch3().variants.empty() && v.batch3().variants[0].rise() >= 16.0f;
            const float s = plainSink(type);
            return s >= 0.0f && s <= 8.0f;
        };
        int waited = 0;
        while (!outNow() && waited < 400) { v.tick(); ++waited; }
        CHECK(outNow(), (std::to_string(type) + " in a pipe: comes out").c_str());
        press(run);
        int f = 0;
        for (int i = 0; i < 30; ++i) { v.tick(); if (i % 3 == 0) shot(v, "b6_yoshi_piranha/pipe_" + std::to_string(type), "f" + std::to_string(f++)); }
        CHECK(!plantThere(type), (std::to_string(type) + " in a pipe: out of it, Yoshi on the ledge eats it").c_str());
    }

    // ---- D. Ground pound (card 0x200): Demo 2.1 FUN_005dbfa0 (fall), FUN_005d73c0 (landing on blocks), FUN_005d6fb0 (enemies) ----
    // Mario starts in the air over column 10 (x 168); a block at (10, 9) has its top at y 144; the ground top is y 208.
    struct PoundRun { bool started = false; bool landed = false; bool itemSeen = false; int blockHits = 0, enemyHits = 0, cannons = 0; float minVyAfterHit = 0; };
    auto pound = [&](const char* name, int flags, bool big, uint16_t tile, int content, int enemyType, const std::string& sub) {
        v.newLevel(name, false);
        v.levelData()["AbilityFlag"] = flags;
        if (tile) v.editTile(10, 9, tile);
        if (content) put(v, "Item", {{"Index", 9 * v.level().widthTiles + 10}, {"Type", content}});
        // The walker heads left at 0.5 px a tick during the ~30-tick pound fall: start it 12 px right so it is under him on impact.
        if (enemyType) put(v, "Enemy", {{"Type", enemyType}, {"X", 180.0}, {"Y", 208.0}});
        v.startPlaytest(168, 90);
        v.applyAbilities();
        if (big) v.giveBig();
        const int b0 = v.poundBlockHits(), e0 = v.poundEnemyHits(), c0 = v.poundCannons();
        const size_t items0 = v.items().size();  // (after the new level: none)
        PoundRun r;
        int f = 0;
        v.setTestInput({});
        v.tick();
        shot(v, sub, "f" + std::to_string(f++));
        PlayerInput down;
        down.down = true;
        v.setTestInput(down);
        v.tick();
        r.started = v.pounding();
        shot(v, sub, "f" + std::to_string(f++));
        for (int i = 0; i < 70; ++i) {
            v.tick();
            r.itemSeen = r.itemSeen || v.items().size() > items0 || v.playerBig();
            if (v.poundEnemyHits() > e0) r.minVyAfterHit = std::min(r.minVyAfterHit, v.playerVy());
            if (i % 2 == 0) shot(v, sub, "f" + std::to_string(f++));
        }
        v.setTestInput({});
        r.landed = v.playerOnGround() && !v.pounding();
        r.blockHits = v.poundBlockHits() - b0;
        r.enemyHits = v.poundEnemyHits() - e0;
        r.cannons = v.poundCannons() - c0;
        return r;
    };
    {
        const PoundRun r = pound("pound off", 0, false, 1, 0, 0, "b6_groundpound/keyless");
        CHECK(!r.started, "ground pound: with no card (a key-less original level) Down in the air does nothing");
        CHECK(v.level().tileAt(10, 9) == 1, "ground pound: no card, the brick he lands on stays");
    }
    {
        const PoundRun r = pound("pound small brick", 0x200, false, 1, 0, 0, "b6_groundpound/small_brick");
        CHECK(r.started, "ground pound: small Mario, Down in the air starts it (gate FUN_005e7c20 has no size rule)");
        // Down is held the whole run: Demo 2.1's state 0x10 (FUN_005dc560) presses again every 6 ticks and hits the blocks under him
        // again, so a brick that stays is bumped several times; 1 was the count before the 2.1 ground-pound rewrite.
        CHECK(r.landed && r.blockHits >= 1 && v.level().tileAt(10, 9) == 1,
              "ground pound: small Mario on an empty brick bumps it, the brick does NOT break (FUN_005d73c0 form 1 -> FUN_0058b7e0)");
        CHECK(r.cannons == 1, "ground pound: a landing faster than 1.5 plays \"Cannon\" (FUN_005d73c0)");
    }
    {
        const PoundRun r = pound("pound big brick", 0x200, true, 1, 0, 0, "b6_groundpound/big_brick");
        CHECK(r.started && r.blockHits == 1 && v.level().tileAt(10, 9) == 0,
              "ground pound: big Mario breaks an empty brick (FUN_005d73c0 -> FUN_0058ad90)");
        CHECK(r.landed && v.playerForTests().y() > 200.0f, "ground pound: after breaking it he falls on to the ground below");
    }
    {
        const PoundRun r = pound("pound small q", 0x200, false, 2, 2002, 0, "b6_groundpound/small_qblock");
        CHECK(r.blockHits == 1 && v.level().tileAt(10, 9) == 5 && r.itemSeen,
              "ground pound: small Mario on a ? block: it gives its item (the Mushroom) and turns used");
    }
    {
        const PoundRun r = pound("pound big coin brick", 0x200, true, 1, 2002, 0, "b6_groundpound/big_item_brick");
        CHECK(r.blockHits == 1 && v.level().tileAt(10, 9) == 5,
              "ground pound: big Mario on a brick holding an item gets the item, the brick does not break (FUN_00596040 -> hit)");
    }
    {
        const PoundRun r = pound("pound hidden", 0x200, false, 3, 2002, 0, "b6_groundpound/hidden");
        CHECK(r.blockHits == 0 && v.level().tileAt(10, 9) == 3, "ground pound: a hidden block is never hit from above (kind 0)");
    }
    {
        const PoundRun r = pound("pound goomba", 0x200, false, 0, 0, 3001, "b6_groundpound/goomba");        CHECK(r.enemyHits == 1 && countState(v, Enemy::State::KnockedAway) == 1,
              "ground pound: a Goomba under him is knocked out (FUN_005d6fb0, attack type 3)");
        CHECK(r.minVyAfterHit >= 0.0f && r.landed && v.playerForTests().y() > 200.0f,
              "ground pound: he goes through it, no stomp bounce, and lands");
    }
    {
        const int lives0 = v.lives();
        const PoundRun r = pound("pound spiny", 0x200, false, 0, 0, 3018, "b6_groundpound/spiny");
        CHECK(r.enemyHits == 1 && v.dyingTicksForTests() == 0 && v.lives() == lives0,
              "ground pound: a Spiny under him is knocked out too (Spiny FUN_00477bf0 takes type 3), Mario unhurt");
    }
    for (const bool withMessage : {true, false}) {  // Message Block (Beta 6, ours: Anthony's choice; Demo 2.1 does not)
        v.newLevel(withMessage ? "pound message" : "pound message empty", false);
        v.levelData()["AbilityFlag"] = 0x200;
        put(v, "MapObject", {{"Type", 1022}, {"X", 10}, {"Y", 9}, {"Message", withMessage ? "Hi" : ""}});
        v.startPlaytest(168, 90);
        v.applyAbilities();
        const int b0 = v.poundBlockHits();
        v.setTestInput({});
        v.tick();
        PlayerInput down;
        down.down = true;
        v.setTestInput(down);
        v.tick();
        const bool started = v.pounding();
        bool opened = false;
        int f = 0;
        for (int i = 0; i < 70; ++i) {
            v.tick();
            opened = opened || v.messagePopupOpen();
            if (withMessage && i % 3 == 0) shot(v, "b6_groundpound/message", "f" + std::to_string(f++));
        }
        v.setTestInput({});
        if (withMessage)
            CHECK(started && opened && v.poundBlockHits() - b0 >= 1,
                  "ground pound: landing on a Message Block opens its message, like a bump from below (ours)");
        else
            CHECK(started && !opened, "ground pound: an empty Message Block opens nothing (the same rule as the bump)");
    }
}

int main(int argc, char** argv) {
    std::vector<std::string> dirs;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--shots" && i + 1 < argc) gShots = argv[++i];
        else dirs.push_back(a);
    }
    if (dirs.empty()) {
        if (const char* home = std::getenv("USERPROFILE")) dirs.push_back(std::string(home) + "/Downloads/Multiverse Revival/Data/Demo 2.1");
    }
    if (!gShots.empty()) std::filesystem::create_directories(gShots);
    inGame(dirs);
    std::printf(failures ? "\n%d FAILED\n" : "\nall passed\n", failures);
    return failures ? 1 : 0;
}
