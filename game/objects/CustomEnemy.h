#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

namespace mvr {

// 3068 Custom Enemy: an enemy the level's author built from pixel-art pictures (the editor's "Manage CustomEnemy Template").
// Original: demo 2.1 enemy factory FUN_00461130, case 0xbfc (= 3068) @ _global.c l.67285 (PixelArtMetaEnemy / CustomEnemy vftable;
// the ctor names the PixelArtID-Walk, PixelArtID-Jump and PixelArtID-Throw lists) [C]. RTTI vftables: CustomEnemy 00bcadc8
// (384 slots), PixelArtMetaEnemy 00bcff4c (385 slots) [C]. The slot bodies that run the behaviour are NOT read.
//
// What is confirmed [C]: the key list and the option strings (docs/object_index.md, "C1 custom enemy template and custom theme
// formats"; property table _global.c l.110270-110440). What is inferred [I]: the option INDEX order (pointer order of the string
// tables, fits the values seen in the 5 shipped levels), JumpSpeed 3.0
// (a literal at _global.c l.6063). Every runtime number below (speeds, distances, timers, damage per hit) is [guess] unless a
// comment says otherwise: the decomp does not expose them.
//
// Level data: the object (Enemy list, Type 3068, also under SubStage[i].Enemy) carries its own keys and may name a template with
// "TemplateID"; templates live in the level's "CustomEnemyTemplate" list, matched by "ID" [C]. Object keys win over template
// keys [guess; the editor writes both and the shipped objects repeat them].
//
// OURS (the original has no such keys; the original ignores them): MVR_Gravity, MVR_SoundStomp, MVR_SoundHit, MVR_SoundDie,
// MVR_SoundJump, MVR_SoundShoot. See CustomEnemySpec.
//
// Layout: CustomEnemySpec (every key, resolved), CustomEnemy (the pure-logic enemy, no SDL, no LevelViewer: the level and the
// editor preview both use it), game/states/LevelViewerCustomEnemy.cpp (the level glue: Mario, projectiles, sounds, drawing).

// ---- option lists (strings [C] from Mario.exe .rdata 0xc9c808..0xc9c978; index order [I]) -----------------------------------
inline constexpr std::array<const char*, 9> kBehaviorPresetNames{"Custom", "Undefined", "Goomba", "Goombrat", "Hammer Bro",
                                                                 "Bullet Bill", "Nipper Plant", "SkipSquek", "Spike SkipSquek"};
inline constexpr std::array<const char*, 4> kBehaviorNames{"Static", "Stand", "Walk", "Fly"};
inline constexpr std::array<const char*, 4> kWalkStyleNames{"Stupid", "No fall", "Chase player", "Chase player (Smooth)"};
// JumpStyle [C]: Demo 2.1 Mario.exe pointer table 0xc9c8b4..0xc9c8d8 (the property grid's list, _global.c l.6063 "JumpStyle" row ->
// PTR_u_None_00c9c8b4), 10 entries in this order. Behaviour of each: CustomEnemy::jumpTrigger / startJump (FUN_004b2180 stand,
// FUN_004b2370 walk, FUN_004b1790 case 7 jump start, FUN_004b59e0 wall hit, FUN_004b44b0 landing).
inline constexpr std::array<const char*, 10> kJumpStyleNames{"None", "Goomba", "Koopa", "Goomba (only works with Winged)",
                                                             "Koopa (only works with Winged)", "Bowser Jr.", "HammerBro",
                                                             "When player jumps", "When near", "When hit wall"};
inline constexpr std::array<const char*, 5> kSwimStyleNames{"None", "Walk", "CheepCheep", "Red CheepCheep", "Blooper"};
inline constexpr std::array<const char*, 9> kFlyStyleNames{"None", "Straight", "Wave", "Chase (Smooth)(Horz)", "Chase (Rough)",
                                                           "Chase (Smooth)", "Chase (HomingBill)", "Patrol", "Chase (HomingBill-Rolling)"};
inline constexpr std::array<const char*, 3> kWingPositionNames{"None", "Single", "Double"};
inline constexpr std::array<const char*, 5> kRollingStyleNames{"Never", "On ground (constant)", "On ground (dynamic)",
                                                               "Air + fixed on ground", "Always"};
inline constexpr std::array<const char*, 7> kWeaponNames{"None", "Hammer", "FireBall", "IceBall", "Bobomb", "Shell", "FlyingFireBall"};
inline constexpr std::array<const char*, 7> kOnStompNames{"None", "Hurt attacker", "Paralyzed", "Squashed", "Damaged", "Die w/ smoke", "Flip over"};
inline constexpr std::array<const char*, 4> kOnHitNames{"Damaged", "Pushed", "Paralyzed", "Immune"};  // fireball, boomerang, shell, object
inline constexpr std::array<const char*, 3> kOnHitIceNames{"Frozen", "Evaporate", "Immune"};
inline constexpr std::array<const char*, 3> kOnDieNames{"Normal", "Smoke", "Bobomb"};
inline constexpr std::array<const char*, 7> kTransformConditionNames{"None", "After certain HP", "After certain frame", "Nearer than pixel",
                                                                     "Farther than pixel", "Face each other", "Look away"};

enum class Behavior : int { Static, Stand, Walk, Fly };
enum class WalkStyle : int { Stupid, NoFall, Chase, ChaseSmooth };
enum class JumpStyle : int { None, Goomba, Koopa, GoombaWinged, KoopaWinged, BowserJr, HammerBro, WhenPlayerJumps, WhenNear, WhenHitWall };
enum class FlyStyle : int { None, Straight, Wave, ChaseSmoothHorz, ChaseRough, ChaseSmooth, ChaseHoming, Patrol, ChaseHomingRolling };
enum class RollingStyle : int { Never, GroundConstant, GroundDynamic, AirOnly, Always };
enum class Weapon : int { None, Hammer, FireBall, IceBall, Bobomb, Shell, FlyingFireBall };
enum class StompAction : int { None, HurtAttacker, Paralyzed, Squashed, Damaged, DieSmoke, FlipOver };  // OnStomp, OnHitSpinJump
// fire, boomerang, shell, object. Kill (4) is past the editor's list: only a BehaviorPreset sets it (OnHitObject = 4, FUN_004b07a0);
// the hit handler FUN_004b5370 sends any value outside 0..3 to its default branch = killed outright (FUN_00573ae0) [C].
enum class HitAction : int { Damaged, Pushed, Paralyzed, Immune, Kill };
enum class IceAction : int { Frozen, Evaporate, Immune };
enum class DieAction : int { Normal, Smoke, Bobomb };
enum class TransformCondition : int { None, AfterHP, AfterFrame, Nearer, Farther, FaceEachOther, LookAway };

// ---- the resolved template -------------------------------------------------------------------------------------------------
struct CustomEnemySpec {
    static constexpr float kDefaultWalkSpeed = 0.5f;  // [C] Goomba walk speed (Enemy.cpp kWalkSpeed); the template default is [guess]
    static constexpr float kMaxWalkSpeed = 4.0f;      // [guess] clamp for broken values
    static constexpr float kDefaultGravity = 0.15f;   // = walkerFall (ExtendedEnemies.h, the Monty Mole number) [I]; MVR_Gravity overrides (ours)
    static constexpr float kDefaultJumpSpeed = 3.0f;  // [C literal] _global.c l.6063, [I] as the default
    static constexpr int kDefaultHP = 100;            // [C] the one shipped HP is 100; as the default [guess]
    // [C] 16: Demo 2.1's 3068 property list (_global.c l.6454, default 0x10) and the PixelArtAttachable ctor FUN_005af700 ([2] =
    // 0x10). The 8 every shipped level stores is a saved value, not the default: online levels that save none animate at 16.
    static constexpr int kDefaultPixelArtDelay = 16;
    static constexpr int kDefaultAIUpdate = 5;        // [guess] ticks between chase decisions (shipped values are 2..8)

