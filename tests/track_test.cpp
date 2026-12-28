// Tracks (6049, ours: game/objects/TrackRail.h): lines, curves, circles and stops that Lifts and Grinders follow, and the
// drag-to-draw pen of the editor.
// Run: build/mvr_track_tests [game data folder ...]   (exit code 0 = all passed; the folders add the in-game checks)
#include <cmath>
#include <cstdio>
#include <set>
#include <string>
#include <vector>
#include "game/objects/Grinder.h"
#include "game/objects/Lift.h"
#ifndef TRACK_LOGIC_ONLY
#include <SDL.h>
#include <SDL_image.h>
#include <cstdlib>
#include <filesystem>
#include "engine/ui/Kit.h"
#include "game/editor/Editor.h"
#include "game/states/LevelViewer.h"
#endif

using namespace mvr;
using nlohmann::json;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

static bool nearf(float a, float b, float eps = 0.05f) { return std::fabs(a - b) < eps; }
// A track object whose anchor is tile (tx, ty): the track runs through the tile's centre.
static json at(int tx, int ty, json extra) {
    json o = {{"Type", rail::kType}, {"X", tx * 16.0 + 8}, {"Y", (ty + 1) * 16.0}};
    o.update(extra);
    return o;
}
static json line(int tx, int ty, int dx, int dy) { return at(tx, ty, {{"Shape", 0}, {"DX", dx}, {"DY", dy}}); }
static json curve(int tx, int ty, int dx, int dy, int bend) { return at(tx, ty, {{"Shape", 1}, {"DX", dx}, {"DY", dy}, {"Bend", bend}}); }
static json circle(int tx, int ty, int r) { return at(tx, ty, {{"Shape", 2}, {"Radius", r}}); }
static json stop(int tx, int ty) { return at(tx, ty, {{"Shape", 3}}); }
static float cx(int tx) { return tx * 16.0f + 8; }

static void pieces() {
    rail::Network n;
    n.build(json::array({line(2, 5, 6, 0), curve(8, 5, 3, 3, 0), circle(20, 10, 4), stop(2, 5), {{"Type", 6003}, {"X", 1.0}, {"Y", 1.0}}}));
    CHECK(n.pieces().size() == 3 && n.stops().size() == 1, "Tracks: line, curve, circle and stop load; other objects do not");
    const auto& p = n.pieces();
    CHECK(nearf(p[0].length(), 96) && nearf(p[0].point(0).x, cx(2)) && nearf(p[0].point(0).y, cx(5)), "Line: 6 tiles long, starts at its tile's centre");
    const float quarter = 3.14159f / 2 * 48;
    CHECK(nearf(p[1].length(), quarter, 0.2f), "Curve: a quarter circle of radius 3 tiles");
    CHECK(nearf(p[1].tangent(0).x, 1, 0.02f) && nearf(p[1].tangent(p[1].length()).y, 1, 0.02f), "Curve: leaves sideways, arrives going down");
    CHECK(nearf(p[2].length(), 2 * 3.14159f * 64, 1.0f) && p[2].closed, "Circle: radius 4 tiles, closed");
    CHECK(p[0].stops.size() == 1 && p[1].stops.empty(), "Stop: sits on the line's end only");
    n.build(json::array({at(1, 1, {{"DX", "x"}, {"DY", nullptr}}), at(1, 1, {{"DX", 0}, {"DY", 0}}), 5, at(3, 3, {{"DX", 9999}, {"DY", 0}})}));
    CHECK(n.pieces().size() == 2 && nearf(n.pieces()[1].length(), rail::kMaxSpan * 16.0f), "Broken values: read as defaults, too long is cut, no crash");
    n.build(json::object());
    CHECK(n.empty(), "No list: no tracks");
}

static rail::Rider rider(const rail::Network& n, float x, float y, json o = json::object()) {
    rail::Rider r;
    r.attach(n, {x, y}, o);
    return r;
}

