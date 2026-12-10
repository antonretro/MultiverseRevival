// Blue falling lift (6003 BridgeType 10, palette "Falling Lift") respawn time (ours, Anthony: "they take a bit too long by
// default ... or you can even customize too"). Demo 2.1 never respawns a falling lift (FUN_004d7b50 case 9 has no reset [C]);
// the respawn is Revival's. Checks: the default timer (1 s = 60 ticks, was 180), the Revival-only key "RespawnTime" (seconds)
// is read, kept on save / load and clamped, and the editor shows "Respawn time" only for lift types 9 / 10 on the on-screen timer.
// Run: build/mvr_blue_plat_tests <game data folder> [more]   (MVR_SHOTS=<folder>: also writes the proof shots)
#include <SDL.h>
#include <SDL_image.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>
#include "engine/assets/Level.h"
#include "engine/assets/LevelWriter.h"
#include "engine/platform/Screen.h"
#include "engine/render/TextureCache.h"
#include "engine/ui/Kit.h"
#include "engine/ui/UiKit.h"
#include "game/editor/Editor.h"
#include "game/objects/Lift.h"
#include "game/states/LevelViewer.h"

namespace fs = std::filesystem;
using namespace mvr;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

// Ticks spent below the stage bottom (+32) before the lift is back at its start, and ticks from the drop to the respawn.
struct Timing { int below = -1, total = -1; };
static Timing timeRespawn(float seconds, bool setSeconds) {
    Lift::Params p;
    p.type = 10;
    if (setSeconds) p.respawnSeconds = seconds;
    std::vector<Lift> v = {Lift(Lift::Kind::Lift, 100, 100, p, 240)};
    v[0].drop();
    Timing t;
    int below = 0;
    for (int tick = 1; tick < 2000; ++tick) {
        v[0].step(v);
        if (v[0].y() > 240 + 32.0f) ++below;
        v[0].tryRespawn(0, 416);
        if (!v[0].fallen() && v[0].y() == 100.0f) { t.below = below; t.total = tick; break; }
    }
    return t;
}

static void timerChecks() {
    const Timing def = timeRespawn(0, false);
    std::printf("  default: %d ticks below the bottom, %d ticks drop -> back\n", def.below, def.total);
    CHECK(def.below == 60, "Default respawn timer is 1 s = 60 ticks (was 180)");
    CHECK(timeRespawn(2.5f, true).below == 150, "RespawnTime 2.5 s = 150 ticks");
    CHECK(timeRespawn(3.0f, true).below == 180, "RespawnTime 3 s = 180 ticks (the old default)");
    CHECK(timeRespawn(0.0f, true).below == 30 && timeRespawn(99.0f, true).below == 600, "RespawnTime clamps to 0.5 .. 10 s");
    Lift::Params never;
    never.type = 10;
    never.respawnMode = 2;
    std::vector<Lift> v = {Lift(Lift::Kind::Lift, 100, 100, never, 240)};
    v[0].drop();
    for (int i = 0; i < 1500; ++i) { v[0].step(v); v[0].tryRespawn(0, 416); }
    CHECK(v[0].fallen(), "RespawnMode Never still never respawns");
}

static void put(LevelViewer& v, nlohmann::json o) {
    nlohmann::json& list = v.levelData()["EventObject"];
    if (!list.is_array()) list = nlohmann::json::array();
    list.push_back(std::move(o));
    v.objectsChanged();
}

static nlohmann::json lift(int bridgeType, double x, double y) {
    return {{"Type", 6003}, {"X", x}, {"Y", y}, {"BridgeType", bridgeType}, {"Length", 3}};
}

// Saves the viewer's level, loads it back and returns the first EventObject as stored in the file.
static nlohmann::json roundTrip(LevelViewer& v, const std::string& ext) {
    const fs::path tmp = fs::temp_directory_path() / ("mvr_blue_plat_test" + ext);
    saveLevel(levelFromJson(v.levelData(), tmp.string()), tmp.string());
    const Level back = loadLevel(tmp.string());
    fs::remove(tmp);
    return back.raw.contains("EventObject") && !back.raw["EventObject"].empty() ? back.raw["EventObject"][0] : nlohmann::json();
}