    bool found = false;               // true when the object or its template gave any picture or data; false = placeholder walker
    std::string templateId;           // the TemplateID the object named ("" for none)
    std::string pictureId;            // first ID of PixelArtID-Walk, else PixelArtID ("Imported,Imported_1" -> "Imported")

    // BehaviorPreset index (kBehaviorPresetNames). The spec keeps the stored keys as saved; the enemy applies the preset when it
    // spawns (applyBehaviorPreset, Demo 2.1 FUN_004b07a0 called from the spawn init FUN_004ae480 / FUN_004b06e0) [C].
    int behaviorPreset = 0;
    Behavior behavior = Behavior::Walk;  // missing = Walk [guess] (the old walker)
    float halfWidth = 8.0f;           // HitBoxWidth / 2 (default 8, the walker box [C, walkerTouch callers])
    float height = 16.0f;             // HitBoxHeight (default 16, the walker box [C])
    int aiUpdateFrequency = kDefaultAIUpdate;
    bool canPlayerStandOn = false;    // a solid top Mario can ride
    bool canHurtPlayer = true;        // [guess] default
    bool showHPBar = false;
    // The picture mirrors with the facing. Absent = true [C]: CustomEnemy +0x179, read at CustomEnemy.c:631; Demo 2.1's memory
    // dump holds true for all 5489 Discord-level Custom Enemies without the key (no template carries it); the 4044 that set
    // it are kept. Rolla Koopa Lane's Rolla Koopas faced the other way without this.
    bool ableToFlip = true;
    bool winged = false;
    int wingPosition = 0;             // 0 None, 1 Single, 2 Double
    // Picture lists (comma lists in the data). PixelArtID is the standing / default list.
    std::vector<std::string> pictureIds, walkIds, jumpIds, throwIds;
    int pixelArtDelay = kDefaultPixelArtDelay;  // ticks per picture

