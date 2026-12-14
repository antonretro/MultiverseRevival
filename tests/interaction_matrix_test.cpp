// Interaction matrix (docs/interaction_matrix.md): Demo 2.1's canBeHit table (game/objects/HitRules.h) and the cells Revival
// implements, driven in the game.
// Usage: build/mvr_interaction_tests [game data folder ...] [--shots dir]
#include <SDL.h>
#include <SDL_image.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "game/objects/GizmosBatch4.h"
#include "game/objects/DryBone.h"
#include "game/objects/HitRules.h"
#include "game/player/PowerUp.h"
#include "game/states/LevelViewer.h"
#include <nlohmann/json.hpp>

using namespace mvr;

static int failures = 0;
#define CHECK(cond, msg)                                         \
    do {                                                         \
        if (cond) std::printf("  ok    %s\n", msg);              \
        else { std::printf("  FAIL  %s\n", msg); ++failures; }   \
    } while (0)

// --- The table itself: one row per Demo 2.1 slot-254 body [C] ---
static void table() {
    using namespace hit;
    constexpr int Fireball = hit::Fireball, Skewer = hit::Skewer;  // mvr::Fireball / mvr::Skewer are classes too
    // Crate: same as the [C] helper already in GizmosBatch4.h, for every kind and SubType.
    bool crateSame = true;
    for (int k = 0; k <= 0x13; ++k)
        for (int s = 0; s <= 4; ++s) {
            Target t;
            t.subType = s;
            crateSame = crateSame && canBeHit(Rule::Crate, k, t) == StageGizmo::crateCanBeHit(k, s);
        }
    CHECK(crateSame, "Crate: HitRules matches crateCanBeHit for kinds 0..0x13, SubTypes 0..4");
    CHECK(!canBeHit(Rule::Never, Shell) && !canBeHit(ruleForType(2001), Giant), "Items and gizmos: no attack kind hits them");
    CHECK(canBeHit(ruleForType(3001), Fireball) && canBeHit(ruleForType(3001), Skewer) && canBeHit(ruleForType(3001), Tail),
          "Goomba (base rule): every kind while alive");
    Target dying;
    dying.dying = true;
    CHECK(!canBeHit(ruleForType(3001), Shell, dying), "Goomba: not again while it is being knocked away");
    CHECK(!canBeHit(ruleForType(3017), Fireball) && canBeHit(ruleForType(3017), Skewer) && canBeHit(ruleForType(3017), Hammer),
          "Buzzy Beetle: fireproof, a Skewer or hammer gets it");
    Target winged;
    winged.winged = true;
    CHECK(canBeHit(Rule::Buzzy, PlayerHit) && !canBeHit(Rule::Buzzy, PlayerHit, winged), "Buzzy Beetle: kind 6 only without wings");
    CHECK(!canBeHit(ruleForType(3025), Fireball) && canBeHit(ruleForType(3025), Hammer) && canBeHit(ruleForType(3025), Skewer),
          "Dry Bones: fireballs bounce off, hammers and Skewers do not");
    Target muncher;
    muncher.muncher = true;
    CHECK(canBeHit(ruleForType(3003), Fireball) && !canBeHit(ruleForType(3020), Fireball, muncher) &&
              canBeHit(ruleForType(3020), Skewer, muncher),
          "Piranha Plant takes a fireball, the Muncher only a Skewer");
    CHECK(!canBeHit(ruleForType(3024), Shell) && canBeHit(ruleForType(3024), Hammer) && canBeHit(ruleForType(3024), Giant),
          "Thwomp: only hammer, Giant Mario and kind 0x11");
    CHECK(!canBeHit(ruleForType(3033), Fireball) && canBeHit(ruleForType(3033), Shell), "Boo: fireproof, a shell gets it");
    CHECK(!canBeHit(ruleForType(3019), Fireball) && canBeHit(ruleForType(3019), Shell), "Bullet Bill: fireproof, a shell gets it");
    CHECK(canBeHit(ruleForType(3069), Hammer) && !canBeHit(ruleForType(3069), Shell), "Banzai Bill: only a hammer or Giant Mario");
    CHECK(!canBeHit(ruleForType(3082), Fireball) && !canBeHit(ruleForType(3082), Explosion) && canBeHit(ruleForType(3082), Hammer),
          "Dry Bowser: no fireball, no blast");
    CHECK(!canBeHit(ruleForType(3008), Explosion) && canBeHit(ruleForType(3008), Fireball), "Bowser: takes a fireball, not a blast");
    Target onStake, offStake;
    offStake.onStake = false;
    CHECK(!canBeHit(ruleForType(3021), Skewer, onStake) && canBeHit(ruleForType(3021), Skewer, offStake) &&
              !canBeHit(ruleForType(3021), Fireball),
          "Chain Chomp: a Skewer only once it is off its stake; fireproof");
    Target lit;
    lit.lit = true;
    CHECK(canBeHit(ruleForType(3022), Fireball) && !canBeHit(ruleForType(3022), Fireball, lit) && canBeHit(ruleForType(3022), PlayerHit, lit),
          "Bob-omb: a fireball until it is lit");
    CHECK(!canBeHit(ruleForType(3039), Fireball) && canBeHit(ruleForType(3039), Skewer), "Wiggler: fireproof, a Skewer gets it");
    CHECK(canBeHit(Rule::FrozenIce, Shell) && !canBeHit(Rule::FrozenIce, Fireball), "Frozen ice block: only a shell or a Skewer");
    CHECK(canBeHit(Rule::Pow, Explosion) && !canBeHit(Rule::Pow, Tail), "POW block: shell, blast, Skewer, shoe pound");
    CHECK(canBeHit(ruleForType(3036), Fireball) && canBeHit(ruleForType(3036), Kind13), "Rocky Wrench: every kind");
}