static void following() {
    rail::Network n;
    // Right 6, curve down 3, down 4, square corner, left 9, square corner, up 7: back at the start.
    n.build(json::array({line(2, 5, 6, 0), curve(8, 5, 3, 3, 0), line(11, 8, 0, 4), line(11, 12, -9, 0), line(2, 12, 0, -7)}));
    rail::Rider r = rider(n, cx(3), cx(5) + 3);
    CHECK(r.on && nearf(r.pos.y, cx(5)), "Rider: takes a track it is placed near, and sits on it");
    const float loop = 96 + n.pieces()[1].length() + 64 + 144 + 112;
    bool jumped = false;
    rail::P last = r.pos;
    for (int i = 0; i < static_cast<int>(loop) + 1; ++i) {
        r.step(n, false);
        jumped = jumped || rail::dist(last, r.pos) > 1.05f || r.piece < 0;
        last = r.pos;
    }
    CHECK(!jumped && rail::dist(r.pos, {cx(3), cx(5)}) < 2.0f, "Rider: round a loop of lines, a curve and square corners, one pixel a tick, back where it began");
    rail::Rider b = rider(n, cx(4), cx(5), {{"MVRTrackBack", true}, {"MVRTrackSpeed", 2}});
    b.step(n, false);
    CHECK(nearf(b.pos.x, cx(4) - 2), "Rider: Back starts the other way, Speed 2 is 2 px a tick");
    rail::Rider w = rider(n, cx(4), cx(5), {{"MVRTrackWait", true}});
    for (int i = 0; i < 30; ++i) w.step(n, false);
    const bool still = nearf(w.pos.x, cx(4));
    w.step(n, true);
    for (int i = 0; i < 9; ++i) w.step(n, false);
    CHECK(still && nearf(w.pos.x, cx(4) + 10), "Rider: Wait stands still until stood on, then keeps going");
    CHECK(!rider(n, cx(4), cx(5) - 30).on, "Rider: too far from a track is not on it");

    n.build(json::array({line(2, 5, 6, 0), stop(2, 5), stop(8, 5)}));
    r = rider(n, cx(5), cx(5), {{"MVRTrackSpeed", 1.5}});
    float lo = 1e9f, hi = -1e9f;
    for (int i = 0; i < 600; ++i) { r.step(n, false); lo = std::min(lo, r.pos.x); hi = std::max(hi, r.pos.x); }
    CHECK(r.piece == 0 && lo >= cx(2) && lo < cx(2) + 2 && hi <= cx(8) && hi > cx(8) - 2, "Stops: it goes back and forth between them");
    n.build(json::array({line(2, 5, 8, 0), stop(6, 5)}));
    r = rider(n, cx(3), cx(5));
    hi = 0;
    for (int i = 0; i < 80; ++i) { r.step(n, false); hi = std::max(hi, r.pos.x); }
    CHECK(nearf(hi, cx(6), 0.1f) && r.way < 0, "A stop in the middle of a line turns it back too");

    n.build(json::array({circle(10, 10, 3)}));
    r = rider(n, cx(10), cx(7));
    r.step(n, false);
    const bool clockwise = r.pos.x > cx(10);
    for (int i = 0; i < 302 * 3; ++i) r.step(n, false);
    float d = 0;
    n.pieces()[0].nearest(r.pos, d);
    CHECK(clockwise && r.piece == 0 && d < 0.1f, "Circle: clockwise, round and round");
    // A line that ends on the circle feeds into it.
    n.build(json::array({circle(10, 10, 3), line(2, 7, 8, 0)}));
    r = rider(n, cx(3), cx(7));
    for (int i = 0; i < 200; ++i) r.step(n, false);
    CHECK(r.piece == 0, "A line ending on a circle leads onto it");
    // Crossing lines: straight on.
    n.build(json::array({line(2, 5, 8, 0), line(6, 1, 0, 8), stop(10, 5)}));
    r = rider(n, cx(3), cx(5));
    for (int i = 0; i < 100; ++i) r.step(n, false);
    CHECK(r.piece == 0 && nearf(r.pos.y, cx(5)), "Two lines that cross: it goes straight on");
    // Y junction: the one that turns least.
    n.build(json::array({line(2, 5, 3, 0), line(5, 5, 0, 3), line(5, 5, 3, -3)}));
    r = rider(n, cx(2), cx(5));
    for (int i = 0; i < 60; ++i) r.step(n, false);
    CHECK(r.piece == 2, "A fork: it takes the way that turns the least");
}