static void loadSaveChecks(LevelViewer& v) {
    v.newLevel("blueplat_keep");
    nlohmann::json o = lift(10, 200.0, 120.0);
    o["RespawnTime"] = 2.5;
    put(v, o);
    CHECK(v.platforms().lifts.size() == 1 && v.platforms().lifts[0].params().respawnSeconds == 2.5f, "A stored RespawnTime is read");
    for (const char* ext : {".sfmb_map", ".mmr"}) {
        const nlohmann::json back = roundTrip(v, ext);
        CHECK(back.value("RespawnTime", 0.0) == 2.5, (std::string("RespawnTime survives save / load (") + ext + ")").c_str());
        v.newLevel("blueplat_back");
        put(v, back);
        CHECK(v.platforms().lifts.size() == 1 && v.platforms().lifts[0].params().respawnSeconds == 2.5f,
              (std::string("...and the reloaded lift uses it (") + ext + ")").c_str());
        v.newLevel("blueplat_keep");
        put(v, o);
    }
    v.newLevel("blueplat_default");
    put(v, lift(10, 200.0, 120.0));
    CHECK(v.platforms().lifts[0].params().respawnSeconds == Lift::kDefaultRespawnSeconds, "No RespawnTime key: the 1 s default");
    CHECK(!roundTrip(v, ".sfmb_map").contains("RespawnTime"), "Saving does not add the key to a level that never set it");

    // In game: drop the lift, count ticks until it is back.
    auto inGame = [&](const nlohmann::json& obj) {
        v.newLevel("blueplat_play");
        put(v, obj);
        v.startPlaytest(40, 200);
        v.platformsForTest().lifts[0].drop();
        for (int t = 1; t < 1500; ++t) {
            v.tick();
            if (v.takeEvent() != LevelViewer::Event::None) v.continueAfterDeath();
            const Lift& l = v.platforms().lifts[0];
            if (!l.fallen() && std::fabs(l.y() - 120.0f) < 0.01f) { v.stopPlaytest(); return t; }
        }
        v.stopPlaytest();
        return -1;
    };
    nlohmann::json three = lift(10, 200.0, 120.0);
    three["RespawnTime"] = 3.0;
    const int tDef = inGame(lift(10, 200.0, 120.0)), tThree = inGame(three);
    std::printf("  in game: default %d ticks, RespawnTime 3 s %d ticks (drop -> back)\n", tDef, tThree);
    CHECK(tDef > 0 && tThree - tDef == 120, "In game: 3 s waits exactly 120 ticks longer than the 1 s default");
}

static SDL_Surface* grab(SDL_Renderer* r, int w, int h) {
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
    return s;
}

// One row of the timing strip: a 112 x 240 crop around the lift's start every 15 ticks (0.25 s) for 4.5 s after the drop.
static void timingRow(LevelViewer& v, SDL_Renderer* r, const nlohmann::json& obj, const std::string& file) {
    SDL_Texture* world = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 416, 240);
    v.newLevel("blueplat_strip");
    put(v, obj);
    v.startPlaytest(40, 200);
    v.platformsForTest().lifts[0].drop();
    constexpr int kFrames = 19, kW = 112, kH = 240;
    SDL_Surface* strip = SDL_CreateRGBSurfaceWithFormat(0, kFrames * (kW + 2), kH, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_FillRect(strip, nullptr, 0xFF202020);
    for (int t = 0, f = 0; f < kFrames; ++t) {
        if (t > 0) {
            v.tick();
            if (v.takeEvent() != LevelViewer::Event::None) v.continueAfterDeath();
        }
        if (t % 15 != 0) continue;
        SDL_SetRenderTarget(r, world);
        v.render(1.0);
        SDL_Surface* full = grab(r, 416, 240);
        const int cx = static_cast<int>(200 - v.cameraX());
        SDL_Rect src{cx - kW / 2, 0, kW, kH}, dst{f * (kW + 2), 0, kW, kH};
        SDL_BlitSurface(full, &src, strip, &dst);
        SDL_FreeSurface(full);
        ++f;
    }
    IMG_SavePNG(strip, file.c_str());
    std::printf("  shot %s\n", file.c_str());
    SDL_FreeSurface(strip);
    v.stopPlaytest();
    SDL_SetRenderTarget(r, nullptr);
    SDL_DestroyTexture(world);
}