    RollingStyle rollingStyle = RollingStyle::Never;
    float rollingSpeed = 0.0f;        // 0 = the walk speed [guess]
    float walkSpeed = kDefaultWalkSpeed;
    WalkStyle walkStyle = WalkStyle::Stupid;
    JumpStyle jumpStyle = JumpStyle::None;
    float jumpSpeed = kDefaultJumpSpeed;
    FlyStyle flyStyle = FlyStyle::None;
    float flyAngle = 0.0f;            // degrees, 0 = right, 90 = up [guess: counter-clockwise]
    float flySpeed = 1.0f;            // [guess] default
    float flyDistance = 0.0f;         // px out and back; 0 = never turns back [guess]
    float flyWaveFrequency = 0.75f;   // [guess] cycles a second (about the Eerie's 0.08 rad a tick)
    float flyWaveAmount = 16.0f;      // [guess] px (the Eerie's amplitude)
    int swimStyle = 0;                // read only: the water rules for custom enemies are not built [guess]
    Weapon weapon = Weapon::None;
    int weaponInterval = 0;           // seconds between attempts; 0 = every half second [guess]
    int weaponChance = 100;           // percent per attempt
    bool canBeEaten = true;           // Yoshi may swallow it [guess default]; read only (no rule yet)
    bool canInteractWithEnemies = false;  // read only (no rule yet)

    StompAction onStomp = StompAction::None;       // None = Squashed [guess], see CustomEnemy::checkMario
    StompAction onHitSpinJump = StompAction::None; // None = the OnStomp reaction [guess]
    HitAction onHitFireBall = HitAction::Damaged;
    IceAction onHitIceBall = IceAction::Frozen;
    HitAction onHitBoomerang = HitAction::Damaged;
    HitAction onHitShell = HitAction::Damaged;
    HitAction onHitObject = HitAction::Damaged;
    DieAction onDie = DieAction::Normal;
    TransformCondition transformCondition = TransformCondition::None;
    double transformConditionValue = 0.0;
    int transformDelay = 0;           // ticks the condition must hold [guess]
    std::string transformId;          // template to turn into
    bool transformKeepPowerUp = false;
    int hp = kDefaultHP;
    int powerUp = 0;                  // the item it carries; read, not dropped yet [guess]

    // OURS (MVR_ keys, ignored by the original). Empty sound = the default for the event.
    float gravity = kDefaultGravity;  // MVR_Gravity
    std::string soundStomp, soundHit, soundDie, soundJump, soundShoot;  // MVR_SoundStomp / Hit / Die / Jump / Shoot (names as playSE takes them)