static void openEnds() {
    rail::Network n;
    n.build(json::array({line(2, 5, 4, 0), line(4, 9, 14, 0)}));
    rail::Rider r = rider(n, cx(3), cx(5));
    int air = 0;
    for (int i = 0; i < 160 && !(air && r.piece >= 0); ++i) { r.step(n, false); air += r.piece < 0; }
    CHECK(air > 10 && r.piece == 1 && r.way == 1 && nearf(r.pos.y, cx(9)), "Open end: it flies off, falls and lands on the track below, going the same way");
    // Off the end of a slope and down past everything.
    n.build(json::array({line(2, 5, 4, -4)}));
    r = rider(n, cx(3), cx(4));
    float top = 1e9f;
    for (int i = 0; i < 400; ++i) { r.step(n, false); top = std::min(top, r.pos.y); }
    CHECK(r.airborne() && top < cx(1) && r.pos.y > 600, "Open end of a slope: it flies up a little, then falls");

    Lift::Params p;
    std::vector<Lift> v{Lift(Lift::Kind::Lift, cx(3), 6 * 16.0f, p, 240)};
    n.build(json::array({line(2, 5, 4, 0)}));
    CHECK(v[0].takeTrack(n, json::object()) && nearf(v[0].top() + 4, cx(5)), "Lift: Static, placed on a track, its middle on the line");
    const float x0 = v[0].x();
    bool gone = false, back = false;
    for (int i = 0; i < 600 && !back; ++i) {
        v[0].step(v, &n);
        v[0].tryRespawn(0, 416);
        gone = gone || v[0].y() > 240 + 32;
        back = gone && nearf(v[0].x(), x0, 1.5f) && v[0].y() < 100;
    }
    CHECK(gone && back, "Lift: falls out of the stage and comes back at its start");
    p.type = 4;
    Lift sine(Lift::Kind::Lift, cx(3), 6 * 16.0f, p, 240);
    CHECK(!sine.takeTrack(n, json::object()), "Lift: one with its own movement leaves tracks alone");

    Grinder g(cx(3), 6 * 16.0f);
    n.build(json::array({circle(3, 9, 4)}));
    CHECK(g.takeTrack(n, json::object()) && nearf(g.centreY(), cx(5)), "Grinder: placed on a track, its middle on the line");
    for (int i = 0; i < 100; ++i) g.tick(&n);
    float d = 0;
    n.pieces()[0].nearest({g.x(), g.centreY()}, d);
    CHECK(d < 0.1f && g.x() > cx(3) + 30, "Grinder: rides the circle");
}

static void pen() {
    rail::Pen q;
    auto drag = [&](std::vector<std::pair<int, int>> tiles) {
        q.begin(tiles[0].first, tiles[0].second);
        for (auto [x, y] : tiles) q.move(x, y);
        return q.lines();
    };
    auto is = [](const rail::Pen::Seg& s, int x, int y, int dx, int dy) { return s.x == x && s.y == y && s.dx == dx && s.dy == dy; };
    auto v = drag({{2, 5}, {3, 5}, {5, 5}, {7, 5}});
    CHECK(v.size() == 1 && is(v[0], 2, 5, 5, 0), "Pen: a drag to the right is one line");
    v = drag({{2, 5}, {4, 5}, {6, 5}, {6, 6}, {6, 7}, {6, 9}});
    CHECK(v.size() == 2 && is(v[0], 2, 5, 4, 0) && is(v[1], 6, 5, 0, 4), "Pen: right, then down: a square corner");
    v = drag({{2, 5}, {3, 5}, {3, 6}, {4, 6}, {4, 7}, {5, 7}, {5, 8}});
    CHECK(v.size() == 1 && is(v[0], 2, 5, 3, 3), "Pen: a diagonal drag is one diagonal line, not stairs");
    v = drag({{2, 5}, {4, 5}, {5, 6}, {6, 5}, {8, 6}});
    CHECK(v.size() == 1 && v[0].dy == 0 && v[0].dx >= 5, "Pen: one tile off is a wobble, the line stays straight");
    v = drag({{2, 5}, {8, 5}, {5, 5}});
    CHECK(v.size() == 1 && is(v[0], 2, 5, 3, 0), "Pen: going back shortens the line");
    CHECK(drag({{2, 5}}).empty(), "Pen: a click alone draws nothing by itself");
}

