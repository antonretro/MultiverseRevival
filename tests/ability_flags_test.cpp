// Ability cards (stage "AbilityFlag", engine/assets/AbilityFlag.h): the bit table, the level loader / writer round
// trip, Mario's moves per bit, the intro card layout and the editor's checkboxes.
// Run: build/mvr_ability_tests [game data folder ...]   (exit code 0 = all passed; the folders add the in-game checks)
#include <SDL.h>
#include <SDL_image.h>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <set>
#include <string>
#include <vector>
#include "engine/assets/AbilityFlag.h"
#include "game/abilities/CardInsert.h"
#include "game/abilities/AbilityCards.h"
#include "engine/assets/Level.h"
#include "engine/assets/LevelWriter.h"
#include "engine/platform/Teardown.h"
#include "engine/render/TextureCache.h"
#include "engine/ui/UiKit.h"
#include "game/editor/Editor.h"
#include "game/levels/LevelTags.h"
#include "game/player/Player.h"
#include "game/states/LevelViewer.h"
#include "game/states/MenuScreens.h"

using namespace mvr;
namespace fs = std::filesystem;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

static void table() {
    CHECK(ability::kCount == 21, "All original and extension cards are registered");
    std::set<int> bits;
    for (int i = 0; i < ability::kCount; ++i) {
        bits.insert(ability::kAll[i].bit);
        if (ability::kAll[i].bit != 1 << i) { CHECK(false, "table is in bit order (bit i -> card i)"); return; }
    }
    CHECK(bits.size() == 21, "every bit once, in bit order");
    CHECK(ability::kAll[6].bit == 0x40 && std::string(ability::kAll[6].anim) == "WallJump", "0x40 = WallJump card");
    CHECK(ability::kAll[12].bit == 0x1000 && std::string(ability::kAll[12].anim) == "HealthPoint", "0x1000 = HealthPoint (HP mode)");
    CHECK(ability::has(0x6d3, ability::WallJump) && !ability::has(0x6d3 & ~0x40, ability::WallJump), "has(): (f & bit) == bit");
    CHECK(ability::defaultFlags(true) == 0x40 && ability::defaultFlags(false) == 0,
          "default: no card (Demo 2.1 / v7.8 Stage reset = 0), wall jump only in wall-jump styles (ours)");
    CHECK(ability::kPresetNSMB == 0x6f1 && ability::kPresetMarioRun == 0x4e8, "editor presets (NSMB 0x6f1, Mario Run 0x4e8)");
    CHECK(ability::has(ability::kPresetMarioRun, ability::AutoWalk), "Mario Run preset has Auto Run (0x8)");
    nlohmann::json j = {{"AbilityFlag", "0x40"}};
    CHECK(ability::read(j).value_or(-1) == 0x40, "read: a numeric string");
    j["AbilityFlag"] = 211.0;
    CHECK(ability::read(j).value_or(-1) == 211, "read: a float");
    CHECK(!ability::read(nlohmann::json::object()).has_value(), "read: missing key -> none");
    CHECK(ability::effective(nlohmann::json::object(), false) == ability::defaultFlags(false), "effective: missing -> default");
    // Editor toggles (ours, b6 #25): Double / Triple one at a time; No jump clears the jump cards and they clear No jump.
    using namespace ability;
    CHECK(toggleCard(NoSlide, SlopeSlide) == SlopeSlide && toggleCard(SlopeSlide, NoSlide) == NoSlide, "Mutually exclusive slide rules");
    CHECK((kPresetSFMB & (SwimExpert | NoSlide | MagnetStar)) == 0, "Existing presets leave new abilities off");
    CHECK(toggleCard(DoubleJump, TripleJump) == TripleJump && toggleCard(TripleJump, DoubleJump) == DoubleJump, "Double and Triple jump are exclusive");
    CHECK(toggleCard(DoubleJump | LongJump | TripleJump | SpinJump, NoJump) == (NoJump | SpinJump), "No jump clears Double / Long / Triple only");
    CHECK(toggleCard(NoJump | CarryObject, LongJump) == (LongJump | CarryObject), "a jump card clears No jump");
    CHECK(toggleCard(LongJump | DoubleJump, DoubleJump) == LongJump && toggleCard(DoubleJump, LongJump) == (DoubleJump | LongJump),
          "turning off never touches others; Long jump goes with Double");
    CHECK(toggleCard(SpinJump, CarryObject) == (SpinJump | CarryObject), "other cards: a plain toggle");
}

