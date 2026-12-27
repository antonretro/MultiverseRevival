#pragma once
#include <functional>
#include <memory>
#include <vector>
#include "game/objects/Bobomb.h"
#include "game/objects/Bosses.h"
#include "game/objects/Bowser.h"
#include "game/objects/Cannon.h"
#include "game/objects/ConveyorBelt.h"
#include "game/objects/CustomEnemy.h"
#include "game/objects/Enemy.h"
#include "game/objects/EnemyGenerator.h"
#include "game/objects/EnemyStop.h"
#include "game/objects/ExtendedEnemies.h"
#include "game/objects/GizmosBatch4.h"
#include "game/objects/GoalBox.h"
#include "game/objects/Item.h"
#include "game/objects/LightBlock.h"
#include "game/objects/LoopFlag.h"
#include "game/objects/LoopHandler.h"
#include "game/objects/NonPlayerCharacter.h"
#include "game/objects/PowBlock.h"
#include "game/objects/Skewer.h"
#include "game/objects/StageTiles.h"
#include "game/objects/Vehicles.h"
#include "game/objects/Wiggler.h"

namespace mvr {

// Complete Batch 3 & Batch 4 state covering all remaining palette objects, vehicles, bosses, extended enemies, and stage tiles.
struct Batch3State {
    std::vector<EnemyGenerator> generators;
    std::vector<LoopHandler> handlers;
    std::vector<LoopFlag> flags;
    std::vector<EnemyStop> enemyStops;
    std::vector<GoalBox> goalBoxes;
    std::vector<ConveyorBelt> conveyors;
    std::vector<PowBlock> powBlocks;
    std::vector<Cannon> cannons;
    std::vector<LightBlock> lightBlocks;
    std::vector<NonPlayerCharacter> npcs;
    std::vector<Wiggler> wigglers;
    std::vector<Bobomb> bobombs;
    std::vector<Skewer> skewers;

    // Vehicles & Helmets
    std::vector<YoshiVehicle> yoshis;
    std::vector<GoombaShoe> shoes;
    std::vector<ClownCar> clownCars;
    struct CarFlame { float px, py, vx, vy; int age = 0; bool alive = true; float x() const { return px; } float y() const { return py; } };
    std::vector<CarFlame> carFlames;  // a Fire Clown Car's big shots (Demo 2.1 BowserFire 0xfa2, source 0xfae)
    std::vector<ShellHelmet> helmets;

    // Bosses
    std::vector<BowserJr> bowserJrs;
    std::vector<BoomBoom> boomBooms;
    std::vector<Bowser> dryBowsers;       // Dry Bowser 3082 runs the Bowser class (Bowser.h, Bosses.h)
    std::vector<BowserFire> dryFlames;    // his fire breath

    // Extended Enemies & Classic Variants
    std::vector<BooEnemy> boos;
    std::vector<StretchEnemy> stretches;
    std::vector<EerieEnemy> eeries;
    std::vector<MontyMole> montyMoles;
    std::vector<RockyWrench> rockyWrenches;
    std::vector<Magikoopa> magikoopas;
    std::vector<FishBone> fishBones;
    std::vector<RexEnemy> rexes;
    std::vector<ChargingChuck> chucks;
    std::vector<RugbyBallEnemy> rugbyBalls;
    std::vector<BoulderEnemy> boulders;
    std::vector<PokeyEnemy> pokeys;
    std::vector<VariantEnemy> variants;
    std::vector<CustomEnemy> customEnemies;                    // 3068 (game/objects/CustomEnemy.h)
    std::shared_ptr<const nlohmann::json> customTemplates;      // the CustomEnemyTemplate list (level + main stage), for transforms

