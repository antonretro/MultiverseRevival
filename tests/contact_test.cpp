// Contact rules (game/player/Contact.h) and the music choice (game/states/BgmChoice.h): stomp chains, Starman kills, combo score,
// Star duration, music resume. Pure checks first, then the same rules inside the real play loop (LevelViewer, hidden window).
// Run: build/mvr_contact_tests [game data folder ...] [--shots <dir>]   (exit code 0 = all passed)
//   no data folders: %USERPROFILE%/Downloads/SFMB-DEMO2.1 and recovery/data/v5.22 (the in-game part FAILS, never skips, without data)
#include <SDL.h>
#include <SDL_image.h>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <cstdio>
#include <string>
#include <vector>
#include "game/objects/Enemy.h"
#include "game/objects/CustomEnemy.h"
#include "game/player/Contact.h"
#include "game/states/BgmChoice.h"
#include "game/states/LevelViewer.h"
#include "game/net/LocalCoop.h"
#include "game/net/PeerInputs.h"
#include "game/editor/CustomBlocksEdit.h"
#include "engine/audio/Audio.h"
#include "engine/platform/Screen.h"
#include "game/profile/Stats.h"

using namespace mvr;
using namespace mvr::contact;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

// One pass of the enemy loop as LevelViewer::updateEnemies runs it: returns what happened to Mario.
struct Pass { int stomps = 0, kills = 0, hurts = 0, score = 0; bool oneUp = false; };
struct Foe { bool stompable = true, immune = false, hittable = true; };
static Pass runLoop(const std::vector<Foe>& foes, bool star, bool falling, ComboCounter& combo) {
    Pass r;
    bool stomped = false;
    for (const Foe& f : foes) {
        Probe p;
        p.overlap = true;
        p.hittable = f.hittable;
        p.stompable = f.stompable;
        p.starImmune = f.immune;
        p.star = star;
        p.fallingAtStart = falling;  // captured before the loop: a bounce does not change it
        p.feetAbove = true;
        p.stompedThisTick = stomped;
        const Kind k = resolve(p);
        if (k == Kind::Stomp) { ++r.stomps; stomped = true; const Award a = combo.next(100); r.score += a.score; r.oneUp |= a.oneUp; }
        else if (k == Kind::StarKill) { ++r.kills; const Award a = combo.next(100); r.score += a.score; r.oneUp |= a.oneUp; }
        else if (k == Kind::Hurt) ++r.hurts;
    }
    return r;
}

// --- Inside the game: a blank level (ground top at y = 208), the real enemy loop ---
static void put(LevelViewer& v, const char* group, nlohmann::json o) {
    nlohmann::json& list = v.levelData()[group];
    if (!list.is_array()) list = nlohmann::json::array();
    list.push_back(std::move(o));
    v.objectsChanged();
}
static void shot(SDL_Renderer* r, SDL_Texture* target, LevelViewer& v, const std::string& dir, const std::string& name) {
    if (dir.empty()) return;
    SDL_SetRenderTarget(r, target);
    v.render(1.0);
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, 416, 240, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
    IMG_SavePNG(s, (std::filesystem::path(dir) / (name + ".png")).string().c_str());
    SDL_FreeSurface(s);
    SDL_SetRenderTarget(r, nullptr);
}
static bool died(LevelViewer& v) { return v.takeEvent() == LevelViewer::Event::Died; }
static const Enemy* enemyOfType(const LevelViewer& v, int type) {
    for (const Enemy& e : v.enemies())
        if (e.type() == type) return &e;
    return nullptr;
}
static bool knocked(const Enemy* e) { return e && (e->state() == Enemy::State::KnockedAway || e->state() == Enemy::State::Gone); }
// A Star rises out of the tile Mario stands in (items come out of blocks; addPreviewItem is the emerge path): ticks until he
// has it. False if he never got it.
static bool pickStar(LevelViewer& v) {
    v.addPreviewItem(Item::Kind::Star, static_cast<int>(v.playerX()) / 16, static_cast<int>(v.playerY()) / 16, 0);
    for (int i = 0; i < 120 && v.starTicks() <= 0; ++i) v.tick();
    return v.starTicks() > 0;
}