static void pixels() {
    {   // a circle looks the same on all four sides (no bump on two of them)
        std::set<std::pair<int, int>> px;
        for (const rail::Run& r : rail::rasterize(rail::pointsOf({{"Type", 6049}, {"Shape", 2}, {"X", 8.0}, {"Y", 16.0}, {"Radius", 2}}), true))
            for (int i = 0; i < r.w; ++i) px.insert({r.x + i - 8, r.y - 8});
        bool same = !px.empty();
        for (const auto& [x, y] : px) same = same && px.count({-x, y}) && px.count({x, -y});
        CHECK(same, "a circle's pixels are the same on every side");
    }
    const auto thin = rail::rasterize({{8, 8}, {40, 8}}, true), thick = rail::rasterize({{8, 8}, {40, 8}}, false);
    CHECK(thin.size() == 1 && thin[0].w == 33, "Pixels: a thin line is one row");
    int rows = 0;
    for (const auto& r : thick) rows += r.core;
    CHECK(rows == 2 && thick.size() >= 4, "Pixels: a thick line has two light rows between dark ones");
    CHECK(rail::rasterize({}, true).empty(), "Pixels: nothing from nothing");
}

#ifndef TRACK_LOGIC_ONLY
static void key(LevelViewer& v, SDL_Keycode k, bool down) {
    SDL_Event e{};
    e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
    e.key.keysym.sym = k;
    e.key.keysym.scancode = SDL_GetScancodeFromKey(k);
    v.handleEvent(e);
}