    const std::string& firstPicture() const { return pictureId; }
};

// obj: the Enemy-list object (Type 3068). templates: the level's "CustomEnemyTemplate" array, or nullptr when the level has none.
// Never throws; a missing template or picture gives found == false (a walker with the placeholder frame). Object keys first, then
// the TemplateID template.
CustomEnemySpec resolveCustomEnemy(const nlohmann::json& obj, const nlohmann::json* templates);
// A template entry alone (no object): the editor preview. found is true.
CustomEnemySpec resolveCustomTemplate(const nlohmann::json& tpl);
// The template with that ID in a "CustomEnemyTemplate" array, or nullptr.
const nlohmann::json* findCustomTemplate(const nlohmann::json* templates, const std::string& id);

// BehaviorPreset (Demo 2.1 FUN_004b07a0, _global.c l.126121-126218 [C]): a preset other than Custom (0) / Undefined (1) overwrites
// the behaviour keys with fixed values when the enemy spawns (and when the editor changes the preset, FUN_0049db30 l.110731).
// The editor then hides the Walk / Jump / Fly / Interaction / Attack / Behavior rows (FUN_0049e230 l.110988). Fields not named by
// the preset keep their stored values (JumpSpeed, WalkSpeed, HP, pictures...). The CustomEnemy constructor calls this.
void applyBehaviorPreset(CustomEnemySpec& s);

// ---- one custom enemy definition as plain JSON (docs/CUSTOM_ENEMY_SCHEMA.md) --------------------------------------------------
// The definition is exactly the object the editor saves in the level's "CustomEnemyTemplate" list (and on a placed 3068): option
// keys as indexes, numbers, booleans, picture lists as comma strings. Level loading and saving never go through these (2.1 stages
// keep every byte); they are for tools, docs and the template editor's import / export.
// spec -> definition: every 2.1 key, plus the MVR_ keys only when they differ from the defaults (so a 2.1 template stays 2.1).
nlohmann::json customEnemyDefinitionToJson(const CustomEnemySpec& s);
// definition -> spec (= resolveCustomTemplate).
CustomEnemySpec customEnemyDefinitionFromJson(const nlohmann::json& def);
// Text read: must parse and be a JSON object; every known key must have the schema's type (number / bool / string). Unknown keys
// are kept. On failure returns false and says why in *error.
bool readCustomEnemyDefinition(const std::string& text, nlohmann::json& out, std::string* error = nullptr);
// Text write: 2-space indented JSON, keys in the object's order.
std::string writeCustomEnemyDefinition(const nlohmann::json& def);

// ---- the enemy -------------------------------------------------------------------------------------------------------------
enum class HitKind { FireBall, IceBall, Boomerang, Shell, Object, SpinJump };
enum class HitResult { Ignored, Damaged, Killed, Pushed, Paralyzed, Immune, Frozen, Evaporated, Squashed, HurtAttacker };

// A shot the level turns into its own projectile (hammer, fireball, iceball, bobomb, shell, flying fireball).
struct FireRequest {
    Weapon weapon = Weapon::None;
    float x = 0, y = 0;  // the hand
    int dir = -1;        // -1 left, 1 right
    float targetY = 0;   // Mario's feet when it fired (FlyingFireBall)
};

// What happened since the last takeEvents(): sounds to play (names as playSE takes them), shots, effects.
struct CustomEnemyEvents {
    std::vector<std::string> sounds;
    std::vector<FireRequest> fires;
    bool smoke = false;       // a puff of smoke where it died (OnDie Smoke / Die w/ smoke)
    bool explode = false;     // an explosion where it died (OnDie Bobomb)
    bool transformed = false; // it turned into another template this tick
    int dropPowerUp = 0;      // the PowerUp it carried, when it died [not dropped by the level yet]
};

// What Mario's box did against it this tick.
struct CustomEnemyContact {
    bool touched = false;
    bool stomp = false;    // Mario bounces
    bool hurt = false;     // Mario is hurt
    bool standOn = false;  // Mario stands on the top (CanPlayerStandOn, or frozen)
    float standY = 0;      // the top
    float carryDx = 0, carryDy = 0;  // how far it moved this tick (carry Mario by this)
};

class CustomEnemy {
public:
    enum class Mode { Alive, Squashed, Knocked, Gone };
    using SolidFn = std::function<bool(int tx, int ty)>;

    static constexpr int kDamagePerHit = 100;     // [guess] so HP 100 = one hit, HP 300 = three
    static constexpr int kHitInvulnTicks = 20;    // [guess] no second hit right after one
    static constexpr int kParalyzeTicks = 240;    // [guess]
    static constexpr int kFreezeTicks = 360;      // [I] the frozen-enemy rule (Enemy::freeze 360, ours)
    static constexpr int kPushTicks = 15;         // [guess]
    static constexpr float kPushSpeed = 3.0f;     // [guess]
    static constexpr int kSquashTicks = 30;       // [guess]
    static constexpr float kMarioHalfW = 6.0f, kMarioH = 16.0f;  // Mario's box for the distance rules [C Player::kHalfWidth / kSmallHeight]

    CustomEnemy(float x, float y, CustomEnemySpec spec, std::shared_ptr<const nlohmann::json> templates = {});

