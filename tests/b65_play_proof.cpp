// Beta 6.5 "play" worker proof shots (offscreen, software). Each scenario builds a small stage in code, plays it and writes
// a PNG strip; the numbers it prints are the checks.
// Run: build/mvr_b65_play_proof <out folder> <game data folder> [more folders]
//   goal_<style>_<character>.png  pole slide / walk / at the castle (rows 171 + Discord "Luigi ignores the castle")
//   mega_smash.png                Mega Mario walking into a brick / ? block wall (row 175)
//   big_shell.png                 a big (PowerUp) Koopa shell kicked into a 2-high brick wall (row 174)
//   buzzy_fire.png                fireballs at a walking Buzzy Beetle and a Goomba (row 172)
//   toad_pick.png                 Toad chosen: plays as Toad (#10)
//   shoe_block.png                Kuribo's Shoe out of a ? block (#25)
// The PNGs show the original art: keep them local.
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include "game/states/LevelViewer.h"
#include "engine/assets/LevelWriter.h"

namespace fs = std::filesystem;
using namespace mvr;

static SDL_Renderer* gR = nullptr;
static SDL_Texture* gWorld = nullptr;
static std::string gOut;
static int gFail = 0;
#define CHECK(c, ...) do { if (!(c)) { ++gFail; std::printf("FAIL: " __VA_ARGS__); std::printf("\n"); } else { std::printf("ok: " __VA_ARGS__); std::printf("\n"); } } while (0)