static void inGame(const std::vector<std::string>& dirs) {
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("track test", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    {
        LevelViewer v(r, dirs);
        v.setStopAtGoal(true);
        v.newLevel("tracks");
        v.levelData()["EventObject"] = json::array({line(4, 9, 4, 0), curve(8, 9, 3, -3, 0), line(11, 6, 0, -2), curve(11, 4, 3, -2, 1), line(14, 2, 4, 0), stop(18, 2), stop(4, 9), line(30, 4, 6, 0),
                                                    {{"Type", 6003}, {"X", 5 * 16.0 + 8}, {"Y", 10 * 16.0}, {"BridgeType", 0}, {"Length", 3}, {"MVRTrackWait", true}}});
        v.levelData()["Enemy"] = json::array({{{"Type", 3048}, {"X", 30 * 16.0 + 8}, {"Y", 5 * 16.0}}});
        v.objectsChanged();
        v.startPlaytest(5 * 16 + 8, 100);
        for (int i = 0; i < 60; ++i) v.tick();
        CHECK(v.platforms().rails.pieces().size() == 6 && v.platforms().standing == 0, "In game: Mario lands on a Lift on a track");
        bool rode = true;
        float highest = 1e9f;
        for (int i = 0; i < 200; ++i) {
            v.tick();
            rode = rode && v.platforms().standing == 0 && std::fabs(v.playerY() - v.platforms().lifts[0].top()) < 0.6f;
            highest = std::min(highest, v.playerY());
        }
        CHECK(rode, "In game: he stays on it along the line, the curve and straight up");
        CHECK(highest < 5 * 16.0f && v.playerX() > 11 * 16, "In game: it carried him up and to the right");
        key(v, SDLK_z, true);
        for (int i = 0; i < 6; ++i) v.tick();
        CHECK(v.platforms().standing == -1, "In game: he can jump off it");
        key(v, SDLK_z, false);
        // A saved copy keeps the tracks.
        const json saved = v.levelData();
        CHECK(saved["EventObject"].size() == 9 && saved["EventObject"][1].value("Bend", -1) == 0, "In game: tracks stay in the level's data as they were");
    }
    kit::shutdown();  // its textures go before the renderer
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
}

// The editor, driven by the mouse on a 1280 x 720 screen. MVR_TRACK_SHOTS=<folder> saves what it looks like.
static void inEditor(const std::vector<std::string>& dirs) {
    namespace fs = std::filesystem;
    const fs::path saves = fs::temp_directory_path() / "mvr_track_test";
    fs::remove_all(saves);
    fs::create_directories(saves);
    SDL_Window* win = SDL_CreateWindow("track editor test", 0, 0, 1280, 720, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    {
        const std::string spriteDir = (fs::path(dirs.front()) / "Resources" / "Sprite").string();
        TextureCache tex(r);
        tex.setSearchPaths({spriteDir});
        UiSkin skin = UiSkin::load(tex, spriteDir);
        LevelViewer v(r, dirs);
        Editor ed(r, v, skin, saves.string());
        ed.setBackgroundPreviews(false);
        v.newLevel("tracks", false);
        const char* style = std::getenv("MVR_TRACK_STYLE");
        v.levelData()["GameTheme"] = style ? style : "SMW";
        v.applySettings();
        SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 1280, 720);
        SDL_SetRenderTarget(r, target);
        screenLayout().update(1280, 720);
        for (int i = 0; i < 5; ++i) ed.tick();
        auto draw = [&](const char* name) {
            for (int i = 0; i < 40; ++i) ed.tick();
            SDL_RenderClear(r);
            SDL_RenderSetScale(r, static_cast<float>(screenLayout().worldPx), static_cast<float>(screenLayout().worldPx));
            ed.renderWorld(1.0);
            SDL_RenderSetScale(r, screenLayout().uiScale, screenLayout().uiScale);
            ed.renderUi();
            SDL_RenderSetScale(r, 1, 1);
            const char* out = std::getenv("MVR_TRACK_SHOTS");
            if (!out) return;
            SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, 1280, 720, 32, SDL_PIXELFORMAT_ARGB8888);
            SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch);
            IMG_SavePNG(shot, (fs::path(out) / (std::string(name) + ".png")).string().c_str());
            SDL_FreeSurface(shot);
        };
        draw("editor_empty");
        // A tile's middle, in the editor's UI units.
        const ScreenLayout& sl = screenLayout();
        const int left = static_cast<int>(std::floor(v.cameraX())) / 16, top = static_cast<int>(std::floor(v.cameraY())) / 16;
        auto ux = [&](int tx) { return static_cast<int>(std::lround((sl.worldX + (tx * 16 + 8 - std::floor(v.cameraX())) * sl.worldPx) / sl.uiScale)); };
        auto uy = [&](int ty) { return static_cast<int>(std::lround((sl.worldY + (ty * 16 + 8 - std::floor(v.cameraY())) * sl.worldPx) / sl.uiScale)); };
        auto send = [&](Uint32 type, int tx, int ty) {
            SDL_Event e{};
            e.type = type;
            if (type == SDL_MOUSEMOTION) { e.motion.x = ux(tx); e.motion.y = uy(ty); }
            else { e.button.x = ux(tx); e.button.y = uy(ty); e.button.button = SDL_BUTTON_LEFT; }
            ed.handleEvent(e);
        };
        auto drag = [&](std::vector<std::pair<int, int>> way) {
            send(SDL_MOUSEMOTION, way[0].first, way[0].second);
            send(SDL_MOUSEBUTTONDOWN, way[0].first, way[0].second);
            for (auto [x, y] : way) send(SDL_MOUSEMOTION, x, y);
            send(SDL_MOUSEBUTTONUP, way.back().first, way.back().second);
            ed.tick();
        };
        auto undo = [&] {
            SDL_Event e{};
            e.type = SDL_KEYDOWN;
            e.key.keysym.sym = SDLK_z;
            SDL_SetModState(KMOD_LCTRL);
            ed.handleEvent(e);
            SDL_SetModState(KMOD_NONE);
        };
        auto list = [&]() -> json& { json& l = v.levelData()["EventObject"]; if (!l.is_array()) l = json::array(); return l; };
        const int x = left + 5, y = top + 9;  // clear of the panels, with room for the circle's handle
        ed.armTypeForTests(rail::kType);
        drag({{x, y}, {x + 2, y}, {x + 4, y}, {x + 4, y - 1}, {x + 4, y - 3}});
        CHECK(list().size() == 2 && list()[0].value("DX", 0) == 4 && list()[1].value("DX", 9) == 0 && list()[1].value("DY", 0) == -3 && list()[0].value("Type", 0) == 6049,
              "Editor: one drag right and up draws two joined lines");
        undo();
        CHECK(list().empty(), "Editor: one undo takes the whole stroke back");
        drag({{x, y}, {x + 2, y}, {x + 4, y}});
        ed.armTypeForTests(rail::kCurveTile);
        drag({{x + 4, y}, {x + 5, y}, {x + 7, y - 3}});
        CHECK(list().size() == 2 && list()[1].value("Shape", 0) == 1 && list()[1].value("DX", 0) == 3 && list()[1].value("DY", 0) == -3 && list()[1].value("Bend", 9) == 0,
              "Editor: a curve drawn on from a line's end, leaving sideways");
        ed.armTypeForTests(rail::kCircleTile);
        drag({{x + 12, y - 2}, {x + 13, y - 2}, {x + 14, y - 2}});
        CHECK(list().size() == 3 && list()[2].value("Radius", 0) == 2, "Editor: dragging a circle sets its size");
        ed.armTypeForTests(rail::kStopTile);
        drag({{x, y}});
        drag({{x, y}});
        CHECK(list().size() == 4 && list()[3].value("Shape", 0) == 3, "Editor: a stop goes on a line's end, once");
        ed.armTypeForTests(6003);
        drag({{x + 2, y}});
        CHECK(list().size() == 5 && list()[4].value("Type", 0) == 6003 && v.platforms().lifts.size() == 1 && v.platforms().lifts[0].track().on,
              "Editor: a Lift put on the line rides it");
        if (list().size() != 5) return;
        CHECK(ed.propertyForTests(list()[4], "MVRTrackSpeed", 1) != "" && nearf(list()[4].value("MVRTrackSpeed", 0.0f), 1.25f), "Editor: that Lift has a track speed in Properties");
        list()[4].erase("MVRTrackSpeed");
        CHECK(std::string(editorEntryOf(list()[1])->name) == "Track Curve" && std::string(editorEntryOf(list()[2])->name) == "Track Circle", "Editor: a placed piece shows as its own tile");
        ed.selectObjectForTests("EventObject", 0);
        drag({{x + 4, y}});
        CHECK(list().size() == 6 && list()[5].value("Type", 0) == 6003 && list()[0].value("DX", 0) == 4, "Editor: with a Lift in hand, a press on a selected track's end puts the Lift there");
        undo();
        // The Select tool: the circle by its line; its handle makes it bigger.
        { SDL_Event e{}; e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_v; ed.handleEvent(e); }
        ed.selectObjectForTests("EventObject", 2);
        drag({{x + 14, y - 2}, {x + 15, y - 2}});
        CHECK(list()[2].value("Radius", 0) == 3, "Editor: a circle's handle resizes it");
        undo();
        CHECK(list()[2].value("Radius", 0) == 2, "Editor: ...and undo puts it back");
        CHECK(!ed.objectAtForTests((x + 12) * 16 + 8, (y - 2) * 16 + 8) && ed.objectAtForTests((x + 14) * 16 + 8, (y - 2) * 16 + 8),
              "Editor: a circle is grabbed by its line, not through its empty middle");
        ed.selectObjectForTests("EventObject", 1);
        draw("editor_tracks");
        ed.inventoryForTests("track");
        draw("editor_palette");
        CHECK(ed.saveAsForTests("Track Test"), "Editor: saves");
        LevelViewer v2(r, dirs);
        std::string file;
        for (const auto& f : fs::recursive_directory_iterator(saves)) if (f.path().filename().string().find("Track Test") == 0) file = f.path().string();
        CHECK(!file.empty() && v2.openLevel(v2.addLevelFile(file)) && v2.platforms().rails.pieces().size() == 3 && v2.platforms().rails.stops().size() == 1 && v2.platforms().lifts.size() == 1 && v2.platforms().lifts[0].track().on,
              "Editor: the saved file opens with the same tracks and the Lift on them");
        SDL_SetRenderTarget(r, nullptr);
        SDL_DestroyTexture(target);
    }
    kit::shutdown();  // its textures go before the renderer
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    std::error_code ec;
    fs::remove_all(saves, ec);
}
#endif

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    pieces();
    following();
    openEnds();
    pen();
    pixels();
#ifndef TRACK_LOGIC_ONLY
    if (argc > 1) {
        const std::vector<std::string> dirs(argv + 1, argv + argc);
        inGame(dirs);
        inEditor(dirs);
    }
#else
    (void)argc; (void)argv;
#endif
    std::printf("\n%s (%d failures)\n", failures ? "FAILED" : "all passed", failures);
    return failures ? 1 : 0;
}