    // One-way tops (semi-solid tiles and platforms): landed on from above and walked on, like the other walkers (Enemy.cpp
    // fall: Solid or SemiSolid) [I]. Without it a custom enemy on a cloud / semi-solid row fell through and its picture sank
    // into the ground (MINECRAFT's creepers). Empty = none.
    void setPlatformTest(SolidFn platform) { platform_ = std::move(platform); }

    // One tick. solid(tx, ty): tile test. floorY: the lowest it may fall (stage bottom). marioFacing: -1 / 1 / 0 (unknown).
    template <typename SolidT>
    void tick(const SolidT& solid, float floorY, float marioX = 1.0e9f, float marioY = 1.0e9f, int marioFacing = 0) {
        tickImpl(SolidFn(std::cref(solid)), floorY, marioX, marioY, marioFacing);
    }

    // Mario's box (feet mx, my; width mw, height mh), vertical speed and last tick's feet. Mario stomps when falling with his feet
    // within 6 px of the top (the walkers' rule); spinning uses OnHitSpinJump. The enemy reacts here (a stomp can kill it).
    CustomEnemyContact checkMario(float mx, float my, float mw, float mh, float marioVy, float prevMy, bool marioSpinning = false);

    // A projectile or thrown thing hit it. fromX: where the thing was (the push direction).
    HitResult hit(HitKind kind, float fromX = 0.0f);
    // Star power, a tail swipe, anything that just removes it (flipped away).
    void knockOut(float fromX);

    CustomEnemyEvents takeEvents();

    // Mario's ground state and vertical speed this tick (JumpStyle 7 "When player jumps"); call before tick().
    void setMarioMotion(bool onGround, float vy) { marioOnGround_ = onGround; marioVy_ = vy; }
    bool jumping() const { return jumping_; }  // in 2.1's jump state (7): from the take-off until it lands

    // --- state for drawing / the level ---
    float x() const { return x_; }
    float y() const { return y_; }
    void setPosition(float x, float y) {  // a crate lets it out (LevelViewer::releaseCrate)
        originX_ += x - x_;
        originY_ += y - y_;
        x_ = prevX_ = x;
        y_ = prevY_ = y;
    }
    float halfWidth() const { return spec_.halfWidth; }
    float height() const { return spec_.height; }
    Mode mode() const { return mode_; }
    bool gone() const { return mode_ == Mode::Gone; }
    bool alive() const { return mode_ == Mode::Alive; }
    int hp() const { return hp_; }
    int maxHp() const { return maxHp_; }
    float hpRatio() const { return maxHp_ > 0 ? static_cast<float>(hp_ < 0 ? 0 : hp_) / static_cast<float>(maxHp_) : 0.0f; }
    bool faceLeft() const { return faceLeft_; }
    int weaponTimer() const { return weaponTimer_; }  // ticks since the last shot (read-only, for the level bot)
    void setFaceLeft(bool left) { faceLeft_ = left; heading_ = left ? 180.0f : 0.0f; }  // start facing (the level may set it)
    bool grounded() const { return grounded_; }
    bool frozen() const { return frozen_ > 0; }
    bool paralyzed() const { return paralyzed_ > 0; }
    bool flashing() const { return invuln_ > 0 && ((invuln_ / 3) & 1); }  // blink while it cannot be hit again
    float vx() const { return vx_; }
    float vy() const { return vy_; }
    const CustomEnemySpec& spec() const { return spec_; }
    // In play at all? Not when neither the object nor a template gave a picture or data (found == false): Demo 2.1's
    // CustomEnemy is a PixelArtMetaEnemy (FUN_00461130 case 0xbfc [C]) made only of its pixel-art lists, so with none
    // there is nothing to see or touch [I]. Play skips it (no draw, no move, no contact, no hits); the editor still shows
    // the placeholder so it can be selected (Beta 6, "Bowser's Snow Base").
    bool inPlay() const { return spec_.found; }
    // The art faces right and is mirrored while heading left [C]: with AbleToFlip the move sets the flip flag +0xf0 = (vx < 0)
    // (CustomEnemy.c:3161-3162); Rolla Koopa Lane's 2.1 capture shows its right-facing Rolla Koopas mirrored as they set off left.
    bool flipX() const { return spec_.ableToFlip && faceLeft_; }
    bool flipY() const { return mode_ == Mode::Knocked; }
    // Placed flip (the level's "FlipH" / "FlipV", the keys the original gives Pixel Art; ours on enemies, Anthony: "a
    // setting to flip enemies upside down"): only the drawing is mirrored, around the enemy's box; the box never changes.
    void setArtFlip(bool h, bool v) { artFlipH_ = h; artFlipV_ = v; }
    bool artFlipH() const { return artFlipH_; }
    bool artFlipV() const { return artFlipV_; }
    bool artFlipH_ = false, artFlipV_ = false;
    float rotation() const { return rotation_; }                  // degrees: rolling / homing
    float squashScale() const { return mode_ == Mode::Squashed ? 0.4f : 1.0f; }
    int age() const { return age_; }
    // The picture to draw now: the throw / jump / walk / base list, one picture every PixelArtDelay ticks. "" = none.
    std::string currentPictureId() const;
    bool rolling() const;
    bool winged() const;  // Winged, or a winged JumpStyle

private:
    void tickImpl(const SolidFn& solid, float floorY, float mx, float my, int mFacing);
    bool fall(const SolidFn& solid, float floorY);
    bool wallAhead(const SolidFn& solid, int dir) const;
    bool groundAhead(const SolidFn& solid, int dir) const;
    void walkX(const SolidFn& solid, float mx);
    void fly(const SolidFn& solid, float mx, float my);
    void moveAlong(bool patrol);
    bool jumpTrigger(const SolidFn& solid, float mx, float my);
    void startJump(const SolidFn& solid);
    bool canDropDown(const SolidFn& solid) const;
    void jumpMove(const SolidFn& solid, float floorY);
    void land();
    bool hitWallJump();
    void weaponLogic(float mx, float my);
    void updateRotation(float dx);
    bool conditionMet(float mx, float my, int mFacing) const;
    void applyTransform(const CustomEnemySpec& next);
    void die(int style, float fromX, bool smoke = false);  // 0 squash, 1 knock away; OnDie may turn it into smoke / an explosion
    int damage();                                          // 0 ignored (just hit), 1 damaged, 2 killed (not yet removed)
    HitResult applyAction(StompAction a, float fromX);
    void sound(const std::string& custom, const char* fallback);
    int percent();
    float gapTo(float mx, float my) const;