static void loaderWriter() {
    // A valid empty page of tiles (an empty TileData string cannot be inflated).
    const std::string tiny = encodeTileData16(std::vector<uint16_t>(static_cast<size_t>(Level::kPageTiles) * Level::kPageTiles, 0));
    nlohmann::json data = {{"Version", "Neoarc's Mario Map v2.4"}, {"MaxPage", 1}, {"MaxVerticalPage", 1},
                           {"AbilityFlag", "4241"}, {"TileData", tiny}};
    Level lv = levelFromJson(data, "test");
    CHECK(lv.abilityFlag == 4241 && lv.raw["AbilityFlag"].is_number_integer() && lv.raw["AbilityFlag"] == 4241,
          "loader: AbilityFlag read and stored as an int");
    const fs::path f = fs::temp_directory_path() / "mvr_ability_roundtrip.sfmb_map";
    lv.raw["AbilityFlag"] = 0x26f3;  // the editor changed it
    saveLevel(lv, f.string());
    Level back = loadLevel(f.string());
    CHECK(back.abilityFlag == 0x26f3 && back.raw["AbilityFlag"] == 0x26f3, "writer -> loader round trip keeps AbilityFlag 0x26f3");
    CHECK(levelToJson(back)["AbilityFlag"].is_number_integer(), "writer: AbilityFlag is written as an int");

    Level none = levelFromJson({{"MaxPage", 1}, {"TileData", tiny}}, "none");
    CHECK(none.abilityFlag == -1 && !levelToJson(none).contains("AbilityFlag"), "a stage without the key keeps none");
    none.raw.erase("AbilityFlag");
    none.abilityFlag = 0x11;
    CHECK(levelToJson(none)["AbilityFlag"] == 0x11, "writer: a Level's abilityFlag is written when raw has none");
    Level bad = levelFromJson({{"MaxPage", 1}, {"TileData", tiny}, {"AbilityFlag", "abc"}}, "bad");
    CHECK(bad.abilityFlag == -1 && !bad.raw.contains("AbilityFlag"), "loader: an unreadable value is dropped");
    fs::remove(f);
}

static void introCards() {
    // Demo 2.1 1-1: 0xd3 = CarryObject, SpinJump, HighJumpOutOfWater, WallJump, GetItemByShell.
    const auto cards = StageIntroCard::cardLayout(0xd3, 416, 240);
    CHECK(cards.size() == 5, "0xd3: five cards");
    CHECK(cards.size() == 5 && cards[0].x == 128 && cards[1].x == 168 && cards[2].x == 208 && cards[4].x == 288,
          "cards 40 px apart, centred (first x = W/2 - (n*40-16)/2 + 12)");
    CHECK(cards.size() == 5 && cards[0].y == 216, "feet at H - 24");
    CHECK(cards.size() == 5 && cards[0].wait == 4 && cards[1].wait == 2 && cards[2].wait == 0 && cards[4].wait == 4,
          "each waits |W/2 - x| / 20 ticks: the middle first");
    CHECK(cards.size() == 5 && std::string(cards[3].anim) == "WallJump", "4th card is WallJump");
    CHECK(StageIntroCard::cardLayout(0, 416, 240).empty(), "classic SMB1 mode (0): no cards");
}