static void inGame(const std::vector<std::string>& dirs, const std::string& shots) {
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("contact test", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 416, 240);
    {
        LevelViewer v(r, dirs);
        v.newLevel("Local co-op");
        v.startPlaytest(100,208);
        LocalCoop team;
        team.start(v);
        std::array<PlayerInput,2> players{};
        players[1].right = true;
        const float startX = team.companion().x();
        for (int i=0;i<24;++i) team.tick(v,players,{});
        CHECK(team.companion().x()>startX+4 && std::fabs(v.playerX()-100)<1,
              "Co-op: P2 moves independently in P1's stage");
        players = {};
        team.tick(v,players,{false,true});
        CHECK(team.inBubble()==1,"Co-op: P2 can bubble");
        players[1].jump=true;
        for (int i=0;i<16;++i) team.tick(v,players,{});
        CHECK(team.inBubble()==-1,"Co-op: jump rejoins beside grounded partner");
        players = {};
        team.tick(v,players,{true,false});
        CHECK(team.inBubble()==0,"Co-op: P1 can give P2 the camera");
        for (int i=0;i<110;++i) team.tick(v,players,{});
        CHECK(team.inBubble()==-1,"Co-op: automatic rescue restores both players");
        v.testPlacePlayer(160,600);
        CHECK(team.tick(v,players,{})==LocalCoop::Playing && team.inBubble()==1,"Co-op: falling player is rescued");
        v.testPlacePlayer(160,600);
        CHECK(team.tick(v,players,{})==LocalCoop::Lost,"Co-op: both players falling ends the attempt");
    }
    {
        LevelViewer host(r,dirs), guest(r,dirs);
        LocalCoop a,b;
        for (auto* world : {&host,&guest}) {
            world->newLevel("Friend input replay");
            world->startPlaytest(100,208);
        }
        a.start(host);
        b.start(guest);
        PeerInputs one(false,112,334),two(true,112,334);
        bool sync=true, rescued=false;
        for (int i=0;i<180 && sync;++i) {
            PlayerInput first{},second{};
            first.right=i<65;
            second.right=i<100;
            second.jump=i>=20 && i<27;
            sync=one.queue(first) && two.queue(second,i==76);
            const auto p=one.packet(),q=two.packet();
            std::array<PlayerInput,2> left{},right{};
            std::array<bool,2> lb{},rb{};
            sync=sync && one.receive(q.data(),q.size()) && two.receive(p.data(),p.size()) &&
                 one.next(left,lb) && two.next(right,rb);
            const auto result=a.tick(host,left,lb);
            sync=sync && b.tick(guest,right,rb)==result && result==LocalCoop::Playing &&
                 host.playerX()==guest.playerX() && host.playerY()==guest.playerY() &&
                 a.companion().x()==b.companion().x() && a.companion().y()==b.companion().y() &&
                 a.inBubble()==b.inBubble() && host.timeLeft()==guest.timeLeft();
            if (i==76) rescued=a.inBubble()==1;
        }
        CHECK(sync && rescued && a.inBubble()==-1 && host.playerX()>100,
              "Co-op: two separate level viewers agree on 180 network input frames including a rescue");
    }
    {
        LevelViewer v(r, dirs);
        v.newLevel("Rotor");
        for (int x : {200, 264}) put(v, "Helmet", {{"Type", 9004}, {"X", x}, {"Y", 208.0}});
        v.startPlaytest(200, 208);
        for (int i = 0; i < 3; ++i) v.tick();
        CHECK(v.batch3().helmetWorn == 0 && v.batch3().helmets[0].kind() == ShellHelmet::Kind::Propeller,
              "Propeller Block: loaded and worn on contact");
        PlayerInput boost{};
        boost.up = boost.jump = true;
        v.setTestInput(boost);
        for (int i = 0; i < 12; ++i) v.tick();
        CHECK(v.player().spinning() && v.player().vy() < 0, "Propeller Block: Up + Jump boosts without a suit");
        shot(r, target, v, shots, "propeller_block");
    }
    {
        LevelViewer v(r, dirs);
        v.setStopAtGoal(true);
        PlayerInput right;
        right.right = true;

        // 1. Star touch kills a Goomba and a Koopa: flipped and falling (knocked away), "Kicked", combo 100 then 200.
        v.newLevel("star kills");
        put(v, "Enemy", {{"Type", 3001}, {"X", 150.0}, {"Y", 208.0}});
        put(v, "Enemy", {{"Type", 3002}, {"X", 190.0}, {"Y", 208.0}});
        v.startPlaytest(60, 208);
        const int score0 = v.score();
        CHECK(pickStar(v), "in game: Mario picks up the Star (2005)");
        CHECK(v.score() - score0 == 1000, "in game: the Star pays 1000 (event 0x7d5, confirmed)");
        CHECK(v.starTicks() > contact::kStarTicks - 40, "in game: the star runs 768 ticks");
        for (int i = 0; i < 8; ++i) v.tick();
        shot(r, target, v, shots, "star_kill_0_before");
        const int scoreStar = v.score();
        bool dead = false, goombaFlew = false, koopaFlew = false;
        float goombaVy = 0;
        int frame = 1, after = -1;
        v.setTestInput(right);
        for (int i = 0; i < 150; ++i) {
            v.tick();
            dead |= died(v);
            const Enemy* g = enemyOfType(v, 3001);
            const Enemy* k = enemyOfType(v, 3002);
            if (knocked(g) && !goombaFlew && g) goombaVy = g->vy();
            if ((knocked(g) && !goombaFlew) || (knocked(k) && !koopaFlew)) after = 0;
            if (after >= 0 && after < 24 && after % 6 == 0) shot(r, target, v, shots, "star_kill_" + std::to_string(frame++));
            if (after >= 0) ++after;
            goombaFlew |= knocked(g);
            koopaFlew |= knocked(k);
        }
        v.setTestInput({});
        CHECK(!dead, "in game: Mario with the star is never hurt by them");
        CHECK(goombaFlew, "in game: the star kills the Goomba on touch (it no longer passes through)");
        CHECK(goombaVy < 0, "in game: the Goomba is knocked up and away (flip, then falls off screen)");
        CHECK(koopaFlew, "in game: the star kills the Koopa on touch");
        CHECK(v.score() - scoreStar == 100 + 200, "in game: combo climbs on the ground while the star runs: 100, then 200");
        CHECK(v.starTicks() > 0, "in game: the star is still running");

        // 2. Bowser is immune: the star does not hurt him, and he does not hurt Mario.
        v.newLevel("star bowser");
        put(v, "Enemy", {{"Type", 3008}, {"X", 140.0}, {"Y", 208.0}, {"CanFire", false}, {"CanThrowHammer", false}, {"PowerUp", false}, {"RealType", 8}});
        v.startPlaytest(60, 208);
        CHECK(pickStar(v), "in game (Bowser): Mario picks up the Star");
        const int hp0 = v.batch2().bowsers.empty() ? -1 : v.batch2().bowsers[0].hp();
        const int scoreB = v.score();
        dead = false;
        v.setTestInput(right);
        for (int i = 0; i < 120; ++i) { v.tick(); dead |= died(v); }
        v.setTestInput({});
        CHECK(hp0 > 0 && !v.batch2().bowsers.empty() && v.batch2().bowsers[0].hp() == hp0 && !v.batch2().bowsers[0].dying(),
              "in game: a star cannot hurt Bowser (HP unchanged, not dying)");
        CHECK(v.score() == scoreB, "in game: touching Bowser with the star scores nothing");
        CHECK(!dead, "in game: Bowser does not hurt Mario while the star runs");

        // 3. Stomp chain: falling onto two overlapping Goombas: both stomped, 100 then 200, Mario not hurt.
        v.newLevel("stomp chain");
        // Both walk left 0.5 px/tick and Mario lands ~17 ticks later: they start 8.5 px right so both are under him then.
        // Stacked on the same X: since walkers turn on an enemy ahead of them (Enemy::enemyAhead, 7.8 vfunction224 [C 7.8]), a pair
        // 8 px apart split at once (the rear one turned and walked away, so only one was under Mario); at the same X neither is
        // "ahead" of the other and they walk together, as two overlapping Goombas do.
        put(v, "Enemy", {{"Type", 3001}, {"X", 112.5}, {"Y", 208.0}});
        put(v, "Enemy", {{"Type", 3001}, {"X", 112.5}, {"Y", 208.0}});
        v.startPlaytest(104, 150);
        const int scoreC = v.score();
        dead = false;
        for (int i = 0; i < 60; ++i) { v.tick(); dead |= died(v); }
        int squashed = 0;
        for (const Enemy& e : v.enemies()) squashed += e.state() == Enemy::State::Squashed || e.state() == Enemy::State::Gone;
        CHECK(squashed == 2 && !dead, "in game: falling onto two overlapping Goombas stomps both, Mario is not hurt");
        CHECK(v.score() - scoreC == 100 + 200, "in game: stomp chain scores 100 + 200 like the original (FUN_004cc920)");

        // 3b. Play report "I squished a Goomba and died" / "landed on the top-ish of the other Goomba and died": two Goombas side by
        // side. In every style, small and big Mario: (a) fall onto the first while walking toward the second, (b) bounce off the
        // first and come down on the second's top corner, (c) land straight on the second's top corner. Mario is never hurt.
        {
            std::vector<std::string> styles = v.catalog().styles();
            int runs = 0, hurts = 0, cornerStomps = 0, cornerTries = 0;
            std::string firstBad;
            for (const std::string& st : styles) {
                for (int big = 0; big < 2; ++big) {
                    for (int mode = 0; mode < 3; ++mode) {
                        v.newLevel("two goombas");
                        v.levelData()["GameTheme"] = st;
                        v.applySettings();
                        put(v, "Enemy", {{"Type", 3001}, {"X", 100.0}, {"Y", 208.0}});
                        put(v, "Enemy", {{"Type", 3001}, {"X", 117.0}, {"Y", 208.0}});
                        // (a) above the first, walking right; (b) above the first's left edge, running right with jump held;
                        // (c) straight above the second's left corner (12 px off its centre: the boxes just overlap).
                        const float sx = mode == 0 ? 100.0f : mode == 1 ? 94.0f : 105.0f;
                        v.startPlaytest(sx, mode == 2 ? 120.0f : 150.0f);
                        if (big) v.giveBig();
                        PlayerInput in;
                        in.right = mode != 2;
                        in.run = mode == 1;
                        in.jump = mode == 1;
                        v.setTestInput(in);
                        bool hurt = false;
                        for (int i = 0; i < 90 && !hurt; ++i) {
                            v.tick();
                            hurt |= died(v) || (big && !v.playerBig());
                        }
                        v.setTestInput({});
                        ++runs;
                        if (hurt) { ++hurts; if (firstBad.empty()) firstBad = st + (big ? " big" : " small") + " mode " + std::to_string(mode); }
                        if (mode == 2) {
                            ++cornerTries;
                            const Enemy* second = v.enemies().size() >= 2 ? &v.enemies()[1] : nullptr;  // level order
                            cornerStomps += second && (second->state() == Enemy::State::Squashed || second->state() == Enemy::State::Gone);
                        }
                    }
                }
            }
            CHECK(runs > 0, "two Goombas: ran in every style");
            const std::string msg = "two Goombas side by side: stomping one never lets the other hurt Mario, small and big, " +
                                    std::to_string(styles.size()) + " styles (" + std::to_string(hurts) + " of " + std::to_string(runs) +
                                    " runs hurt" + (firstBad.empty() ? "" : ", first: " + firstBad) + ")";
            CHECK(hurts == 0, msg.c_str());
            CHECK(cornerStomps == cornerTries, "two Goombas: falling onto a Goomba's top corner is a stomp");
        }

        // 3c. Stomp under a low ceiling: big Mario stomps a tall walking Koopa with ? blocks 48 px above the ground. The feet
        // snap onto the Koopa must not put his head inside the blocks. A size-1 walking Koopa's box is 16 tall since Playtest B
        // #59c (e1d84101), too short to make this tight, so the Koopa is the 2x "PowerUp" one (32 tall, bug #75).
        {
            v.newLevel("stomp ceiling");
            for (int tx = 3; tx <= 9; ++tx) v.editTile(tx, 9, 2);  // ceiling: tile row 9, bottom at y 160 (ground top 208)
            put(v, "Enemy", {{"Type", 3002}, {"X", 100.0}, {"Y", 208.0}, {"PowerUp", 1}});
            const float koopaTop = v.enemies().empty() ? 176.0f : v.enemies()[0].y() - v.enemies()[0].height();
            v.startPlaytest(100, koopaTop + 10.0f);  // feet 10 px into the Koopa (head just under the blocks): the snap lifts him
            v.giveBig();
            const std::string setup = "ceiling: the setup is tight (Koopa top " + std::to_string(koopaTop) + " - big Mario " +
                                      std::to_string(v.playerHeight()) + " reaches above the block bottom 160)";
            CHECK(koopaTop - v.playerHeight() < 160.0f, setup.c_str());
            bool stomped = false, inside = false;
            for (int i = 0; i < 6; ++i) {
                v.tick();
                if (!v.enemies().empty() && v.enemies()[0].state() != Enemy::State::Walk) stomped = true;
                if (v.playerY() - v.playerHeight() < 160.0f - 0.01f) inside = true;
            }
            CHECK(stomped && v.playerBig(), "ceiling: big Mario stomps the Koopa under a low ceiling (not hurt)");
            const std::string m = "ceiling: after the stomp his head is not inside the block above (head y " +
                                  std::to_string(v.playerY() - v.playerHeight()) + ", block bottom 160)";
            CHECK(!inside, m.c_str());
        }

        // 5. Power-up transformation (GameStateShapeChange): a Mushroom freezes the world for 60 ticks while Mario flickers
        // small / big, then he is big and the world moves again.
        {
            v.newLevel("grow");
            put(v, "Enemy", {{"Type", 3001}, {"X", 300.0}, {"Y", 208.0}});
            v.startPlaytest(60, 208);
            v.addPreviewItem(Item::Kind::Mushroom, 3, 13, 0);
            int guard = 0;
            while (!v.shapeChanging() && guard++ < 200) v.tick();
            CHECK(v.shapeChanging() && !v.playerBig(), "grow: taking the Mushroom starts the shape change, Mario still small");
            const float gx = v.enemies().empty() ? 0.0f : v.enemies()[0].x();
            int ticks = 0, flips = 0;
            bool last = v.playerBig(), frozen = true;
            while (v.shapeChanging() && ticks < 200) {
                if (ticks % 4 == 0 && ticks <= 28) shot(r, target, v, shots, "grow_" + std::to_string(ticks / 4));
                v.tick();
                ++ticks;
                if (v.playerBig() != last) { ++flips; last = v.playerBig(); }
                frozen &= !v.shapeChanging() || v.enemies().empty() || v.enemies()[0].x() == gx;  // the last tick ends it and runs the world
            }
            const std::string m = "grow: the world is frozen " + std::to_string(ticks) + " ticks (60) while Mario's size flips " +
                                  std::to_string(flips) + " times";
            CHECK(ticks >= 59 && ticks <= 61 && frozen && flips >= 6, m.c_str());
            CHECK(v.playerBig(), "grow: after the change Mario is big");
            for (int i = 0; i < 10; ++i) v.tick();
            CHECK(!v.enemies().empty() && v.enemies()[0].x() != gx, "grow: then the world moves again");
        }

        // 5b. Every pickup still changes him; the suit he already wears (Hammer + Hammer) does not freeze.
        {
            v.newLevel("same suit");
            put(v, "Enemy", {{"Type", 3001}, {"X", 300.0}, {"Y", 208.0}});
            v.startPlaytest(60, 208);
            auto take = [&](Item::Kind kind, int type) {
                const int before = v.score();
                v.addPreviewItem(kind, 3, 13, 0, type);
                for (int i = 0; i < 100 && v.score() == before; ++i) v.tick();
                return v.score() > before;
            };
            auto settle = [&] { for (int i = 0; i < 200 && v.shapeChanging(); ++i) v.tick(); };
            const int plain = v.playerForm();
            CHECK(!v.playerBig(), "pickups: starts small");
            CHECK(take(Item::Kind::Mushroom, 0), "pickups: the Mushroom is taken");
            settle();
            CHECK(v.playerBig() && v.playerForm() == plain, "pickups: Mushroom makes him big");
            CHECK(take(Item::Kind::FireFlower, 0) && v.shapeChanging(), "pickups: Fire Flower starts a shape change");
            settle();
            const int fire = v.playerForm();
            CHECK(v.playerBig() && fire != plain, "pickups: he is Fire");
            CHECK(take(Item::Kind::Suit, 2030) && v.shapeChanging(), "pickups: Hammer starts a shape change");
            settle();
            const int hammer = v.playerForm();
            CHECK(v.playerBig() && hammer != fire && hammer != plain, "pickups: he wears the Hammer suit");
            const bool again = take(Item::Kind::Suit, 2030);
            const float gx = v.enemies().empty() ? 0.0f : v.enemies()[0].x();
            const bool froze = v.shapeChanging();
            v.tick();
            CHECK(again && !froze && !v.enemies().empty() && v.enemies()[0].x() != gx,
                  "pickups: a second Hammer gives points, no freeze, the world moves on");
            CHECK(v.playerBig() && v.playerForm() == hammer, "pickups: still the Hammer suit");
            CHECK(take(Item::Kind::Suit, 2031) && v.shapeChanging(), "pickups: Tanooki starts a shape change");
            settle();
            CHECK(v.playerBig() && v.playerForm() != hammer && v.playerForm() != plain, "pickups: he wears the Tanooki suit");
        }

        // 6. A frozen enemy is a solid block: Mario lands and stands still on it (no jitter), walks off it, jumps off it, and bumps
        // his head on it from below.
        {
            v.newLevel("frozen block");
            put(v, "Enemy", {{"Type", 3001}, {"X", 150.0}, {"Y", 208.0}, {"MVRFrozen", true}, {"MVRFreezeTicks", 100000}});
            v.startPlaytest(150, 150);
            // the ice block's top (the block is taller than the enemy: Enemy::iceHeight)
            const float top = v.enemies().empty() ? 194.0f : v.enemies()[0].y() - v.enemies()[0].solidHeight();
            for (int i = 0; i < 40; ++i) v.tick();
            float lo = 1e9f, hi = -1e9f;
            for (int i = 0; i < 30; ++i) { v.tick(); lo = std::min(lo, v.playerY()); hi = std::max(hi, v.playerY()); }
            CHECK(std::fabs(v.playerY() - top) < 0.01f && hi - lo < 0.01f && v.playerOnGround(),
                  "frozen: Mario lands on a frozen Goomba and stands still on its top (no jitter, on the ground)");
            shot(r, target, v, shots, "frozen_stand");
            PlayerInput jumpIn; jumpIn.jump = true;
            v.setTestInput(jumpIn);
            float peak = v.playerY();
            for (int i = 0; i < 12; ++i) { v.tick(); peak = std::min(peak, v.playerY()); }
            v.setTestInput({});
            CHECK(peak < top - 20.0f, "frozen: Mario jumps off it");
            for (int i = 0; i < 80; ++i) v.tick();
            PlayerInput right; right.right = true;
            v.setTestInput(right);
            bool inside = false;
            for (int i = 0; i < 80; ++i) {
                v.tick();
                const bool overX = std::fabs(v.playerX() - 150.0f) < 7.0f + 6.0f - 0.5f;
                inside |= overX && v.playerY() > top + 1.0f && v.playerY() < 208.0f - 1.0f;
            }
            v.setTestInput({});
            CHECK(!inside && v.playerX() > 170.0f && std::fabs(v.playerY() - 208.0f) < 0.01f,
                  "frozen: Mario walks across and off it to the ground, never inside it");

            v.newLevel("frozen head");
            put(v, "Enemy", {{"Type", 3001}, {"X", 100.0}, {"Y", 176.0}, {"MVRFrozen", true}, {"MVRFreezeTicks", 100000}});
            v.startPlaytest(100, 208);
            for (int i = 0; i < 5; ++i) v.tick();
            v.setTestInput(jumpIn);
            float head = 1e9f;
            for (int i = 0; i < 30; ++i) { v.tick(); head = std::min(head, v.playerY() - v.playerHeight()); }
            v.setTestInput({});
            CHECK(head >= 176.0f - 0.5f, ("frozen: a jump from below stops at its underside (head " + std::to_string(head) + ", bottom 176)").c_str());
            const Enemy& fz = v.enemies()[0];
            const uint64_t held = fz.animTick(1000);
            CHECK(fz.frozen() && fz.animTick(1013) == held && fz.frame(fz.animTick(1013)) == fz.frame(held),
                  "frozen: the sprite holds one frame (no walk cycle while frozen)");
            // Custom enemies: a frozen one holds its picture and carries Mario on its top, tick after tick.
            auto floorOnly = [](int, int ty) { return ty >= 13; };
            CustomEnemy ce(100.0f, 208.0f, resolveCustomEnemy({{"Type", 3068}, {"PixelArtID", "A,B,C"}, {"PixelArtDelay", 1}}, nullptr));
            for (int i = 0; i < 3; ++i) ce.tick(floorOnly, 208.0f);
            ce.hit(HitKind::IceBall, 90.0f);
            const std::string pic = ce.currentPictureId();
            bool samePic = ce.frozen(), carried = true;
            const float ctop = ce.y() - ce.height();
            for (int i = 0; i < 30; ++i) {
                ce.tick(floorOnly, 208.0f);
                samePic &= ce.currentPictureId() == pic;
                const CustomEnemyContact c = ce.checkMario(ce.x(), ctop, 12.0f, 16.0f, 0.33f, ctop);
                carried &= c.standOn && std::fabs(c.standY - ctop) < 0.01f;
            }
            CHECK(samePic && !pic.empty(), "frozen custom enemy: holds one picture while frozen");
            CHECK(carried, "frozen custom enemy: Mario stands on its top every tick");
        }

        // Both directions move on the first tick. The renderer and hazard test
        // consume these same ball centres in LevelViewerBatch1.
        {
            v.newLevel("fire bar rotation");
            put(v, "Enemy", {{"Type", 3006}, {"X", 128.0}, {"Y", 96.0}, {"Length", 12}, {"Speed", 1.7307693}});
            put(v, "Enemy", {{"Type", 3006}, {"X", 272.0}, {"Y", 96.0}, {"Length", 12}, {"Speed", -1.7307693}});
            v.startPlaytest(40, 208);
            shot(r, target, v, shots, "firebar_start");
            const auto& bars = v.batch1().fireBars;
            bool moved = bars.size() == 2;
            float left = 128, rightEdge = 272;
            for (int i = 0; moved && i < 5; ++i) {
                v.tick();
                moved = bars.size() == 2 && bars[0].balls().back().x < left && bars[1].balls().back().x > rightEdge;
                if (moved) {
                    left = bars[0].balls().back().x;
                    rightEdge = bars[1].balls().back().x;
                }
            }
            CHECK(moved && left < 114 && rightEdge > 286, "Fire bars rotate in opposite directions before tick six");
            shot(r, target, v, shots, "firebar_tick5");
        }

        // GH-30: only one edge of each swimmer overlaps the wall vertically. A
        // centre-only check lets both swim through the corner of the tile.
        {
            v.newLevel("fish at corners");
            v.levelData()["LiquidLayer"] = 2;
            v.levelData()["LiquidLayerHeight"] = 8;
            v.applySettings();
            v.editTile(9, 10, 0x79);
            v.editTile(16, 10, 0x79);
            put(v, "Enemy", {{"Type", 3011}, {"X", 168.0}, {"Y", 166.0}});
            put(v, "Enemy", {{"Type", 3012}, {"X", 280.0}, {"Y", 185.0}});
            v.startPlaytest(40, 208);
            shot(r, target, v, shots, "gh30_before");
            bool clear = true;
            for (int i = 0; i < 40; ++i) {
                v.tick();
                const auto& fish = v.batch1().cheepCheeps;
                clear &= fish.size() == 2 && fish[0].x() >= 168 && fish[1].x() >= 280;
            }
            shot(r, target, v, shots, "gh30_after");
            const auto& fish = v.batch1().cheepCheeps;
            CHECK(clear && fish[0].x() > 180 && fish[1].x() > 295, "GH-30: both swimmers turn clear of tile corners in play");
        }

        // The Clock adds 50 to the stage's clock and gives no points; enemies walk on (Demo 2.1 [C]). No limit: it does nothing.
        for (int limit : {200, 980, -1}) {
            v.newLevel("clock");
            v.levelData()["Time"] = limit;
            v.applySettings();
            put(v, "Enemy", {{"Type", 3001}, {"X", 180.0}, {"Y", 208.0}});
            v.startPlaytest(60, 208);
            const int score = v.score();
            v.addPreviewItem(Item::Kind::Clock, 3, 13, 0, 2028);
            int before = v.timeLeft(), guard = 0;  // the item comes out of the tile first; the clock itself runs on meanwhile
            while (guard++ < 100) {
                before = v.timeLeft();
                v.tick();
                if (v.timeLeft() > before) break;
            }
            const int want = limit < 0 ? before : std::min(before + 50, 999);
            CHECK(v.timeLeft() == want && v.score() == score && (limit < 0 || guard < 100), "Clock: 50 more time, no points, nothing without a limit");
            const Enemy* e = enemyOfType(v, 3001);
            const float x = e ? e->x() : 0;
            for (int i = 0; i < 30; ++i) v.tick();
            e = enemyOfType(v, 3001);
            CHECK(e && e->x() < x - 5 && !e->clockStopped(), "Clock: the enemies walk on");
        }

        // GH-9: an enemy in ice rises to the water's surface, bobs there and walks on when it has melted.
        {
            v.newLevel("ice in water");
            v.levelData()["LiquidLayer"] = 2;
            v.levelData()["LiquidLayerHeight"] = 6;
            v.applySettings();
            put(v, "Enemy", {{"Type", 3001}, {"X", 180.0}, {"Y", 208.0}});
            v.startPlaytest(60, 208);
            {
                v.addPreviewItem(Item::Kind::Suit, 3, 13, 0, 2033);
                // Let the enemy walk into range of the first bounce. Use the real
                // input edge, projectile and collision path instead of a frozen fixture.
                for (int i = 0; i < 400 && !v.enemies().empty() && v.enemies()[0].x() > 94; ++i) v.tick();
                CHECK(v.playerForm() == static_cast<int>(powerup::Form::Ice) && !v.shapeChanging(),
                      "GH-9: picking up the Ice Flower enables the ice throw");
                CHECK(!v.enemies().empty() && !v.enemies()[0].frozen(), "GH-9: the target starts unfrozen");
                PlayerInput fire;
                fire.run = true;
                v.setTestInput(fire);
                v.tick();
                v.setTestInput({});
                shot(r, target, v, shots, "gh9_projectile");
            }
            for (int i = 0; i < 60; ++i) {
                v.tick();
                if (!v.enemies().empty() && v.enemies()[0].frozen()) break;
            }
            const Enemy* e = enemyOfType(v, 3001);
            CHECK(e && e->frozen(), "GH-9: the ice ball freezes it");
            const float x = e ? e->x() : 0, y = e ? e->y() : 0;
            shot(r, target, v, shots, "gh9_ice_start");
            for (int i = 0; i < 160; ++i) v.tick();
            e = enemyOfType(v, 3001);
            const float surface = (v.level().heightTiles - 6) * 16.0f - 8;
            CHECK(e && e->frozen() && e->y() < y - 20 && std::fabs(e->y() - e->height() / 2 - surface) < 6,
                  "GH-9: ice rises from the floor to the waterline");
            shot(r, target, v, shots, "gh9_ice_surface");
            bool melting = false;
            for (int i = 0; i < 450 && e && e->frozen(); ++i) {
                melting |= e->iceMelting();
                v.tick();
                e = enemyOfType(v, 3001);
            }
            CHECK(melting && e && !e->frozen(), "GH-9: the ice block melts");
            for (int i = 0; i < 5; ++i) v.tick();
            e = enemyOfType(v, 3001);
            CHECK(e && e->x() != x, "GH-9: enemy movement resumes after the effect expires");
        }

        // 7. Water (Anthony: "none of the themes' water works"). Every style: each underwater theme (whole stage water), a LiquidLayer 2
        // level (water at the bottom), placed water tiles. Mario dropped in mid-stage must be in the water, sink slowly (vy <= 2), and a
        // stroke must push him up.
        {
            struct Case { std::string style, theme, kind; bool water = false, slowSink = false, stroke = false, frames = false; float vy = 0; };
            std::vector<Case> cases;
            auto run = [&](Case& c, float x, float y) {
                v.startPlaytest(x, y);
                float maxVy = -99.0f;
                for (int i = 0; i < 50; ++i) { v.tick(); maxVy = std::max(maxVy, v.playerVy()); }
                c.water = v.playerInWater();
                c.vy = maxVy;
                c.slowSink = maxVy <= 2.05f;
                // Strokes every 6 ticks (a fresh press each time) must carry him up: the swim the player does.
                v.startPlaytest(x, y);
                for (int i = 0; i < 6; ++i) v.tick();
                const float y0 = v.playerY();
                bool swimFrame = false;
                for (int i = 0; i < 36; ++i) {
                    PlayerInput in; in.jump = i % 6 == 0;
                    v.setTestInput(in);
                    v.tick();
                    const std::string a = v.marioPose().anim;
                    swimFrame |= a == "Swim" || a == "SwimIdle" || a == "SwimStroke";
                    if (i == 20 && c.kind == "water tiles" && (c.style == "SMB" || c.style == "SMW" || c.style == "NSMBU"))
                        shot(r, target, v, shots, "water_" + c.style);
                }
                v.setTestInput({});
                c.stroke = v.playerY() < y0 - 8.0f;
                c.frames = swimFrame || !v.marioHasSwimFrames();
            };
            for (const std::string& st : v.catalog().styles()) {
                for (const std::string& th : v.catalog().themes(st)) {
                    v.newLevel("water");
                    v.levelData()["GameTheme"] = st;
                    std::string low = th;
                    for (char& ch : low) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
                    if (low.find("underwater") == std::string::npos) continue;  // Underwater, CastleUnderWater, UnderwaterNight ... (not Waterfall)
                    v.levelData()["Theme"] = th;
                    v.applySettings();
                    Case c{st, th, "underwater theme"};
                    run(c, 120, 120);
                    cases.push_back(c);
                }
                v.newLevel("water");
                v.levelData()["GameTheme"] = st;
                v.levelData()["LiquidLayer"] = 2;
                v.levelData()["LiquidLayerHeight"] = 6;  // surface y = (H - 6) * 16 - 8
                v.applySettings();
                {
                    // dig a pit under x 120..200 so the water there is deep
                    for (int tx = 6; tx <= 12; ++tx) for (int ty = 13; ty < v.level().heightTiles; ++ty) v.editTile(tx, ty, 0);
                    Case c{st, "(first)", "LiquidLayer 2"};
                    run(c, 150, static_cast<float>((v.level().heightTiles - 2) * 16));
                    cases.push_back(c);
                }
                v.newLevel("water");
                v.levelData()["GameTheme"] = st;
                v.applySettings();
                {
                    // a pool of water tiles standing on the ground (ground top y 208): surface row 8, body rows 9..12
                    for (int tx = 6; tx <= 12; ++tx) { v.editTile(tx, 8, 85); for (int ty = 9; ty <= 12; ++ty) v.editTile(tx, ty, 101); }
                    Case c{st, "(first)", "water tiles"};
                    run(c, 150, 176.0f);
                    cases.push_back(c);
                }
            }
            int bad = 0;
            for (const Case& c : cases) {
                const bool ok = c.water && c.slowSink && c.stroke && c.frames;
                if (!ok) { ++bad; std::printf("      water BAD: %-18s %-22s %-16s in %d sinkVy %.2f stroke %d frames %d\n", c.style.c_str(), c.theme.c_str(), c.kind.c_str(), c.water, c.vy, c.stroke, c.frames); }
            }
            const std::string m = "water: Mario swims (in water, sinks at most 2, strokes carry him up, swim frames) in " + std::to_string(cases.size() - bad) + " of " +
                                  std::to_string(cases.size()) + " style / theme cases";
            CHECK(bad == 0 && !cases.empty(), m.c_str());
        }

        // 8. 3UP Moon (item 2051): three lives, and the "3UP" sign (Effect 151) shows; the extra "1UP" sounds are queued.
        {
            v.newLevel("moon");
            v.startPlaytest(60, 208);
            const int lives0 = v.lives();
            v.addPreviewItem(Item::Kind::OneUp, 3, 13, 0, 2051);
            int guard = 0;
            while (v.lives() == lives0 && guard++ < 200) v.tick();
            shot(r, target, v, shots, "moon_3up");
            CHECK(v.lives() == lives0 + 3, "3UP Moon: taking it gives three lives");
        }

        // 10. Object Generators of the shipped levels (GenerateType table DAT_008773e0 [C]) and the Yoshi egg hatch.
        {
            for (int position : {0, 3}) {
                v.newLevel("fish generator");
                put(v, "EventObject", {{"Type", 6012}, {"X", 128.0}, {"Y", 80.0}, {"EnemyType", 11},
                                       {"GeneratePosition", position}, {"MaxCount", 1}});
                v.startPlaytest(40, 208);
                v.tick();
                const auto& fish = v.batch1().cheepCheeps;
                CHECK(fish.size() == 1 && fish.front().x() == 136 && fish.front().y() == 96,
                      "BonusUnderwater2: generated fish feet use the bottom centre of the 16x16 box");
            }
            v.newLevel("flying fish generator");
            put(v, "EventObject", {{"Type", 6012}, {"X", 368.0}, {"Y", 208.0}, {"EnemyType", 14},
                                   {"GeneratePosition", 1}, {"Range", 1}, {"MaxCount", 1}});
            v.startPlaytest(40, 208);
            v.tick();
            const auto& flyers = v.batch1().cheepCheeps;
            CHECK(flyers.size() == 1 && flyers.front().type() == 3014 && flyers.front().y() == 344,
                  "Classic 2-3: the flying fish generator starts below the screen");
            bool surfaced = false, replaced = false, limited = true;
            for (int i = 0; i < 480 && !replaced; ++i) {
                v.tick();
                limited &= flyers.size() <= 1;
                if (flyers.empty()) continue;
                const auto& fish = flyers.front();
                if (!surfaced && fish.y() < 165 && fish.x() > 10 && fish.x() < 406) {
                    surfaced = true;
                    shot(r, target, v, shots, "gh30_leap");
                }
                if (surfaced && fish.waitingToLeap()) replaced = true;
            }
            CHECK(surfaced && replaced && limited, "Classic 2-3: flying fish emerges, leaves and frees its generator slot");
            auto gen = [&](const char* name, int generateType) {
                v.newLevel(name);
                put(v, "EventObject", {{"Type", 6035}, {"X", 200.0}, {"Y", 208.0}, {"GenerateType", generateType}, {"Interval", 1},
                                       {"Chance", 100}, {"MaxCount", 3}});
                v.startPlaytest(120, 208);
                for (int i = 0; i < 60; ++i) v.tick();
            };
            gen("gen_coin", 9);
            int coins = 0;
            for (const Item& it : v.items()) coins += it.type() == 2023;
            CHECK(coins >= 1, "generator: GenerateType 9 makes coins (id 2023) - 70 shipped levels");
            gen("gen_drybone", 25);
            CHECK(!v.batch1().dryBones.empty(), "generator: GenerateType 25 makes Dry Bones");
            gen("gen_chomp", 22);
            CHECK(!v.batch2().chomps.empty(), "generator: GenerateType 22 makes a Chain Chomp");
            // Yoshi egg (item 2019 in a block): hatches into a green Yoshi where it lands (FUN_0048c4d0(x, y, 0x1f41) [C]).
            v.newLevel("egg");
            v.startPlaytest(60, 208);
            v.testPlaceBlock(10, 9, 2, 2019);  // after the start: startPlaytest's respawn puts the level back as loaded
            const size_t yoshis0 = v.batch3().yoshis.size();
            v.testHitBlock(10, 9);
            for (int i = 0; i < 120; ++i) v.tick();
            CHECK(v.batch3().yoshis.size() == yoshis0 + 1, "Yoshi egg: hatches into a Yoshi");
        }

        // 14. Vine climbing contact sheet (--shots): one row per style, columns Mario / Luigi / Toad / Peach x small / big / fire, each
        // climbing a 6-tile vine (6019) with a red line on the vine's centre. Every case must hold the vine on its centre line.
        {
            const char* chars[] = {"Mario", "Luigi", "Toad", "Peach"};
            const std::vector<std::string> styles = v.catalog().styles();
            constexpr int cw = 40, ch = 80, cols = 12;
            SDL_Surface* sheet = shots.empty() ? nullptr
                                               : SDL_CreateRGBSurfaceWithFormat(0, cw * cols, ch * static_cast<int>(styles.size()), 32, SDL_PIXELFORMAT_ARGB8888);
            if (sheet) SDL_FillRect(sheet, nullptr, 0xff202020u);
            int bad = 0, total = 0;
            std::string firstBad;
            for (size_t row = 0; row < styles.size(); ++row) {
                for (int col = 0; col < cols; ++col) {
                    v.newLevel("vine sheet");
                    v.levelData()["GameTheme"] = styles[row];
                    v.applySettings();
                    v.setCharacter(chars[col / 3]);
                    put(v, "EventObject", {{"Type", 6019}, {"X", 120.0}, {"Y", 208.0}, {"Length", 6}});
                    v.startPlaytest(120, 208);
                    if (col % 3 == 1) v.giveBig();
                    if (col % 3 == 2) v.giveForm(powerup::Form::Fire);
                    PlayerInput up;
                    up.up = true;
                    v.setTestInput(up);
                    for (int i = 0; i < 40; ++i) v.tick();
                    v.setTestInput({});
                    v.tick();
                    ++total;
                    if (v.batch1().vine < 0 || std::fabs(v.playerX() - 120.0f) > 0.01f) {
                        ++bad;
                        if (firstBad.empty()) firstBad = styles[row] + "/" + chars[col / 3];
                    }
                    if (!sheet) continue;
                    SDL_SetRenderTarget(r, target);
                    v.render(1.0);
                    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, 416, 240, 32, SDL_PIXELFORMAT_ARGB8888);
                    SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
                    SDL_SetRenderTarget(r, nullptr);
                    const LevelViewer::PlayerDraw& pd = v.lastPlayerDraw();
                    const int vineSx = 120 - pd.camPx;  // world x 120 on screen (1:1 at 416 x 240)
                    SDL_Rect src{vineSx - cw / 2, static_cast<int>(v.playerY()) - ch + 8, cw, ch};
                    SDL_Rect dst{col * cw, static_cast<int>(row) * ch, cw, ch};
                    SDL_BlitSurface(s, &src, sheet, &dst);
                    SDL_Rect line{dst.x + cw / 2, dst.y, 1, ch};
                    SDL_FillRect(sheet, &line, 0xffff3030u);
                    SDL_FreeSurface(s);
                }
            }
            if (sheet) {
                IMG_SavePNG(sheet, (std::filesystem::path(shots) / "vine_climb_sheet.png").string().c_str());
                SDL_FreeSurface(sheet);
            }
            const std::string m = "vine: every style x character x size holds the vine on its centre line (" + std::to_string(total - bad) + " of " +
                                  std::to_string(total) + (firstBad.empty() ? "" : ", first miss " + firstBad) + ")";
            CHECK(bad == 0 && total > 0, m.c_str());
        }

        // 15. Run meter (Demo +0x13c [C]): running flat out fills it (+3 over the cap, -1 a tick, max 80), stopping drains it,
        // and a Raccoon with 70+ takes off into flight on a jump (vy -3.0, state 0x58).
        {
            v.newLevel("p-meter");
            v.startPlaytest(40, 208);
            // Sections 15-19: one idle tick after each start. On the first tick he is not on the ground yet, so a Jump held
            // from tick 1 is spent there and never reads as a fresh press (found in ship 62).
            v.setTestInput({}); v.tick();
            PlayerInput runR;
            runR.run = runR.right = true;
            v.setTestInput(runR);
            int peak = 0;
            for (int i = 0; i < 240; ++i) { v.tick(); peak = std::max(peak, v.playerForTests().pMeter()); }
            // Each tick caps it at 80 and takes 1, then the walk state adds 3, so read after a tick it tops out at 82 [C order].
            CHECK(peak >= Player::kPMeterFly && peak <= Player::kPMeterMax + 2, "p-meter: running flat out fills the meter to 70+ (80 cap, +3 after it)");
            v.setTestInput({});
            for (int i = 0; i < 100; ++i) v.tick();
            CHECK(v.playerForTests().pMeter() == 0, "p-meter: it drains to 0 once he stops running");

            v.newLevel("flight");
            v.startPlaytest(40, 208);
            v.setTestInput({}); v.tick();
            v.giveForm(powerup::Form::Raccoon);
            v.setTestInput(runR);
            for (int i = 0; i < 200 && v.playerForTests().pMeter() < Player::kPMeterFly; ++i) v.tick();
            PlayerInput runJump = runR;
            runJump.jump = true;
            v.setTestInput(runJump);
            v.tick();
            v.tick();
            CHECK(v.flying(), "p-meter: a Raccoon with a full meter takes off into flight on a jump");
            float topY = v.playerY();
            for (int i = 0; i < 60; ++i) {
                PlayerInput in = runR;
                in.jump = (i % 8) < 4;  // flap
                v.setTestInput(in);
                v.tick();
                topY = std::min(topY, v.playerY());
            }
            v.setTestInput({});
            CHECK(topY < 208 - 48, "p-meter: flapping keeps him up (above 3 tiles)");
            v.newLevel("no flight");
            v.startPlaytest(40, 208);
            v.setTestInput({}); v.tick();
            v.giveForm(powerup::Form::Raccoon);
            v.setTestInput(runJump);
            v.tick();
            v.tick();
            v.setTestInput({});
            CHECK(!v.flying(), "p-meter: an empty meter gives a plain jump, no flight");
        }

        // 16. Spin jump (card SpinJump 0x2): Up + Jump from the ground -> state 0x1b (vy -4.0, "JumpSpin"), ends on landing; the
        // card off gives a plain jump.
        {
            v.newLevel("spin");
            v.levelData()["AbilityFlag"] = 0x2;  // the card (a stage without the key has none since Beta 6, as the originals)
            v.startPlaytest(60, 208);
            v.applyAbilities();
            v.setTestInput({}); v.tick();
            PlayerInput spinBtn;
            spinBtn.spin = true;
            v.setTestInput(spinBtn);
            v.tick();
            v.tick();
            CHECK(v.playerForTests().spinJump(), "spin jump: Spin button starts a spin jump (state 0x1b)");
            v.setTestInput({});
            for (int i = 0; i < 120; ++i) v.tick();
            CHECK(!v.playerForTests().spinJump() && v.playerForTests().onGround(), "spin jump: it ends when he lands");
            v.newLevel("spin off");
            v.levelData()["AbilityFlag"] = 0;
            v.startPlaytest(60, 208);
            v.setTestInput({}); v.tick();
            v.applyAbilities();
            v.setTestInput(spinBtn);
            v.tick();
            v.tick();
            v.setTestInput({});
            CHECK(!v.playerForTests().spinJump(), "spin jump: with the card off Spin does not spin jump");
            // Options > Spin-jump key "Up + Jump" (Demo 2.1 SpinJumpKeyType 1): Up held as Jump is pressed spins; a Trampoline
            // launch with Up held (no new Jump press) stays the full launch, not a -4.0 spin (review of b65-ui-b11).
            {
                v.setSpinKeyTypes(1, 0);
                v.newLevel("spin up+jump");
                v.levelData()["AbilityFlag"] = 0x2;
                v.startPlaytest(60, 208);
                v.applyAbilities();
                v.setTestInput({}); v.tick();
                PlayerInput upJump;
                upJump.up = true;
                upJump.jump = true;
                v.setTestInput(upJump);
                v.tick();
                v.tick();
                CHECK(v.playerForTests().spinJump(), "Spin-jump key Up + Jump: Up held as Jump is pressed starts a spin jump");
                v.setTestInput({});
                for (int i = 0; i < 120; ++i) v.tick();
                v.newLevel("spring up held");
                v.levelData()["AbilityFlag"] = 0x2;
                v.levelData()["EventObject"] = nlohmann::json::array({{{"Type", 6008}, {"X", 200.0}, {"Y", 208.0}}});
                v.objectsChanged();
                v.startPlaytest(200, 100);
                v.applyAbilities();
                PlayerInput upOnly;
                upOnly.up = true;
                v.setTestInput(upOnly);
                float minY = 1e9f;
                bool spun = false;
                for (int i = 0; i < 200; ++i) {
                    v.tick();
                    spun = spun || v.playerForTests().spinJump();
                    if (i > 40) minY = std::fmin(minY, v.playerY());
                }
                v.setTestInput({});
                CHECK(!spun, "Spin-jump key Up + Jump: a Trampoline launch with Up held is not a spin jump");
                CHECK(minY < 176 - 60, "...and the launch keeps its full height (about 7.4 high)");
                v.setSpinKeyTypes(0, 0);
            }
            // Spin stomp = the Yoshi stomp (attack kind 4): a Goomba is finished outright (gone, not squashed); a Spiny is
            // bounced off unhurt.
            for (const int type : {3001, 3018}) {  // Goomba, Spiny
                v.newLevel(type == 3001 ? "spin goomba" : "spin spiny");
                put(v, "Enemy", {{"Type", type}, {"X", 100.0}, {"Y", 208.0}});
                v.levelData()["AbilityFlag"] = 0x2;  // card SpinJump (a stage without the key has none)
                v.startPlaytest(60, 208);
                v.applyAbilities();
                v.setTestInput({}); v.tick();
                PlayerInput spinR = spinBtn;
                spinR.right = true;
                v.setTestInput(spinR);
                bool dead = false;
                for (int i = 0; i < 90; ++i) { v.tick(); dead |= v.dyingTicksForTests() > 0; }
                v.setTestInput({});
                const Enemy* e = enemyOfType(v, type);
                if (type == 3001)
                    CHECK(!dead && e && e->state() == Enemy::State::Gone, "spin jump: a spin stomp finishes a Goomba outright (YoshiStomp, kind 4 [C])");
                else
                    CHECK(!dead && e && e->state() != Enemy::State::Gone, "spin jump: a spin onto a Spiny bounces off unhurt (YoshiStompImmune [C])");
            }
        }

        // GH-54: the two cards share a button. A second press cannot interrupt a spin jump.
        {
            v.newLevel("spin jump with air spin");
            v.levelData()["AbilityFlag"] = 0x402;
            v.levelData()["MVRAirSpins"] = 3;
            v.startPlaytest(60, 208);
            v.applyAbilities();
            v.setTestInput({}); v.tick();
            PlayerInput spin;
            spin.spin = true;
            v.setTestInput(spin); v.tick();
            v.setTestInput({});
            for (int i = 0; i < 5; ++i) v.tick();
            CHECK(v.playerForTests().spinJump() && !v.playerForTests().onGround(), "spin jump with both cards is airborne");
            v.setTestInput(spin); v.tick();
            CHECK(v.playerForTests().spinJump() && !v.playerForTests().airSpinning(),
                  "a second Spin press during a spin jump cannot start an air spin");
            shot(r, target, v, shots, "spin_jump_second_press");
            v.setTestInput({});
        }

        // 17. Air spin (card AirSpin 0x400): a fresh Spin in mid-air gives a small hop (vy -0.5), once per air time.
        {
            v.newLevel("air spin");
            v.levelData()["AbilityFlag"] = 0x400;
            v.startPlaytest(60, 208);
            v.setTestInput({}); v.tick();
            v.applyAbilities();
            PlayerInput jump;
            jump.jump = true;
            v.setTestInput(jump);
            for (int i = 0; i < 20; ++i) v.tick();  // up, then on the way down
            v.setTestInput({});
            for (int i = 0; i < 6 && v.playerForTests().vy() < 0.5f; ++i) v.tick();  // falling
            PlayerInput spinBtn;
            spinBtn.spin = true;
            v.setTestInput(spinBtn);
            v.tick();
            const float vyAfter = v.playerForTests().vy();
            // the float holds vy -0.5 for 13 ticks (Player::kAirSpinFloatTicks): press again once it has ended
            v.setTestInput({});
            for (int i = 0; i < Player::kAirSpinTicks + 2; ++i) v.tick();
            const float vyBefore2 = v.playerForTests().vy();
            v.setTestInput(spinBtn);
            v.tick();
            const float vySecond = v.playerForTests().vy();
            v.setTestInput({});
            CHECK(vyAfter < 0.0f && vyAfter > -1.0f, "air spin: a mid-air Spin gives a small hop (vy -0.5, state 0x11)");
            CHECK(vyBefore2 > 0.0f && vySecond >= vyBefore2, "air spin: only once per air time");
        }

        for (int limit : {2, 3}) {
            v.newLevel("repeat air spin");
            auto& raw = v.levelData();
            raw["AbilityFlag"] = 0x400;
            raw["MVRAirSpins"] = "3";
            CHECK(v.airSpinLimit() == 1, "GH-54: invalid air spin data keeps the original limit");
            raw["MVRAirSpins"] = 4;
            CHECK(v.airSpinLimit() == 1, "GH-54: out-of-range limits cannot give endless spins");
            raw["MVRAirSpins"] = limit;
            v.startPlaytest(120, 60);
            v.applyAbilities();
            PlayerInput spin;
            spin.spin = true;
            v.setTestInput({}); v.tick();
            for (int i = 0; i < limit; ++i) {
                v.setTestInput(spin); v.tick();
                CHECK(v.playerForTests().airSpinning(), "GH-54: fresh press starts an available twirl");
                if (i == 1 && limit == 2) {
                    shot(r, target, v, shots, "gh54_second_twirl");
                    v.setReduceMotion(true);
                    shot(r, target, v, shots, "gh54_reduced_motion");
                    v.setReduceMotion(false);
                }
                v.setTestInput({}); v.tick();
                v.setTestInput(spin); v.tick();
                v.setTestInput({});
                for (int t = 2; t < Player::kAirSpinTicks; ++t) v.tick();
                CHECK(!v.playerForTests().airSpinning(), "GH-54: early presses cannot prolong a twirl");
            }
            v.setTestInput(spin); v.tick();
            CHECK(!v.playerForTests().airSpinning() && !v.playerForTests().onGround(), "GH-54: airborne spin cap enforced");
            v.setTestInput({});
            for (int t = 0; t < 120 && !v.playerForTests().onGround(); ++t) v.tick();
            PlayerInput jump;
            jump.jump = true;
            v.setTestInput(jump); v.tick();
            v.setTestInput(spin); v.tick();
            CHECK(v.playerForTests().airSpinning(), "GH-54: landing restores twirls");
            v.setTestInput({});
        }

        // 18. Ground pound (card GroundPound 0x200): Down in the air stops him (vx 0) and drops him fast (up to 5.0); he lands.
        {
            v.newLevel("pound");
            v.levelData()["AbilityFlag"] = 0x200;
            v.startPlaytest(60, 208);
            v.setTestInput({}); v.tick();
            v.applyAbilities();
            PlayerInput jr;
            jr.jump = jr.right = true;
            v.setTestInput(jr);
            for (int i = 0; i < 20; ++i) v.tick();
            PlayerInput down;
            down.down = true;
            v.setTestInput(down);
            v.tick();
            CHECK(v.pounding() && v.playerForTests().vx() == 0.0f && std::fabs(v.playerForTests().vy() + 0.5f) < 1e-4f,
                  "ground pound: Down in the air starts it, vx 0, vy -0.5 (state 0xe, FUN_005d2b50 [C])");
            // Demo 2.1 traced with the default gravity 0.33 (E:/mvr_tmp/gameplay/orig_pound_*.csv): +0.165 a tick for 8 ticks (the
            // flip, almost in place), then +0.825 a tick up to 5.0; Right held does nothing.
            PlayerInput dr;
            dr.right = true;
            v.setTestInput(dr);
            const float x0 = v.playerForTests().x();
            std::vector<float> vys;
            for (int i = 0; i < 60 && v.pounding(); ++i) {
                v.tick();
                if (v.pounding()) vys.push_back(v.playerForTests().vy());
                if (i == 3 || i == 7 || i == 10) shot(r, target, v, shots, "b6_pound_air_t" + std::to_string(i + 1));  // the flip, then the drop
            }
            shot(r, target, v, shots, "b6_pound_landed");
            bool slow = vys.size() > 10, fast = true;
            for (size_t i = 0; slow && i < 8; ++i) slow = std::fabs(vys[i] - (-0.5f + 0.165f * static_cast<float>(i + 1))) < 1e-3f;
            for (size_t i = 8; i < vys.size(); ++i) fast = fast && std::fabs(vys[i] - std::min(vys[i - 1] + 0.825f, 5.0f)) < 1e-3f;
            const float maxVy = vys.empty() ? 0.0f : *std::max_element(vys.begin(), vys.end());
            CHECK(slow && fast && maxVy == 5.0f, "ground pound: vy +0.165 a tick for 8 ticks, then +0.825, at most 5.0 (FUN_005dbfa0 x g 0.33 [C, T])");
            CHECK(!v.pounding() && v.playerForTests().onGround() && v.poundStalled() && v.playerForTests().x() == x0,
                  "ground pound: lands straight down (Right ignored) into the landing stall (state 0xf)");
            // Landing stall GroundPoundDelay: 13 ticks with no movement, Right still held; then he walks.
            int stall = 0;
            while (v.poundStalled() && stall < 40) { v.tick(); ++stall; if (stall == 8) shot(r, target, v, shots, "b6_pound_stall_t8"); }
            const float xStall = v.playerForTests().x();
            for (int i = 0; i < 10; ++i) v.tick();
            v.setTestInput({});
            CHECK(stall == 14 && xStall == x0 && v.playerForTests().x() > x0 + 2.0f,
                  "ground pound: 13-tick landing stall (FUN_005dc4a0 age > 12), no movement, then he walks again");
        }

        // 18b. #69: a pound by big Mario goes through a stack of two bricks and lands on what is solid (ours; 2.1 stops at one block).
        {
            v.newLevel("pound stack");
            v.levelData()["AbilityFlag"] = 0x200;
            v.startPlaytest(60, 208);
            v.setTestInput({}); v.tick();
            v.applyAbilities();
            v.giveBig();
            for (int tx = 0; tx < 20; ++tx) { v.setTileForTests(tx, 13, 1); v.setTileForTests(tx, 14, 1); }
            PlayerInput jr;
            jr.jump = jr.right = true;
            v.setTestInput(jr);
            for (int i = 0; i < 20; ++i) v.tick();
            PlayerInput down;
            down.down = true;
            v.setTestInput(down);
            for (int i = 0; i < 120 && !(v.playerForTests().onGround() && !v.pounding()); ++i) { v.tick(); down.down = false; v.setTestInput(down); }
            CHECK(v.displayTileForTests(3, 13) == 0 || v.displayTileForTests(5, 13) == 0, "pound stack: the upper brick row broke");
            int broken14 = 0;
            for (int tx = 0; tx < 20; ++tx) broken14 += v.displayTileForTests(tx, 14) == 0 ? 1 : 0;
            CHECK(broken14 > 0, "pound stack: one pound broke the second brick row too (goes through the whole stack, #69)");
            CHECK(std::fabs(v.playerForTests().y() - 240.0f) < 1.5f, "pound stack: he ends on the solid ground under the stack");
        }
        // 18c. #72: bumping a brick from below collects a coin lying on it.
        {
            v.newLevel("bump coin");
            v.startPlaytest(60, 208);
            v.setTestInput({}); v.tick();
            v.setTileForTests(10, 11, 1);
            v.addPlacedCoinForTests(10, 10);
            const int c0 = v.coins(), s0 = v.score();
            const float y0 = v.items().back().y();
            shot(r, target, v, shots, "coin_resting");
            v.hitBlockForTests(10, 11);
            CHECK(v.coins() == c0 + 1 && v.score() == s0 + 200, "bump: collect a resting coin once (#72)");
            CHECK(!v.items().empty() && v.items().back().popping(), "bump: coin enters its non-collectable jump");
            v.hitBlockForTests(10, 11);
            for (int k = 0; k < 6; ++k) v.tick();
            CHECK(!v.items().empty() && v.items().back().y() < y0, "bump: coin rises from its original position");
            shot(r, target, v, shots, "coin_rising");
            for (int k = 0; k < 60; ++k) v.tick();
            CHECK(v.items().empty() || v.items().back().state() == Item::State::Gone, "bump: jumping coin expires");
            CHECK(v.coins() == c0 + 1 && v.score() == s0 + 200, "bump: second bump does not award another coin");
        }
        // 18d. A coin one empty tile above the brick is not touching it: the bump leaves it.
        {
            v.newLevel("bump coin gap");
            v.startPlaytest(60, 208);
            v.setTestInput({}); v.tick();
            v.setTileForTests(10, 11, 1);
            v.addPlacedCoinForTests(10, 9);
            shot(r, target, v, shots, "coin_gap_before");
            const int c0 = v.coins();
            v.hitBlockForTests(10, 11);
            CHECK(v.coins() == c0, "bump: a coin one empty tile above the block is not collected");
            shot(r, target, v, shots, "coin_gap_after");
        }

        // 19. Item box (card ItemBox 0x20): a Fire Flower taken by big Mario stores a Mushroom; a second Mushroom does not replace
        // it; Item drops it from the top of the view and empties the box.
        {
            v.newLevel("item box");
            v.levelData()["AbilityFlag"] = 0x20;
            v.startPlaytest(60, 208);
            v.setTestInput({}); v.tick();
            v.applyAbilities();
            v.giveBig();
            v.addPreviewItem(Item::Kind::FireFlower, 3, 12, 0);
            for (int i = 0; i < 90 && v.reserveItem() < 0; ++i) v.tick();
            CHECK(v.reserveItem() == 2002, "item box: big Mario taking a Fire Flower stores a Mushroom (FUN_005b5e60 [C])");
            for (int i = 0; i < 80; ++i) v.tick();  // the Fire Flower's shape change (GameStateShapeChange) freezes play for 60 ticks
            const size_t items0 = v.items().size();
            PlayerInput item;
            item.item = true;
            v.setTestInput(item);
            v.tick();
            v.setTestInput({});
            CHECK(v.reserveItem() < 0 && v.items().size() == items0 + 1, "item box: Item drops the stored item and empties the box");
            v.newLevel("item box off");
            v.levelData()["AbilityFlag"] = 0;
            v.startPlaytest(60, 208);
            v.applyAbilities();
            v.giveBig();
            v.addPreviewItem(Item::Kind::FireFlower, 3, 12, 0);
            for (int i = 0; i < 90; ++i) v.tick();
            CHECK(v.reserveItem() < 0, "item box: with the card off nothing is stored");
        }

        // 20. Super jump (card SuperJump 0x2000): a jump after crouching 60+ ticks starts 1.0 faster (Demo l.348709 [C]).
        {
            auto jumpVy = [&](int crouchTicks) {
                v.newLevel("super jump");
                v.levelData()["AbilityFlag"] = 0x2000;
                v.startPlaytest(60, 208);
                v.applyAbilities();
                PlayerInput down;
                down.down = true;
                v.setTestInput(down);
                for (int i = 0; i < crouchTicks; ++i) v.tick();
                PlayerInput dj = down;
                dj.jump = true;
                v.setTestInput(dj);
                float vy = 0;
                for (int i = 0; i < 4 && vy >= 0; ++i) { v.tick(); vy = v.playerForTests().vy(); }
                v.setTestInput({});
                return vy;
            };
            const float shortCrouch = jumpVy(10), longCrouch = jumpVy(80);
            CHECK(longCrouch < shortCrouch - 0.9f, "super jump: a jump after 60+ ticks crouched starts 1.0 faster");
        }

        // 20b. Double / Triple / Long jump cards (Revival, SM64-style; 0x8000 / 0x20000 / 0x10000, off = plain jumps).
        {
            auto chain = [&](int flags, float out[3]) {
                v.newLevel("jump chain");
                v.levelData()["AbilityFlag"] = flags;
                v.startPlaytest(60, 208);
                v.applyAbilities();
                v.setTestInput({}); v.tick();
                PlayerInput run;
                run.right = run.run = true;
                v.setTestInput(run);
                for (int i = 0; i < 40; ++i) v.tick();  // up to speed
                for (int k = 0; k < 3; ++k) {
                    PlayerInput j = run;
                    j.jump = true;
                    v.setTestInput(j);
                    float vy = 0;
                    for (int i = 0; i < 4 && vy >= 0; ++i) { v.tick(); vy = v.playerForTests().vy(); }
                    out[k] = vy;
                    v.setTestInput(run);  // let go, keep running, land
                    for (int i = 0; i < 90 && !(v.playerForTests().onGround() && i > 3); ++i) v.tick();
                }
                v.setTestInput({});
            };
            float plain[3], full[3];
            chain(0, plain);
            chain(0x8000 | 0x20000, full);
            CHECK(std::fabs(plain[0] - plain[1]) < 0.3f && std::fabs(plain[1] - plain[2]) < 0.3f, "jump chain: cards off = three equal jumps");
            CHECK(full[1] < full[0] - 0.5f, "double jump: the 2nd jump in a row starts higher");
            CHECK(full[2] < full[1] - 0.5f, "triple jump: the 3rd jump in a row is the highest");
            auto longJ = [&](int flags) {
                v.newLevel("long jump");
                v.levelData()["AbilityFlag"] = flags;
                v.startPlaytest(60, 208);
                v.applyAbilities();
                v.setTestInput({}); v.tick();
                PlayerInput run;
                run.right = run.run = true;
                v.setTestInput(run);
                for (int i = 0; i < 40; ++i) v.tick();
                PlayerInput lj = run;
                lj.down = lj.jump = true;
                v.setTestInput(lj);
                float vy = 0;
                for (int i = 0; i < 4 && vy >= 0; ++i) { v.tick(); vy = v.playerForTests().vy(); }
                v.setTestInput({});
                return std::make_pair(v.playerForTests().vx(), vy);
            };
            const auto lon = longJ(0x10000), loff = longJ(0);
            CHECK(lon.first > loff.first + 0.3f && lon.second > loff.second + 0.5f, "long jump: crouch + jump while running = faster and lower");
        }

        // 21. Items from shells (card GetItemByShell 0x80): a kicked shell sliding through a coin gives Mario the coin.
        {
            for (const int flags : {0x80, 0}) {
                v.newLevel("shell coin");
                v.levelData()["AbilityFlag"] = flags;
                put(v, "Enemy", {{"Type", 3002}, {"X", 100.0}, {"Y", 208.0}});
                v.startPlaytest(60, 208);
                v.applyAbilities();
                v.testMakeShell(0);
                v.testPlaceItem(Item::Kind::Coin, 15, 12, 2023);  // a still coin in the shell's path, far from Mario
                const int coins0 = v.coins();
                PlayerInput right;
                right.right = true;
                v.setTestInput(right);  // walk into the resting shell: a side touch kicks it (card 0x1 is off here)
                for (int i = 0; i < 80; ++i) v.tick();
                v.setTestInput({});
                if (flags) CHECK(v.coins() > coins0, "items from shells: a kicked shell through a coin gives it to Mario (FUN_005b7830 [C])");
                else CHECK(v.coins() == coins0, "items from shells: with the card off the shell passes the coin");
            }
        }

        // 21b. A kicked shell hits the block it slides into (Anthony's SMB3 rule; the original only bounces, Turtle.c [C]):
        // an empty brick breaks even with small Mario, a coin brick gives Mario the coin and turns used, an item brick
        // pops its item and turns used, a ? block pops its item; plain ground only bounces the shell.
        {
            struct Case { uint16_t tile; int content; const char* what; };
            const Case cases[] = {{1, 0, "empty brick"}, {1, 2001, "coin brick"}, {1, 2002, "item brick"}, {2, 2002, "? block"}, {0, 0, "ground"}};
            for (const Case& c : cases) {
                v.newLevel("shell block");
                put(v, "Enemy", {{"Type", 3002}, {"X", 100.0}, {"Y", 208.0}});
                const int bx = 15, by = 12;  // the shell's row (feet 208 -> body 192..208)
                v.editTile(bx, by, c.tile ? c.tile : 0x79);  // 0x79: a ground tile, a plain wall
                if (c.content) put(v, "Item", {{"Index", by * v.level().widthTiles + bx}, {"Type", c.content}});
                v.startPlaytest(60, 208);
                v.setTestInput({}); v.tick();
                v.testMakeShell(0);
                const int coins0 = v.coins();
                const size_t items0 = v.items().size();
                PlayerInput right;
                right.right = true;
                v.setTestInput(right);  // walk into the resting shell: a side touch kicks it toward the block
                // Mario starts 40 px away: walk until the shell slides (4 ticks never reached it), then let go.
                bool kicked = false;
                for (int i = 0; i < 80 && !kicked; ++i) {
                    v.tick();
                    kicked = !v.enemies().empty() && v.enemies()[0].state() == Enemy::State::ShellSliding;
                }
                v.setTestInput({});
                CHECK(kicked, (std::string("shell vs block: Mario kicks the shell (") + c.what + ")").c_str());
                for (int i = 0; i < 60; ++i) v.tick();
                const uint16_t after = v.level().tileAt(bx, by);
                const std::string m = std::string("shell vs block: ") + c.what;
                if (c.content == 0 && c.tile == 1) CHECK(after == 0, (m + " breaks (small Mario)").c_str());
                if (c.content == 2001) CHECK(after == 5 && v.coins() == coins0 + 1, (m + ": one coin for Mario, then the used block").c_str());
                if (c.content == 2002) CHECK(after == 5 && v.items().size() > items0, (m + ": the item pops out, then the used block").c_str());
                if (c.tile == 0) CHECK(after == 0x79, (m + ": the shell only bounces").c_str());
            }
        }

        // A Revival rotor is independent of the big flag and standard wing AI.
        for (int id : {3001, 3043, 3002, 3009, 3004, 3005, 3017, 3018}) {
            v.newLevel("propeller walker");
            put(v, "Enemy", {{"Type", id}, {"X", 192.0}, {"Y", 208.0}, {"MVRPropeller", true}});
            v.startPlaytest(30, 208);
            v.setTestInput({});
            for (int i = 0; i < 72; ++i) v.tick();
            CHECK(!v.enemies().empty() && v.enemies()[0].propeller() &&
                  v.enemies()[0].y() < 180 && !v.enemies()[0].winged(), "Propeller walker lifts off");
            if (!v.enemies().empty()) {
                auto enemy = v.enemies()[0];
                if (enemy.stompable()) {
                    enemy.stomp(30);
                    CHECK(!enemy.propeller() && enemy.state() == Enemy::State::Walk, "First stomp removes the rotor");
                }
            }
        }
        {
            Enemy flyer(Enemy::Kind::Goomba, 120, 208);
            flyer.setType(3001);
            flyer.setPropeller(true);
            flyer.activate(50);
            bool clear = true;
            for (int i = 0; i < 360; ++i) {
                flyer.tick([](int x, int y) { return x == 4 || x == 12 || y == 10 || y == 13
                                                       ? TileCollision::Solid : TileCollision::None; }, 0.33f);
                clear &= flyer.y() - flyer.height() >= 176 && flyer.y() <= 208 &&
                         flyer.x() - flyer.halfWidth() >= 80 && flyer.x() + flyer.halfWidth() <= 192;
            }
            CHECK(clear, "Propeller patrol respects walls, ceilings and floors");
        }
        // HeXX: a Penguin hop must fit between ice and spikes, then give control back.
        {
            v.newLevel("Penguin hop");
            for (int x = 2; x < 24; ++x) v.editTile(x, 13, 120);
            v.startPlaytest(80, 208);
            v.setTestInput({}); v.tick();
            v.giveForm(powerup::Form::Penguin);
            PlayerInput slide;
            slide.right = slide.down = slide.run = true;
            v.setTestInput(slide);
            for (int i = 0; i < 12; ++i) v.tick();
            slide.jump = true;
            v.setTestInput(slide);
            for (int i = 0; i < 12; ++i) v.tick();
            CHECK(!v.player().onGround() && v.playerY() < 180 && v.player().height() <= 16 &&
                  v.player().vx() > 3, "Penguin keeps a low, fast slide through a jump");
            PlayerInput brake;
            brake.left = true;
            v.setTestInput(brake);
            for (int i = 0; i < 5; ++i) v.tick();
            CHECK(v.player().height() > 16 && v.player().vx() < 3.3f, "Penguin release ends the forced slide");
        }

        {
            v.newLevel("Penguin tunnel");
            for (int x = 5; x < 15; ++x) {
                v.editTile(x, 11, 66);
                v.editTile(x, 13, 120);
            }
            v.editTile(9, 12, 1);
            v.editTile(10, 12, 1);
            v.editTile(14, 12, 6);
            v.startPlaytest(48, 208);
            v.setTestInput({}); v.tick();
            v.giveForm(powerup::Form::Penguin);
            PlayerInput slide;
            slide.down = slide.right = slide.run = true;
            v.setTestInput(slide);
            for (int i = 0; i < 70; ++i) v.tick();
            CHECK(v.playerX() > 200 && v.playerX() < 224 && v.level().tileAt(14, 12) == 6 &&
                  !v.level().tileAt(9, 12) && !v.level().tileAt(10, 12),
                  "Penguin clears ordinary bricks under spikes and stops at a hard wall");
        }

        {
            PlayerInput slide;
            slide.down = slide.run = slide.right = true;
            v.newLevel("Penguin switch");
            for (int x = 2; x < 14; ++x) v.editTile(x, 13, 120);
            v.editTile(9, 12, 176);
            v.editTile(12, 12, 183);
            v.startPlaytest(48, 208);
            v.setTestInput({}); v.tick();
            v.giveForm(powerup::Form::Penguin);
            v.setTestInput(slide);
            for (int i = 0; i < 65; ++i) v.tick();
            CHECK(v.level().tileAt(12, 12) == 182, "Sliding into a switch triggers one swap even if held");
        }
        {
            v.newLevel("Penguin glide");
            for (int x = 2; x < 20; ++x)
                for (int y = 3; y < 13; ++y) v.editTile(x, y, 85);
            v.startPlaytest(80, 112);
            v.giveForm(powerup::Form::Penguin);
            v.setTestInput({});
            for (int i = 0; i < 3; ++i) v.tick();
            const float depth = v.playerY();
            PlayerInput glide;
            glide.down = glide.right = glide.run = true;
            v.setTestInput(glide);
            for (int i = 0; i < 40; ++i) v.tick();
            CHECK(v.player().swimming() && v.player().height() <= 16 && v.playerX() > 90 &&
                  std::fabs(v.playerY() - depth) < 0.1f, "Penguin glides level through submerged passages");
            glide.jump = true;
            v.setTestInput(glide);
            for (int i = 0; i < 5; ++i) v.tick();
            CHECK(v.playerY() < depth, "Swimming jump leaves the glide");
        }

        // Classic 3-3: throw a carried shell into a two-deep wall with a solid lintel.
        for (bool giant : {false, true}) {
            v.newLevel("shell tunnel");
            v.levelData()["AbilityFlag"] = 4097;
            v.applySettings();
            put(v, "Enemy", {{"Type", 3004}, {"PowerUp", giant}, {"X", 100.0}, {"Y", 208.0}});
            for (int x : {11, 12}) {
                v.editTile(x, 10, 121);
                for (int y : {11, 12}) v.editTile(x, y, 6);
            }
            v.startPlaytest(60, 208);
            v.setTestInput({}); v.tick();
            v.testMakeShell(0);
            PlayerInput grab;
            grab.run = grab.right = true;
            v.setTestInput(grab);
            for (int i = 0; i < 80 && !v.holding(); ++i) v.tick();
            CHECK(v.holding(), "Classic 3-3: pick up the Koopa shell");
            v.setTestInput({});
            for (int i = 0; i < 42; ++i) v.tick();
            bool intact = true;
            for (int x : {11, 12}) {
                intact &= v.level().tileAt(x, 10) == 121;
                for (int y : {11, 12}) intact &= v.level().tileAt(x, y) == (giant ? 0 : 6);
            }
            CHECK(intact, giant ? "Giant shell clears both columns and leaves the ceiling" :
                                  "Normal shell still bounces off hard bricks");
        }

        {
            v.newLevel("door from vine");
            put(v, "EventObject", {{"Type", 6019}, {"X", 104.0}, {"Y", 224.0}, {"Length", 6}});
            for (double x : {104.0, 264.0})
                put(v, "EventObject", {{"Type", 6023}, {"Locked", true}, {"X", x}, {"Y", 176.0}});
            v.startPlaytest(104, 208);
            v.giveKeys(1);
            PlayerInput up;
            up.up = true;
            v.setTestInput(up);
            for (int i = 0; i < 44; ++i) v.tick();
            v.setTestInput({}); v.tick();
            v.setTestInput(up); v.tick();
            v.setTestInput({});
            for (int i = 0; i < 8; ++i) v.tick();
            CHECK(v.keyCount() == 0 && v.playerX() > 250, "Door releases the entrance vine after travel");
        }

        {
            v.newLevel("End pipe");
            put(v, "MapObject", {{"Type", 1001}, {"X", 6}, {"Y", 8}, {"Direction", 4}, {"PipeType", 5}});
            v.levelData()["NextStageName"] = "NextRoom";
            v.startPlaytest(112, 208);
            v.setStopAtGoal(true);
            v.setTestInput({}); v.tick();
            PlayerInput enter;
            enter.up = enter.jump = true;
            v.setTestInput(enter);
            LevelViewer::Event result = LevelViewer::Event::None;
            for (int i = 0; i < 1200 && result == LevelViewer::Event::None; ++i) {
                v.tick();
                result = v.takeEvent();
            }
            CHECK(result == LevelViewer::Event::Cleared && v.clearedNext() == "NextRoom",
                  "Jumping up into an End pipe clears the level and preserves pack progression");
            v.setStopAtGoal(false);
        }

        // GH-54: a stationary player looks up using the active style's own sheet.
        int upCases = 0;
        for (const std::string style : {"SMB", "SMB2", "SMB3", "SMW", "NSMBU"}) {
            v.newLevel("look up");
            v.levelData()["GameTheme"] = style;
            v.applySettings();
            v.startPlaytest(128, 208);
            v.setTestInput({});
            for (int i = 0; i < 8; ++i) v.tick();
            const auto idle = v.marioPose();
            if (idle.anim != "Idle" || idle.frame < 0) continue;  // optional style data
            ++upCases;
            shot(r, target, v, shots, "gh54_idle_" + style);
            PlayerInput up;
            up.up = true;
            v.setTestInput(up);
            for (int i = 0; i < 20; ++i) v.tick();
            const auto looking = v.marioPose();
            CHECK(looking.frame >= 0 && (looking.anim == "LookUp" || looking.anim == "Idle"),
                  "GH-54: actual style always retains a visible standing pose");
            std::printf("GH-54 %s: %s %d -> %s %d\n", style.c_str(), idle.anim.c_str(), idle.frame, looking.anim.c_str(), looking.frame);
            shot(r, target, v, shots, "gh54_up_" + style);
            SpriteSheet sample;
            sample.frames.resize(2);
            CHECK(v.playerAnimName(sample) == "Idle", "GH-54: a missing look-up animation preserves Idle");
            sample.animations["LookUp"].frames.clear();
            CHECK(v.playerAnimName(sample) == "Idle", "GH-54: an empty look-up animation preserves Idle");
            sample.animations["LookUp"].frames = {1, 99};
            CHECK(v.playerAnimName(sample) == "Idle", "GH-54: an invalid look-up frame never hides the player");
            sample.animations["LookUp"].frames = {1};
            CHECK(v.playerAnimName(sample) == "LookUp", "GH-54: holding Up uses a valid look-up animation");
            v.setTestInput({});
            v.tick();
            CHECK(v.marioPose().anim == "Idle", "GH-54: releasing Up restores Idle");
            up.right = true;
            v.setTestInput(up);
            for (int i = 0; i < 8; ++i) v.tick();
            CHECK(v.playerX() > 128 && v.playerAnimName(sample) != "LookUp", "GH-54: movement has priority over looking up");
            up.jump = true;
            v.setTestInput(up);
            for (int i = 0; i < 3; ++i) v.tick();
            CHECK(!v.player().onGround() && v.playerAnimName(sample) != "LookUp", "GH-54: jump has priority over looking up");
            v.setTestInput({});
        }

        CHECK(upCases > 0, "GH-54: exercised the player pose in a loaded style");

        // GH-34: sustained input against a one-way wall should give a single
        // visual bump, without moving the blocking face or losing ground contact.
        for (int dir : {0, 2}) {
            v.newLevel("one-way wall feedback");
            put(v, "EventObject", {{"Type", 6025}, {"X", 160.0}, {"Y", 208.0}, {"Direction", dir}});
            v.startPlaytest(96, 208);
            v.setTestInput(right);
            int hits = 0;
            bool moved = false;
            for (int i = 0; i < 100; ++i) {
                v.tick();
                if (v.platforms().oneWayWalls.empty()) break;
                const auto& wall = v.platforms().oneWayWalls.front();
                if (wall.bumpX() && !moved) {
                    ++hits;
                    shot(r, target, v, shots, "gh34_impact");
                    v.setReduceMotion(true);
                    shot(r, target, v, shots, "gh34_reduced");
                    v.setReduceMotion(false);
                }
                moved = wall.bumpX() != 0;
            }
            CHECK(v.platforms().oneWayWalls.size() == 1, "GH-34: the test level spawns the one-way wall");
            if (dir == 2) {
                CHECK(hits == 1 && !moved && v.player().onGround() &&
                      std::fabs(v.playerX() + v.player().halfWidth() - 144) < 0.01f,
                      "GH-34: leaning on a wall gives one bump and keeps feet grounded");
                shot(r, target, v, shots, "gh34_settled");
            } else CHECK(!hits && v.playerX() > 184, "GH-34: passing with the arrow leaves the wall still");
            v.setTestInput({});
        }

        v.newLevel("one-way floor");
        put(v, "EventObject", {{"Type", 6025}, {"X", 160.0}, {"Y", 176.0}, {"Direction", 3}});
        v.startPlaytest(160, 100);
        int landings = 0, offsetFrames = 0;
        bool displaced = false, supported = true;
        for (int i = 0; i < 120; ++i) {
            v.tick();
            if (v.platforms().oneWayWalls.empty()) break;
            const auto& wall = v.platforms().oneWayWalls.front();
            if (wall.bumpY()) {
                ++offsetFrames;
                if (!displaced) ++landings;
            }
            displaced = wall.bumpY() != 0;
            if (landings) supported &= v.player().onGround() && v.player().vy() == 0;
        }
        CHECK(landings == 1 && offsetFrames == 6 && std::fabs(v.playerY() - 144) < 0.01f,
              "GH-34: standing on the floor after landing never restarts its six-tick bump");
        CHECK(supported && landings, "GH-34: exact top contact stays grounded on every tick");
        PlayerInput wallJumpInput;
        wallJumpInput.jump = true;
        v.setTestInput(wallJumpInput);
        for (int i = 0; i < 4; ++i) v.tick();
        CHECK(!v.player().onGround() && v.playerY() < 144 && v.player().vy() < 0,
              "GH-34: jumping from rest releases the one-way floor");
        v.setTestInput({});

        // GH-37: a Goomba rebounds from a wall into a walker stored in a
        // different list. Both must reverse before their centres cross.
        for (const int type : {3022, 3025, 3039, 3035}) {
            v.newLevel("mixed walkers");
            for (int y = 10; y <= 12; ++y) v.editTile(6, y, 0x79);
            put(v, "Enemy", {{"Type", 3001}, {"X", 128.0}, {"Y", 208.0}});
            put(v, "Enemy", {{"Type", type}, {"X", 184.0}, {"Y", 208.0}});
            v.startPlaytest(40, 208);
            bool met = false, separated = false, crossed = false;
            for (int i = 0; i < 120; ++i) {
                v.tick();
                const auto* g = enemyOfType(v, 3001);
                if (!g) break;
                auto inspect = [&](const auto& walkers) {
                    if (walkers.empty()) return;
                    const auto& other = walkers.front();
                    const float gap = other.x() - g->x();
                    if (gap < 0) crossed = true;
                    if (gap < 24 && g->vx() > 0 && other.vx() < 0) met = true;
                    if (met && g->vx() < 0 && other.vx() > 0 && gap > 22) separated = true;
                };
                if (type == 3022) inspect(v.batch3().bobombs);
                if (type == 3025) inspect(v.batch1().dryBones);
                if (type == 3039) inspect(v.batch3().wigglers);
                if (type == 3035) inspect(v.batch3().montyMoles);
                if (crossed || separated) {
                    shot(r, target, v, shots, "gh37_pair_" + std::to_string(type));
                    break;
                }
            }
            CHECK(met && separated && !crossed, ("GH-37: mixed walkers separate at a wall, type " + std::to_string(type)).c_str());
        }

        // GH-3 and GH-4: capture the SMW actors in motion. Direction comes from their actual
        // displacement, so the screenshots can be checked independently of the sprite flip code.
        {
            v.newLevel("SMW walk and bounce");
            v.levelData()["GameTheme"] = "SMW";
            v.levelData()["Theme"] = "Overworld";
            v.applySettings();
            for (int tx : {5, 12}) v.editTile(tx, 12, 0x79);
            put(v, "Enemy", {{"Type", 3022}, {"X", 128.0}, {"Y", 208.0}});
            put(v, "Enemy", {{"Type", 3043}, {"X", 240.0}, {"Y", 208.0}});
            v.startPlaytest(40, 208);
            SDL_Texture* icon = nullptr;
            SDL_Rect src{};
            CHECK(v.typeIconFrame(3043, icon, src) && icon && src.w > 0 && src.h > 0, "GH-3: Galoomba has an editor icon");
            // Compare the same patch with and without objects. A missing frame still
            // walks and collides, so position assertions alone miss an invisible enemy.
            auto visibleAt = [&](int x) {
                SDL_Rect area{x - 8, 192, 16, 16};
                uint32_t pixels[2][256]{};
                SDL_SetRenderTarget(r, target);
                bool ok = true;
                for (int i = 0; i < 2; ++i) {
                    v.setHidden(false, i == 0);
                    v.render(1.0);
                    if (SDL_RenderReadPixels(r, &area, SDL_PIXELFORMAT_ARGB8888, pixels[i], 16 * 4) != 0) ok = false;
                }
                SDL_SetRenderTarget(r, nullptr);
                int changed = 0;
                for (int i = 0; i < 256; ++i) changed += pixels[0][i] != pixels[1][i];
                return ok && changed > 16;
            };
            CHECK(visibleAt(128) && visibleAt(240), "GH-3: both SMW enemies are visible in play");
            v.addPreviewItem(Item::Kind::Star, 6, 9, 0);
            bool left = false, right = false, rising = false, fell = false, bounced = false;
            for (int t = 0; t < 100; ++t) {
                const Enemy* g = enemyOfType(v, 3043);
                if (!g || v.batch3().bobombs.empty() || v.items().empty()) break;
                const float gx = g->x(), bx = v.batch3().bobombs.front().x(), y = v.items().front().y();
                v.tick();
                g = enemyOfType(v, 3043);
                if (!g || v.batch3().bobombs.empty() || v.items().empty()) break;
                const float dx = v.batch3().bobombs.front().x() - bx;
                if (dx < 0 && g->x() < gx) left = true;
                if (dx > 0 && g->x() > gx) right = true;
                const float dy = v.items().front().y() - y;
                if (dy < 0) { rising = true; if (fell) bounced = true; }
                if (dy > 0 && rising) fell = true;
                if (!shots.empty() && t % 4 == 3)
                    shot(r, target, v, shots, "gh3_4_smw_" + std::to_string(t + 1));
            }
            CHECK(left && right, "GH-3: SMW Bob-omb and Galoomba walk both directions at walls");
            CHECK(bounced, "GH-4: SMW star rises, falls and rebounds");
        }

        // 21c. Walkers and walls (Anthony, ship 67: "Koopas don't understand walls"). A Goomba / Koopa / Buzzy walking left
        // toward Mario turns at a Solid 1027 area and at a tile wall, and never ends up inside one; on a slope ("\" climbed
        // leftward) it walks up and onto the flat block at the top instead of passing through the slope (before: slope
        // tiles were air to enemies, so it walked through the slope at ground level and turned at the block behind it).
        for (const int type : {3001, 3002, 3017}) {
            const std::string who = type == 3001 ? "Goomba" : type == 3002 ? "Koopa" : "Buzzy";
            for (int wall = 0; wall < 2; ++wall) {
                v.newLevel("enemy wall");
                if (wall == 0) put(v, "MapObject", {{"Type", 1027}, {"X", 6}, {"Y", 10}, {"Width", 3}, {"Height", 3}});  // tiles 6-8, rows 10-12
                else for (int ty = 10; ty <= 12; ++ty) v.editTile(8, ty, 0x79);
                put(v, "Enemy", {{"Type", type}, {"X", 220.0}, {"Y", 208.0}});
                v.startPlaytest(40, 208);
                bool turned = false, inside = false;
                for (int i = 0; i < 240; ++i) {
                    v.tick();
                    const Enemy& e = v.enemies()[0];
                    turned = turned || e.vx() > 0;
                    inside = inside || e.x() - e.halfWidth() < 9 * 16 - 0.5f;
                }
                CHECK(turned && !inside, ("walls: a " + who + " turns at a " + (wall ? "tile wall" : "Solid 1027 area") + " and stays out of it").c_str());
            }
            v.newLevel("enemy slope");
            v.editTile(10, 12, 0x301);  // "\": high on the left
            v.editTile(9, 12, 0x79);
            v.editTile(8, 12, 0x79);
            put(v, "Enemy", {{"Type", type}, {"X", 220.0}, {"Y", 208.0}});
            v.startPlaytest(40, 208);
            bool reached = false;
            float yAtTop = 0;
            for (int i = 0; i < 300 && !reached; ++i) {
                v.tick();
                const Enemy& e = v.enemies()[0];
                if (e.x() < 9 * 16) { reached = true; yAtTop = e.y(); }  // centre over the plateau (it walks off the far side later)
            }
            CHECK(reached && std::fabs(yAtTop - 192) < 1.0f, ("slopes: a " + who + " walks up a slope onto the block at its top (y 192)").c_str());
            if (type == 3002) shot(r, target, v, shots, "enemy_slope");
        }

        // 13. Carrying (card CarryObject 0x1): Run + touch picks a shell up (FUN_004cc650 [C]); letting go of Run kicks it at 3.3,
        // Up throws it up (vy -8.0), Down puts it down; a held shell knocks out an enemy; with the card off a touch just kicks.
        {
            PlayerInput runRight;
            runRight.run = runRight.right = true;
            auto setup = [&](const char* name, bool goomba, bool cardOff) {
                v.newLevel(name);
                put(v, "Enemy", {{"Type", 3002}, {"X", 120.0}, {"Y", 208.0}});
                if (goomba) put(v, "Enemy", {{"Type", 3001}, {"X", 300.0}, {"Y", 208.0}});
                v.levelData()["AbilityFlag"] = cardOff ? 0 : 0x1;  // card CarryObject (a stage without the key has none)
                v.startPlaytest(60, 208);
                v.applyAbilities();
                v.testMakeShell(0);
                v.setTestInput(runRight);
                for (int i = 0; i < 90 && v.heldEnemy() < 0 && v.enemies()[0].state() == Enemy::State::Shell; ++i) v.tick();
                return v.heldEnemy() >= 0;
            };
            CHECK(setup("carry kick", false, false), "carry: Run + touching a resting shell picks it up");
            for (int i = 0; i < 6; ++i) v.tick();
            CHECK(v.heldEnemy() == 0 && v.enemies()[0].held() && std::fabs(v.enemies()[0].x() - v.playerX()) < 20, "carry: the shell stays in his hands");
            shot(r, target, v, shots, "carry_hold");
            v.setTestInput({});
            v.tick();
            CHECK(v.heldEnemy() < 0 && v.enemies()[0].state() == Enemy::State::ShellSliding && std::fabs(v.enemies()[0].vx() - 3.3f) < 0.01f,
                  "carry: letting go of Run kicks it forward at 3.3 (message 0x37 [C])");
            for (int i = 0; i < 3; ++i) v.tick();
            shot(r, target, v, shots, "carry_kick");

            setup("carry up", false, false);
            PlayerInput up;
            up.up = true;
            v.setTestInput(up);
            const float y0 = v.enemies()[0].y();
            v.tick();
            for (int i = 0; i < 4; ++i) v.tick();
            CHECK(v.heldEnemy() < 0 && v.enemies()[0].y() < y0 - 15, "carry: Up + let go throws it up (vy -8.0, message 0x6b [C])");

            setup("carry place", false, false);
            PlayerInput down;
            down.down = true;
            v.setTestInput(down);
            v.tick();
            v.tick();
            CHECK(v.heldEnemy() < 0 && v.enemies()[0].state() == Enemy::State::Shell && v.enemies()[0].vx() == 0.0f,
                  "carry: Down + let go puts it down (message 0x6a [C])");
            v.setTestInput({});

            setup("carry kill", true, false);
            bool killed = false;
            for (int i = 0; i < 240 && !killed; ++i) {
                v.tick();
                killed = knocked(enemyOfType(v, 3001));
            }
            v.setTestInput({});
            CHECK(killed && knocked(&v.enemies()[0]) && v.heldEnemy() < 0, "carry: a held shell knocks out a Goomba and breaks (SMW rule [guess])");

            CHECK(!setup("carry off", false, true) && v.enemies()[0].state() == Enemy::State::ShellSliding,
                  "carry: with the card off the touch kicks the shell, no pickup");
            v.setTestInput({});

            // 13c. Running while carrying (int51 playtest: "holding something and running ... really, really fast"). The original's
            // run max with a held object is the plain run max (the 0.33 "heavy" factor is never on: every object's query returns 0,
            // Demo 0044e200 / 7.8 00432950 [C]), so per style: the carrier's top speed equals the runner's, never above it, and the
            // CarryRun legs turn no faster than the Run legs at the same speed (walk step counter, not one frame a tick [C]).
            for (const char* style : {"SMB", "SMB3", "SMW", "NSMBU"}) {
                auto runFor = [&](bool carry, int& legChanges, std::string& anim) {
                    v.newLevel(carry ? "carry run" : "plain run");
                    v.levelData()["GameTheme"] = style;
                    v.applySettings();
                    if (carry) put(v, "Enemy", {{"Type", 3002}, {"X", 90.0}, {"Y", 208.0}});
                    v.startPlaytest(60, 208);
                    v.applyAbilities();
                    if (carry) v.testMakeShell(0);
                    v.setTestInput(runRight);
                    float maxV = 0;
                    int lastSlot = -1;
                    legChanges = 0;
                    for (int i = 0; i < 240; ++i) {
                        v.tick();
                        maxV = std::max(maxV, v.playerVx());
                        if (i >= 180) {  // flat out
                            const LevelViewer::MarioPose p = v.marioPose();
                            anim = p.anim;
                            if (lastSlot >= 0 && p.slot != lastSlot) ++legChanges;
                            lastSlot = p.slot;
                        }
                    }
                    if (carry && v.heldEnemy() < 0) maxV = -1.0f;  // never picked it up
                    return maxV;
                };
                int legsRun = 0, legsCarry = 0;
                std::string animRun, animCarry;
                const float vRun = runFor(false, legsRun, animRun);
                if (std::string(style) == "SMW") shot(r, target, v, shots, "b6_carry_run_plain");
                const float vCarry = runFor(true, legsCarry, animCarry);
                if (std::string(style) == "SMW") shot(r, target, v, shots, "b6_carry_run_shell");
                std::printf("      carry run %-6s: run max %.3f, carry max %.3f; legs %s %d / %s %d frame changes in 60 ticks\n", style, vRun, vCarry,
                            animRun.c_str(), legsRun, animCarry.c_str(), legsCarry);
                CHECK(vCarry > 0 && std::fabs(vCarry - vRun) < 0.001f,
                      (std::string("carry run: ") + style + " - carrying a shell runs exactly as fast as a plain run (no speed-up, no slow-down) [C]").c_str());
                CHECK(legsCarry <= legsRun + 1 && legsCarry <= 30,
                      (std::string("carry run: ") + style + " - the CarryRun legs turn no faster than the Run legs (was one frame every tick)").c_str());
            }
            v.setTestInput({});

            // 13c2. Where the held shell sits (Beta 6 #18): Demo 2.1 FUN_005e9390 [C], the same anchor for every character -
            // 12 px in front of his centre (either way), 2 px above his feet when small, a quarter of his box when big
            // (int(height x 1/32 x -8)). Before, big Mario held it 6 px up and 11 px out whatever his size.
            const std::string charBefore = v.character();
            for (const char* who : {"Mario", "Luigi", "Toad"})
                for (int big = 0; big < 2; ++big)
                    for (int left = 0; left < 2; ++left) {
                        v.newLevel("carry anchor");
                        v.levelData()["GameTheme"] = "SMW";
                        v.applySettings();
                        v.setCharacter(who);
                        put(v, "Enemy", {{"Type", 3002}, {"X", left ? 60.0 : 180.0}, {"Y", 208.0}});
                        v.levelData()["AbilityFlag"] = 0x1;
                        v.startPlaytest(120, 208);
                        v.applyAbilities();
                        if (big) v.giveBig();
                        v.testMakeShell(0);
                        PlayerInput in;
                        in.run = true;
                        (left ? in.left : in.right) = true;
                        v.setTestInput(in);
                        for (int i = 0; i < 90 && v.heldEnemy() < 0; ++i) v.tick();
                        for (int i = 0; i < 4; ++i) v.tick();
                        const Enemy& s = v.enemies()[0];
                        const float dx = s.x() - v.playerX(), dy = s.y() - v.playerY();
                        const float wantX = left ? -12.0f : 12.0f;
                        const float wantY = big ? static_cast<float>(static_cast<int>(v.playerHeight() * 0.03125f * -8.0f)) : -2.0f;
                        std::printf("      carry anchor %-5s %s %s: shell at (%+.1f, %+.1f) from his feet, box %.0f\n", who, big ? "big  " : "small",
                                    left ? "left " : "right", dx, dy, v.playerHeight());
                        CHECK(v.heldEnemy() == 0 && std::fabs(dx - wantX) < 0.01f && std::fabs(dy - wantY) < 0.01f &&
                                  (!big || dy <= -6.0f),
                              (std::string("carry anchor: ") + who + (big ? " big" : " small") + (left ? " facing left" : " facing right") +
                               " holds the shell 12 px in front, " + (big ? "a quarter of his box" : "2 px") + " above his feet (2.1 FUN_005e9390 [C])").c_str());
                        if (!left && std::string(who) == "Mario") shot(r, target, v, shots, big ? "b6_carry_anchor_big" : "b6_carry_anchor_small");
                    }
            v.setTestInput({});
            if (!charBefore.empty()) v.setCharacter(charBefore);  // the sections below keep the character they ran with before

            // 13d. SMW Galoomba (3043): stomped, it lies stunned and can be picked up with Run at once (7.8 Galoomba::vfunction201
            // says yes while stunned [C]), carried, and thrown: the 0x37 kick flies at 3.5 with vy -2.0 and it stays stunned [C].
            {
                v.newLevel("galoomba carry");
                v.levelData()["GameTheme"] = "SMW";
                v.applySettings();
                put(v, "Enemy", {{"Type", 3043}, {"X", 120.0}, {"Y", 208.0}});
                v.startPlaytest(120, 150);  // falls onto it
                v.applyAbilities();
                bool stunned = false;
                for (int i = 0; i < 60 && !stunned; ++i) { v.tick(); stunned = v.enemies()[0].state() == Enemy::State::Shell; }
                CHECK(stunned && v.enemies()[0].flipY(), "galoomba carry: a stomp leaves it stunned upside down");
                shot(r, target, v, shots, "b6_galoomba_1_stomped");
                PlayerInput left;
                left.left = true;
                v.setTestInput(left);  // walk off it to the left (no Run), then stop
                for (int i = 0; i < 40; ++i) v.tick();
                v.setTestInput({});
                for (int i = 0; i < 30; ++i) v.tick();
                PlayerInput toward;
                toward.run = toward.right = true;
                v.setTestInput(toward);
                for (int i = 0; i < 90 && v.heldEnemy() < 0; ++i) v.tick();
                CHECK(v.heldEnemy() == 0 && v.enemies()[0].held(), "galoomba carry: Run + walking into the stunned Galoomba picks it up");
                shot(r, target, v, shots, "b6_galoomba_2_picked_up");
                PlayerInput runR;
                runR.run = runR.right = true;
                v.setTestInput(runR);
                for (int i = 0; i < 45; ++i) v.tick();
                CHECK(v.heldEnemy() == 0 && std::fabs(v.enemies()[0].x() - v.playerX()) < 24, "galoomba carry: it stays in his hands while he runs");
                shot(r, target, v, shots, "b6_galoomba_3_carried");
                PlayerInput rightOnly;
                rightOnly.right = true;
                v.setTestInput(rightOnly);  // let go of Run: the 0x37 kick
                v.tick();
                const Enemy& g = v.enemies()[0];
                CHECK(v.heldEnemy() < 0 && !g.held() && g.state() == Enemy::State::Shell && std::fabs(g.vx() - Enemy::kGaloombaKickSpeed) < 0.01f,
                      "galoomba carry: letting go of Run throws it forward at 3.5, still stunned (7.8 Galoomba vfunction54 0x37 [C])");
                const float x0 = g.x();
                for (int i = 0; i < 6; ++i) v.tick();
                shot(r, target, v, shots, "b6_galoomba_4_thrown");
                for (int i = 0; i < 60; ++i) v.tick();
                CHECK(v.enemies()[0].x() > x0 + 10 && v.enemies()[0].state() != Enemy::State::Gone, "galoomba carry: the thrown Galoomba flies on and lands, not removed");
                v.setTestInput({});
            }

            // 13d2. A thrown Galoomba is a projectile (Beta 6, Anthony: thrown at another Galoomba it "went layered in front of it.
            // Didn't even interact"). Demo 2.1 traced (E:/mvr_tmp/gameplay/orig_throw_galoomba_*.csv): state 0x47 knocks out the
            // Goomba / Galoomba it touches and turns back; it bounces (vx x0.75 a landing: 3.5 -> 2.62 -> 1.97) before it rests.
            for (const int victim : {3001, 3043}) {
                v.newLevel("galoomba throw hit");
                v.levelData()["GameTheme"] = "SMW";
                v.applySettings();
                put(v, "Enemy", {{"Type", 3043}, {"X", 120.0}, {"Y", 208.0}});
                put(v, "Enemy", {{"Type", victim}, {"X", 300.0}, {"Y", 208.0}});
                v.startPlaytest(120, 150);  // falls onto the first one
                v.applyAbilities();
                for (int i = 0; i < 60 && v.enemies()[0].state() != Enemy::State::Shell; ++i) v.tick();
                PlayerInput left;
                left.left = true;
                v.setTestInput(left);
                for (int i = 0; i < 40; ++i) v.tick();
                v.setTestInput({});
                for (int i = 0; i < 10; ++i) v.tick();
                PlayerInput toward;
                toward.run = toward.right = true;
                v.setTestInput(toward);
                for (int i = 0; i < 90 && v.heldEnemy() < 0; ++i) v.tick();
                v.setTestInput({});
                v.tick();  // let go of Run, no direction: the 0x37 kick forward
                const bool thrown = v.heldEnemy() < 0 && v.enemies()[0].thrown() && v.enemies()[0].vx() > 3.0f;
                bool hit = false, turned = false;
                std::vector<float> landVx;
                float lastVy = 0;
                const std::string tag = victim == 3001 ? "b6_galthrow_goomba_" : "b6_galthrow_galoomba_";
                shot(r, target, v, shots, tag + "1_thrown");
                for (int i = 0; i < 120 && !hit; ++i) {
                    v.tick();
                    if (std::fabs(v.enemies()[0].x() - v.enemies()[1].x()) < 30.0f && v.enemies()[1].state() != Enemy::State::KnockedAway)
                        shot(r, target, v, shots, tag + "2_about_to_hit");
                    const Enemy& g = v.enemies()[0];
                    if (lastVy > 0.0f && g.vy() < 0.0f) landVx.push_back(std::fabs(g.vx()));  // a bounce off the ground
                    lastVy = g.vy();
                    hit = v.enemies()[1].state() == Enemy::State::KnockedAway;
                    turned = hit && g.vx() < 0.0f;
                }
                for (int i = 0; i < 6; ++i) v.tick();
                shot(r, target, v, shots, tag + "3_knocked_out");
                CHECK(thrown && hit && turned, victim == 3001 ? "galoomba throw: the thrown Galoomba knocks out a Goomba and turns back (state 0x47 [T])"
                                                              : "galoomba throw: the thrown Galoomba knocks out another Galoomba and turns back (state 0x47 [T])");
                if (victim == 3001)
                    CHECK(!landVx.empty() && std::fabs(landVx[0] - 3.5f * 0.75f) < 0.05f,
                          "galoomba throw: each landing bounces it, vx x0.75 (FUN_004938d0 [C], traced 3.5 -> 2.62)");
                for (int i = 0; i < 400; ++i) v.tick();
                CHECK(!v.enemies()[0].thrown() && v.enemies()[0].state() != Enemy::State::Gone, "galoomba throw: the bounces die out and it rests");
            }

            // 13e. A stomped shell is never removed (int51 playtest: "I jumped on a Koopa, and I jumped on it again and it disappeared").
            // 7.8 Turtle::vfunction53 message 0x38 (stomp) [C]: a walker goes into its shell ("Pressed"), a resting shell (state 0x33 /
            // 0x35) is kicked ("Kicked"), a sliding one (0x34) stops; only the spin-jump / Yoshi kind 4 ("YoshiStomp") removes it.
            // Same in every style (no style test in the handler). Small Mario, green and red Koopa, SMB / SMB3 / SMW.
            for (const char* style : {"SMB", "SMB3", "SMW"}) {
                for (const int type : {3002, 3004}) {
                    v.newLevel("restomp");
                    v.levelData()["GameTheme"] = style;
                    v.applySettings();
                    put(v, "Enemy", {{"Type", type}, {"X", 160.0}, {"Y", 208.0}});
                    v.startPlaytest(160, 120);
                    v.setTestInput({});
                    bool everGone = false, shell = false, kicked = false;
                    int stompsSeen = 0;
                    Enemy::State last = Enemy::State::Walk;
                    const bool proof = type == 3002 && (std::string(style) == "SMW" || std::string(style) == "SMB");
                    int shotN = 0;
                    for (int i = 0; i < 200; ++i) {
                        // Hold Mario over the Koopa so he lands on it twice (it walks; he follows its x).
                        const Enemy& k = v.enemies()[0];
                        PlayerInput in;
                        if (stompsSeen < 2 && k.state() != Enemy::State::ShellSliding) {
                            if (v.playerX() < k.x() - 2) in.right = true;
                            else if (v.playerX() > k.x() + 2) in.left = true;
                        }
                        v.setTestInput(in);
                        v.tick();
                        const Enemy& e = v.enemies()[0];
                        if (e.state() != last) {
                            if (e.state() == Enemy::State::Shell) { shell = true; ++stompsSeen; }
                            if (e.state() == Enemy::State::ShellSliding && shell) { kicked = true; ++stompsSeen; }
                            last = e.state();
                        }
                        if (proof && i % 6 == 0 && shotN < 16) {  // frame strip: every 6 ticks
                            char nm[64];
                            std::snprintf(nm, sizeof nm, "b6_restomp_%s_%02d", style, shotN++);
                            shot(r, target, v, shots, nm);
                        }
                        everGone |= e.state() == Enemy::State::Gone || e.state() == Enemy::State::KnockedAway;
                    }
                    v.setTestInput({});
                    std::printf("      restomp %-4s %d: shell %d kicked %d gone %d\n", style, type, shell, kicked, everGone);
                    CHECK(shell && kicked && !everGone,
                          (std::string("restomp: ") + style + " " + std::to_string(type) + " - stomp makes a shell, stomping it again kicks it; it never vanishes").c_str());
                }
            }
        }

        // 13b. Carrying a lit Bob-omb: Run + touch picks it up; letting go of Run throws it forward.
        {
            v.newLevel("carry bobomb");
            put(v, "Enemy", {{"Type", 3022}, {"X", 120.0}, {"Y", 208.0}, {"Ignited", true}});
            v.levelData()["AbilityFlag"] = 0x1;  // card CarryObject (a stage without the key has none)
            v.startPlaytest(60, 208);
            v.applyAbilities();
            PlayerInput runRight;
            runRight.run = runRight.right = true;
            v.setTestInput(runRight);
            for (int i = 0; i < 60 && v.heldBobomb() < 0; ++i) v.tick();
            CHECK(v.heldBobomb() == 0 && v.holding(), "carry: Run + touch picks up a lit Bob-omb");
            v.setTestInput({});
            v.tick();
            CHECK(v.heldBobomb() < 0 && !v.batch3().bobombs[0].isCarried(), "carry: letting go of Run throws the Bob-omb");
        }

        // 13c. Fireballs and block bumps on Bob-ombs (Demo 2.1 [C]: FireBall contact FUN_0044f2a0 -> hurt gate FUN_0047ee10 ->
        // handler FUN_0047cc70; the bump is the same message 0x4a, type 2).
        for (const bool lit : {false, true}) {
            v.newLevel(lit ? "fire lit bobomb" : "fire bobomb");
            put(v, "Enemy", {{"Type", 3022}, {"X", 130.0}, {"Y", 208.0}, {"Ignited", lit}});
            v.startPlaytest(60, 208);
            v.giveForm(powerup::Form::Fire);
            bool knocked = false, explodedEarly = false;
            for (int i = 0; i < 40; ++i) {
                PlayerInput in;
                in.run = (i % 8) < 2;  // a fresh Run press every 8 ticks throws
                v.setTestInput(in);
                v.tick();
                if (v.batch3().bobombs.empty()) break;
                const Bobomb& b = v.batch3().bobombs[0];
                knocked = knocked || b.isKnockedAway() || (b.isDead() && !b.isExploding() && !lit);
                explodedEarly = explodedEarly || b.isExploding();
            }
            v.setTestInput({});
            if (!lit) {
                CHECK(knocked && !explodedEarly, "fireball: a walking Bob-omb is knocked away (state 9), no fuse, no explosion [C]");
                bool fell = false;
                for (int i = 0; i < 200 && !fell; ++i) { v.tick(); fell = v.batch3().bobombs.empty() || v.batch3().bobombs[0].isDead(); }
                CHECK(fell && !v.batch3().bobombs.empty() && !v.batch3().bobombs[0].isExploding(), "fireball: ...it falls off the stage, never exploding");
            } else {
                CHECK(!knocked && !v.batch3().bobombs.empty() && v.batch3().bobombs[0].isIgnited(),
                      "fireball: a lit Bob-omb ignores fireballs (FUN_0047ee10 takes only type 6 in state 0x97) [C]");
            }
        }
        {  // A block bumped from below under a walking Bob-omb knocks it away (type 2), it does not light it.
            // The brick goes in after the play starts (play reloads the level, as in "bump kills" below); a tile edited before
            // startPlaytest was dropped, so the Bob-omb fell to the floor and there was nothing to bump (the first FAIL).
            v.newLevel("bump bobomb");
            put(v, "Enemy", {{"Type", 3022}, {"X", 168.0}, {"Y", 160.0}});
            v.startPlaytest(60, 208);
            v.setTileForTests(10, 10, 1);
            const float vx0 = v.batch3().bobombs[0].vx(), vy0 = v.batch3().bobombs[0].vy();
            v.hitBlockForTests(10, 10);
            const Bobomb& b = v.batch3().bobombs[0];
            const bool knocked = b.isKnockedAway() && std::fabs(b.vx() - vx0) < 1e-4f && std::fabs(b.vy() - vy0) < 1e-4f;
            const bool ignited = b.isIgnited();
            CHECK(knocked && !ignited, "bump: a Bob-omb on a bumped block is knocked away (state 9, vx / vy unchanged: the handler sets them only for 0xfa1 / 0xbcc / 0xfa7), not lit [C]");
        }

        // 13d. Title living background (LevelViewer::setScenery, ours; CLAUDE.md rule 2): enemies walk as in play, Mario is
        // parked off the level, never hit, no death / game over, playing() stays false; panCamera pans in sub-pixel steps.
        {
            v.newLevel("scenery");
            put(v, "Enemy", {{"Type", 3001}, {"X", 120.0}, {"Y", 208.0}});
            put(v, "Enemy", {{"Type", 3001}, {"X", 40.0}, {"Y", 208.0}});
            v.newGame();
            v.setPlaying(false);
            v.setDemo(false);
            v.setCamera(0, v.cameraY());
            v.setScenery(true);
            v.setRunStats(4, 17, 1230);
            const int livesBefore = v.lives(), coinsBefore = v.coins(), scoreBefore = v.score();
            const stats::Stats statsBefore = stats::current();
            std::vector<float> x0;
            for (const Enemy& e : v.enemies()) x0.push_back(e.x());
            double cam = 0;
            bool frac = false, event = false, moved = false;
            std::string camList;
            for (int i = 0; i < 600; ++i) {
                v.setTestInput({});
                v.tick();
                event = event || v.takeEvent() != LevelViewer::Event::None;
                cam += 0.5;
                v.panCamera(cam, v.cameraY());
                if (std::fabs(v.cameraX() - std::round(v.cameraX())) > 0.1) frac = true;
                if (i < 12) camList += std::to_string(v.cameraX()).substr(0, 4) + " ";
            }
            for (size_t i = 0; i < v.enemies().size() && i < x0.size(); ++i) moved = moved || std::fabs(v.enemies()[i].x() - x0[i]) > 8.0f;
            std::printf("      attract camera x per tick: %s...\n", camList.c_str());
            CHECK(moved, "scenery: enemies walk on the title background as in play");
            CHECK(!event && v.lives() == livesBefore && v.player().y() < -1000.0f, "scenery: Mario stays parked above the level; no death, time-up or game over");
            CHECK(std::fabs(v.playerX() - static_cast<float>(v.cameraX() + screenLayout().worldW * 0.5)) < 1.0f,
                  "scenery: the neutral target is the middle of the view across (chasers do not all drift one way)");
            CHECK(v.coins() == coinsBefore && v.score() == scoreBefore && stats::current().n == statsBefore.n && !stats::frozen(),
                  "scenery: coins, score, lives and the profile stats stay unchanged");
            {  // anything the world tick counts is dropped while frozen (a shell hitting a coin block bumps Coins: LevelViewer ~1006)
                const uint64_t c0 = stats::get(stats::Coins);
                stats::setFrozen(true);
                stats::bump(stats::Coins, 5);
                stats::setFrozen(false);
                CHECK(stats::get(stats::Coins) == c0, "scenery: a frozen stats::bump counts nothing");
            }
            CHECK(!v.playing() && !v.demo() && v.scenery(), "scenery: not play and not the demo (nobody walks Mario)");
            CHECK(frac, "scenery: the attract pan moves in sub-pixel (0.5 px) steps");
            v.setPlaying(false);
            CHECK(!v.scenery(), "scenery: setPlaying ends it");
            v.setScenery(true);
            v.startPlaytest(60, 208);
            CHECK(!v.scenery() && v.playing(), "scenery: startPlaytest ends it (real play)");
            v.setScenery(true);
            v.stopPlaytest();
            CHECK(!v.scenery(), "scenery: stopPlaytest ends it");
            v.newLevel("after scenery");
            CHECK(!v.scenery(), "scenery: opening a level ends it");
        }

        // 12. Goomba Shoe level keys (GoombaShoe::vfunction2 [C]): ShoeType / Winged / PowerUp reach the shoe; the PowerUp shoe leaps on Run.
        {
            v.newLevel("shoe keys");
            put(v, "Vehicle", {{"Type", 8004}, {"X", 120.0}, {"Y", 208.0}, {"ShoeType", 1}, {"Winged", true}, {"PowerUp", true}});
            v.startPlaytest(120, 160);
            CHECK(v.batch3().shoes.size() == 1 && v.batch3().shoes[0].type() == GoombaShoe::Type::Stiletto && v.batch3().shoes[0].winged() &&
                      v.batch3().shoes[0].powerUp(),
                  "shoe: ShoeType 1, Winged and PowerUp are read from the level");
            for (int i = 0; i < 60 && v.batch3().shoeRider < 0; ++i) v.tick();
            CHECK(v.batch3().shoeRider == 0, "shoe: Mario dropping on it gets in");
            for (int i = 0; i < 20; ++i) v.tick();
            PlayerInput down;
            down.down = true;
            v.setTestInput(down);
            v.tick();
            v.setTestInput({});
            bool rose = false;
            for (int i = 0; i < 6; ++i) { v.tick(); rose |= v.playerY() < 208 - 4; }
            CHECK(rose, "shoe: the PowerUp shoe leaps up on Down (vy -3.0, state 0xe [C])");
        }

        // 11. Stage EntranceType (GameStateStageIntro::vfunction16 [C]): 1 = the CommonEntrance walk-in, 2 = out of pipe exit 0.
        {
            namespace fs = std::filesystem;
            const fs::path classic = fs::path("recovery/data/v5.22/Resources/Map/Classic");
            auto stem = [&]() { return fs::path(v.currentFile()).stem().string(); };
            if (fs::exists(classic / "1-2.map") && fs::exists(classic / "CommonEntrance.map")) {
                v.setTestInput({});
                v.openLevel(v.addLevelFile((classic / "1-2.map").string()));
                v.setPlaying(true);
                CHECK(v.entranceType() == 1, "entrance: Classic 1-2 has EntranceType 1");
                v.tick();
                CHECK(v.inEntranceStage() && stem() == "CommonEntrance", "entrance: 1-2 starts in CommonEntrance (FUN_00441600 [C])");
                const float x0 = v.playerX();
                int t = 0;
                for (; t < 900 && v.inEntranceStage(); ++t) {
                    v.tick();
                    if (t == 40) shot(r, target, v, shots, "entrance_walk_in");
                }
                CHECK(v.playerX() > x0 || !v.inEntranceStage(), "entrance: Mario walks right by himself");
                CHECK(!v.inEntranceStage() && stem() == "1-2", "entrance: through the side pipe Mario is back in 1-2");
                for (int i = 0; i < 10; ++i) v.tick();
                shot(r, target, v, shots, "entrance_back_in_1-2");
                // A fresh Jump skips the walk-in.
                v.openLevel(v.addLevelFile((classic / "1-2.map").string()));
                v.tick();
                PlayerInput jump;
                jump.jump = true;
                v.setTestInput(jump);
                v.tick();
                v.setTestInput({});
                CHECK(!v.inEntranceStage() && stem() == "1-2", "entrance: Jump skips the walk-in");
            }
            if (fs::exists(classic / "CommonExit.map")) {
                v.openLevel(v.addLevelFile((classic / "CommonExit.map").string()));
                v.setPlaying(true);
                v.tick();
                v.tick();
                CHECK(v.playerY() > 11 * 16 + 4, "entrance: EntranceType 2 starts inside the pipe of exit 0 (GameStateExitPipe [C])");
                for (int i = 0; i < 60; ++i) v.tick();
                CHECK(std::fabs(v.playerY() - 11 * 16) < 1.0f, "entrance: ... and climbs out onto its head");
                // CommonExit has a Piranha Plant in that very pipe: it stays in while he stands there, and comes up once he has left.
                int plants = 0;
                bool out = false;
                for (int i = 0; i < 300; ++i) {
                    v.tick();
                    for (const Enemy& e : v.enemies())
                        if (e.kind() == Enemy::Kind::Piranha) { plants += i == 0; out |= e.harmful(); }
                }
                CHECK(plants == 1 && !out && std::fabs(v.playerY() - 11 * 16) < 1.0f,
                      "entrance: the plant in the exit pipe stays in while Mario stands on it");
                PlayerInput right;
                right.right = true;
                v.setTestInput(right);
                for (int i = 0; i < 40; ++i) v.tick();
                v.setTestInput({});
                for (int i = 0; i < 90; ++i) {
                    v.tick();
                    for (const Enemy& e : v.enemies()) out |= e.kind() == Enemy::Kind::Piranha && e.harmful();
                }
                CHECK(out, "entrance: it comes up again once he has walked away");
                // A lost life starts over that pipe with the plants back out: he must not land on the plant, wherever he starts from.
                const auto survives = [&] {
                    v.takeEvent();
                    const int lives = v.lives();
                    for (int i = 0; i < 300; ++i) v.tick();
                    return v.lives() == lives && std::fabs(v.playerY() - 11 * 16) < 1.0f;
                };
                const auto loseOne = [&] {
                    v.killForTests();
                    for (int i = 0; i < 600 && v.takeEvent() != LevelViewer::Event::Died; ++i) v.tick();
                    v.continueAfterDeath();
                };
                loseOne();
                CHECK(survives(), "entrance: a lost life starts at the start point over the pipe, not in its plant");
                v.testExitPipe(0, false);
                loseOne();
                CHECK(survives(), "entrance: ... and so does one lost after coming in through that pipe");
                v.startPlaytest();
                CHECK(survives(), "entrance: ... and the editor's test of that stage");
            }
        }

        // 9. Custom Blocks 900-907 + tile overrides (CustomBlock.h, spec custom_blocks_spec.md) [I]
        {
            // Pure: the TileSet cutter keeps opaque cells that differ from the theme, skips transparent / identical ones.
            PixelArtImage sheet;
            sheet.width = 48;
            sheet.height = 16;
            sheet.rgba.assign(48 * 16 * 4, 0);
            for (int y = 0; y < 16; ++y)
                for (int x = 0; x < 16; ++x) {
                    sheet.rgba[(y * 48 + x) * 4 + 3] = 255;       // cell 0 opaque
                    sheet.rgba[(y * 48 + 32 + x) * 4 + 3] = 255;  // cell 2 opaque, but "the same as the theme"
                }
            std::map<int, std::string> ov;
            const auto cut = cutTileSet(sheet, [](int id, const PixelArtImage&) { return id == 2; }, ov);
            CHECK(cut.size() == 1 && ov.size() == 1 && ov.count(0) && ov[0] == "TileSet_0",
                  "custom blocks: Import TileSet keeps the changed opaque cell only (transparent and unchanged cells skipped)");

            auto setup = [&](const char* name, nlohmann::json blocks) {
                v.newLevel(name);
                v.levelData()["MVRCustomBlocks"] = std::move(blocks);
                v.levelData()["MVRTileOverrides"] = {{"1", "BrickPic"}};
            };
            // Solid by default (CollideWith 3): Mario lands on a 900 block; the level's keys are read.
            setup("cb_solid", nlohmann::json::array());
            v.editTile(10, 11, 900);  // top at y 176
            v.startPlaytest(168, 120);
            for (int i = 0; i < 60; ++i) v.tick();
            CHECK(std::fabs(v.playerY() - 176.0f) < 0.5f && v.customBlocks().overrides.count(1) == 1,
                  "custom blocks: a Custom Block is solid (CollideWith 3), Mario stands on it; MVRTileOverrides read");
            // CollideWith 0: passable.
            setup("cb_pass", {{{"Type", 900}, {"CollideWith", 0}}});
            v.editTile(10, 11, 900);
            v.startPlaytest(168, 120);
            for (int i = 0; i < 60; ++i) v.tick();
            CHECK(std::fabs(v.playerY() - 208.0f) < 0.5f, "custom blocks: CollideWith 0 lets Mario through to the ground");
            // CanKillPlayer: walking into it kills Mario.
            setup("cb_kill", {{{"Type", 901}, {"CanKillPlayer", true}}});
            v.editTile(12, 12, 901);  // on the ground row, in front of Mario
            v.startPlaytest(160, 208);
            PlayerInput rightIn; rightIn.right = true;
            v.setTestInput(rightIn);
            bool killed = false;  // the death starts on the touch (the Died event itself only comes after the 180-tick fall)
            for (int i = 0; i < 120 && !killed; ++i) { v.tick(); killed = v.dyingTicksForTests() > 0; }
            v.setTestInput({});
            CHECK(killed, "custom blocks: CanKillPlayer kills Mario on touch");
            // Strength 1 (Weak Brick): big Mario's head breaks it.
            setup("cb_weak", {{{"Type", 902}, {"Strength", 1}}});
            v.startPlaytest(168, 208);
            v.editTile(10, 9, 902);  // underside at y 160 (after the start, like the egg)
            v.giveBig();
            for (int i = 0; i < 80; ++i) v.tick();  // the grow (GameStateShapeChange) freezes play for 60 ticks: let it finish first
            PlayerInput jumpIn2; jumpIn2.jump = true;
            v.setTestInput(jumpIn2);
            float topHead = 1e9f;
            for (int i = 0; i < 40; ++i) { v.tick(); topHead = std::min(topHead, v.playerY() - v.playerBoxHeight()); }
            v.setTestInput({});
            if (v.level().tileAt(10, 9) != 0)
                std::printf("      weak brick: tile %d, big %d, highest head y %.1f (block bottom 160)\n", v.level().tileAt(10, 9),
                            v.playerForTests().big() ? 1 : 0, topHead);
            CHECK(v.level().tileAt(10, 9) == 0, "custom blocks: Strength 1 (Weak Brick) breaks under big Mario's head");

            // CollideWith per mover: 2 (Enemy only) lets Mario through, 1 (Player only) holds him.
            setup("cb_enemyonly", {{{"Type", 903}, {"CollideWith", 2}}, {{"Type", 904}, {"CollideWith", 1}}});
            v.editTile(10, 11, 903);
            v.editTile(20, 11, 904);
            v.startPlaytest(168, 120);
            for (int i = 0; i < 60; ++i) v.tick();
            const float throughY = v.playerY();
            v.startPlaytest(328, 120);
            for (int i = 0; i < 60; ++i) v.tick();
            CHECK(std::fabs(throughY - 208.0f) < 0.5f && std::fabs(v.playerY() - 176.0f) < 0.5f,
                  "custom blocks: CollideWith 2 (Enemy) lets Mario through, 1 (Player) holds him");

            // Editor side (CustomBlocksEdit.h): a block's entry is made with the defaults, the panel's copy round-trips, an import
            // writes TileSet_* pictures + overrides and Clear removes them.
            nlohmann::json lvl = nlohmann::json::object();
            nlohmann::json view = customedit::viewOf(lvl, 2);
            CHECK(view.value("Block", -1) == 2 && view.value("CollideWith", -1) == 3 && lvl["MVRCustomBlocks"].size() == 1 &&
                      lvl["MVRCustomBlocks"][0].value("Type", 0) == 902,
                  "custom blocks editor: opening block #3 makes its entry (Type 902) with the defaults");
            view["CanKillPlayer"] = true;
            customedit::applyView(lvl, view);
            CustomBlocks loaded;
            loaded.load(lvl);
            CHECK(loaded.def(902) && loaded.def(902)->canKillPlayer, "custom blocks editor: an edited property is saved and read back");
            const int n = customedit::importTileSet(lvl, sheet, [](int, const PixelArtImage&) { return false; });
            loaded.load(lvl);
            CHECK(n == 2 && loaded.overrides.size() == 2 && lvl["Texture"].size() == 2 && !loadPixelArtImages(lvl["Texture"]).empty(),
                  "custom blocks editor: Import TileSet adds the pictures (Texture) and the overrides");
            customedit::clearOverrides(lvl);
            loaded.load(lvl);
            CHECK(loaded.overrides.empty() && lvl["Texture"].empty(), "custom blocks editor: Clear tile overrides removes them and their pictures");
            // The per-tile list (the dialog's left list): tiles 0-256 then 900-907; one tile's override set and removed by hand.
            const std::vector<int> rows = customedit::listRows();
            CHECK(rows.size() == 257 + 8 && rows[0] == 0 && rows[256] == 256 && rows[257] == 900 && rows.back() == 907,
                  "custom blocks editor: the list shows tiles 0-256, then Custom Blocks 900-907");
            customedit::setOverride(lvl, 121, "MyGround");
            loaded.load(lvl);
            const bool set = customedit::overrideOf(lvl, 121) == "MyGround" && loaded.pictureFor(121) == "MyGround";
            customedit::setOverride(lvl, 121, "");
            loaded.load(lvl);
            CHECK(set && customedit::overrideOf(lvl, 121).empty() && loaded.pictureFor(121).empty(),
                  "custom blocks editor: a tile's picture set by hand is used, and \"\" puts the theme's own back");
        }

        // 4. Music: after the star the level's OWN track comes back, not the style's default theme track.
        v.newLevel("star music");
        const std::string style = v.styleName();
        const std::vector<std::string> themes = v.catalog().themes(style);
        v.levelData()["Theme"] = themes.empty() ? std::string() : themes.front();
        v.applySettings();
        const std::string defaultTrack = v.themeBgm();
        std::string pick;
        for (const std::string& t : themes) {
            v.levelData()["Theme"] = t;
            v.applySettings();
            if (!v.themeBgm().empty() && v.themeBgm() != defaultTrack) { pick = t; break; }
        }
        CHECK(!pick.empty(), "in game (music): the style has a theme with its own track");
        v.startPlaytest(60, 208);
        const std::string levelTrack = v.themeBgm();
        CHECK(pickStar(v), "in game (music): Mario picks up the Star");
        v.tick();
        CHECK(Audio::get().bgm() == "Starman", "in game (music): Starman plays during the star");
        int guard = 0;
        while (v.starTicks() > contact::kStarMusicEnds && guard++ < 1000) v.tick();
        v.tick();
        CHECK(v.starTicks() > 0 && Audio::get().bgm() == levelTrack,
              "in game (music): with 192 ticks of star left the level's own track resumes (FUN_004cad40)");
        while (v.starTicks() > 0 && guard++ < 2000) v.tick();
        v.tick();
        const std::string msg = "in game (music): after the star the level's track (" + levelTrack + ") plays, not the style default (" + defaultTrack + ")";
        CHECK(Audio::get().bgm() == levelTrack && levelTrack != defaultTrack && levelTrack != "Starman", msg.c_str());
    }
    if (const char* out = std::getenv("MVR_WRITE_BUMP_LEVEL")) {  // proof helper: writes the level the installed-exe bump proof plays
        LevelViewer b(r, dirs);
        b.newLevel("bump proof");
        put(b, "MapObject", {{"Type", 1003}, {"X", 10}, {"Y", 12}});  // Mario starts under the first brick
        put(b, "Enemy", {{"Type", 3015}, {"X", 10 * 16.0 + 8.0}, {"Y", 160.0}});  // Hammer Bro
        put(b, "Enemy", {{"Type", 3029}, {"X", 14 * 16.0 + 8.0}, {"Y", 160.0}});  // Boomerang Bro
        put(b, "Enemy", {{"Type", 3023}, {"X", 18 * 16.0 + 8.0}, {"Y", 160.0}});  // Sledge Bro
        for (int tx : {10, 14, 18}) b.setTileForTests(tx, 10, 1);  // after the puts: objectsChanged() reloads the tiles
        b.saveLevelAs(out);
    }
    {   // 5. Bumping a block from below defeats whatever stands on it, for every enemy type that can be knocked away (Beta 6: the Hammer
        //    and Boomerang Bros survived). 7.8: the same knocked-away state for the whole EnemyObjectBase family [I per class].
        //    Hazards that have no knocked-away state (Thwomp, Podoboo, fire bars) are immune: they are still there afterwards.
        LevelViewer v(r, dirs);
        v.newLevel("bump kills");
        struct Spot { int type; int tx; };
        const Spot spots[] = {
            {3001, 3}, {3002, 6}, {3015, 9}, {3029, 12}, {3030, 15}, {3054, 18}, {3023, 21}, {3077, 24}, {3078, 27}, {3079, 30}, {3025, 33}, {3021, 36},
            {3039, 45}, {3022, 48}, {3035, 51}, {3036, 54}, {3041, 57}, {3034, 60}, {3083, 63}, {3031, 66}, {3080, 69}, {3060, 72}, {3074, 75},
            {3033, 81}, {3085, 84},  // Boo, Eerie: immune
        };
        constexpr int ty = 10;  // brick row: its top is y = 160
        for (const Spot& s : spots) {
            v.setTileForTests(s.tx, ty, 1);
            put(v, "Enemy", {{"Type", s.type}, {"X", s.tx * 16.0 + 8.0}, {"Y", ty * 16.0}});
        }
        for (int tx : {39, 42}) v.setTileForTests(tx, ty, 1);
        put(v, "Enemy", {{"Type", 3024}, {"X", 39 * 16.0 + 8.0}, {"Y", ty * 16.0}});   // Thwomp: immune
        put(v, "Enemy", {{"Type", 3007}, {"X", 42 * 16.0 + 8.0}, {"Y", ty * 16.0}});   // Podoboo: immune
        v.startPlaytest(20, 208);
        for (const Spot& s : spots) v.setTileForTests(s.tx, ty, 1);  // (play reloads the level: the bricks go in after it starts)
        for (int tx : {39, 42}) v.setTileForTests(tx, ty, 1);
        const auto& b1 = v.batch1();
        const auto& b2 = v.batch2();
        const auto nearX = [](float x, int tx) { return std::fabs(x - (tx * 16.0f + 8.0f)) < 12.0f; };
        int before = 0;
        for (const Enemy& e : v.enemies()) before += nearX(e.x(), 3) || nearX(e.x(), 6);
        CHECK(before == 2, "bump: the Goomba and the Koopa stand on their bricks");
        CHECK(b1.hammerBros.size() == 1 && b1.boomerangBros.size() == 1 && b1.fireBros.size() == 1 && b1.sledgeBros.size() == 1 &&
                  b1.heavyBros.size() == 3 && b1.dryBones.size() == 1 && b2.chomps.size() == 1 && b1.thwomps.size() == 1 &&
                  b1.podoboos.size() == 1 && v.iceBrosForTests().size() == 1,
              "bump: every enemy type spawned from the level");
        for (const Spot& s : spots) v.hitBlockForTests(s.tx, ty);
        v.hitBlockForTests(39, ty);
        v.hitBlockForTests(42, ty);
        const auto knockedAt = [&](int tx) {
            for (const Enemy& e : v.enemies())
                if (nearX(e.x(), tx)) return e.state() == Enemy::State::KnockedAway || e.state() == Enemy::State::Gone;
            return false;
        };
        CHECK(knockedAt(3), "bump: Goomba defeated");
        CHECK(knockedAt(6), "bump: Koopa defeated");
        CHECK(!b1.hammerBros.empty() && b1.hammerBros[0].knockedAway(), "bump: Hammer Bro defeated (survived before Beta 6)");
        CHECK(!b1.boomerangBros.empty() && b1.boomerangBros[0].knockedAway(), "bump: Boomerang Bro defeated (survived before Beta 6)");
        CHECK(!b1.fireBros.empty() && b1.fireBros[0].knockedAway(), "bump: Fire Bro defeated");
        CHECK(!v.iceBrosForTests().empty() && v.iceBrosForTests()[0].knockedAway(), "bump: Ice Bro defeated");
        CHECK(!b1.sledgeBros.empty() && b1.sledgeBros[0].knockedAway(), "bump: Sledge Bro defeated");
        for (size_t i = 0; i < b1.heavyBros.size(); ++i)
            CHECK(b1.heavyBros[i].body.knockedAway(), (std::string("bump: Heavy Bro #") + std::to_string(i + 1) + " defeated").c_str());
        // Demo 2.1 canBeHit(2) (virtual +0x3f8) refuses the bump for Dry Bones (0x00483850), Chain Chomp (0x0047c570), Wiggler
        // (0x0048c000), Fish Bone (0x0048fff0), Boo (0x00487da0) and Thwomp (0x00482380): they stay untouched.
        CHECK(!b1.dryBones.empty() && b1.dryBones[0].state() != DryBone::State::KnockedAway && b1.dryBones[0].state() != DryBone::State::Gone,
              "bump: Dry Bones is immune (Demo 2.1 0x00483850)");
        CHECK(!b2.chomps.empty() && !b2.chomps[0].dying() && !b2.chomps[0].gone(), "bump: Chain Chomp is immune (Demo 2.1 0x0047c570)");
        // The rest take the base 0x4a reaction (vy -3.0, dies); Batch3 classes have no flipped sprite and go the way their stomp does [I].
        const auto& b3 = v.batch3();
        CHECK(b3.wigglers.size() == 1 && !b3.wigglers[0].isAngry(), "bump: Wiggler is immune (Demo 2.1 0x0048c000)");
        // Was "lit like a stomp [I]" (a guess); the handler FUN_0047cc70 knocks it away (state 9, no fuse) [C], see 13c.
        CHECK(b3.bobombs.size() == 1 && b3.bobombs[0].isKnockedAway() && !b3.bobombs[0].isIgnited(),
              "bump: Bob-omb takes type 2 (Demo 2.1 0x0047ee10) and is knocked away, not lit (FUN_0047cc70) [C]");
        CHECK(b3.montyMoles.size() == 1 && b3.montyMoles[0].squashed(), "bump: Monty Mole defeated");
        CHECK(b3.rockyWrenches.size() == 1 && b3.rockyWrenches[0].gone(), "bump: Rocky Wrench defeated");
        CHECK(b3.magikoopas.size() == 1 && b3.magikoopas[0].gone(), "bump: Magikoopa defeated");
        CHECK(b3.fishBones.size() == 1 && !b3.fishBones[0].gone(), "bump: Fish Bone is immune (Demo 2.1 0x0048fff0)");
        CHECK(b3.rexes.size() == 1 && b3.rexes[0].defeated(), "bump: Rex defeated");
        CHECK(b3.chucks.size() == 1 && b3.chucks[0].defeated(), "bump: Charging Chuck defeated");
        CHECK(b3.pokeys.size() == 1 && b3.pokeys[0].defeated(), "bump: Pokey defeated");
        int variantsGone = 0;
        for (const VariantEnemy& ve : b3.variants) variantsGone += ve.gone();
        CHECK(b3.variants.size() == 2 && variantsGone == 2, "bump: Goombrat and Goombud defeated");
        CHECK(b3.boos.size() == 1 && b3.eeries.size() == 1, "bump: Boo and Eerie are immune (still there)");
        CHECK(b1.thwomps.size() == 1 && b1.podoboos.size() == 1, "bump: Thwomp and Podoboo have no knocked-away state, so the bump leaves them alone");
        LevelViewer w(r, dirs);  // a bump on another block leaves a Bro alone
        w.newLevel("bump elsewhere");
        w.setTileForTests(3, ty, 1);
        w.setTileForTests(9, ty, 1);
        put(w, "Enemy", {{"Type", 3015}, {"X", 9 * 16.0 + 8.0}, {"Y", ty * 16.0}});
        w.startPlaytest(20, 208);
        w.setTileForTests(3, ty, 1);
        w.setTileForTests(9, ty, 1);
        w.hitBlockForTests(3, ty);
        CHECK(!w.batch1().hammerBros.empty() && !w.batch1().hammerBros[0].knockedAway(), "bump: a Hammer Bro on another block is not hit");
        shot(r, target, v, shots, "bump_kills");
    }
    SDL_DestroyTexture(target);
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    IMG_Quit();
    SDL_Quit();
}