    // Gizmos, Hazards, Environments & Endings
    std::vector<MessageBlock> messageBlocks;
    std::vector<BurnerHazard> burners;
    std::vector<BanzaiBill> banzaiBills;
    std::vector<BanzaiBillBlaster> banzaiBlasters;
    std::vector<MagicOrb> magicOrbs;
    std::vector<StageGizmo> gizmos;
    // Crate (6065) contents, Demo 2.1 vector +0x13c [C]: objects taken out of the live lists at play start (FUN_0058ff30), kept at
    // crate origin + (rx, ry) and drawn by the crate, given back when it breaks (FUN_005037c0). `crate` = index in gizmos.
    struct CrateItem { size_t crate; Item item; float rx, ry; };
    struct CrateEnemy { size_t crate; Enemy enemy; float rx, ry; };
    std::vector<CrateItem> crateItems;
    std::vector<CrateEnemy> crateEnemies;
    // Held objects of the other lists (Bros, batch enemies, POW / Spring / Light Block, vehicles): the object is kept inside
    // `giveBack`, which puts it at the point it is given and back on its own list. type = the object's type id (tests).
    struct CrateOther { size_t crate; int type; float rx, ry; std::function<void(float x, float y)> giveBack; };
    std::vector<CrateOther> crateOthers;
    // What a broken crate gives back this tick, added to the stage lists at the end of the tick (LevelViewer::flushCrateReleases).
    std::vector<std::function<void()>> crateOut;
    // A broken crate's pieces, EffectCrateDebris 0x13cf (FUN_00502ee0 spawns them, tick @004ccf40) [C]: Crate.png frame `frame`,
    // turned by `angle` degrees, a 12 x 12 box. bounce: the 50% roll of the constructor (+0x138 byte); it bounces on landing
    // (again only on higher ground than lastBounceY), else it falls through the ground and off the screen.
    struct CratePiece { float x, y, vx, vy, angle, spin; int frame, age; bool bounce, bounced, onGround; float lastBounceY; };
    std::vector<CratePiece> cratePieces;
    // A defeated Batch 3 enemy flying off (LevelViewer::spawnDeathGhost): knocked up (vy -3), upside down, falling off the screen.
    struct DeathGhost { int type; const char* anim; int frame; float x, y, vx, vy; bool flip; int age; float scale = 1.0f; };
    std::vector<DeathGhost> deathGhosts;
    // A beaten Dry Bowser's three pieces, EffectDryBowserBones 0x13ce: Effect.sprite 0x98 body, 0x99 head, 0x9a bone [C].
    struct DryBone { int kind; float x, y, vx, vy; bool flip; };
    std::vector<DryBone> dryBones;
    WeatherEffect weather;

    // Interactive Tile States
    std::vector<DonutLiftState> donutBlocks;
    std::vector<FlipBlockState> flipBlocks;
    OnOffSystem onOff;
    WeirdMarioForm weirdForm;

    int loops = 0;      // how many times a maze loop has sent Mario back (tests)
    int quakeTimer = 0; // screen earthquake shake ticks triggered by POW block
    int yoshiRider = -1;          // index in yoshis of the Yoshi Mario rides, or -1
    bool yoshiPrevDown = false;   // Down / Run / Jump held last tick (edges for the tongue, spit, dismount, flutter)
    bool yoshiPrevRun = false;
    bool yoshiPrevJump = false;
    bool yoshiWasOnGround = true; // landing edge for the Yellow Yoshi's shock waves
    int yoshiFlightLift = 0;      // test counter: ticks a Blue Yoshi fluttered
    int shoeRider = -1;           // index in shoes of the Goomba's Shoe Mario wears, or -1 [guess rules]
    int clownRider = -1;          // index in clownCars of the Clown Car Mario flies, or -1
    int helmetWorn = -1;          // index in helmets of the helmet Mario wears, or -1
    bool vehPrevDown = false;     // Down / Run held last tick for the shoe and car (their own edges)
    bool vehPrevRun = false;

    void reset() {
        yoshiRider = -1;
        yoshiPrevDown = yoshiPrevRun = yoshiPrevJump = false;
        yoshiWasOnGround = true;
        yoshiFlightLift = 0;
        shoeRider = clownRider = helmetWorn = -1;
        vehPrevDown = vehPrevRun = false;
        generators.clear();
        handlers.clear();
        flags.clear();
        enemyStops.clear();
        goalBoxes.clear();
        conveyors.clear();
        powBlocks.clear();
        cannons.clear();
        lightBlocks.clear();
        npcs.clear();
        wigglers.clear();
        bobombs.clear();
        skewers.clear();
        yoshis.clear();
        shoes.clear();
        clownCars.clear();
        carFlames.clear();
        helmets.clear();
        bowserJrs.clear();
        boomBooms.clear();
        dryBowsers.clear();
        dryFlames.clear();
        boos.clear();
        stretches.clear();
        eeries.clear();
        montyMoles.clear();
        rockyWrenches.clear();
        magikoopas.clear();
        fishBones.clear();
        rexes.clear();
        chucks.clear();
        rugbyBalls.clear();
        boulders.clear();
        pokeys.clear();
        variants.clear();
        customEnemies.clear();
        customTemplates.reset();
        messageBlocks.clear();
        burners.clear();
        banzaiBills.clear();
        banzaiBlasters.clear();
        magicOrbs.clear();
        gizmos.clear();
        crateItems.clear();
        crateEnemies.clear();
        crateOthers.clear();
        crateOut.clear();
        cratePieces.clear();
        deathGhosts.clear();
        dryBones.clear();
        weather = WeatherEffect{};
        donutBlocks.clear();
        flipBlocks.clear();
        onOff = OnOffSystem{};
        weirdForm = WeirdMarioForm{};
        loops = 0;
        quakeTimer = 0;
    }
};

}  // namespace mvr