static SDL_Surface* frame(LevelViewer& v) {
    SDL_SetRenderTarget(gR, gWorld);
    v.render(1.0);
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, 416, 240, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_RenderReadPixels(gR, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
    SDL_SetRenderTarget(gR, nullptr);
    return s;
}

// A strip of whole frames, scaled 2x.
struct Strip {
    std::vector<SDL_Surface*> shots;
    void add(LevelViewer& v) { shots.push_back(frame(v)); }
    void save(const std::string& name) {
        if (shots.empty()) return;
        SDL_Surface* out = SDL_CreateRGBSurfaceWithFormat(0, 416 * 2 * static_cast<int>(shots.size()), 240 * 2, 32, SDL_PIXELFORMAT_ARGB8888);
        for (size_t i = 0; i < shots.size(); ++i) {
            SDL_Rect d{static_cast<int>(i) * 832, 0, 832, 480};
            SDL_BlitScaled(shots[i], nullptr, out, &d);
            SDL_FreeSurface(shots[i]);
        }
        shots.clear();
        const std::string p = (fs::path(gOut) / (name + ".png")).string();
        IMG_SavePNG(out, p.c_str());
        SDL_FreeSurface(out);
        std::printf("wrote %s\n", p.c_str());
    }
};

static void run(LevelViewer& v, const PlayerInput& in, int ticks) {
    for (int t = 0; t < ticks; ++t) {
        v.setTestInput(in);
        v.tick();
        if (v.takeEvent() != LevelViewer::Event::None) {}
    }
}

static int groundTop(LevelViewer& v) { return v.level().heightTiles - 3; }

static void blank(LevelViewer& v, const std::string& style, const char* name) {
    v.newLevel(name);
    v.levelData()["GameTheme"] = style;
    v.applySettings();
}

static void addEvent(LevelViewer& v, int type, float x, float y, nlohmann::json extra = nlohmann::json::object()) {
    nlohmann::json o = {{"Type", type}, {"X", x}, {"Y", y}};
    for (auto it = extra.begin(); it != extra.end(); ++it) o[it.key()] = it.value();
    v.levelData()["EventObject"].push_back(o);
}

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc < 3) { std::printf("usage: mvr_b65_play_proof <out folder> <data folder>...\n"); return 2; }
    gOut = argv[1];
    fs::create_directories(gOut);
    const std::vector<std::string> dirs(argv + 2, argv + argc);
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("b65 play", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    gR = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    gWorld = SDL_CreateTexture(gR, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 416, 240);
    {  // Destroy viewer textures before their renderer.
    LevelViewer v(gR, dirs);
    const std::string only = std::getenv("B65_ONLY") ? std::getenv("B65_ONLY") : "";
    auto want = [&](const char* s) { return only.empty() || only.find(s) != std::string::npos; };

    // ---- goal: every character, a few styles ----
    if (want("goal")) {
        const char* styles[] = {"SMB", "SMW", "SMB2", "SMB3"};
        const char* chars[] = {"Mario", "Luigi", "Toad", "YellowToad"};
        for (const char* style : styles)
            for (const char* who : chars) {
                blank(v, style, "goal");
                const float gy = static_cast<float>(groundTop(v) * 16);
                const float poleX = 20 * 16 + 8, castleX = 26 * 16 + 8;
                addEvent(v, 6001, poleX, gy);
                addEvent(v, 6002, castleX, gy);
                v.applySettings();
                v.setCharacter(who);
                v.startPlaytest(poleX - 60, gy);
                PlayerInput right; right.right = true;
                PlayerInput none;
                int t = 0;
                while (!v.goalSequenceRunning() && t < 300) { run(v, right, 1); ++t; }
                const bool grabbed = v.goalSequenceRunning();
                const int time0 = v.timeLeft(), score0 = v.score();
                Strip s;
                run(v, none, 14);
                s.add(v);  // sliding
                const bool slidePic = v.lastPlayerPicture().valid;
                const std::string slideImg = v.lastPlayerPicture().image;
                run(v, none, 60);
                s.add(v);  // walking
                const int timeWalk = v.timeLeft();
                float lastX = v.playerX();
                run(v, none, 240);
                s.add(v);  // at the castle (hidden behind the door)
                const float endX = v.playerX();
                const bool hidden = !v.lastPlayerPicture().valid;
                run(v, none, 120);
                const float endX2 = v.playerX();
                std::printf("goal %s %s: grabbed %d slidePic %d (%s) walkX %.0f endX %.0f -> %.0f castleX %.0f hidden %d character %s\n", style, who,
                            grabbed, slidePic, slideImg.c_str(), lastX, endX, endX2, castleX, hidden, v.character().c_str());
                CHECK(grabbed && hidden && std::fabs(endX - castleX) < 4.0f && endX2 == endX, "%s %s stops at the castle and is hidden", style, who);
                // #53 "timer keeps running": the clock stops at the pole; at the castle the rest turns into points.
                std::printf("goal %s %s timer: at pole %d, walking %d, end %d; score %d -> %d\n", style, who, time0, timeWalk, v.timeLeft(), score0, v.score());
                CHECK(timeWalk == time0 && (v.timeLeft() == time0 || (v.timeLeft() < time0 && v.score() > score0)),
                      "%s %s: the timer stops at the flagpole (then turns into points)", style, who);
                s.save(std::string("goal_") + style + "_" + who);
            }
        v.setCharacter("Mario");
    }

    // ---- Mega Mario smashes a wall (row 175) ----
    if (want("mega")) {
        const auto build = [&]() {
            blank(v, "SMB", "mega");
            const int gg = groundTop(v);
            for (int ty = gg - 6; ty < gg; ++ty) {
                v.editTile(14, ty, 1);  // bricks
                v.editTile(15, ty, ty == gg - 2 ? 2 : 1);  // one ? block
                v.editTile(17, ty, 5);  // used blocks
            }
            v.applySettings();
            return gg;
        };
        const int g = build();
        PlayerInput right; right.right = true;
        Strip s;
        // Control: normal Super Mario walks into the same wall: he stops and nothing breaks (the smash is Mega-only).
        v.startPlaytest(8 * 16, static_cast<float>(g * 16));
        v.setPowerState(true, 0);
        run(v, right, 120);
        int superLeft = 0;
        for (int ty = g - 6; ty < g; ++ty)
            for (int tx : {14, 15, 17}) superLeft += v.level().tileAt(tx, ty) != 0 ? 1 : 0;
        std::printf("mega: control Super Mario giant %d h %.0f x %.0f, blocks left %d of 18\n", v.player().giant(), v.playerHeight(), v.playerX(), superLeft);
        s.add(v);
        CHECK(!v.player().giant() && superLeft == 18 && v.playerX() < 14 * 16, "Super Mario (not Mega) is stopped by the wall and breaks nothing");
        build();
        v.startPlaytest(8 * 16, static_cast<float>(g * 16));
        v.setPowerState(true, static_cast<int>(powerup::Form::Giant));
        std::printf("mega: giant %d h %.0f\n", v.player().giant(), v.playerHeight());
        run(v, PlayerInput{}, 30);
        std::printf("mega: after 30 ticks giant %d h %.0f\n", v.player().giant(), v.playerHeight());
        s.add(v);
        run(v, right, 40);
        s.add(v);
        for (int k = 0; k < 160; ++k) {  // he waits ~32 ticks at the ? block while its item comes out (review fix)
            run(v, right, 1);
            if (k == 50) s.add(v);  // mid-smash
            if (k == 75) s.add(v);  // the item out of the ? block, the used block still there
            if (k % 20 == 0) {
                std::printf("mega t%d: x %.1f hw %.1f h %.0f vx %.2f col14/15/17 [", k, v.playerX(), v.player().halfWidth(), v.playerHeight(), v.player().vx());
                for (int ty = g - 6; ty < g; ++ty) std::printf("%d %d %d|", v.level().tileAt(14, ty), v.level().tileAt(15, ty), v.level().tileAt(17, ty));
                std::printf("]\n");
            }
        }
        s.add(v);
        int left = 0;
        for (int ty = g - 6; ty < g; ++ty)
            for (int tx : {14, 15, 17}) left += v.level().tileAt(tx, ty) != 0 ? 1 : 0;
        std::printf("mega: x %.0f, blocks left in the wall %d\n", v.playerX(), left);
        CHECK(v.playerX() > 18 * 16 && left <= 6, "Mega Mario walks through the brick / ? / used wall (the rows above his head may stay)");
        s.save("mega_smash");
    }

    // ---- a big shell breaks a 2-high brick wall (row 174) ----
    if (want("shell")) {
        blank(v, "SMB", "shell");
        const int g = groundTop(v);
        for (int ty = g - 2; ty < g; ++ty) v.editTile(16, ty, 1);
        v.levelData()["Enemy"] = nlohmann::json::array({{{"Type", 3002}, {"X", 11 * 16 + 8}, {"Y", g * 16}, {"PowerUp", true}}});
        v.applySettings();
        v.startPlaytest(3 * 16, static_cast<float>(g * 16));
        v.setPowerState(true, 0);
        run(v, PlayerInput{}, 4);
        std::vector<Enemy>& es = v.enemiesForTest();
        std::printf("shell: %zu enemies, big %d\n", es.size(), es.empty() ? 0 : es[0].sizeScale() > 1.0f);
        Strip s;
        if (!es.empty()) { es[0].stomp(0.0f); es[0].kick(0.0f); }  // a shell kicked to the right (as Mario's kick from its left)
        run(v, PlayerInput{}, 6);
        s.add(v);
        int t = 0;
        const int b0 = (v.level().tileAt(16, g - 1) != 0) + (v.level().tileAt(16, g - 2) != 0);
        while (t < 60 && ((v.level().tileAt(16, g - 1) != 0) + (v.level().tileAt(16, g - 2) != 0)) == b0) { run(v, PlayerInput{}, 1); ++t; }
        run(v, PlayerInput{}, 2);
        s.add(v);
        run(v, PlayerInput{}, 20);
        s.add(v);
        const int bricks = (v.level().tileAt(16, g - 1) != 0) + (v.level().tileAt(16, g - 2) != 0);
        std::printf("shell: state %d x %.0f, bricks left %d\n", es.empty() ? -1 : static_cast<int>(es[0].state()), es.empty() ? 0.f : es[0].x(), bricks);
        CHECK(bricks == 0, "a big shell breaks both bricks of the 2-high wall");
        CHECK(!es.empty() && es[0].x() < 16 * 16, "the big shell bounces back off the wall (2.1's wall rule), it doesn't carry on");
        s.save("big_shell");

        // Two stacked On/Off switches: one bump flips the stage once, not twice (review fix).
        blank(v, "SMB", "shell");
        for (int ty = g - 2; ty < g; ++ty) v.editTile(16, ty, 0xB0);
        v.levelData()["Enemy"] = nlohmann::json::array({{{"Type", 3002}, {"X", 11 * 16 + 8}, {"Y", g * 16}, {"PowerUp", true}}});
        v.applySettings();
        v.startPlaytest(3 * 16, static_cast<float>(g * 16));
        run(v, PlayerInput{}, 4);
        std::vector<Enemy>& es2 = v.enemiesForTest();
        if (!es2.empty()) { es2[0].stomp(0.0f); es2[0].kick(0.0f); }
        const bool on0 = v.batch3().onOff.isOn;
        int flips = 0;
        bool last = on0;
        for (int k = 0; k < 60; ++k) { run(v, PlayerInput{}, 1); if (v.batch3().onOff.isOn != last) { ++flips; last = v.batch3().onOff.isOn; } }
        std::printf("shell on/off: flips %d (start on %d)\n", flips, on0);
        CHECK(flips == 1, "a big shell into two stacked On/Off switches flips the stage once");
    }

    // ---- fireballs vs Buzzy Beetle (row 172) ----
    if (want("fire")) {
        blank(v, "SMB", "fire");
        const int g = groundTop(v);
        v.levelData()["Enemy"] = nlohmann::json::array({{{"Type", 3017}, {"X", 14 * 16}, {"Y", g * 16}}, {{"Type", 3001}, {"X", 30 * 16}, {"Y", g * 16}}});
        v.applySettings();
        v.startPlaytest(9 * 16, static_cast<float>(g * 16));
        v.setPowerState(true, static_cast<int>(powerup::Form::Fire));
        Strip s;
        PlayerInput fire; fire.run = true;
        run(v, PlayerInput{}, 20);
        for (int k = 0; k < 6; ++k) { run(v, fire, 2); run(v, PlayerInput{}, 6); if (k == 1) s.add(v); }
        run(v, PlayerInput{}, 10);
        s.add(v);
        const auto& es = v.enemies();
        bool buzzyAlive = false;
        for (const Enemy& e : es) if (e.type() == 3017) buzzyAlive = e.state() == Enemy::State::Walk;
        CHECK(buzzyAlive, "a walking Buzzy Beetle survives fireballs");
        // The Goomba still burns: walk over, throw.
        v.startPlaytest(25 * 16, static_cast<float>(g * 16));
        v.setPowerState(true, static_cast<int>(powerup::Form::Fire));
        run(v, PlayerInput{}, 10);
        for (int k = 0; k < 6; ++k) { run(v, fire, 2); run(v, PlayerInput{}, 8); }
        bool goombaDown = false;
        for (const Enemy& e : es) if (e.type() == 3001) goombaDown = e.state() == Enemy::State::KnockedAway || e.state() == Enemy::State::Gone;
        CHECK(goombaDown, "a Goomba still burns");
        s.save("buzzy_fire");

        // Dry Bones ignores fireballs too (2.1 FUN_00483850 has no case for kind 2).
        blank(v, "SMB3", "fire");
        v.levelData()["Enemy"] = nlohmann::json::array({{{"Type", 3025}, {"X", 14 * 16}, {"Y", g * 16}}});
        v.applySettings();
        v.startPlaytest(9 * 16, static_cast<float>(g * 16));
        v.setPowerState(true, static_cast<int>(powerup::Form::Fire));
        Strip d;
        run(v, PlayerInput{}, 20);
        for (int k = 0; k < 6; ++k) { run(v, fire, 2); run(v, PlayerInput{}, 6); if (k == 1) d.add(v); }
        run(v, PlayerInput{}, 10);
        d.add(v);
        const auto& db = v.batch1().dryBones;
        const bool dryAlive = !db.empty() && db[0].state() == DryBone::State::Walk;
        std::printf("fire: Dry Bones state %d\n", db.empty() ? -1 : static_cast<int>(db[0].state()));
        CHECK(dryAlive, "Dry Bones survives fireballs");
        d.save("drybones_fire");
    }

    // ---- Toad chosen plays as Toad (#10) ----
    if (want("toad")) {
        Strip s;
        for (const char* style : {"SMB", "SMB3", "NSMBU", "NSMBWii"})
            for (const char* who : {"Toad", "YellowToad"}) {
                blank(v, style, "toad");
                v.setCharacter(who);
                v.startPlaytest(6 * 16, static_cast<float>(groundTop(v) * 16));
                v.setPowerState(true, 0);  // Super: the big form uses his own sheet too
                run(v, PlayerInput{}, 20);
                s.add(v);
                const std::string img = v.lastPlayerPicture().image;
                const std::string src = v.textures() ? v.textures()->pathOf(img) : std::string();
                std::printf("toad %s %s: character %s picture %s from %s, box %.0f px\n", style, who, v.character().c_str(), img.c_str(),
                            src.c_str(), v.player().height());
                CHECK(v.character() == who && img.find("Mario") == std::string::npos,
                      "%s: %s plays as %s in his own art (roster rule, #10)", style, who, who);
                if (std::string(who) == "YellowToad") CHECK(img.find("YellowToad") == 0, "%s: Yellow Toad wears a yellow sheet (%s)", style, img.c_str());
                if (std::string(style).rfind("NSMB", 0) == 0) {
                    CHECK(src.find(std::string("GameThemes\\") + style + "\\") != std::string::npos ||
                              src.find(std::string("GameThemes/") + style + "/") != std::string::npos,
                          "%s: %s picture from the style's own folder (%s)", style, who, src.c_str());
                    CHECK(v.player().height() <= 17.0f, "%s: Super %s draws his small sheet, so his box is small too (%.0f px)", style, who,
                          v.player().height());
                }
            }
        s.save("toad_pick");
        // NSMB DS packs vary. Wonder always restricts the roster to Mario, Luigi and Blue Toad.
        Strip y;
        for (const char* style : {"NSMB DS", "Wonder"}) {
            blank(v, style, "toad");
            v.setCharacter("YellowToad");
            v.startPlaytest(6 * 16, static_cast<float>(groundTop(v) * 16));
            run(v, PlayerInput{}, 20);
            y.add(v);
            std::printf("yellow %s: allowed %d, plays %s picture %s\n", style, v.styleRules().characterAllowed("YellowToad") ? 1 : 0,
                        v.character().c_str(), v.lastPlayerPicture().image.c_str());
            const bool yellow = std::string(style) != "Wonder" && LevelViewer::realYellowToadArt(v.styleSpriteDirs());
            CHECK(v.styleRules().characterAllowed("YellowToad") == yellow &&
                      v.character() == (yellow ? "YellowToad" : "Toad") &&
                      v.lastPlayerPicture().image.rfind(yellow ? "YellowToad" : "Toad", 0) == 0,
                  "%s: roster, selected character and sprite agree with the installed sheets", style);
        }
        y.save("toad_noyellow");
        // Borrowed heroes (kHeroBorrow): SMBLL wears the SMB1 Luigi / Toads, NSMBW the NSMBWii Toads (never the SMB 8-bit one).
        Strip b;
        for (const char* style : {"SMBLL", "NSMBW"})
            for (const char* who : {"Luigi", "Toad", "YellowToad"}) {
                blank(v, style, "toad");
                v.setCharacter(who);
                v.startPlaytest(6 * 16, static_cast<float>(groundTop(v) * 16));
                run(v, PlayerInput{}, 20);
                b.add(v);
                const std::string img = v.lastPlayerPicture().image;
                const std::string src = v.textures() ? v.textures()->pathOf(img) : std::string();
                std::printf("borrow %s %s: character %s picture %s from %s\n", style, who, v.character().c_str(), img.c_str(), src.c_str());
                CHECK(v.character() == who && img.find("Mario") == std::string::npos, "%s: %s plays in borrowed real art", style, who);
                if (std::string(style) == "NSMBW" && who != std::string("Luigi"))
                    CHECK(src.find("NSMBWii") != std::string::npos, "NSMBW: %s picture comes from NSMBWii (%s)", who, src.c_str());
            }
        b.save("toad_borrow");
        // A plain-JSON NSMBU level for the real exe's intro-card shot (--intro <file> with Toad picked).
        blank(v, "NSMBU", "toadcard");
        v.applySettings();
        try { mvr::saveLevel(v.level(), (fs::path(gOut) / "nsmbu_toadcard.sfmb_map").string()); } catch (const std::exception& e) { std::printf("toadcard save: %s\n", e.what()); }
        blank(v, "Wonder", "wondercard");  // the Wonder intro card's hero row (Yellow Toad picked): Mario, Luigi, Blue Toad
        v.applySettings();
        try { mvr::saveLevel(v.level(), (fs::path(gOut) / "wonder_toadcard.sfmb_map").string()); } catch (const std::exception& e) { std::printf("wondercard save: %s\n", e.what()); }
        // Every style: where does a picked Toad play as someone else, and why (style rule or no Toad sprites)?
        for (const char* who : {"Toad", "Luigi", "YellowToad"}) {
            int ok = 0, swapped = 0;
            std::string swappedIn;
            for (const std::string& style : v.styleNames()) {
                blank(v, style.c_str(), "toad");
                v.setCharacter(who);
                v.startPlaytest(6 * 16, static_cast<float>(groundTop(v) * 16));
                run(v, PlayerInput{}, 2);
                SDL_FreeSurface(frame(v));  // draws him: lastPlayerPicture is this style's
                if (v.character() == who) {
                    ++ok;
                    CHECK(v.lastPlayerPicture().image.find(std::string(who) == "Toad" ? "Toad" : who) == 0 ||
                              (std::string(who) == "Toad" && v.lastPlayerPicture().image.find("Toad") == 0),
                          "sweep %s: %s wears his own sheet (%s)", style.c_str(), who, v.lastPlayerPicture().image.c_str());
                    continue;
                }
                ++swapped;
                if (std::string(who) != "YellowToad") swappedIn += style + ";";
                std::printf("roster sweep %s %s: plays %s (%s)\n", who, style.c_str(), v.character().c_str(),
                            v.styleCharacterNote().empty() ? "no real art in the style's own folders" : v.styleCharacterNote().c_str());
            }
            std::printf("roster sweep %s: %d styles play him, %d swap\n", who, ok, swapped);
            if (std::string(who) != "YellowToad")
                CHECK(swappedIn == "SMB1 Reimagined;", "sweep: %s swaps only in SMB1 Reimagined (Mario only), got [%s]", who, swappedIn.c_str());
        }
        v.setCharacter("Mario");
    }

    // ---- Kuribo's Shoe out of a ? block (#25) ----
    // b65 review: Yellow Toad only with real art. Hidden where his sheet is the Toad's own pixels (MarioInKA, WL2, WarioLand,
    // SML2) or where the style's Toad is not a Blue Toad (SMO, Mario Arcade, Candy Arcade: red caps), whatever "YellowToad"
    // sheet the folder holds. Shown in SMB3 (own art), SMBLL (the SMB1 one, borrowed) and NSMBW (NSMBWii's, borrowed).
    if (want("yellowrule")) {
        for (const char* style : {"MarioInKA", "WL2", "WarioLand", "SML2", "SMO", "MarioArcade", "CandyArcade"}) {
            blank(v, style, "yellowrule");
            const bool shown = v.characterAvailable("YellowToad") || v.styleRules().characterAllowed("YellowToad");
            std::printf("yellowrule %s: available %d allowed %d\n", style, v.characterAvailable("YellowToad") ? 1 : 0,
                        v.styleRules().characterAllowed("YellowToad") ? 1 : 0);
            CHECK(!shown, "%s: no Yellow Toad (no real art of him)", style);
            v.saveLevelJson(gOut + "/yellowrule_" + style + ".json");  // for the --intro picker shot
        }
        for (const char* style : {"SMB3", "SMBLL", "NSMBW"}) {
            blank(v, style, "yellowrule");
            v.saveLevelJson(gOut + "/yellowrule_" + style + ".json");
            CHECK(v.characterAvailable("YellowToad") && v.styleRules().characterAllowed("YellowToad"), "%s: Yellow Toad is offered", style);
        }
    }
    if (want("shoe")) {
        blank(v, "SMB", "shoe");
        const int g = groundTop(v);
        v.startPlaytest(4 * 16, static_cast<float>(g * 16));
        v.editTile(10, g - 4, 2);
        v.setItemAt(10, g - 4, 8004);
        Strip s;
        s.add(v);
        v.hitBlockForTests(10, g - 4);
        run(v, PlayerInput{}, 30);
        s.add(v);
        CHECK(v.level().tileAt(10, g - 4) == 5, "the ? block is used after the hit");
        s.save("shoe_block");
    }

    // ---- a Down skewer smashes the crate under its tip (#39: the crate box used the old direction table) ----
    if (want("skewer")) {
        blank(v, "SMB", "skewer");
        const int g = groundTop(v);
        // Skewer hanging under a ceiling block row (its plate in the row, tip 6 tiles over the ground), Direction 0 (Down), Length 6; a 1x1 crate on the ground under it,
        // a second crate 3 tiles to its right (the old box reached there).
        for (int tx = 14; tx <= 22; ++tx) v.editTile(tx, g - 9, 4);
        v.levelData()["Enemy"] = nlohmann::json::array({{{"Type", 3045}, {"X", 16 * 16 + 8}, {"Y", (g - 6) * 16}, {"Direction", 0}, {"Length", 6}}});
        v.levelData()["EventObject"] = nlohmann::json::array({{{"Type", 6065}, {"X", 16 * 16 + 8}, {"Y", g * 16}, {"Width", 1}, {"Height", 1}},
                                                              {{"Type", 6065}, {"X", 21 * 16 + 8}, {"Y", g * 16}, {"Width", 1}, {"Height", 1}}});
        v.applySettings();
        v.startPlaytest(4 * 16, static_cast<float>(g * 16));
        auto crates = [&](float& underX) {
            int n = 0;
            underX = -1;
            for (const auto& gz : v.batch3().gizmos)
                if (gz.active && gz.type == 6065 && gz.crateHp >= 1) { ++n; if (gz.x < 18 * 16) underX = gz.x; }
            return n;
        };
        float under = 0;
        Strip s;
        run(v, PlayerInput{}, 100);
        s.add(v);
        const int before = crates(under);
        run(v, PlayerInput{}, 120);
        s.add(v);
        const int after = crates(under);
        std::printf("skewer: crates %d -> %d (the one under it %s)\n", before, after, under < 0 ? "gone" : "still there");
        CHECK(before == 2 && after == 1 && under < 0, "the Down skewer breaks the crate under it, not the one beside it");
        s.save("skewer_crate");
    }

    // ---- #8: a crate under water floats up (Beta 5.1 fix, re-proven) ----
    if (want("crate")) {
        blank(v, "SMB", "crate");
        const int g = groundTop(v);
        for (int tx = 9; tx <= 15; ++tx)
            for (int ty = g - 6; ty < g; ++ty) v.editTile(tx, ty, 85);  // water tiles
        v.levelData()["EventObject"] = nlohmann::json::array({{{"Type", 6065}, {"X", 12 * 16 + 8}, {"Y", g * 16}, {"Width", 1}, {"Height", 1}}});
        v.applySettings();
        v.startPlaytest(4 * 16, static_cast<float>(g * 16));
        auto crateY = [&]() { for (const auto& gz : v.batch3().gizmos) if (gz.active && gz.type == 6065) return gz.y; return -1.0f; };
        Strip s;
        run(v, PlayerInput{}, 2);
        const float y0 = crateY();
        s.add(v);
        run(v, PlayerInput{}, 120);
        s.add(v);
        const float y1 = crateY();
        std::printf("crate: y %.0f -> %.0f (water top %d)\n", y0, y1, (g - 6) * 16);
        CHECK(y0 > 0 && y1 < y0 - 32, "a crate in water floats up");
        s.save("crate_float");
    }

    // ---- #26: a Bill Blaster placed in the air falls to the ground (Beta 5.2 fix, re-proven) ----
    if (want("blaster")) {
        blank(v, "SMB", "blaster");
        const int g = groundTop(v);
        v.levelData()["MapObject"] = nlohmann::json::array({{{"Type", 1018}, {"X", 12}, {"Y", g - 6}}});
        v.applySettings();
        v.startPlaytest(4 * 16, static_cast<float>(g * 16));
        Strip s;
        run(v, PlayerInput{}, 1);
        const float y0 = v.batch2().blasters.empty() ? -1.0f : v.batch2().blasters[0].y();
        s.add(v);
        run(v, PlayerInput{}, 90);
        s.add(v);
        const float y1 = v.batch2().blasters.empty() ? -1.0f : v.batch2().blasters[0].y();
        std::printf("blaster: y %.0f -> %.0f (ground %d)\n", y0, y1, g * 16);
        CHECK(y0 > 0 && std::fabs(y1 - g * 16) < 0.5f && y1 > y0, "the Bill Blaster falls and lands on the ground");
        s.save("blaster_gravity");
    }

    // ---- #53 (Android list): power-up pickups, stomp reactions, Galoomba carry, Yoshi art per style, passable Wall ----
    if (want("a53")) {
        // Power-ups picked up for real: a Mushroom and a Fire Flower standing on the ground, Mario walks into them.
        {
            blank(v, "SMB", "a53pu");
            const int g = groundTop(v), w = v.level().widthTiles;
            v.levelData()["Item"] = nlohmann::json::array({{{"Index", (g - 1) * w + 5}, {"Type", 2002}}, {{"Index", (g - 1) * w + 20}, {"Type", 2004}}});
            v.applySettings();
            v.startPlaytest(4 * 16, static_cast<float>(g * 16));
            Strip s;
            PlayerInput right; right.right = true;
            s.add(v);
            int t = 0;
            while (!v.playerBig() && t < 200) { run(v, right, 1); ++t; }
            run(v, PlayerInput{}, 4);
            s.add(v);  // growing
            run(v, PlayerInput{}, 60);
            s.add(v);  // Super
            for (int k = 0; k < 160 && v.lastPlayerPicture().image.find("Fire") == std::string::npos; ++k) run(v, right, 1);
            run(v, PlayerInput{}, 60);
            s.add(v);  // Fire
            const std::string img = v.lastPlayerPicture().image;
            std::printf("a53 powerups: big %d picture %s\n", v.playerBig(), img.c_str());
            CHECK(v.playerBig() && img.find("Fire") != std::string::npos, "#53: Mushroom then Fire Flower picked up, Mario drawn as Super then Fire");
            s.save("a53_powerups");
        }
        // Stomps: SMB Goomba squashes, SMB Koopa turns into a shell, SMW Galoomba flips over and can be carried.
        {
            Strip s;
            const struct { const char* style; int type; } cases[] = {{"SMB", 3001}, {"SMB", 3002}, {"SMW", 3043}};
            for (const auto& c : cases) {
                blank(v, c.style, "a53stomp");
                const int g = groundTop(v);
                v.levelData()["Enemy"] = nlohmann::json::array({{{"Type", c.type}, {"X", 10 * 16 + 8}, {"Y", g * 16}}});
                v.applySettings();
                v.startPlaytest(4 * 16, static_cast<float>(g * 16));
                v.setPowerState(true, 0);
                run(v, PlayerInput{}, 2);
                std::vector<Enemy>& es = v.enemiesForTest();
                const float ex = es.empty() ? 0.0f : es[0].x();
                v.playerForTests().spawn(ex, static_cast<float>(g * 16 - 40));
                for (int k = 0; k < 40 && !es.empty() && es[0].state() == Enemy::State::Walk; ++k) run(v, PlayerInput{}, 1);
                const int st0 = es.empty() ? -1 : static_cast<int>(es[0].state());
                run(v, PlayerInput{}, 14);  // the stomp poof is gone; the flat Goomba / shell shows
                s.add(v);
                const int st = st0;
                std::printf("a53 stomp %s %d: state %d (1 squashed, 2 shell) gone-in-list %d\n", c.style, c.type, st, es.empty());
                if (c.type == 3001) CHECK(st == 1 || st == static_cast<int>(Enemy::State::Gone), "#53: a stomped SMB Goomba squashes flat (2.1)");
                else CHECK(st == 2, "#53: a stomped Koopa / Galoomba becomes a carriable shell / flipped Galoomba, it doesn't vanish");
                if (c.type == 3043) {
                    run(v, PlayerInput{}, Enemy::kCarryAfterStomp);
                    v.playerForTests().spawn(es[0].x() - 40.0f, static_cast<float>(g * 16));
                    PlayerInput grab; grab.run = true; grab.right = true;
                    for (int k = 0; k < 60 && v.heldEnemy() < 0; ++k) run(v, grab, 1);
                    run(v, grab, 20);
                    s.add(v);
                    std::printf("a53 galoomba: held %d\n", v.heldEnemy());
                    CHECK(v.heldEnemy() >= 0, "#53: the flipped Galoomba is picked up and carried");
                }
            }
            s.save("a53_stomps");
        }
        // Yoshi: each style draws its own Yoshi (green), with Mario riding.
        {
            Strip s;
            for (const char* style : {"SMB3", "SMW", "NSMBU"}) {
                blank(v, style, "a53yoshi");
                const int g = groundTop(v);
                v.levelData()["Vehicle"] = nlohmann::json::array({{{"Type", 8001}, {"Hatched", true}, {"X", 10 * 16 + 8}, {"Y", g * 16}}});
                v.applySettings();
                v.startPlaytest(10 * 16 + 8, static_cast<float>(g * 16 - 48));
                for (int k = 0; k < 60 && !v.yoshiMounted(); ++k) run(v, PlayerInput{}, 1);
                run(v, PlayerInput{}, 20);
                s.add(v);
                std::printf("a53 yoshi %s: mounted %d picture %s\n", style, v.yoshiMounted(), v.lastPlayerPicture().image.c_str());
                CHECK(v.yoshiMounted(), "#53: Mario rides Yoshi in %s", style);
            }
            s.save("a53_yoshi");
        }
        // Passable walls: the Wall map object (1020) is scenery; Mario walks through it.
        {
            blank(v, "SMB", "a53wall");
            const int g = groundTop(v);
            v.levelData()["MapObject"] = nlohmann::json::array({{{"Type", 1020}, {"X", 10}, {"Y", g - 4}, {"Width", 3}}});
            v.applySettings();
            v.startPlaytest(4 * 16, static_cast<float>(g * 16));
            Strip s;
            PlayerInput right; right.right = true;
            run(v, right, 70);
            s.add(v);
            run(v, right, 50);
            s.add(v);
            std::printf("a53 wall: x %.0f (wall tiles 10..12)\n", v.playerX());
            CHECK(v.playerX() > 13 * 16, "#53: Mario walks through a passable Wall");
            s.save("a53_wall");
        }
    }

    // ---- #38: the Burner's base is a solid block (Mario walks into it and stops; its flame idles for the first 180 ticks) ----
    if (want("burner")) {
        blank(v, "SMB3", "burner");
        const int g = groundTop(v);
        v.levelData()["EventObject"] = nlohmann::json::array({{{"Type", 6033}, {"X", 10 * 16 + 8}, {"Y", g * 16}, {"Direction", 1}, {"Action", 1}}});
        v.applySettings();
        v.startPlaytest(4 * 16, static_cast<float>(g * 16));
        Strip s;
        PlayerInput right; right.right = true;
        run(v, right, 90);
        s.add(v);
        const float stopX = v.playerX();
        std::printf("burner: Mario stopped at x %.1f (burner tile left edge %d)\n", stopX, 10 * 16);
        CHECK(stopX < 10 * 16 && stopX > 9 * 16 - 8, "Mario is stopped by the Burner's solid base");
        s.save("burner_solid");
    }

    // ---- #53: stomp a Koopa and pick up its shell (with the CarryObject card the stage allows) ----
    if (want("carry")) {
        blank(v, "SMB", "carry");
        const int g = groundTop(v);
        v.levelData()["Enemy"] = nlohmann::json::array({{{"Type", 3002}, {"X", 9 * 16}, {"Y", g * 16}}});
        v.applySettings();
        v.startPlaytest(4 * 16, static_cast<float>(g * 16));
        v.setPowerState(true, 0);
        std::printf("carry: ability flags 0x%x carry %d\n", v.abilityFlags(), v.hasAbility(1));
        Strip s;
        // The Koopa is stomped into a resting shell (same call the stomp code makes), then left alone past the
        // 32-tick carry timer; Mario walks into it from the side with Run held.
        std::vector<Enemy>& es = v.enemiesForTest();
        run(v, PlayerInput{}, 2);
        if (!es.empty()) es[0].stomp(0);
        run(v, PlayerInput{}, Enemy::kCarryAfterStomp + 8);
        std::printf("carry: after the stomp, state %d canBePickedUp %d shell x %.0f mario x %.0f\n",
                    es.empty() ? -1 : static_cast<int>(es[0].state()), es.empty() ? 0 : es[0].canBePickedUp(),
                    es.empty() ? 0.0f : es[0].x(), v.playerX());
        s.add(v);
        PlayerInput grab; grab.run = true;
        grab.right = !es.empty() && es[0].x() > v.playerX();
        grab.left = !grab.right;
        for (int k = 0; k < 60 && v.heldEnemy() < 0; ++k) run(v, grab, 1);
        PlayerInput hold; hold.run = true;
        run(v, hold, 20);
        s.add(v);
        PlayerInput carryRight; carryRight.run = true; carryRight.right = true;
        run(v, carryRight, 30);
        s.add(v);
        CHECK(v.heldEnemy() >= 0, "the stomped Koopa's shell is picked up with Run and carried");
        s.save("carry_shell");
    }

    // ---- Batch 6: KeyCoin -> DoorKey (Demo 2.1): a touched KeyCoin pops, the last one makes a key that flies to Mario,
    //      and a held key follows him ----
    if (want("keys")) {
        blank(v, "SMB", "keys");
        const int g = groundTop(v), w = v.level().widthTiles;
        v.levelData()["Item"] = nlohmann::json::array({{{"Index", (g - 1) * w + 8}, {"Type", 2024}},
                                                      {{"Index", (g - 1) * w + 12}, {"Type", 2024}}});
        addEvent(v, 6023, 24 * 16 + 8, static_cast<float>(g * 16), {{"PairIndex", 1}, {"Locked", true}});
        addEvent(v, 6023, 30 * 16 + 8, static_cast<float>(g * 16), {{"PairIndex", 1}, {"Locked", true}});
        v.applySettings();
        v.startPlaytest(4 * 16, static_cast<float>(g * 16));
        CHECK(v.keyCoinMax() == 2, "keys: both placed KeyCoins count toward the stage max (%d)", v.keyCoinMax());
        Strip s;
        PlayerInput right; right.right = true;
        int t = 0;
        while (v.keyCoinCount() < 1 && t++ < 200) run(v, right, 1);
        run(v, PlayerInput{}, 3);
        s.add(v);  // 1: the first KeyCoin pops up
        CHECK(v.keyCoinCount() == 1 && v.keysFlying() == 0, "keys: one KeyCoin counted, no key yet");
        while (v.keyCoinCount() < 2 && t++ < 400) run(v, right, 1);
        run(v, PlayerInput{}, 1);
        s.add(v);  // 2: the last one pops and the key appears on it
        CHECK(v.keysFlying() == 1, "keys: the last KeyCoin makes a key");
        run(v, PlayerInput{}, 2 + 16 + 25);
        s.add(v);  // 3: the key flying to Mario
        run(v, PlayerInput{}, 40);
        CHECK(v.keysFlying() == 0 && v.keyCount() == 1, "keys: the key reached Mario and he holds it");
        run(v, right, 45);
        run(v, PlayerInput{}, 2);
        s.add(v);  // 4: walking on, the key trails behind him
        float kx = 0, ky = 0;
        CHECK(v.heldKeyAt(0, kx, ky) && kx < v.playerX() - 4.0f, "keys: the held key trails behind Mario (key x %.0f, Mario x %.0f)",
              kx, v.playerX());
        s.save("keys_keycoin_flow");
    }

    // ---- Batch 6: the Weird Mushroom jump (Demo 2.1 jump state 0x1e) next to a plain big jump ----
    if (want("weird")) {
        float apex[2] = {0, 0};
        for (int weird = 0; weird < 2; ++weird) {
            blank(v, "SMB", "weird");
            const int g = groundTop(v);
            v.applySettings();
            v.startPlaytest(6 * 16, static_cast<float>(g * 16));
            v.setPowerState(true, weird ? static_cast<int>(powerup::Form::Weird) : 0);
            run(v, PlayerInput{}, 4);
            Strip s;
            PlayerInput jump; jump.jump = true; jump.right = true;
            const float y0 = v.player().y();
            float top = y0;
            for (int k = 0; k < 90; ++k) {
                run(v, k < 40 ? jump : PlayerInput{}, 1);
                top = std::min(top, v.player().y());
                if (k == 10 || k == 30 || k == 50 || k == 70) s.add(v);
            }
            apex[weird] = y0 - top;
            s.save(weird ? "weird_jump_arc" : "plain_jump_arc");
        }
        std::printf("weird: plain apex %.1f px, Weird apex %.1f px\n", apex[0], apex[1]);
        CHECK(apex[1] > apex[0], "weird: the Weird jump goes higher than a plain big jump");
    }

    }
    SDL_DestroyTexture(gWorld);
    SDL_DestroyRenderer(gR);
    SDL_DestroyWindow(win);
    IMG_Quit();
    SDL_Quit();
    std::printf("%d failure(s)\n", gFail);
    return gFail ? 1 : 0;
}