// --- In the game ---
static void put(LevelViewer& v, const char* group, nlohmann::json o) {
    nlohmann::json& list = v.levelData()[group];
    if (!list.is_array()) list = nlohmann::json::array();
    list.push_back(std::move(o));
    v.objectsChanged();
}

static int liveOf(const LevelViewer& v, int type) {
    int n = 0;
    for (const Enemy& e : v.enemies())
        n += e.type() == type && e.state() != Enemy::State::Gone && e.state() != Enemy::State::KnockedAway;
    return n;
}

// The game's frame, scaled 2x (same as the proof tools).
static void shot(SDL_Renderer* r, LevelViewer& v, const std::string& dir, const char* name) {
    if (dir.empty()) return;
    static SDL_Texture* world = nullptr;
    if (!world) world = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 416, 240);
    SDL_SetRenderTarget(r, world);
    v.render(1.0);
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, 416, 240, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
    SDL_SetRenderTarget(r, nullptr);
    SDL_Surface* big = SDL_CreateRGBSurfaceWithFormat(0, 832, 480, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_BlitScaled(s, nullptr, big, nullptr);
    const std::string p = dir + "/" + name + ".png";
    IMG_SavePNG(big, p.c_str());
    SDL_FreeSurface(big);
    SDL_FreeSurface(s);
    std::printf("  shot  %s\n", p.c_str());
}