    CustomEnemySpec spec_;
    std::shared_ptr<const nlohmann::json> templates_;
    float x_, y_, prevX_, prevY_;
    float originX_, originY_;
    float vx_ = 0, vy_ = 0;
    bool faceLeft_ = true;
    bool grounded_ = false;
    Mode mode_ = Mode::Alive;
    int modeTimer_ = 0;
    int hp_, maxHp_;
    int invuln_ = 0, frozen_ = 0, paralyzed_ = 0, pushTimer_ = 0;
    float pushVx_ = 0;
    int age_ = 0, animTick_ = 0;
    mutable std::string heldPicture_;  // the picture it froze on (shown until it thaws)
    int throwTimer_ = 0, weaponTimer_ = 0, aiTimer_ = 0, patrolPause_ = 0, transformHold_ = 0;
    float flyDir_ = 1.0f, flyTravel_ = 0, waveT_ = 0, heading_ = 180.0f, rotation_ = 0, svx_ = 0, svy_ = 0;
    float lastMarioY_ = 0;
    bool marioOnGround_ = true;
    float marioVy_ = 0;
    // The jump state (Demo 2.1 field offsets in brackets, FUN_004b1790 / FUN_004b2c30 / FUN_004b44b0 / FUN_004b59e0 [C]).
    bool jumping_ = false;          // in state 7
    int stateTicks_ = 0;            // [+0xe8] ticks since it entered the stand / walk state (landed or spawned) [I: state timer]
    int jumpCycle_ = 0;             // [+0x284] Goomba hop count (small, small, big) / Bowser Jr. 4-step pattern
    int hammerMode_ = 0;            // [+0x294] Hammer Bro: 1 jump up, 2 drop down
    float jumpStartX_ = 0, jumpStartY_ = 0;  // [+0x288 / +0x28c] where the jump began
    bool jumpCleared_ = true;       // [+0x290] When hit wall: the last jump landed elsewhere (not the same height within 4 px)
    bool landedAfterJump_ = false;  // [+0x291] it landed since the last take-off
    float jumpVx_ = 0;              // [+0x88] horizontal speed kept through the jump
    float lastWalkDx_ = 0;          // how far the last walk tick moved it (the vx the jump keeps)
    bool wallJump_ = false;         // When hit wall: the walk met a wall ahead this tick, jump
    bool transformedThisTick_ = false;
    SolidFn platform_;
    uint32_t rng_;
    CustomEnemyEvents events_;
};

}  // namespace mvr