static void editorChecks(LevelViewer& v, SDL_Renderer* r, const std::vector<std::string>& dirs, const char* shots) {
    const std::string spriteDir = (fs::path(dirs.front()) / "Resources" / "Sprite").string();
    TextureCache tex(r);
    tex.setSearchPaths({spriteDir});
    UiSkin skin = UiSkin::load(tex, spriteDir);
    const fs::path saveDir = fs::temp_directory_path() / "mvr_blue_plat_editor";
    Editor ed(r, v, skin, saveDir.string());
    ed.setBackgroundPreviews(false);
    constexpr int W = 1280, H = 720;
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, W, H);
    ScreenLayout saved = screenLayout();
    SDL_SetRenderTarget(r, target);
    screenLayout().update(W, H);
    ed.setClassicLayout(false);
    v.newLevel("blueplat_editor");
    put(v, lift(10, 120.0, 120.0));                       // 0: blue falling lift, on-screen timer
    put(v, lift(9, 200.0, 120.0));                        // 1: type 9 falling lift
    put(v, lift(4, 280.0, 120.0));                        // 2: side-to-side lift (never respawns)
    nlohmann::json off = lift(10, 360.0, 120.0);
    off["RespawnMode"] = 1;
    put(v, off);                                          // 3: blue lift, off-screen respawn
    ed.open();
    auto shows = [&](int index) {
        ed.selectObjectForTests("EventObject", index);
        ed.tick();
        ed.renderUi();
        int x = 0, y = 0;
        return ed.findButton("prop:RespawnTime", x, y);
    };
    CHECK(shows(0), "Editor: a blue falling lift shows Respawn time");
    CHECK(shows(1), "Editor: a type 9 falling lift shows Respawn time");
    CHECK(!shows(2), "Editor: a lift that never falls has no Respawn time");
    CHECK(!shows(3), "Editor: Off-Screen respawn has no Respawn time (it is not a timer)");
    CHECK(!v.levelData()["EventObject"][0].contains("RespawnTime"), "Editor: showing the field does not write the key");
    if (shots) {
        ed.selectObjectForTests("EventObject", 0);
        for (int pass = 0; pass < 4; ++pass) {
            ed.tick();
            SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
            SDL_RenderClear(r);
            SDL_RenderSetScale(r, static_cast<float>(screenLayout().worldPx), static_cast<float>(screenLayout().worldPx));
            ed.renderWorld(1.0);
            SDL_RenderSetScale(r, static_cast<float>(screenLayout().uiScale), static_cast<float>(screenLayout().uiScale));
            ed.renderUi();
            SDL_RenderSetScale(r, 1, 1);
        }
        SDL_Surface* shot = grab(r, W, H);
        const std::string file = std::string(shots) + "/editor_respawn_time.png";
        IMG_SavePNG(shot, file.c_str());
        SDL_FreeSurface(shot);
        std::printf("  shot %s\n", file.c_str());
    }
    SDL_SetRenderTarget(r, nullptr);
    SDL_DestroyTexture(target);
    screenLayout() = saved;
    fs::remove_all(saveDir);
}

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    timerChecks();
    if (argc > 1) {
        const std::vector<std::string> dirs(argv + 1, argv + argc);
        const char* shots = std::getenv("MVR_SHOTS");
        if (shots) fs::create_directories(shots);
        SDL_Init(SDL_INIT_VIDEO);
        IMG_Init(IMG_INIT_PNG);
        SDL_Window* win = SDL_CreateWindow("blue plat test", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
        SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
        {
            LevelViewer v(r, dirs);
            loadSaveChecks(v);
            if (shots) {
                nlohmann::json before = lift(10, 200.0, 120.0);
                before["RespawnTime"] = 3.0;  // the old fixed timer
                timingRow(v, r, before, std::string(shots) + "/timing_before_3s.png");
                timingRow(v, r, lift(10, 200.0, 120.0), std::string(shots) + "/timing_after_1s.png");
            }
            editorChecks(v, r, dirs, shots);
        }
        kit::shutdown();
        SDL_DestroyRenderer(r);
        SDL_DestroyWindow(win);
        IMG_Quit();
        SDL_Quit();
    }
    std::printf("\n%s (%d failures)\n", failures ? "FAILED" : "all passed", failures);
    return failures ? 1 : 0;
}