static void waterJump() {
    auto swim = [](bool expert, bool up) {
        Player p;
        p.setSwimExpert(expert);
        p.setWater([](float, float) { return true; });
        p.spawn(100, 110);
        PlayerInput in;
        in.right = true;
        in.up = up;
        in.down = !up;
        for (int i = 0; i < 35; ++i) p.tick(in, [](int, int) { return TileCollision::None; }, 0.33f);
        return std::make_pair(p.x(), p.y());
    };
    CHECK(swim(true, true).first > swim(false, true).first, "Swim Expert increases swimming speed");
    CHECK(swim(true, true).second < 110 && swim(true, false).second > 110, "Swim Expert steers vertically without a jump press");
    CHECK(!(ability::toggleCard(ability::NoSlide, ability::SlopeSlide) & ability::NoSlide), "Slope slide replaces No Slide");
    CHECK(!(ability::toggleCard(ability::SlopeSlide, ability::NoSlide) & ability::SlopeSlide), "No Slide replaces Slope slide");

    // Mario swims up to the surface (water below y = 100) and leaves it: the jump out is stronger with bit 0x10.
    auto exitSpeed = [](bool high) {
        Player p;
        p.setHighWaterJump(high);
        p.setWater([](float, float y) { return y > 100.0f; });
        p.spawn(100, 110);
        float best = 0;
        auto open = [](int, int) { return TileCollision::None; };
        for (int i = 0; i < 240; ++i) {
            PlayerInput in;
            in.jump = (i / 4) % 2 == 0;  // tap jump: strokes
            in.up = true;
            p.tick(in, open, 0.33f);
            if (p.y() < 100.0f - 2.0f) best = std::min(best, p.vy());
        }
        return best;
    };
    const float hi = exitSpeed(true), lo = exitSpeed(false);
    std::printf("      water exit vy: with 0x10 %.2f, without %.2f\n", hi, lo);
    CHECK(hi < lo, "HighJumpOutOfWater: leaving the water is a higher jump with the bit than without");
    CHECK(lo >= -4.0f - 0.01f, "without the bit: never faster than -4.0 (v7.8 DAT_008ca6a0)");
}