static void inGame(const std::vector<std::string>& dirs, const std::string& shots) {
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("interaction test", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    {
        LevelViewer v(r, dirs);
        v.setStopAtGoal(true);
        auto ticks = [&](int n) { for (int i = 0; i < n; ++i) v.tick(); };

        const auto play = [&](const PlayerInput& in, int n) { for (int i = 0; i < n; ++i) { v.setTestInput(in); v.tick(); } };
        PlayerInput right;
        right.right = true;
        PlayerInput runPress;
        runPress.run = true;

        // Giant Mario walks into a Goomba, a Koopa and a Hammer Bro: his touch (kind 0x10) knocks them all away, and he is not hurt.
        v.newLevel("imgiantplay");
        put(v, "Enemy", {{"Type", 3001}, {"X", 150.0}, {"Y", 208.0}});
        put(v, "Enemy", {{"Type", 3002}, {"X", 190.0}, {"Y", 208.0}});
        put(v, "Enemy", {{"Type", 3015}, {"X", 240.0}, {"Y", 208.0}});
        v.startPlaytest(60, 208);
        v.setPowerState(true, static_cast<int>(powerup::Form::Giant));
        play(PlayerInput{}, 20);
        int shotAt = -1;
        for (int i = 0; i < 160; ++i) {
            play(right, 1);
            if (shotAt < 0 && liveOf(v, 3002) == 0) shotAt = i + 6;  // a few frames after the Koopa flips
            if (i == shotAt) shot(r, v, shots, "giant_knocks_enemies");
        }
        const bool broGone = !v.batch1().hammerBros.empty() && v.batch1().hammerBros[0].knockedAway();
        std::printf("  giant: goomba %d koopa %d bro knocked %d (bros %zu) dying %d x %.0f\n", liveOf(v, 3001), liveOf(v, 3002), broGone,
                    v.batch1().hammerBros.size(), v.dyingTicksForTests(), v.playerX());
        CHECK(liveOf(v, 3001) == 0 && liveOf(v, 3002) == 0 && broGone && v.dyingTicksForTests() == 0,
              "Giant Mario: Goomba, Koopa and Hammer Bro knocked away by his touch, Mario unhurt");

        // Raccoon tail next to a Hammer Bro (a list the tail used to skip).
        v.newLevel("imtailplay");
        put(v, "Enemy", {{"Type", 3015}, {"X", 80.0}, {"Y", 208.0}});
        v.startPlaytest(64, 208);
        v.setPowerState(true, static_cast<int>(powerup::Form::Raccoon));
        play(PlayerInput{}, 2);
        play(runPress, 1);
        play(PlayerInput{}, 6);
        shot(r, v, shots, "tail_hammer_bro");
        CHECK(!v.batch1().hammerBros.empty() && v.batch1().hammerBros[0].knockedAway(), "Tail: knocks away a Hammer Bro beside Mario");

        // Hammer Suit: Mario's hammer flies into a Dry Bones (kind 7 takes it; the hammer used to fly through).
        v.newLevel("imhammerplay");
        put(v, "Enemy", {{"Type", 3025}, {"X", 120.0}, {"Y", 208.0}});
        v.startPlaytest(64, 208);
        v.setPowerState(true, static_cast<int>(powerup::Form::Hammer));
        play(PlayerInput{}, 2);
        bool dbHit = false;
        for (int i = 0; i < 60 && !dbHit; ++i) {
            play(i % 10 == 0 ? runPress : PlayerInput{}, 1);
            dbHit = !v.batch1().dryBones.empty() && v.batch1().dryBones[0].state() == DryBone::State::KnockedAway;
        }
        if (dbHit) shot(r, v, shots, "hammer_dry_bones");
        CHECK(dbHit, "Hammer Suit: Mario's hammer knocks away a Dry Bones");

        // The shared attack, one source at a time, against several lists in one row.
        const auto row = [&](const char* name, int kind, std::vector<int> types, int expectHit) {
            v.newLevel(name);
            float x = 160.0f;
            for (int t : types) { put(v, "Enemy", {{"Type", t}, {"X", x}, {"Y", 208.0}}); x += 40.0f; }
            v.startPlaytest(40, 208);
            v.tick();
            const int n = v.attackEnemies(140.0f, 150.0f, x, 210.0f, kind, 100.0f);
            return n == expectHit;
        };
        CHECK(row("imtail", hit::Tail, {3001, 3015, 3083, 3035}, 4), "Tail: Goomba, Hammer Bro, Rex and Monty Mole all taken");
        CHECK(row("imtail2", hit::Tail, {3020}, 0), "Tail: the Muncher refuses it");
        CHECK(row("imfire", hit::Fireball, {3017, 3025, 3020}, 0), "Fireball kind: Buzzy, Dry Bones and Muncher refuse");
        CHECK(row("imhammer", hit::Hammer, {3025, 3017, 3033}, 3), "Hammer: Dry Bones, Buzzy and Boo all taken");
        CHECK(row("imgiant", hit::Giant, {3001, 3002, 3025, 3015}, 4), "Giant Mario: Goomba, Koopa, Dry Bones, Hammer Bro knocked away");
        CHECK(row("imskew2", hit::Skewer, {3001, 3017, 3033}, 2), "Skewer kind: Goomba and Buzzy yes, Boo no (wired in after b65-play)");

        // Hazards with no knocked-away state (Thwomp, Podoboo, Boulder, Roto Disc, Rugby Ball): the base 0x4a handler knocks them
        // away [C]; each leaves its list as a falling death ghost. A tall box, so a Podoboo in mid-jump is inside it.
        const auto hazards = [&](const char* name, int kind, std::vector<int> types) {
            v.newLevel(name);
            float x = 160.0f;
            for (int t : types) { put(v, "Enemy", {{"Type", t}, {"X", x}, {"Y", 208.0}}); x += 40.0f; }
            v.startPlaytest(40, 208);
            v.tick();
            return v.attackEnemies(140.0f, 0.0f, x + 80.0f, 240.0f, kind, 100.0f);
        };
        CHECK(hazards("imhaz1", hit::Hammer, {3024, 3007, 3075, 3064, 3076}) == 5,
              "Hammer: Thwomp, Podoboo, Boulder, Roto Disc, Rugby Ball all knocked away");
        CHECK(v.batch1().thwomps.empty() && v.batch1().podoboos.empty() && v.batch3().boulders.empty() && v.batch3().rugbyBalls.empty(),
              "Hammer: the knocked hazards leave their lists");
        CHECK(hazards("imhaz2", hit::Tail, {3024, 3007, 3064}) == 0, "Tail: Thwomp, Podoboo and Roto Disc refuse it");
        CHECK(hazards("imhaz3", hit::Tail, {3075, 3076}) == 2, "Tail: Boulder and Rugby Ball taken");
        CHECK(hazards("imhaz4", hit::Giant, {3024, 3007, 3064}) == 3, "Giant Mario: Thwomp, Podoboo and Roto Disc knocked away");
        CHECK(hazards("imhaz7", hit::Hammer, {3056}) == 0 && hazards("imhaz8", hit::Giant, {3056}) == 1 && v.ballNChains().empty(),
              "Ball 'n' Chain: only Giant Mario (kind 0x10) knocks it away");
        CHECK(hazards("imhaz5", hit::Shell, {3024, 3007, 3075, 3076}) == 3, "Shell: Podoboo, Boulder, Rugby Ball taken; Thwomp refuses");
        hazards("imhaz6", hit::Hammer, {});
        {
            float x = 160.0f;
            for (int t : {3024, 3007, 3075, 3064, 3076}) { put(v, "Enemy", {{"Type", t}, {"X", x}, {"Y", 208.0}}); x += 40.0f; }
            v.startPlaytest(40, 208);
            v.tick();
            CHECK(v.attackEnemies(140.0f, 0.0f, x + 80.0f, 240.0f, hit::Fireball, 100.0f, LevelViewer::AttackLists::Hazards) == 1 &&
                      v.batch3().rugbyBalls.empty(),
                  "Fireball on the hazards: only the Rugby Ball takes it (FUN_004a3cc0)");
        }

        // In play: a kicked Koopa shell slides into Chargin' Chuck: 17 of his 75 (it used to kill him at once), "HitBlock".
        v.newLevel("imshellchuck");
        put(v, "Enemy", {{"Type", 3002}, {"X", 100.0}, {"Y", 208.0}});
        put(v, "Enemy", {{"Type", 3031}, {"X", 220.0}, {"Y", 208.0}});
        v.applySettings();
        v.startPlaytest(40, 208);
        play(PlayerInput{}, 2);
        {
            std::vector<Enemy>& es = v.enemiesForTest();
            if (!es.empty()) { es[0].stomp(0.0f); es[0].kick(0.0f); }
        }
        int chuckShot = -1;
        for (int i = 0; i < 90; ++i) {
            play(PlayerInput{}, 1);
            if (chuckShot < 0 && !v.batch3().chucks.empty() && v.batch3().chucks[0].hp() < 75) chuckShot = i + 2;
            if (i == chuckShot) shot(r, v, shots, "shell_chuck");
        }
        const int chuckHp = v.batch3().chucks.empty() ? -1 : v.batch3().chucks[0].hp();
        std::printf("  shell chuck hp %d\n", chuckHp);
        CHECK(chuckHp == 75 - 17, "Kicked shell on Chargin' Chuck: 17 of 75 HP, once per flash");

        CHECK(hazards("imboss1", hit::Giant, {3008, 3082, 3032, 3042}) == 4, "Giant Mario: Bowser, Dry Bowser, Bowser Jr, Boom Boom defeated");
        CHECK(!v.batch3().boomBooms.empty() && v.batch3().boomBooms[0].defeated() && !v.batch3().bowserJrs.empty() &&
                  v.batch3().bowserJrs[0].defeated(),
              "Giant Mario: the bosses are down (HP zeroed, kind 0x10)");
        CHECK(hazards("imboss2", hit::Tail, {3008, 3032, 3042}) == 2, "Tail: Bowser and Bowser Jr take it, Boom Boom refuses (FUN_00491690)");

        CHECK(hazards("imboss5", hit::Explosion, {3008, 3032, 3042}) == 0, "Bob-omb blast: every boss refuses kind 0xc");

        // Boss damage on 2.1's scale (hit::bossDamage): a hammer takes 17 of Bowser Jr's 50 (x100: 1700 of 5000) and 17 of Chuck's
        // 75; a second hit inside Chuck's 60-tick flash takes nothing [C].
        hazards("imboss3", hit::Hammer, {3032});
        CHECK(!v.batch3().bowserJrs.empty() && v.batch3().bowserJrs[0].hp() == 5000 - 1700, "Hammer on Bowser Jr: 17 of 2.1's 50 HP");
        hazards("imboss4", hit::Hammer, {3031});
        const int chuck1 = v.batch3().chucks.empty() ? -1 : v.batch3().chucks[0].hp();
        v.attackEnemies(140.0f, 0.0f, 260.0f, 240.0f, hit::Hammer, 100.0f);
        const int chuck2 = v.batch3().chucks.empty() ? -1 : v.batch3().chucks[0].hp();
        std::printf("  chuck hp: %d then %d\n", chuck1, chuck2);
        CHECK(chuck1 == 75 - 17 && chuck2 == chuck1, "Hammer on Chargin' Chuck: 17 of 75, none again during his flash");

        hazards("imboss6", hit::Hammer, {3042});
        CHECK(!v.batch3().boomBooms.empty() && v.batch3().boomBooms[0].hp() == 75 - 17, "Hammer on Boom Boom: 17 of 2.1's 75 HP");
        ticks(18);  // after his 16-tick hit flash, so he is drawn every frame
        std::printf("  boom boom hp after the hammer: %d / %d\n", v.batch3().boomBooms.empty() ? -1 : v.batch3().boomBooms[0].hp(), BoomBoom::kHp);
        shot(r, v, shots, "hammer_boom_boom");

        // Banzai Bill: hammer or Giant knocks it away; its death picture falls at its own 4x size.
        CHECK(hazards("imbanzai", hit::Giant, {3069}) == 1 && v.batch3().banzaiBills.empty() && !v.batch3().deathGhosts.empty() &&
                  v.batch3().deathGhosts.back().scale == 4.0f,
              "Giant Mario: Banzai Bill knocked away, its ghost drawn 4x");
        ticks(6);
        shot(r, v, shots, "banzai_knocked");

        // Star Mario walks into a Rex and a Monty Mole (Batch 3 lists had no star code): both knocked away, Mario unhurt.
        v.newLevel("imstar");
        put(v, "Item", {{"Index", 12 * v.level().widthTiles + 3}, {"Type", 2005}});
        put(v, "Enemy", {{"Type", 3083}, {"X", 150.0}, {"Y", 208.0}});
        put(v, "Enemy", {{"Type", 3035}, {"X", 200.0}, {"Y", 208.0}});
        v.applySettings();
        v.startPlaytest(56, 208);
        play(PlayerInput{}, 3);
        const bool starred = v.starTicks() > 0;
        int starShot = -1;
        for (int i = 0; i < 120; ++i) {
            play(right, 1);
            if (starShot < 0 && !v.batch3().rexes.empty() && v.batch3().rexes[0].defeated()) starShot = i + 4;
            if (i == starShot) shot(r, v, shots, "star_rex");
        }
        const bool rexDown = v.batch3().rexes.empty() || v.batch3().rexes[0].defeated();
        const bool moleDown = v.batch3().montyMoles.empty() || v.batch3().montyMoles[0].gone() || v.batch3().montyMoles[0].squashed();
        std::printf("  star: starred %d rex %d mole %d dying %d\n", starred, rexDown, moleDown, v.dyingTicksForTests());
        CHECK(starred && rexDown && moleDown && v.dyingTicksForTests() == 0, "Star Mario: Rex and Monty Mole knocked away, Mario unhurt");

        // A Bob-omb's blast knocks away a Goomba next to it (kind 0x10 to every enemy in the box, FUN_0047dd70) [C].
        v.newLevel("imblast");
        put(v, "Enemy", {{"Type", 3022}, {"X", 200.0}, {"Y", 208.0}, {"Ignited", 1}});
        put(v, "Enemy", {{"Type", 3001}, {"X", 222.0}, {"Y", 208.0}});
        v.applySettings();
        v.startPlaytest(40, 208);
        int blastShot = -1;
        for (int i = 0; i < 300; ++i) {
            play(PlayerInput{}, 1);
            if (i % 30 == 0 && !v.batch3().bobombs.empty() && !v.enemies().empty())
                std::printf("  blast t%d: bomb state %d x %.0f, goomba x %.0f\n", i, static_cast<int>(v.batch3().bobombs[0].state()),
                            v.batch3().bobombs[0].x(), v.enemies()[0].x());
            if (blastShot < 0 && liveOf(v, 3001) == 0) blastShot = i + 3;
            if (i == blastShot) { shot(r, v, shots, "bobomb_blast_goomba"); break; }
        }
        CHECK(blastShot >= 0, "Bob-omb blast: knocks away a Goomba beside it");

        // In play: Giant Mario walks into Boom Boom.
        v.newLevel("imgiantboss");
        put(v, "Enemy", {{"Type", 3042}, {"X", 200.0}, {"Y", 208.0}});
        v.startPlaytest(60, 208);
        v.setPowerState(true, static_cast<int>(powerup::Form::Giant));
        play(PlayerInput{}, 20);
        int bossShot = -1;
        for (int i = 0; i < 120; ++i) {
            play(right, 1);
            if (bossShot < 0 && !v.batch3().boomBooms.empty() && v.batch3().boomBooms[0].defeated()) bossShot = i + 6;
            if (i == bossShot) shot(r, v, shots, "giant_boom_boom");
        }
        std::printf("  giant boss: shot at %d, boom booms %zu, dying %d\n", bossShot, v.batch3().boomBooms.size(), v.dyingTicksForTests());
        CHECK(bossShot >= 0 && v.dyingTicksForTests() == 0,
              "Giant Mario walks into Boom Boom: Boom Boom defeated, Mario unhurt");

        // In play: Giant Mario walks into a still Ball 'n' Chain: the ball is knocked away and the links fly off (FUN_0049abd0).
        v.newLevel("imgiantbnc");
        put(v, "Enemy", {{"Type", 3056}, {"X", 200.0}, {"Y", 168.0}, {"Length", 4}, {"Speed", 0.0}, {"InitialAngle", 90}});
        v.startPlaytest(60, 208);
        v.setPowerState(true, static_cast<int>(powerup::Form::Giant));
        play(PlayerInput{}, 20);
        int bncShot = -1;
        for (int i = 0; i < 120; ++i) {
            play(right, 1);
            if (bncShot < 0 && v.ballNChains().empty()) bncShot = i + 5;
            if (i == bncShot) shot(r, v, shots, "giant_ball_n_chain");
        }
        CHECK(bncShot >= 0 && v.dyingTicksForTests() == 0, "Giant Mario walks into a Ball 'n' Chain: knocked away, Mario unhurt");

        // In play: a Goomba and a Mushroom drop into a Lava pool (map object 1025): they sink (0x4e FallIntoLava, vy +0.15,
        // FUN_00564970 / FUN_005aad60) [C]; they used to walk on through the lava untouched.
        v.newLevel("imlava");
        for (int tx = 12; tx <= 19; ++tx)
            for (int ty = 13; ty < v.level().heightTiles; ++ty) v.editTile(tx, ty, 0);  // a pit
        const int ground = v.level().tileAt(0, 13);
        for (int ty = 9; ty < v.level().heightTiles; ++ty) v.editTile(20, ty, ground);  // its right wall
        put(v, "MapObject", {{"Type", 1025}, {"X", 12}, {"Y", 11}});
        put(v, "Enemy", {{"Type", 3001}, {"X", 230.0}, {"Y", 150.0}});
        put(v, "Item", {{"Index", 8 * v.level().widthTiles + 17}, {"Type", 2002}});
        v.applySettings();
        v.startPlaytest(40, 208);
        bool goombaSank = false, shroomSank = false;
        float goombaY0 = 0, goombaY1 = 0;
        int lavaShot = -1;
        for (int i = 0; i < 200; ++i) {
            play(PlayerInput{}, 1);
            for (const Enemy& e : v.enemies())
                if (e.type() == 3001 && e.sinkingInLiquid()) {
                    if (!goombaSank) { goombaSank = true; goombaY0 = e.y(); lavaShot = i + 6; }
                    goombaY1 = e.y();
                }
            for (const Item& it : v.items()) shroomSank = shroomSank || it.sinkingInLiquid();
            if (i == lavaShot) shot(r, v, shots, "lava_goomba_sinks");
        }
        std::printf("  lava: goomba sank %d (%.2f -> %.2f), mushroom sank %d\n", goombaSank, goombaY0, goombaY1, shroomSank);
        CHECK(goombaSank && goombaY1 > goombaY0 && shroomSank, "Lava: a Goomba and a Mushroom sink in it (0x4e, vy +0.15)");

        // In play: a Rex dropped into the same Lava pool sinks too (every class's slot 43, FUN_00564970) [C]: its picture sinks
        // upright as a death ghost, no points.
        v.newLevel("imlava2");
        for (int tx = 12; tx <= 19; ++tx)
            for (int ty = 13; ty < v.level().heightTiles; ++ty) v.editTile(tx, ty, 0);
        for (int ty = 9; ty < v.level().heightTiles; ++ty) v.editTile(20, ty, ground);
        put(v, "MapObject", {{"Type", 1025}, {"X", 12}, {"Y", 11}});
        put(v, "Enemy", {{"Type", 3083}, {"X", 230.0}, {"Y", 150.0}});
        v.applySettings();
        v.startPlaytest(40, 208);
        const int lavaScore0 = v.score();
        bool rexSank = false;
        int rexShot = -1;
        for (int i = 0; i < 200; ++i) {
            play(PlayerInput{}, 1);
            for (const auto& g : v.batch3().deathGhosts)
                if (g.type == 3083 && g.sink && !rexSank) { rexSank = true; rexShot = i + 8; }
            if (i == rexShot) shot(r, v, shots, "lava_rex_sinks");
        }
        std::printf("  lava rex: sank %d, score %d -> %d\n", rexSank, lavaScore0, v.score());
        CHECK(rexSank && v.score() == lavaScore0, "Lava: a Rex sinks in it too, no points (0x4e)");

        // In play: the stage-wide LiquidLayer 4 (Lava) fills a pit; a Goomba dropped into it sinks (BgLava's rect goes in the
        // stage's lava list, FUN_0060c630 / FUN_0060ce80) [C]. It used to be drawn only.
        v.newLevel("imlavalayer");
        for (int tx = 12; tx <= 19; ++tx)
            for (int ty = 13; ty < v.level().heightTiles; ++ty) v.editTile(tx, ty, 0);
        for (int ty = 9; ty < v.level().heightTiles; ++ty) v.editTile(20, ty, ground);
        v.levelData()["LiquidLayer"] = 4;
        v.levelData()["LiquidLayerHeight"] = 1;
        put(v, "Enemy", {{"Type", 3001}, {"X", 230.0}, {"Y", 150.0}});
        v.applySettings();
        v.startPlaytest(40, 208);
        bool layerSank = false;
        int layerShot = -1;
        for (int i = 0; i < 300; ++i) {
            play(PlayerInput{}, 1);
            for (const Enemy& e : v.enemies())
                if (e.type() == 3001 && e.sinkingInLiquid() && !layerSank) { layerSank = true; layerShot = i + 4; }
            if (i == layerShot) shot(r, v, shots, "lava_layer_goomba_sinks");
        }
        std::printf("  lava layer: goomba sank %d\n", layerSank);
        CHECK(layerSank, "LiquidLayer Lava: a Goomba falling into it sinks (BgLava in the lava list)");

        // In play: a Rex and Boom Boom standing on Safe Blocks (tile 138) are gone in a puff of star dust, with no points (every
        // enemy class's slot 357 is FUN_005aa3a0 -> state 0xaa "Dead", bosses included) [C]; only the main list did it before.
        v.newLevel("imsafe");
        for (int tx = 11; tx <= 16; ++tx) v.editTile(tx, 13, 138);
        put(v, "Enemy", {{"Type", 3083}, {"X", 200.0}, {"Y", 208.0}});
        put(v, "Enemy", {{"Type", 3042}, {"X", 240.0}, {"Y", 208.0}});
        v.applySettings();
        v.startPlaytest(40, 208);
        const int score0 = v.score();
        int safeShot = -1;
        for (int i = 0; i < 40; ++i) {
            play(PlayerInput{}, 1);
            const bool rexGone = v.batch3().rexes.empty() || v.batch3().rexes[0].defeated();
            const bool bbGone = v.batch3().boomBooms.empty() || v.batch3().boomBooms[0].defeated();
            if (safeShot < 0 && rexGone && bbGone) safeShot = i + 2;
            if (i == safeShot) shot(r, v, shots, "safe_block_rex_boom_boom");
        }
        std::printf("  safe block: shot at %d, score %d -> %d\n", safeShot, score0, v.score());
        CHECK(safeShot >= 0 && v.score() == score0, "Safe Block: Rex and Boom Boom on it are gone, no points (FUN_005aa3a0)");

        // In play: a Down Skewer comes down on a Goomba walking under it (kind 0xd, FUN_00498050 [C]; it used to pass through).
        v.newLevel("imskewer");
        for (int tx = 14; tx <= 22; ++tx) v.editTile(tx, 4, 4);
        put(v, "Enemy", {{"Type", 3045}, {"X", 16 * 16 + 8}, {"Y", 7 * 16}, {"Direction", 0}, {"Length", 6}});
        put(v, "Enemy", {{"Type", 3001}, {"X", 350.0}, {"Y", 208.0}});
        v.applySettings();
        v.startPlaytest(40, 208);
        int skShot = -1;
        for (int i = 0; i < 400; ++i) {
            play(PlayerInput{}, 1);  // no input held over from the test before
            if (skShot < 0 && liveOf(v, 3001) == 0) skShot = i + 4;
            if (i == skShot) { shot(r, v, shots, "skewer_goomba"); break; }
        }
        CHECK(skShot >= 0, "Skewer: comes down on a Goomba and knocks it away");

        // In play: Fire Mario's fireballs take a Rex (no fire code before) and bounce off a Muncher (its rule refuses kind 2).
        const auto fireAt = [&](const char* name, int type, const char* shotName) {
            v.newLevel(name);
            put(v, "Enemy", {{"Type", type}, {"X", 180.0}, {"Y", 208.0}});
            v.startPlaytest(120, 208);
            v.setPowerState(true, static_cast<int>(powerup::Form::Fire));
            play(PlayerInput{}, 2);
            bool shotDone = false;
            for (int i = 0; i < 60; ++i) {
                play(i % 12 == 0 ? runPress : PlayerInput{}, 1);
                if (!shotDone && shotName && i == 14) { shot(r, v, shots, shotName); shotDone = true; }
            }
        };
        fireAt("imfirerex", 3083, "fireball_rex");
        CHECK(v.batch3().rexes.empty() || v.batch3().rexes[0].defeated(), "Fireball: knocks a Rex out");
        fireAt("imfiremuncher", 3020, nullptr);
        CHECK(liveOf(v, 3020) == 1, "Fireball: a Muncher refuses it (stays)");

        // In play: Mario's hammer hits a Thwomp resting on the ground beside him.
        v.newLevel("imthwomp");
        put(v, "Enemy", {{"Type", 3024}, {"X", 120.0}, {"Y", 208.0}});
        v.startPlaytest(64, 208);
        v.setPowerState(true, static_cast<int>(powerup::Form::Hammer));
        play(PlayerInput{}, 2);
        int thShot = -1;
        for (int i = 0; i < 60; ++i) {
            play(i % 10 == 0 ? runPress : PlayerInput{}, 1);
            if (thShot < 0 && v.batch1().thwomps.empty()) thShot = i + 8;
            if (i == thShot) shot(r, v, shots, "hammer_thwomp");
        }
        CHECK(v.batch1().thwomps.empty(), "Hammer Suit: Mario's hammer knocks a Thwomp away");

        // Fire Mario throws fireballs at Dry Bowser: they bounce off (canBeHit FUN_00473160 refuses kind 2) [C]; his HP stays.
        v.newLevel("imdrybowser");
        put(v, "Enemy", {{"Type", 3082}, {"X", 200.0}, {"Y", 208.0}});
        v.startPlaytest(120, 208);
        v.setPowerState(true, static_cast<int>(powerup::Form::Fire));
        play(PlayerInput{}, 2);
        const int hp0 = v.batch3().dryBowsers.empty() ? -1 : v.batch3().dryBowsers[0].hp();
        bool dbShot = false;
        for (int i = 0; i < 40; ++i) {
            play(i % 12 == 0 ? runPress : PlayerInput{}, 1);
            if (!dbShot && i == 9) { shot(r, v, shots, "dry_bowser_fireball"); dbShot = true; }
        }
        const int hp1 = v.batch3().dryBowsers.empty() ? -2 : v.batch3().dryBowsers[0].hp();
        CHECK(hp0 > 0 && hp1 == hp0, "Dry Bowser: Mario's fireballs bounce off, his HP stays");

        // The block bump under a crate (message 0x33): a Wooden crate on a ? block takes 1 HP, an Ice one 3 [C].
        v.newLevel("imbump");
        for (int tx = 11; tx <= 13; ++tx) v.editTile(tx, 10, 2);  // ? blocks, their top at y = 160
        put(v, "EventObject", {{"Type", 6065}, {"X", 192.0}, {"Y", 128.0}, {"SubType", 0}});
        v.applySettings();
        v.startPlaytest(40, 208);
        ticks(30);
        int crate = -1;
        for (size_t i = 0; i < v.batch3().gizmos.size(); ++i)
            if (v.batch3().gizmos[i].type == 6065) crate = static_cast<int>(i);
        const int before = crate >= 0 ? v.batch3().gizmos[crate].crateHp : -1;
        v.hitBlockForTests(12, 10);
        v.tick();
        const int after = crate >= 0 ? v.batch3().gizmos[crate].crateHp : -1;
        CHECK(crate >= 0 && before - after == 1, "? block bump under a Wooden crate: 1 HP (message 0x33)");
        shot(r, v, shots, "bump_crate");

        // A mushroom on a bumped ? block hops: item state 0x33 sets vy -4.0 (FUN_00565770) [C]; with gravity 0.33 that is a rise
        // of about 24 px (it was -3.0, about 14 px).
        v.newLevel("imitemhop");
        for (int tx = 11; tx <= 13; ++tx) v.editTile(tx, 10, 2);
        put(v, "Item", {{"Index", 9 * v.level().widthTiles + 12}, {"Type", 2002}});
        v.applySettings();
        v.startPlaytest(40, 208);
        ticks(2);
        int mush = -1;
        for (size_t i = 0; i < v.items().size(); ++i)
            if (v.items()[i].kind() == Item::Kind::Mushroom) mush = static_cast<int>(i);
        const float y0 = mush >= 0 ? v.items()[mush].y() : 0.0f;
        float top = y0;
        if (mush >= 0) v.hitBlockForTests(static_cast<int>(v.items()[mush].x() / 16.0f), 10);
        for (int i = 0; i < 30 && mush >= 0; ++i) {
            v.tick();
            if (static_cast<size_t>(mush) >= v.items().size()) break;
            top = std::min(top, v.items()[mush].y());
            if (i == 9) shot(r, v, shots, "bump_mushroom_hop");
        }
        std::printf("  item hop: from y %.1f up to %.1f (rise %.1f)\n", y0, top, y0 - top);
        CHECK(mush >= 0 && y0 - top > 19.0f, "? block bump: the mushroom on top hops about 24 px (vy -4.0)");
    }
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
}

int main(int argc, char** argv) {
    table();
    std::vector<std::string> dirs;
    std::string shots;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--shots") && i + 1 < argc) shots = argv[++i];
        else dirs.push_back(argv[i]);
    }
    if (!dirs.empty()) inGame(dirs, shots);
    std::printf("\n%s (%d failures)\n", failures ? "FAILED" : "all passed", failures);
    return failures ? 1 : 0;
}