int main(int argc, char** argv) {
    // --- combo table [C] ---
    {
        ComboCounter c;
        const int want[8] = {100, 200, 400, 500, 1000, 2000, 4000, 8000};
        bool ok = true;
        for (int i = 0; i < 8; ++i) { const Award a = c.next(100); ok = ok && a.score == want[i] && !a.oneUp; }
        CHECK(ok, "combo: 100, 200, 400, 500, 1000, 2000, 4000, 8000");
        CHECK(c.next(100).oneUp, "combo: the ninth kill in a chain is a 1UP");
        c.reset();
        CHECK(c.next(100).score == 100, "combo: landing resets the chain");
        c.reset();
        CHECK(c.next(200).score == 200 && c.next(200).score == 400, "combo: a 200 base starts at the second slot");
        c.reset();
        CHECK(c.next(800).score == 800 && c.count() == 1, "combo: a value not in the table (800) is paid as it is and still counts (FUN_004cc920)");
        CHECK(resetsChain(true, 0) && !resetsChain(true, 300) && !resetsChain(false, 0),
              "combo: landing resets the chain only with no star (landing @ 0x005fe7d0)");
    }
    // --- stomp chain [C gate, fix] ---
    {
        ComboCounter c;
        Pass r = runLoop({Foe{}, Foe{}}, false, true, c);
        CHECK(r.stomps == 2 && r.hurts == 0 && r.score == 300, "chain: two overlapping walkers are both stomped (100 + 200), Mario is not hurt");
        c = ComboCounter();
        r = runLoop({Foe{}, Foe{false, false, true}}, false, true, c);  // goomba then a Spiny
        CHECK(r.stomps == 1 && r.hurts == 1, "chain: a Spiny next to a stomped Goomba still hurts, exactly once");
        Probe side;
        side.overlap = true; side.fallingAtStart = false; side.feetAbove = false; side.stompedThisTick = true;
        CHECK(resolve(side) == Kind::None, "chain: a stompable walker touched after a stomp never hurts");
        side.stompedThisTick = false;
        CHECK(resolve(side) == Kind::Hurt, "side touch with no stomp hurts");
        Probe dead;
        dead.overlap = true; dead.hittable = false; dead.fallingAtStart = false;
        CHECK(resolve(dead) == Kind::None, "a stomped / kicked / dying enemy cannot hurt (vfunction167)");
    }
    // --- Starman [C duration, I kill rule] ---
    {
        ComboCounter c;
        Pass r = runLoop({Foe{}, Foe{false}, Foe{}}, true, false, c);  // Goomba, Spiny / Piranha (not stompable), Goomba
        CHECK(r.kills == 3 && r.hurts == 0 && r.score == 100 + 200 + 400, "star: every hittable enemy dies, stompable or not, combo 100/200/400");
        c = ComboCounter();
        r = runLoop({Foe{true, true}}, true, false, c);
        CHECK(r.kills == 0, "star: an immune class (Thwomp / Grinder / boss) is not killed");
        c = ComboCounter();
        r = runLoop({Foe{true, false, false}}, true, false, c);
        CHECK(r.kills == 0 && r.hurts == 0, "star: a dying enemy is ignored");
        CHECK(kStarTicks == 768 && kStarMusicEnds == 192, "star: 768 ticks, music ends with 192 left [C]");
        c = ComboCounter();
        std::vector<Foe> nine(9);
        r = runLoop(nine, true, false, c);
        CHECK(r.kills == 9 && r.oneUp, "star: nine kills in a row end in a 1UP");
        Probe off;
        off.overlap = true; off.fallingAtStart = false; off.star = false;
        CHECK(resolve(off) == Kind::Hurt, "star over: contact hurts again");
    }
    // --- kick-away speed [C] ---
    {
        Enemy e(Enemy::Kind::Goomba, 100, 160);
        e.knockAway(50);
        CHECK(std::fabs(e.vx() - 2.0f) < 0.001f, "kick-away: 2.0 px/tick away from Mario (DAT_007899f8)");
        Enemy f(Enemy::Kind::Goomba, 100, 160);
        f.knockAway(150);
        CHECK(std::fabs(f.vx() + 2.0f) < 0.001f, "kick-away: -2.0 when Mario is on the right");
    }
    // --- shell vs blocks [C v5.22]: a sliding shell bounces off any solid tile and bumps ("HitBlock"); no brick / ? / note block reaction ---
    {
        auto wallAt20 = [](int tx, int ty) { return (tx >= 20 || tx <= 0 || ty >= 10) ? TileCollision::Solid : TileCollision::None; };
        Enemy k(Enemy::Kind::GreenKoopa, 200, 160);
        k.activate();
        for (int i = 0; i < 4; ++i) k.tick(wallAt20, 0.33f);
        k.stomp(200);
        k.kick(150);  // kicked to the right
        int bumps = 0;
        float vxBefore = k.vx();
        for (int i = 0; i < 120; ++i) { k.tick(wallAt20, 0.33f); if (k.takeWallBump()) ++bumps; }
        CHECK(vxBefore > 0 && bumps >= 1 && k.state() == Enemy::State::ShellSliding, "shell: hits the tile side, bumps, keeps sliding");
        CHECK(k.vx() < 0 || bumps >= 2, "shell: reverses off the block");
        CHECK(!k.takeWallBump(), "shell: one bump event per hit");
        // A shell wedged in a gap narrower than it hits a wall every tick: one bump sound for the whole contact.
        auto gap = [](int tx, int ty) { return (tx != 10 || ty >= 10) ? TileCollision::Solid : TileCollision::None; };  // 16 px wide pit
        Enemy w(Enemy::Kind::GreenKoopa, 168, 160);
        w.activate();
        w.stomp(168);
        w.kick(160);
        int wedged = 0;
        for (int i = 0; i < 60; ++i) { w.tick(gap, 0.33f); if (w.takeWallBump()) ++wedged; }
        CHECK(wedged == 1, ("shell: wedged in a narrow gap, the bump sounds once, not every tick (" + std::to_string(wedged) + ")").c_str());
    }
    // --- music resume: Airship level, area zone, Star, pipe, death ---
    {
        const std::string stage = "Airship", overworld = "Overworld";
        bgm::AreaTrack area;
        CHECK(bgm::loopTrack(0, area.file, stage) == "Airship", "music: the level starts on its own Theme track (Airship)");
        area.update("Zone", "zone.ogg");  // enters a 6050 zone
        CHECK(bgm::loopTrack(0, area.file, stage) == "zone.ogg", "music: a BGM Area zone plays its song");
        area.update("", "");  // walks out of the zone
        CHECK(bgm::loopTrack(0, area.file, stage) == "Airship", "music: leaving the zone puts the stage track back (BgmArea, v7.8 confirmed)");
        area.reset();  // level reload / sub-area load
        CHECK(bgm::loopTrack(0, area.file, stage) == "Airship", "music: a reload returns to the level's Theme track, never the 1-1 default");
        CHECK(bgm::loopTrack(0, area.file, stage) != overworld, "music: the style default is never chosen over the level's track");
        CHECK(bgm::loopTrack(kStarTicks, area.file, stage) == "Starman", "music: Star music while the star runs");
        CHECK(bgm::loopTrack(kStarMusicEnds, area.file, stage) == "Airship", "music: with 192 ticks left the stage track returns (Airship)");
        CHECK(bgm::loopTrack(0, area.file, stage) == "Airship", "music: after the star ends it is still Airship");
        area.update("Zone", "zone.ogg");
        CHECK(bgm::loopTrack(0, area.file, stage) == "zone.ogg", "music: back inside the zone its song plays again");
        area.update("", "");
        CHECK(bgm::loopTrack(0, area.file, stage) == "Airship", "music: after a pipe round trip / respawn outside every zone it is the stage track");
    }
    // --- in game ---
    {
        std::vector<std::string> dirs;
        std::string shots;
        for (int i = 1; i < argc; ++i) {
            const std::string a = argv[i];
            if (a == "--shots" && i + 1 < argc) shots = argv[++i];
            else dirs.push_back(a);
        }
        if (dirs.empty()) {
            if (const char* home = std::getenv("USERPROFILE")) dirs.push_back(std::string(home) + "/Downloads/SFMB-DEMO2.1");
            dirs.push_back("recovery/data/v5.22");
        }
        bool any = false;
        for (const std::string& d : dirs) any |= std::filesystem::exists(d);
        CHECK(any, "in game: a game data folder is there (pass data folders as arguments)");
        if (!shots.empty()) std::filesystem::create_directories(shots);
        if (any) inGame(dirs, shots);
    }
    std::printf(failures ? "\n%d FAILED\n" : "\nall passed\n", failures);
    return failures ? 1 : 0;
}