// --- Inside the game ---
static void inGame(const std::vector<std::string>& dirs) {
    {   // The improved card sheet is found (Demo 2.1 format, 14 named cards) and points at its own PNG.
        SpriteSheet cards;
        CHECK(mvr::abilities::loadImprovedSheet(dirs, cards) && cards.animation("SuperJump") && cards.image.find("AbilityFlag") != std::string::npos,
              "The improved ability-card sheet (14 cards incl. SuperJump) loads from the data folders");
    }
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("ability test", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    {   // Beta 6 (Anthony): card pictures went blank after a while. Every card picture is a STATIC texture (a render target
        // loses its pixels on a Direct3D reset) with real pixels, and still draws after the sheet texture is freed and reloaded.
        SpriteSheet cards;
        if (mvr::abilities::loadImprovedSheet(dirs, cards)) {
            const std::string png = fs::path(cards.image).extension() == ".png" ? cards.image : cards.image + ".png";
            SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 80, 80);
            auto pictured = [&](SDL_Texture* sheetTex, const mvr::abilities::Card& c, bool& isStatic) {
                SDL_SetRenderTarget(r, target);
                SDL_SetRenderDrawColor(r, 0, 0, 0, 0);
                SDL_RenderClear(r);
                const bool drawn = mvr::abilities::drawImprovedCard(r, sheetTex, cards, c, 0, 0, 1.0f, 1.0f);
                std::vector<Uint32> px(80 * 80);
                SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, px.data(), 80 * 4);
                SDL_SetRenderTarget(r, nullptr);
                isStatic = true;
                for (const ability::Info& a : ability::kAll)
                    if (a.bit == c.id)
                        if (const SpriteAnimation* an = cards.animation(a.anim); an && !an->frames.empty()) {
                            const SpriteFrame& f = cards.frames[static_cast<size_t>(an->frames[0])];
                            SDL_Texture* own = mvr::abilities::cardFrameTexture(r, sheetTex, cards, SDL_Rect{f.x, f.y, f.w, f.h});
                            int access = -1;
                            if (own) SDL_QueryTexture(own, nullptr, &access, nullptr, nullptr);
                            isStatic = own && access == SDL_TEXTUREACCESS_STATIC;
                        }
                int opaque = 0;
                for (Uint32 p : px) opaque += (p >> 24) > 0;
                return drawn && opaque > 100;
            };
            int bad = 0, notStatic = 0, n = 0;
            for (int pass = 0; pass < 3; ++pass) {  // pass 1: the sheet texture freed and loaded again (respawn), new address
                if (pass == 2) mvr::abilities::forgetCardTextures();  // pass 2: after a render reset (what the event loop does)
                SDL_Texture* sheetTex = IMG_LoadTexture(r, png.c_str());
                for (const mvr::abilities::Card& c : mvr::abilities::cardsForFlags(0x7FFFFFFF)) {
                    if (c.id > ability::SuperJump) continue;  // the Revival cards' art (Ours/AbilityCard*.png) is made by a tool, not in git
                    bool st = false;
                    ++n;
                    if (!pictured(sheetTex, c, st)) { ++bad; std::printf("      no picture: %s (pass %d)\n", c.name.c_str(), pass); }
                    if (!st) ++notStatic;
                }
                SDL_DestroyTexture(sheetTex);
            }
            CHECK(n == 3 * 14 && bad == 0, "every ability card draws its picture, also after the sheet texture is reloaded");
            CHECK(notStatic == 0, "card pictures are static textures, never render targets (Direct3D wipes those on reset)");
            SDL_DestroyTexture(target);
        }
    }
    SDL_RenderSetLogicalSize(r, 416, 240);
    {
        LevelViewer v(r, dirs);
        auto key = [&](SDL_Keycode k, bool down) {
            SDL_Event e{};
            e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
            e.key.keysym.sym = k;
            v.handleEvent(e);
        };
        auto ticks = [&](int n) { for (int i = 0; i < n; ++i) v.tick(); };
        auto stage = [&](const char* name, int flags) {
            v.newLevel(name, false);  // plays like a key-less original
            if (flags >= 0) v.levelData()["AbilityFlag"] = flags;
            v.applyAbilities();
        };

        stage("ab_collect", ability::MagnetStar);
        v.setItemAt(6,12,2005);
        v.setItemAt(10,12,2001);
        v.startPlaytest(104,208);
        const int before = v.coins();
        ticks(30);
        CHECK(v.starTicks() > 0 && v.coins() == before + 1, "Magnet Star pulls an ordinary coin from four tiles away");
        v.stopPlaytest();

        stage("ab_ricochet", 0);
        v.setItemAt(6,12,2991);
        v.startPlaytest(104,208);
        ticks(80);
        CHECK(v.playerForm() == int(powerup::Form::SuperBall), "Collecting Super Ball gives its own form");
        v.stopPlaytest();

        stage("ab_jet", 0);
        v.levelData()["MapObject"].push_back({{"Type",1001},{"X",6},{"Y",12},{"Length",2},{"Direction",1},{"MVRBubbleJet",6}});
        v.levelData()["EventObject"].push_back({{"Type",6991},{"X",112},{"Y",208},{"Zoom",160}});
        v.levelData()["MVRSnow"] = true;
        v.objectsChanged();
        v.startPlaytest(112,192);
        ticks(24);
        CHECK(v.playerY() < 166, "Upright bubble jet lifts a player from the pipe mouth");
        float sx,sy,afterX,afterY;
        SDL_RenderGetScale(r,&sx,&sy);
        v.render(1);
        SDL_RenderGetScale(r,&afterX,&afterY);
        CHECK(sx == afterX && sy == afterY, "ZoomArea restores the renderer for HUD and menus");
        v.stopPlaytest();

        stage("ab_side_jet", 0);
        v.levelData()["MapObject"].push_back({{"Type",1009},{"X",6},{"Y",11},{"Length",2},{"LeftToRight",false},{"MVRBubbleJet",6}});
        v.objectsChanged();
        v.startPlaytest(120,208);
        ticks(16);
        CHECK(v.playerX() > 140, "A reversed sideways jet pushes out of the right mouth");
        v.stopPlaytest();

        // An editor-created stage with all three extension IDs and the original flagpole.
        const int extraFlags = ability::MagnetStar | ability::NoSlide | ability::SwimExpert;
        stage("Snowbound Springs", extraFlags);
        v.levelData()["MVRSnow"] = true;
        v.levelData()["MapObject"].push_back({{"Type",1001},{"X",14},{"Y",11},{"Length",2},{"Direction",1},{"MVRBubbleJet",5}});
        v.levelData()["EventObject"].push_back({{"Type",6991},{"X",240},{"Y",208},{"Width",12},{"Height",14},{"Zoom",140}});
        v.addObject("Enemy", 3991, 24*16, 207);
        v.addObject("EventObject", 6001, 46*16, 207);
        v.addObject("EventObject", 6002, 52*16, 207);
        v.setItemAt(6,12,2991);
        v.setItemAt(30,12,2005);
        for (int x = 9; x <= 20; ++x) v.setItemAt(x, 6 + std::abs(x-14)/2, 2001);
        for (int x = 32; x <= 39; ++x) v.setItemAt(x, 10, 2001);
        const auto demo = fs::temp_directory_path() / "mvr_ability_springs.mmr";
        v.saveLevelAs(demo.string(), false);
        const auto saved = loadLevel(demo.string());
        CHECK(saved.raw.at("AbilityFlag") == extraFlags && saved.raw.at("MVRSnow") &&
              saved.raw.at("EventObject").at(0).at("Zoom") == 140 && saved.raw.at("MapObject").at(1).at("MVRBubbleJet") == 5 &&
              saved.raw.at("Enemy").at(0).at("Type") == 3991 && saved.raw.at("Item").at(0).at("Type") == 2991,
              "A new stage reloads with its ability flags, snow, camera, pipe, enemy and power-up intact");

        stage("ab_default", -1);
        CHECK(v.abilityFlags() == ability::defaultFlags(false), "SMB stage without the key: default flags, no wall jump bit");

        // Wall jump: a wall at tile x 12 (rows 6..12), Mario jumps right into it and keeps pressing.
        auto wallTest = [&](int flags) {
            stage("ab_wall", flags);
            for (int y = 4; y <= 12; ++y) v.editTile(12, y, 1);
            v.startPlaytest(150, 208);
            key(SDLK_RIGHT, true);
            key(SDLK_z, true);
            bool slid = false;
            float minY = 1e9f;
            for (int i = 0; i < 90; ++i) {
                v.tick();
                slid = slid || v.player().wallSliding();
                if (i == 40) { key(SDLK_z, false); }
                if (i == 50) key(SDLK_z, true);  // a second press while on the wall = the kick
                minY = std::min(minY, v.playerY());
            }
            key(SDLK_RIGHT, false);
            key(SDLK_z, false);
            ticks(60);
            return slid;
        };
        CHECK(wallTest(ability::WallJump), "WallJump bit on: Mario wall-slides on the wall");
        CHECK(!wallTest(ability::WallJump | ability::NoSlide), "No Slide prevents a wall slide");
        CHECK(!wallTest(0x6d3 & ~ability::WallJump), "WallJump bit off: no wall slide (and so no wall jump)");

        // NoJump: the jump button does nothing.
        stage("ab_nojump", ability::NoJump);
        v.startPlaytest(100, 208);
        ticks(10);
        const float groundY = v.playerY();
        key(SDLK_z, true);
        float top = groundY;
        for (int i = 0; i < 40; ++i) { v.tick(); top = std::min(top, v.playerY()); }
        key(SDLK_z, false);
        CHECK(top >= groundY - 0.01f, "NoJump: pressing jump does not leave the ground");
        stage("ab_jump", 0);
        v.startPlaytest(100, 208);
        ticks(10);
        key(SDLK_z, true);
        top = v.playerY();
        for (int i = 0; i < 40; ++i) { v.tick(); top = std::min(top, v.playerY()); }
        key(SDLK_z, false);
        CHECK(top < groundY - 16.0f, "without NoJump the same press jumps");

        // AutoWalk: no key held, Mario walks right.
        stage("ab_autowalk", ability::AutoWalk);
        v.startPlaytest(100, 208);
        ticks(120);
        CHECK(v.playerX() > 200.0f, "AutoWalk: Mario walks right by himself");
        stage("ab_still", 0);
        v.startPlaytest(100, 208);
        ticks(120);
        CHECK(std::fabs(v.playerX() - 100.0f) < 2.0f, "without AutoWalk he stands still");

        // Run rules: distance in 150 ticks holding right (+ run).
        auto dist = [&](int flags, bool run) {
            stage("ab_run", flags);
            v.startPlaytest(60, 208);
            key(SDLK_RIGHT, true);
            if (run) key(SDLK_x, true);
            ticks(150);
            key(SDLK_RIGHT, false);
            key(SDLK_x, false);
            const float d = v.playerX() - 60.0f;
            ticks(60);
            return d;
        };
        const float walk = dist(0, false), run = dist(0, true);
        const float noAccel = dist(ability::NoAccel, true), autoAccel = dist(ability::AutoAccel, false);
        const float both = dist(ability::AutoAccel | ability::NoAccel, true);
        std::printf("      150 ticks: walk %.1f, run %.1f, NoAccel+run %.1f, AutoAccel walk %.1f, both %.1f\n", walk, run,
                    noAccel, autoAccel, both);
        CHECK(run > walk + 20.0f, "holding run goes further than walking");
        CHECK(std::fabs(noAccel - walk) < 0.5f, "NoAccel: holding run is only a walk");
        CHECK(std::fabs(autoAccel - run) < 0.5f, "AutoAccel: walking runs without the button");
        CHECK(std::fabs(both - walk) < 0.5f, "AutoAccel + NoAccel: NoAccel wins (checked last)");
        // Options > Always run (N-25) is applied before the cards: NoAccel still wins over it.
        v.setAlwaysRun(true);
        const float alwaysNoAccel = dist(ability::NoAccel, false), alwaysPlain = dist(0, false);
        std::printf("      Always run: plain %.1f, NoAccel %.1f\n", alwaysPlain, alwaysNoAccel);
        CHECK(std::fabs(alwaysPlain - run) < 0.5f, "Always run: walking runs without the button");
        CHECK(std::fabs(alwaysNoAccel - walk) < 0.5f, "Always run + NoAccel: NoAccel wins, only a walk");
        // N-28: the clear-check replay records the raw buttons, not Always run (the proof's "always_run" carries that), so a
        // Run press for a fireball stays a press in the replay.
        {
            stage("ab_rec", 0);
            v.startPlaytest(60, 208);
            std::vector<uint8_t> rec;
            v.setInputRecorder(&rec);
            key(SDLK_RIGHT, true);
            ticks(20);
            key(SDLK_x, true);  // a Run press (fireball) in the middle
            ticks(4);
            key(SDLK_x, false);
            ticks(6);
            key(SDLK_RIGHT, false);
            v.setInputRecorder(nullptr);
            size_t withRun = 0;
            for (uint8_t m : rec) withRun += (m & 16) != 0;
            CHECK(rec.size() == 30 && withRun >= 3 && withRun <= 5, "Always run: the recorded replay has only the real Run press (raw buttons)");
        }
        v.setAlwaysRun(false);

        // HP mode stays on bit 0x1000 (game/player/HealthPoint.h).
        stage("ab_hp", ability::HealthPoint);
        v.levelData()["MaxHP"] = 3;
        v.startPlaytest(60, 208);
        CHECK(v.hasAbility(ability::HealthPoint), "HealthPoint bit read for HP mode");
        {
            const int livesBefore = v.lives();
            v.giveUpLife();  // Pause > Give up 1 life
            CHECK(v.health().enabled && v.lives() == livesBefore - 1, "HP mode: Give up 1 life costs a life (not just a heart)");
        }
        // A Text object (6009) with the original's backslash-n escape shows lines, not a literal "\n".
        stage("ab_text", -1);
        v.levelData()["EventObject"] = nlohmann::json::array({{{"Type", 6009}, {"X", 64.0}, {"Y", 64.0}, {"Text", "Mushroom\\nCity\\nAirport"}}});
        v.objectsChanged();
        CHECK(v.warpTexts().size() == 1 && v.warpTexts()[0].text == "Mushroom\nCity\nAirport", "Text object: the \\n escape becomes a line break");

        // Editor: the stage settings have the preset row and one checkbox per bit; toggling writes the int.
        {
            const std::string spriteDir = (fs::path(dirs.front()) / "Resources" / "Sprite").string();
            TextureCache tex(r);
            tex.setSearchPaths({spriteDir});
            UiSkin skin = UiSkin::load(tex, spriteDir);
            const fs::path saveDir = fs::temp_directory_path() / "mvr_ability_editor";
            Editor ed(r, v, skin, saveDir.string());
            ed.setClassicLayout(true);
            ed.open();
            SDL_Event e{};
            e.type = SDL_KEYDOWN;
            SDL_SetModState(KMOD_LCTRL);
            e.key.keysym.sym = SDLK_n;
            ed.handleEvent(e);
            SDL_SetModState(KMOD_NONE);
            CHECK(!v.levelData().contains("AbilityFlag"), "editor: a new level has no AbilityFlag yet (default shown)");
            auto press = [&](SDL_Keycode k) { SDL_Event k1{}; k1.type = SDL_KEYDOWN; k1.key.keysym.sym = k; ed.handleEvent(k1); };
            press(SDLK_ESCAPE);                              // editor menu
            for (int i = 0; i < 2; ++i) press(SDLK_DOWN);
            press(SDLK_RETURN);                              // Stage settings
            // From the bottom, cross the tags, clear condition and all cards down to WallJump (bit 6).
            for (int i = 0; i < ability::kCount - 6 + 1 + static_cast<int>(std::size(leveltags::kPickable)); ++i) press(SDLK_UP);
            press(SDLK_RIGHT);
            CHECK(v.levelData().value("AbilityFlag", -1) == (ability::legacyDefaultFlags(false) | ability::WallJump),
                  "editor: the wall jump checkbox sets bit 0x40 on top of the shown default");
            CHECK(v.hasAbility(ability::WallJump), "editor: the change reaches play at once (applyAbilities)");
            press(SDLK_RIGHT);
            CHECK(v.levelData().value("AbilityFlag", -1) == ability::legacyDefaultFlags(false), "editor: toggling again clears it (a new editor level shows the pre-Beta 6 default)");
            // Screenshot of the scrolled panel for the report.
            SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 416, 240);
            SDL_SetRenderTarget(r, target);
            ed.renderWorld(1.0);
            ed.renderUi();
            SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, 416, 240, 32, SDL_PIXELFORMAT_ARGB8888);
            SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
            const fs::path shot = fs::temp_directory_path() / "mvr_ability_settings.png";
            IMG_SavePNG(s, shot.string().c_str());
            std::printf("      settings panel: %s\n", shot.string().c_str());
            SDL_FreeSurface(s);
            SDL_SetRenderTarget(r, nullptr);
            SDL_DestroyTexture(target);
            press(SDLK_ESCAPE);
            fs::remove_all(saveDir);
        }

        // Intro screen with the cards (screenshot for the report).
        {
            const std::string spriteDir = (fs::path(dirs.front()) / "Resources" / "Sprite").string();
            TextureCache tex(r);
            tex.setSearchPaths({spriteDir});
            UiSkin skin = UiSkin::load(tex, spriteDir);
            StageIntroCard intro;
            intro.load(spriteDir);
            intro.open("1-1", 5);
            intro.setAbilities(0xd3);
            UiInput in;
            for (int i = 0; i < 60; ++i) intro.update(in);
            SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 416, 240);
            SDL_SetRenderTarget(r, target);
            intro.draw(r, skin);
            SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, 416, 240, 32, SDL_PIXELFORMAT_ARGB8888);
            SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
            // A card is drawn: the middle card's area (x 208, y 216 - 42 .. 216) is not all black.
            const Uint32* px = static_cast<const Uint32*>(s->pixels);
            int lit = 0;
            for (int y = 180; y < 214; ++y)
                for (int x = 196; x < 220; ++x) lit += (px[y * (s->pitch / 4) + x] & 0xFFFFFF) != 0;
            CHECK(lit > 50, "intro: the ability cards are drawn along the bottom");
            const fs::path shot = fs::temp_directory_path() / "mvr_ability_intro.png";
            IMG_SavePNG(s, shot.string().c_str());
            std::printf("      intro: %s\n", shot.string().c_str());
            SDL_FreeSurface(s);
            SDL_SetRenderTarget(r, nullptr);
            SDL_DestroyTexture(target);
        }
    }
    mvr::abilities::forgetCardTextures();
    shutdownBeforeRenderer();  // the kit's font textures go before the renderer (else: a flaky access violation at exit)
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
}

// Cartridge interface for the lives screen (game/abilities/AbilityCards.h).
static void cartridges() {
    using namespace mvr::abilities;
    const std::vector<Card> c = cardsForFlags(ability::kPresetSMW);  // 0xb3 = carry + spin + high water jump + wall? bits 1,2,0x10,0x20,0x80
    CHECK(!c.empty(), "SMW preset gives cards");
    bool seenRule = false, ordered = true;
    for (const Card& k : c) { if (k.kind == CardKind::Rule) seenRule = true; else if (seenRule) ordered = false; }
    CHECK(ordered, "Cards come movement first, then rules");
    CHECK(cardsForFlags(0).empty(), "Flag 0 (classic SMB1) has no cards");
    const std::vector<Card> r = cardsForFlags(ability::ItemBox | ability::SpinJump);
    CHECK(r.size() == 2 && r[0].id == ability::SpinJump && r[0].kind == CardKind::Movement && r[1].id == ability::ItemBox && r[1].kind == CardKind::Rule,
          "Spin jump is a movement card, item box a rule card, movement first");
    CHECK(kindOf(ability::HealthPoint) == CardKind::Rule && kindOf(ability::NoJump) == CardKind::Rule && kindOf(ability::WallJump) == CardKind::Movement,
          "Health points / no jump are rules, wall jump a move");
    Level lv;
    lv.raw = nlohmann::json::object();
    lv.raw["AbilityFlag"] = ability::kPresetSMB3;
    CHECK(stageCards(lv).size() == cardsForFlags(ability::kPresetSMB3).size(), "stageCards reads the stage's AbilityFlag");
    CHECK(cartridgeSize().w == 40 && cartridgeSize().h == 52, "A cartridge is 40 x 52 u");
}

// Card insert motion (game/abilities/CardInsert.h): spin, stop face-on, slide, one click.
static void insertAnim() {
    using namespace mvr::abilities;
    int snaps = 0;
    for (int t = 0; t <= kInsertTicks + 5; ++t) snaps += cardInsertAnim(t).snap ? 1 : 0;
    CHECK(snaps == 1 && cardInsertAnim(kSnapTick).snap, "The card clicks exactly once, at the end of the slide");
    const InsertPose spun = cardInsertAnim(kSpin);
    CHECK(std::fabs(spun.scaleX - 1.0f) < 0.001f && spun.dy == kDrop, "After the spin it stands face-on, still above its place");
    CHECK(cardInsertAnim(kSpin + kHold + kSlide / 2).dy < kDrop && cardInsertAnim(kSnapTick).dy == 0.0f, "It slides down into its place");
    CHECK(cardInsertAnim(kSnapTick + 1).dy < 0.0f && cardInsertAnim(kInsertTicks).done && cardInsertAnim(kInsertTicks).dy == 0.0f && cardInsertAnim(kInsertTicks).alpha == 1.0f,
          "It dips a little on the click, then rests (done, alpha 1)");
}

int main(int argc, char** argv) {
    table();
    loaderWriter();
    introCards();
    waterJump();
    cartridges();
    insertAnim();
    if (argc > 1) inGame(std::vector<std::string>(argv + 1, argv + argc));
    std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
