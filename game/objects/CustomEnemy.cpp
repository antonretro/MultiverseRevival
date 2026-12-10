// 3068 Custom Enemy: the template reader (every key of the C1 list) and the pure-logic enemy. Rules and evidence labels: CustomEnemy.h
// and docs/object_index.md ("B12 custom enemy (3068)"). Every runtime number here is a [guess] unless CustomEnemy.h says otherwise.
#include "game/objects/CustomEnemy.h"
#include <algorithm>
#include <cctype>
#include <cmath>

namespace mvr {

using nlohmann::json;

namespace {

constexpr float kPi = 3.14159265358979f;
constexpr float kChaseAccel = 0.01f;    // [C value] the Boo's chase acceleration (ExtendedEnemies.h BooEnemy), borrowed
constexpr float kHomingTurn = 2.0f;     // [guess] degrees a tick a homing flyer may turn
constexpr int kPatrolPause = 30;        // [guess] ticks a patrol waits at each end
constexpr int kThrowPose = 20;          // [guess] ticks the throw pictures show after a shot
constexpr float kRollTurnPerTick = 6.0f;// [guess] degrees a tick for HomingBill-Rolling

const json* pick(const json* obj, const json* tpl, const char* key) {
    if (obj) {
        if (auto it = obj->find(key); it != obj->end() && !it->is_null()) return &*it;
    }
    if (tpl) {
        if (auto it = tpl->find(key); it != tpl->end() && !it->is_null()) return &*it;
    }
    return nullptr;
}

bool toNumber(const json* v, double& out) {
    if (!v) return false;
    if (v->is_number()) { out = v->get<double>(); return true; }
    if (v->is_boolean()) { out = v->get<bool>() ? 1.0 : 0.0; return true; }
    if (v->is_string()) {
        try {
            size_t used = 0;
            const std::string s = v->get<std::string>();
            const double d = std::stod(s, &used);
            if (used > 0) { out = d; return true; }
        } catch (...) {}
    }
    return false;
}

// Clamped to +-1e9 (NaN = the default) so the int casts below stay defined for any number an internet level holds.
double num(const json* v, double def) {
    double d = def;
    if (!toNumber(v, d) || d != d) return def;
    return std::clamp(d, -1.0e9, 1.0e9);
}

bool flag(const json* v, bool def) {
    if (!v) return def;
    if (v->is_boolean()) return v->get<bool>();
    double d = 0;
    if (toNumber(v, d)) return d != 0.0;
    return def;
}

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// An option: the index as a number, or the option's own text. Out of range gives the default.
template <size_t N>
int option(const json* v, const std::array<const char*, N>& names, int def) {
    if (!v) return def;
    double d = 0;
    if (v->is_string()) {
        const std::string s = lower(v->get<std::string>());
        for (size_t i = 0; i < N; ++i)
            if (lower(names[i]) == s) return static_cast<int>(i);
    }
    if (toNumber(v, d)) {
        const int i = static_cast<int>(d);
        return i >= 0 && i < static_cast<int>(N) ? i : def;
    }
    return def;
}

std::string trim(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t"), b = s.find_last_not_of(" \t");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

// A comma list: "Imported,Imported_1" -> {"Imported", "Imported_1"}. Blank entries are dropped.
std::vector<std::string> splitIds(const json* v) {
    std::vector<std::string> out;
    if (!v || !v->is_string()) return out;
    const std::string s = v->get<std::string>();
    size_t start = 0;
    while (start <= s.size()) {
        const size_t comma = s.find(',', start);
        const std::string part = trim(s.substr(start, comma == std::string::npos ? std::string::npos : comma - start));
        if (!part.empty()) out.push_back(part);
        if (comma == std::string::npos) break;
        start = comma + 1;
    }
    return out;
}

float clampf(double v, double lo, double hi) { return static_cast<float>(v < lo ? lo : v > hi ? hi : v); }

CustomEnemySpec resolveFrom(const json* obj, const json* tpl) {
    CustomEnemySpec s;
    auto get = [&](const char* key) { return pick(obj, tpl, key); };

    if (tpl) {
        if (auto it = tpl->find("ID"); it != tpl->end() && it->is_string()) s.templateId = it->get<std::string>();
    }
    if (obj) {
        if (auto it = obj->find("TemplateID"); it != obj->end() && it->is_string()) s.templateId = it->get<std::string>();
    }

    s.pictureIds = splitIds(get("PixelArtID"));
    s.walkIds = splitIds(get("PixelArtID-Walk"));
    s.jumpIds = splitIds(get("PixelArtID-Jump"));
    s.throwIds = splitIds(get("PixelArtID-Throw"));
    s.pictureId = !s.walkIds.empty() ? s.walkIds[0] : (!s.pictureIds.empty() ? s.pictureIds[0] : std::string());
    s.found = tpl != nullptr || !s.pictureId.empty();

    s.behaviorPreset = option(get("BehaviorPreset"), kBehaviorPresetNames, 0);
    s.behavior = static_cast<Behavior>(option(get("Behavior"), kBehaviorNames, static_cast<int>(Behavior::Walk)));
    if (const json* w = get("HitBoxWidth"); w && num(w, 0) > 0.0) s.halfWidth = static_cast<float>(num(w, 16)) * 0.5f;
    if (const json* h = get("HitBoxHeight"); h && num(h, 0) > 0.0) s.height = static_cast<float>(num(h, 16));
    s.aiUpdateFrequency = std::max(1, static_cast<int>(num(get("AIUpdateFrequency"), CustomEnemySpec::kDefaultAIUpdate)));
    s.canPlayerStandOn = flag(get("CanPlayerStandOn"), false);
    s.canHurtPlayer = flag(get("CanHurtPlayer"), true);
    s.showHPBar = flag(get("ShowHPBar"), false);
    s.ableToFlip = flag(get("AbleToFlip"), true);  // absent = true in Demo 2.1 [C] (CustomEnemy.h)
    s.winged = flag(get("Winged"), false);
    s.wingPosition = option(get("WingPosition"), kWingPositionNames, 0);
    s.pixelArtDelay = std::clamp(static_cast<int>(num(get("PixelArtDelay"), CustomEnemySpec::kDefaultPixelArtDelay)), 1, 0x7fff);

    s.rollingStyle = static_cast<RollingStyle>(option(get("RollingStyle"), kRollingStyleNames, 0));
    s.rollingSpeed = clampf(num(get("RollingSpeed"), 0.0), 0.0, 16.0);
    s.walkSpeed = clampf(num(get("WalkSpeed"), CustomEnemySpec::kDefaultWalkSpeed), 0.0, CustomEnemySpec::kMaxWalkSpeed);
    s.walkStyle = static_cast<WalkStyle>(option(get("WalkStyle"), kWalkStyleNames, 0));
    s.jumpStyle = static_cast<JumpStyle>(option(get("JumpStyle"), kJumpStyleNames, 0));
    s.jumpSpeed = clampf(num(get("JumpSpeed"), CustomEnemySpec::kDefaultJumpSpeed), 0.0, 12.0);
    s.flyStyle = static_cast<FlyStyle>(option(get("FlyStyle"), kFlyStyleNames, 0));
    s.flyAngle = static_cast<float>(num(get("FlyAngle"), 0.0));
    s.flySpeed = clampf(num(get("FlySpeed"), 1.0), 0.0, 16.0);
    s.flyDistance = clampf(num(get("FlyDistance"), 0.0), 0.0, 4096.0);
    s.flyWaveFrequency = clampf(num(get("FlyWaveFrequency"), 0.75), 0.0, 20.0);
    s.flyWaveAmount = clampf(num(get("FlyWaveAmount"), 16.0), 0.0, 256.0);
    s.swimStyle = option(get("SwimStyle"), kSwimStyleNames, 0);
    s.weapon = static_cast<Weapon>(option(get("Weapon"), kWeaponNames, 0));
    s.weaponInterval = std::max(0, static_cast<int>(num(get("WeaponInterval"), 0)));
    s.weaponChance = std::clamp(static_cast<int>(num(get("WeaponChance"), 100)), 0, 100);
    s.canBeEaten = flag(get("CanBeEaten"), true);
    s.canInteractWithEnemies = flag(get("CanInteractWithEnemies"), false);

    s.onStomp = static_cast<StompAction>(option(get("OnStomp"), kOnStompNames, 0));
    s.onHitSpinJump = static_cast<StompAction>(option(get("OnHitSpinJump"), kOnStompNames, 0));
    s.onHitFireBall = static_cast<HitAction>(option(get("OnHitFireBall"), kOnHitNames, 0));
    s.onHitIceBall = static_cast<IceAction>(option(get("OnHitIceBall"), kOnHitIceNames, 0));
    s.onHitBoomerang = static_cast<HitAction>(option(get("OnHitBoomerang"), kOnHitNames, 0));
    s.onHitShell = static_cast<HitAction>(option(get("OnHitShell"), kOnHitNames, 0));
    s.onHitObject = static_cast<HitAction>(option(get("OnHitObject"), kOnHitNames, 0));
    s.onDie = static_cast<DieAction>(option(get("OnDie"), kOnDieNames, 0));
    s.transformCondition = static_cast<TransformCondition>(option(get("TransformCondition"), kTransformConditionNames, 0));
    s.transformConditionValue = num(get("TransformConditionValue"), 0.0);
    s.transformDelay = std::max(0, static_cast<int>(num(get("TransformDelay"), 0)));
    if (const json* t = get("TransformID"); t && t->is_string()) s.transformId = t->get<std::string>();
    s.transformKeepPowerUp = flag(get("TransformKeepPowerUp"), false);
    {
        const int hp = static_cast<int>(num(get("HP"), CustomEnemySpec::kDefaultHP));
        s.hp = hp > 0 ? hp : CustomEnemySpec::kDefaultHP;
    }
    s.powerUp = static_cast<int>(num(get("PowerUp"), 0));

    // OURS
    s.gravity = clampf(num(get("MVR_Gravity"), CustomEnemySpec::kDefaultGravity), 0.0, 2.0);
    auto str = [&](const char* key) {
        const json* v = get(key);
        return v && v->is_string() ? v->get<std::string>() : std::string();
    };
    s.soundStomp = str("MVR_SoundStomp");
    s.soundHit = str("MVR_SoundHit");
    s.soundDie = str("MVR_SoundDie");
    s.soundJump = str("MVR_SoundJump");
    s.soundShoot = str("MVR_SoundShoot");
    return s;
}

}  // namespace

const json* findCustomTemplate(const json* templates, const std::string& id) {
    if (!templates || !templates->is_array() || id.empty()) return nullptr;
    for (const auto& t : *templates)
        if (t.is_object() && t.value("ID", std::string()) == id) return &t;
    return nullptr;
}

CustomEnemySpec resolveCustomEnemy(const json& obj, const json* templates) {
    if (!obj.is_object()) return CustomEnemySpec{};
    const json* tpl = nullptr;
    if (auto ref = obj.find("TemplateID"); ref != obj.end() && ref->is_string()) tpl = findCustomTemplate(templates, ref->get<std::string>());
    return resolveFrom(&obj, tpl);
}

CustomEnemySpec resolveCustomTemplate(const json& tpl) {
    if (!tpl.is_object()) return CustomEnemySpec{};
    CustomEnemySpec s = resolveFrom(nullptr, &tpl);
    s.found = true;
    return s;
}

// FUN_004b07a0 (_global.c l.126121-126218), field by field. Offsets: Behavior +0x150, WalkStyle +0x1cc, JumpStyle +0x1d0,
// JumpSpeed +0x1d4, FlyStyle +0x1d8, FlyAngle +0x1dc, FlySpeed +0x1e0, WingPosition +0x17c, Weapon +0x20c, OnStomp +0x21c,
// OnHitSpinJump +0x220, OnHitFireBall +0x22c, OnHitIceBall +0x230, OnHitBoomerang +0x234, OnHitShell +0x238, OnHitObject +0x23c,
// OnDie +0x240 (key -> offset: the loader FUN_0049d0f0 l.110194). +0x224 / +0x228 are set too but no key reads them (not kept).
void applyBehaviorPreset(CustomEnemySpec& s) {
    const int p = s.behaviorPreset;
    if (p < 2 || p > 8) return;  // 0 Custom, 1 Undefined: nothing (the switch's default)
    // The tail every preset shares (labels LAB_004b09b4 / 09c8 / 09f0), then each preset's own values over it.
    auto tail = [&](bool weaponOff, bool flyAndFire, bool objectShell) {
        if (weaponOff) s.weapon = Weapon::None;
        if (flyAndFire) { s.flyStyle = FlyStyle::None; s.onHitFireBall = HitAction::Damaged; }
        if (objectShell) { s.onHitObject = HitAction::Kill; s.onHitShell = HitAction::Damaged; }
        s.onHitIceBall = IceAction::Frozen;
        s.onHitBoomerang = HitAction::Damaged;
        s.onDie = DieAction::Normal;
    };
    switch (p) {
        case 2:  // Goomba
        case 3:  // Goombrat
            s.behavior = Behavior::Walk;
            s.walkStyle = p == 2 ? WalkStyle::Stupid : WalkStyle::NoFall;
            s.jumpStyle = p == 2 ? JumpStyle::None : JumpStyle::GoombaWinged;
            s.wingPosition = 2;
            s.onStomp = StompAction::Squashed;
            s.onHitSpinJump = StompAction::DieSmoke;
            tail(true, true, true);
            break;
        case 4:  // Hammer Bro
            s.behavior = Behavior::Stand;
            s.jumpStyle = JumpStyle::HammerBro;
            s.jumpSpeed = 5.0f;  // 0x40a00000
            s.wingPosition = 1;
            s.onStomp = StompAction::Squashed;
            s.onHitSpinJump = StompAction::DieSmoke;
            s.weapon = Weapon::Hammer;
            tail(false, true, true);
            break;
        case 5:  // Bullet Bill
            s.behavior = Behavior::Fly;
            s.flyStyle = FlyStyle::Straight;
            s.flyAngle = 0.0f;
            s.flySpeed = 1.5f;  // 0x3fc00000
            s.wingPosition = 1;
            s.onStomp = StompAction::Damaged;
            s.onHitSpinJump = StompAction::Damaged;
            s.onHitFireBall = HitAction::Immune;
            s.weapon = Weapon::None;
            tail(false, false, true);
            break;
        case 6:  // Nipper Plant
            s.behavior = Behavior::Stand;
            s.jumpStyle = JumpStyle::WhenNear;
            s.flyStyle = FlyStyle::None;
            s.wingPosition = 2;
            s.onStomp = StompAction::HurtAttacker;
            s.onHitSpinJump = StompAction::None;
            s.onHitFireBall = HitAction::Immune;
            s.onHitShell = HitAction::Immune;
            s.onHitObject = HitAction::Damaged;
            s.weapon = Weapon::None;
            tail(false, false, false);
            break;
        case 7:  // SkipSquek
        case 8:  // Spike SkipSquek
            s.onStomp = p == 7 ? StompAction::Damaged : StompAction::HurtAttacker;
            s.onHitSpinJump = p == 7 ? StompAction::Damaged : StompAction::None;
            s.wingPosition = 1;
            s.jumpStyle = JumpStyle::WhenPlayerJumps;
            s.behavior = Behavior::Stand;
            tail(true, true, true);
            break;
        default: break;
    }
}

// ---- the definition as plain JSON ---------------------------------------------------------------------------------------------
namespace {
std::string joinIds(const std::vector<std::string>& ids) {
    std::string out;
    for (size_t i = 0; i < ids.size(); ++i) out += (i ? "," : "") + ids[i];
    return out;
}

enum class KeyType { Number, Bool, String };
struct SchemaKey { const char* key; KeyType type; };
// Every key the 2.1 editor writes for a custom enemy (loader FUN_0049d0f0, l.110194-110450), plus ours (MVR_).
constexpr SchemaKey kSchemaKeys[] = {
    {"ID", KeyType::String}, {"TemplateID", KeyType::String}, {"BehaviorPreset", KeyType::Number}, {"Behavior", KeyType::Number},
    {"HitBoxWidth", KeyType::Number}, {"HitBoxHeight", KeyType::Number}, {"AIUpdateFrequency", KeyType::Number},
    {"Brightness", KeyType::Number}, {"CanPlayerStandOn", KeyType::Bool}, {"CanHurtPlayer", KeyType::Bool}, {"ShowHPBar", KeyType::Bool},
    {"AbleToFlip", KeyType::Bool}, {"Winged", KeyType::Bool}, {"WingPosition", KeyType::Number}, {"RollingStyle", KeyType::Number},
    {"RollingSpeed", KeyType::Number}, {"WalkSpeed", KeyType::Number}, {"WalkStyle", KeyType::Number}, {"FlyStyle", KeyType::Number},
    {"FlyAngle", KeyType::Number}, {"FlySpeed", KeyType::Number}, {"FlyWaveFrequency", KeyType::Number}, {"FlyWaveAmount", KeyType::Number},
    {"FlyDistance", KeyType::Number}, {"SwimStyle", KeyType::Number}, {"JumpStyle", KeyType::Number}, {"JumpSpeed", KeyType::Number},
    {"Weapon", KeyType::Number}, {"WeaponInterval", KeyType::Number}, {"WeaponChance", KeyType::Number}, {"CanBeEaten", KeyType::Bool},
    {"CanInteractWithEnemies", KeyType::Bool}, {"OnStomp", KeyType::Number}, {"OnHitSpinJump", KeyType::Number},
    {"OnHitFireBall", KeyType::Number}, {"OnHitIceBall", KeyType::Number}, {"OnHitBoomerang", KeyType::Number},
    {"OnHitShell", KeyType::Number}, {"OnHitObject", KeyType::Number}, {"OnDie", KeyType::Number}, {"PixelArtID", KeyType::String},
    {"PixelArtDelay", KeyType::Number}, {"PixelArtID-Walk", KeyType::String}, {"PixelArtID-Jump", KeyType::String},
    {"PixelArtID-Throw", KeyType::String}, {"TransformCondition", KeyType::Number}, {"TransformConditionValue", KeyType::Number},
    {"TransformDelay", KeyType::Number}, {"TransformID", KeyType::String}, {"TransformKeepPowerUp", KeyType::Bool},
    {"HP", KeyType::Number}, {"PowerUp", KeyType::Number}, {"MVR_Gravity", KeyType::Number}, {"MVR_SoundStomp", KeyType::String},
    {"MVR_SoundHit", KeyType::String}, {"MVR_SoundDie", KeyType::String}, {"MVR_SoundJump", KeyType::String},
    {"MVR_SoundShoot", KeyType::String}};
}  // namespace

json customEnemyDefinitionToJson(const CustomEnemySpec& s) {
    json d = json::object();
    if (!s.templateId.empty()) d["ID"] = s.templateId;
    d["BehaviorPreset"] = s.behaviorPreset;
    d["Behavior"] = static_cast<int>(s.behavior);
    d["HitBoxWidth"] = s.halfWidth * 2.0f;
    d["HitBoxHeight"] = s.height;
    d["AIUpdateFrequency"] = s.aiUpdateFrequency;
    d["CanPlayerStandOn"] = s.canPlayerStandOn;
    d["CanHurtPlayer"] = s.canHurtPlayer;
    d["ShowHPBar"] = s.showHPBar;
    d["AbleToFlip"] = s.ableToFlip;
    d["Winged"] = s.winged;
    d["WingPosition"] = s.wingPosition;
    d["RollingStyle"] = static_cast<int>(s.rollingStyle);
    d["RollingSpeed"] = s.rollingSpeed;
    d["WalkSpeed"] = s.walkSpeed;
    d["WalkStyle"] = static_cast<int>(s.walkStyle);
    d["FlyStyle"] = static_cast<int>(s.flyStyle);
    d["FlyAngle"] = s.flyAngle;
    d["FlySpeed"] = s.flySpeed;
    d["FlyWaveFrequency"] = s.flyWaveFrequency;
    d["FlyWaveAmount"] = s.flyWaveAmount;
    d["FlyDistance"] = s.flyDistance;
    d["SwimStyle"] = s.swimStyle;
    d["JumpStyle"] = static_cast<int>(s.jumpStyle);
    d["JumpSpeed"] = s.jumpSpeed;
    d["Weapon"] = static_cast<int>(s.weapon);
    d["WeaponInterval"] = s.weaponInterval;
    d["WeaponChance"] = s.weaponChance;
    d["CanBeEaten"] = s.canBeEaten;
    d["CanInteractWithEnemies"] = s.canInteractWithEnemies;
    d["OnStomp"] = static_cast<int>(s.onStomp);
    d["OnHitSpinJump"] = static_cast<int>(s.onHitSpinJump);
    d["OnHitFireBall"] = static_cast<int>(s.onHitFireBall);
    d["OnHitIceBall"] = static_cast<int>(s.onHitIceBall);
    d["OnHitBoomerang"] = static_cast<int>(s.onHitBoomerang);
    d["OnHitShell"] = static_cast<int>(s.onHitShell);
    d["OnHitObject"] = static_cast<int>(s.onHitObject);
    d["OnDie"] = static_cast<int>(s.onDie);
    d["PixelArtID"] = joinIds(s.pictureIds);
    d["PixelArtDelay"] = s.pixelArtDelay;
    d["PixelArtID-Walk"] = joinIds(s.walkIds);
    d["PixelArtID-Jump"] = joinIds(s.jumpIds);
    d["PixelArtID-Throw"] = joinIds(s.throwIds);
    d["TransformCondition"] = static_cast<int>(s.transformCondition);
    d["TransformConditionValue"] = s.transformConditionValue;
    d["TransformDelay"] = s.transformDelay;
    d["TransformID"] = s.transformId;
    d["TransformKeepPowerUp"] = s.transformKeepPowerUp;
    d["HP"] = s.hp;
    d["PowerUp"] = s.powerUp;
    if (s.gravity != CustomEnemySpec::kDefaultGravity) d["MVR_Gravity"] = s.gravity;
    if (!s.soundStomp.empty()) d["MVR_SoundStomp"] = s.soundStomp;
    if (!s.soundHit.empty()) d["MVR_SoundHit"] = s.soundHit;
    if (!s.soundDie.empty()) d["MVR_SoundDie"] = s.soundDie;
    if (!s.soundJump.empty()) d["MVR_SoundJump"] = s.soundJump;
    if (!s.soundShoot.empty()) d["MVR_SoundShoot"] = s.soundShoot;
    return d;
}

CustomEnemySpec customEnemyDefinitionFromJson(const json& def) { return resolveCustomTemplate(def); }

bool readCustomEnemyDefinition(const std::string& text, json& out, std::string* error) {
    auto fail = [&](const std::string& why) {
        if (error) *error = why;
        return false;
    };
    json d = json::parse(text, nullptr, false);
    if (d.is_discarded()) return fail("not JSON");
    if (!d.is_object()) return fail("not a JSON object");
    for (const SchemaKey& k : kSchemaKeys) {
        auto it = d.find(k.key);
        if (it == d.end() || it->is_null()) continue;
        // 2.1 also accepts numbers written as text (the editor's grid stores some that way); a bool may be 0 / 1.
        const bool ok = k.type == KeyType::String   ? it->is_string()
                        : k.type == KeyType::Bool   ? (it->is_boolean() || it->is_number())
                                                    : (it->is_number() || it->is_boolean() || it->is_string());
        if (!ok) return fail(std::string("key ") + k.key + " has the wrong type");
    }
    out = std::move(d);
    return true;
}

std::string writeCustomEnemyDefinition(const json& def) { return def.dump(2); }

// ---------------------------------------------------------------------------------------------------------------------------
CustomEnemy::CustomEnemy(float x, float y, CustomEnemySpec spec, std::shared_ptr<const json> templates)
    : spec_(std::move(spec)), templates_(std::move(templates)), x_(x), y_(y), prevX_(x), prevY_(y), originX_(x), originY_(y),
      hp_(spec_.hp), maxHp_(spec_.hp),
      rng_(0x9E3779B9u ^ (static_cast<uint32_t>(static_cast<int>(x)) * 73856093u) ^ (static_cast<uint32_t>(static_cast<int>(y)) * 19349663u)) {
    applyBehaviorPreset(spec_);  // at spawn, as 2.1's init FUN_004ae480 (l.124560) does
}

int CustomEnemy::percent() {
    rng_ = rng_ * 1664525u + 1013904223u;
    return static_cast<int>((rng_ >> 16) % 100u);
}

void CustomEnemy::sound(const std::string& custom, const char* fallback) {
    events_.sounds.push_back(custom.empty() ? std::string(fallback) : custom);
}

CustomEnemyEvents CustomEnemy::takeEvents() {
    CustomEnemyEvents out = std::move(events_);
    events_ = CustomEnemyEvents{};
    return out;
}

bool CustomEnemy::winged() const {
    // Only the Winged key [+0x7d]: "Goomba / Koopa (only works with Winged)" need it set, they do not add wings (2.1 list text).
    return spec_.winged;
}

bool CustomEnemy::rolling() const {
    switch (spec_.rollingStyle) {
        case RollingStyle::Never: return false;
        case RollingStyle::GroundConstant:
        case RollingStyle::GroundDynamic: return grounded_;
        case RollingStyle::AirOnly: return !grounded_;
        case RollingStyle::Always: return true;
    }
    return false;
}

// --- picture ---------------------------------------------------------------------------------------------------------------
std::string CustomEnemy::currentPictureId() const {
    // Frozen: the sprite holds the picture it froze on, no walk / jump cycle until it thaws (Anthony).
    if (frozen_ > 0 && !heldPicture_.empty()) return heldPicture_;
    if (frozen_ <= 0) heldPicture_.clear();
    const std::vector<std::string>* list = nullptr;
    const bool moving = std::fabs(x_ - prevX_) > 0.01f || std::fabs(y_ - prevY_) > 0.01f;
    if (throwTimer_ > 0 && !spec_.throwIds.empty()) list = &spec_.throwIds;
    else if (!grounded_ && spec_.behavior != Behavior::Fly && spec_.behavior != Behavior::Static && !spec_.jumpIds.empty()) list = &spec_.jumpIds;
    else if (moving && !spec_.walkIds.empty()) list = &spec_.walkIds;
    else if (!spec_.pictureIds.empty()) list = &spec_.pictureIds;
    else if (!spec_.walkIds.empty()) list = &spec_.walkIds;
    else if (!spec_.jumpIds.empty()) list = &spec_.jumpIds;
    else if (!spec_.throwIds.empty()) list = &spec_.throwIds;
    if (!list || list->empty()) return {};
    const size_t idx = static_cast<size_t>(animTick_ / std::max(1, spec_.pixelArtDelay)) % list->size();
    if (frozen_ > 0) heldPicture_ = (*list)[idx];
    return (*list)[idx];
}

// --- movement --------------------------------------------------------------------------------------------------------------
bool CustomEnemy::fall(const SolidFn& solid, float floorY) {
    vy_ = std::min(vy_ + spec_.gravity, 4.0f);
    const float prevFeet = y_;
    y_ += vy_;
    bool landed = false;
    if (vy_ >= 0.0f) {
        const int row = static_cast<int>(std::floor(y_ / 16.0f));
        const float hw = std::max(spec_.halfWidth - 1.0f, 0.0f);
        const bool fromAbove = prevFeet <= row * 16.0f + 0.01f;  // a one-way top only stops it coming down onto it
        for (float sx : {x_ - hw, x_, x_ + hw}) {
            const int tx = static_cast<int>(std::floor(sx / 16.0f));
            if (solid(tx, row) || (fromAbove && platform_ && platform_(tx, row))) {
                y_ = row * 16.0f;
                vy_ = 0.0f;
                landed = true;
                break;
            }
        }
    }
    if (y_ >= floorY) {
        y_ = floorY;
        vy_ = 0.0f;
        landed = true;
    }
    return landed;
}

bool CustomEnemy::wallAhead(const SolidFn& solid, int dir) const {
    const int frontX = static_cast<int>(std::floor((x_ + dir * spec_.halfWidth) / 16.0f));
    return solid(frontX, static_cast<int>(std::floor((y_ - 1.0f) / 16.0f))) ||
           solid(frontX, static_cast<int>(std::floor((y_ - std::max(spec_.height * 0.5f, 1.0f)) / 16.0f)));
}

bool CustomEnemy::groundAhead(const SolidFn& solid, int dir) const {
    const int frontX = static_cast<int>(std::floor((x_ + dir * spec_.halfWidth) / 16.0f));
    const int row = static_cast<int>(std::floor((y_ + 1.0f) / 16.0f));
    return solid(frontX, row) || (platform_ && platform_(frontX, row));
}

void CustomEnemy::walkX(const SolidFn& solid, float mx) {
    const bool marioKnown = std::fabs(mx) < 1.0e8f;
    float spd = spec_.walkSpeed;
    const RollingStyle rs = spec_.rollingStyle;
    if (spec_.rollingSpeed > 0.0f && grounded_ &&
        (rs == RollingStyle::GroundConstant || rs == RollingStyle::GroundDynamic || rs == RollingStyle::Always))
        spd = spec_.rollingSpeed;  // rolling on the ground moves at RollingSpeed [guess]

    const bool chase = spec_.walkStyle == WalkStyle::Chase || spec_.walkStyle == WalkStyle::ChaseSmooth;
    if (chase && marioKnown && ++aiTimer_ >= spec_.aiUpdateFrequency) {
        aiTimer_ = 0;
        if (std::fabs(mx - x_) > 2.0f) faceLeft_ = mx < x_;
    }
    int dir = faceLeft_ ? -1 : 1;
    switch (spec_.walkStyle) {
        case WalkStyle::Stupid:  // turns at walls, walks off ledges
            if (wallAhead(solid, dir)) {
                if (hitWallJump()) break;
                faceLeft_ = !faceLeft_;
                dir = -dir;
            }
            x_ += dir * spd;
            break;
        case WalkStyle::NoFall:  // turns at walls and at ledges
            if (wallAhead(solid, dir)) {
                if (hitWallJump()) break;
                faceLeft_ = !faceLeft_;
                dir = -dir;
            } else if (grounded_ && !groundAhead(solid, dir)) {
                faceLeft_ = !faceLeft_;
                dir = -dir;
            }
            x_ += dir * spd;
            break;
        case WalkStyle::Chase: {
            // Never steps past Mario's x: before, a chaser on top of him shuffled back and forth every AIUpdate ticks (#81, where
            // the Koopa is meant to shadow him) [guess, verify vs 2.1]
            const float step = marioKnown ? std::min(spd, std::fabs(mx - x_)) : spd;
            if (!wallAhead(solid, dir)) x_ += dir * step;
            else hitWallJump();
            break;
        }
        case WalkStyle::ChaseSmooth: {
            const float target = dir * spd;
            svx_ += std::clamp(target - svx_, -0.05f, 0.05f);
            const int sd = svx_ < 0 ? -1 : 1;
            if (wallAhead(solid, sd)) {
                svx_ = 0.0f;
                hitWallJump();
            } else {
                x_ += svx_;
            }
            break;
        }
    }
}

void CustomEnemy::moveAlong(bool patrol) {
    const float rad = spec_.flyAngle * kPi / 180.0f;
    const float dx = std::cos(rad) * spec_.flySpeed * flyDir_;
    const float dy = -std::sin(rad) * spec_.flySpeed * flyDir_;
    x_ += dx;
    y_ += dy;
    if (std::fabs(dx) > 0.01f) faceLeft_ = dx < 0.0f;
    flyTravel_ += spec_.flySpeed;
    const float dist = spec_.flyDistance > 0.0f ? spec_.flyDistance : (patrol ? 100.0f : 0.0f);  // patrol default 100 px [guess]
    if (dist > 0.0f && flyTravel_ >= dist) {
        flyDir_ = -flyDir_;
        flyTravel_ = 0.0f;
        if (patrol) patrolPause_ = kPatrolPause;
    }
}

void CustomEnemy::fly(const SolidFn& solid, float mx, float my) {
    const bool marioKnown = std::fabs(mx) < 1.0e8f;
    const float spd = spec_.flySpeed;
    const bool decide = ++aiTimer_ >= spec_.aiUpdateFrequency;
    if (decide) aiTimer_ = 0;
    const float tx = mx, ty = my - kMarioH * 0.5f;  // aims at Mario's middle [guess]
    const float cy = y_ - spec_.height * 0.5f;      // its own middle
    switch (spec_.flyStyle) {
        case FlyStyle::None: break;
        case FlyStyle::Straight: moveAlong(false); break;
        case FlyStyle::Patrol:
            if (patrolPause_ > 0) --patrolPause_;
            else moveAlong(true);
            break;
        case FlyStyle::Wave: {
            const int dir = faceLeft_ ? -1 : 1;
            if (wallAhead(solid, dir) || (spec_.flyDistance > 0.0f && flyTravel_ >= spec_.flyDistance)) {
                faceLeft_ = !faceLeft_;
                flyTravel_ = 0.0f;
            }
            x_ += (faceLeft_ ? -1.0f : 1.0f) * spd;
            flyTravel_ += spd;
            waveT_ += 1.0f;
            y_ = originY_ + std::sin(waveT_ * 2.0f * kPi * spec_.flyWaveFrequency / 60.0f) * spec_.flyWaveAmount;
            break;
        }
        case FlyStyle::ChaseSmoothHorz:
            if (marioKnown) {
                if (decide && std::fabs(tx - x_) > 1.0f) heading_ = tx < x_ ? 180.0f : 0.0f;
                svx_ = std::clamp(svx_ + (heading_ > 90.0f ? -kChaseAccel : kChaseAccel), -spd, spd);
            }
            x_ += svx_;
            if (std::fabs(svx_) > 0.01f) faceLeft_ = svx_ < 0.0f;
            break;
        case FlyStyle::ChaseSmooth:
            if (marioKnown) {
                svx_ = std::clamp(svx_ + (tx < x_ ? -kChaseAccel : kChaseAccel), -spd, spd);
                svy_ = std::clamp(svy_ + (ty < cy ? -kChaseAccel : kChaseAccel), -spd, spd);
            }
            x_ += svx_;
            y_ += svy_;
            if (std::fabs(svx_) > 0.01f) faceLeft_ = svx_ < 0.0f;
            break;
        case FlyStyle::ChaseRough:
            if (marioKnown && decide) {
                const float ddx = tx - x_, ddy = ty - cy, len = std::sqrt(ddx * ddx + ddy * ddy);
                if (len > 1.0f) { svx_ = ddx / len * spd; svy_ = ddy / len * spd; }
            }
            x_ += svx_;
            y_ += svy_;
            if (std::fabs(svx_) > 0.01f) faceLeft_ = svx_ < 0.0f;
            break;
        case FlyStyle::ChaseHoming:
        case FlyStyle::ChaseHomingRolling: {
            if (marioKnown) {
                const float want = std::atan2(-(ty - cy), tx - x_) * 180.0f / kPi;  // math degrees
                float diff = std::fmod(want - heading_ + 540.0f, 360.0f) - 180.0f;
                diff = std::clamp(diff, -kHomingTurn, kHomingTurn);
                heading_ += diff;
            }
            const float rad = heading_ * kPi / 180.0f;
            x_ += std::cos(rad) * spd;
            y_ -= std::sin(rad) * spd;
            if (std::fabs(std::cos(rad)) > 0.05f) faceLeft_ = std::cos(rad) < 0.0f;
            break;
        }
    }
}

// --- jumping (Demo 2.1, every number [C] unless marked) -----------------------------------------------------------------------
// Where a jump may start: only in the stand (2) / walk (4) state, i.e. on the ground. FUN_004b2180 (stand update, l.127084) and
// FUN_004b2370 (walk update, l.127199) run the same switch on JumpStyle [+0x1d0]; a true case enters the jump state 7. "When hit
// wall" (9) is not in that switch: the wall-hit handler FUN_004b59e0 (l.129802) starts it (see walkX).
bool CustomEnemy::jumpTrigger(const SolidFn& solid, float mx, float my) {
    const bool marioKnown = std::fabs(mx) < 1.0e8f;
    switch (spec_.jumpStyle) {
        case JumpStyle::None:
        case JumpStyle::WhenHitWall: return false;
        case JumpStyle::Goomba:
        case JumpStyle::Koopa: return stateTicks_ > 8;  // state timer > 8 and on the ground (l.127144-127149, vcall +0x50(3))
        case JumpStyle::GoombaWinged:
        case JumpStyle::KoopaWinged: return spec_.winged;  // only with Winged [+0x7d], again the moment it lands (l.127150-127152)
        case JumpStyle::BowserJr: return stateTicks_ > 160;  // 0xa0 (l.127153-127156)
        case JumpStyle::HammerBro:  // > 0x5f ticks: half the time up; else down when there is a floor to drop to (l.127163-127174)
            if (stateTicks_ <= 95) return false;
            hammerMode_ = (percent() & 1) == 0 ? 1 : (canDropDown(solid) ? 2 : 1);
            return true;
        case JumpStyle::WhenPlayerJumps:  // FUN_004b7c80 (l.131533): the player rises (vy < 0) and is not on the ground
            return marioKnown && marioVy_ < 0.0f && !marioOnGround_;  // (2.1 also skips two player states 0x24 / 0x25 [I: unknown])
        case JumpStyle::WhenNear: {  // FUN_004b7de0 (l.131648): distance between the two positions (centre x, feet y) <= 32.0 (DAT_00c32888)
            if (!marioKnown) return false;
            const float dx = mx - x_, dy = my - y_;
            return std::sqrt(dx * dx + dy * dy) <= 32.0f;
        }
    }
    return false;
}

// FUN_004b2a40: the ground under its feet is one tile thick (the tile below it is empty) and a tile 2..6 rows under the ground
// row exists: the Hammer Bro may drop through to it (l.127531).
bool CustomEnemy::canDropDown(const SolidFn& solid) const {
    const int tx = static_cast<int>(std::floor(x_ / 16.0f));
    const int row = static_cast<int>(std::floor(y_ / 16.0f));  // the ground's row (feet on its top)
    auto any = [&](int ty) { return solid(tx, ty) || (platform_ && platform_(tx, ty)); };
    if (any(row + 1)) return false;
    for (int i = 2; i < 7; ++i)
        if (any(row + i)) return true;
    return false;
}

// Entering state 7 (FUN_004b1790 case 7, l.126716-126770 and the Bowser Jr. block l.126931-126970). vy = -JumpSpeed except:
// Goomba (1, 3): two small hops (JumpSpeed / 3.0) then one full one; Hammer Bro: up = full, down = JumpSpeed * 0.5;
// Bowser Jr.: a 4-step cycle: hop backward (vx +-1.0), hop forward, hop a random way, then straight up at JumpSpeed / 3 * 5;
// winged, a full-speed Bowser Jr. hop is 1.0 lower. Horizontal speed: Bowser Jr. sets it; the rest keep the walk's.
void CustomEnemy::startJump(const SolidFn& solid) {
    (void)solid;
    const float j = spec_.jumpSpeed;
    jumping_ = true;
    grounded_ = false;
    jumpStartX_ = x_;
    jumpStartY_ = y_;
    landedAfterJump_ = false;
    jumpVx_ = spec_.behavior == Behavior::Walk ? lastWalkDx_ : 0.0f;  // the stand state has vx 0 (FUN_004b13c0 / l.126106)
    switch (spec_.jumpStyle) {
        case JumpStyle::Goomba:
        case JumpStyle::GoombaWinged:
            hammerMode_ = 0;
            if (jumpCycle_ < 2) { vy_ = -j / 3.0f; ++jumpCycle_; }
            else { vy_ = -j; jumpCycle_ = 0; }
            break;
        case JumpStyle::HammerBro:
            if (hammerMode_ == 2) vy_ = -j * 0.5f;   // DAT_00c325e4
            else { hammerMode_ = 1; vy_ = -j; }
            break;
        case JumpStyle::BowserJr: {
            hammerMode_ = 0;
            const float back = faceLeft_ ? 1.0f : -1.0f;  // the flip flag +0xf0 (set while heading left)
            switch (jumpCycle_) {
                case 0: jumpVx_ = back; vy_ = -j; break;
                case 1: jumpVx_ = -back; vy_ = -j; break;
                case 2: jumpVx_ = (percent() & 1) == 0 ? -1.0f : 1.0f; vy_ = -j; break;
                default: jumpVx_ = 0.0f; vy_ = -(j / 3.0f * 5.0f); break;
            }
            if (vy_ == -j && spec_.winged) vy_ += 1.0f;
            jumpCycle_ = (jumpCycle_ + 1) % 4;
            break;
        }
        default:  // Koopa (2, 4), When player jumps, When near, When hit wall
            hammerMode_ = 0;
            vy_ = -j;
            break;
    }
    if (!spec_.soundJump.empty()) sound(spec_.soundJump, "");  // 2.1 plays no sound on take-off [C: FUN_004b1790 case 7]; ours only
}

// The jump state's tick (FUN_004b2c30, l.127617): gravity 0.15 a tick (DAT_00c325a8; MVR_Gravity overrides, ours) capped at
// 4.0, the kept vx; lands through FUN_004b44b0. A Hammer Bro dropping down ignores the ground until it is 32 px (DAT_00c32888)
// below where it jumped, falling at 0.5 x the stage gravity factor (FUN_005663a0; 0.33 at l.278219 [I: the factor's default]).
void CustomEnemy::jumpMove(const SolidFn& solid, float floorY) {
    if (std::fabs(jumpVx_) > 0.0001f) {
        const int d = jumpVx_ < 0.0f ? -1 : 1;
        if (wallAhead(solid, d)) {
            // FUN_004b59e0: When hit wall presses on against it; the rest bounce off (vx * -1, the flip flag toggles).
            if (spec_.jumpStyle != JumpStyle::WhenHitWall) {
                jumpVx_ = -jumpVx_;
                faceLeft_ = !faceLeft_;
            }
        } else {
            x_ += jumpVx_;  // the facing is kept through the jump
        }
    }
    if (hammerMode_ == 2 && y_ <= jumpStartY_ + 32.0f) {
        vy_ = std::min(vy_ + 0.5f * 0.33f, 4.0f);
        y_ += vy_;
        if (y_ >= floorY) { y_ = floorY; vy_ = 0.0f; land(); }
        return;
    }
    if (fall(solid, floorY)) land();
}

// The walk met a wall ahead (FUN_004b59e0, l.129802). JumpStyle 9 "When hit wall": jump instead of turning, on the ground only
// (vy == 0; in the air it just presses on). Exception: the last jump landed at the take-off height less than 4 px away (it could
// not get over): this time it turns like any walker and forgets that jump. True = do not turn.
bool CustomEnemy::hitWallJump() {
    if (spec_.jumpStyle != JumpStyle::WhenHitWall) return false;
    if (landedAfterJump_ && !jumpCleared_) {
        landedAfterJump_ = false;
        return false;
    }
    if (grounded_ && vy_ == 0.0f) wallJump_ = true;
    return true;
}

// Landing (FUN_004b44b0, l.128782): back to stand / walk with a fresh state timer. When hit wall remembers whether the jump got
// anywhere: same height as the take-off and less than 4.0 px (DAT_00c327b8) sideways = it did not.
void CustomEnemy::land() {
    jumping_ = false;
    grounded_ = true;
    vy_ = 0.0f;
    stateTicks_ = 0;
    hammerMode_ = 0;
    jumpCleared_ = !(spec_.jumpStyle == JumpStyle::WhenHitWall && y_ == jumpStartY_ && std::fabs(jumpStartX_ - x_) < 4.0f);
    landedAfterJump_ = true;
}

void CustomEnemy::weaponLogic(float mx, float my) {
    if (spec_.weapon == Weapon::None) return;
    const int period = spec_.weaponInterval > 0 ? spec_.weaponInterval * 60 : 30;  // seconds [guess]; 0 = every half second [guess]
    if (++weaponTimer_ < period) return;
    weaponTimer_ = 0;
    if (percent() >= spec_.weaponChance) return;
    const bool marioKnown = std::fabs(mx) < 1.0e8f;
    if (marioKnown && spec_.behavior != Behavior::Walk) faceLeft_ = mx < x_;  // shooters that stand or fly face Mario
    FireRequest f;
    f.weapon = spec_.weapon;
    f.dir = faceLeft_ ? -1 : 1;
    f.x = x_ + f.dir * spec_.halfWidth;
    f.y = y_ - spec_.height * 0.6f;
    f.targetY = marioKnown ? my : y_;
    events_.fires.push_back(f);
    throwTimer_ = kThrowPose;
    const char* fallback = "ThrowFireball";
    switch (spec_.weapon) {
        case Weapon::Hammer: fallback = "Hammer"; break;
        case Weapon::FireBall: fallback = "FireBall"; break;
        case Weapon::IceBall: fallback = "ThrowIceBall"; break;
        case Weapon::FlyingFireBall: fallback = "BowserFire"; break;
        default: break;
    }
    sound(spec_.soundShoot, fallback);
}

void CustomEnemy::updateRotation(float dx) {
    const float hw = std::max(spec_.halfWidth, 1.0f);
    const float rate = spec_.rollingSpeed > 0.0f ? spec_.rollingSpeed : spec_.walkSpeed;
    const float sign = faceLeft_ ? -1.0f : 1.0f;
    const float constant = sign * rate / hw * 180.0f / kPi;  // true rolling at the nominal speed
    switch (spec_.rollingStyle) {
        case RollingStyle::Never: break;
        case RollingStyle::GroundConstant:
            if (grounded_) rotation_ += constant;
            break;
        case RollingStyle::GroundDynamic:
            if (grounded_) rotation_ += dx / hw * 180.0f / kPi;
            break;
        case RollingStyle::AirOnly:  // spins in the air, fixed on the ground
            if (!grounded_) rotation_ += constant;
            else rotation_ = 0.0f;
            break;
        case RollingStyle::Always: rotation_ += constant; break;
    }
    if (spec_.flyStyle == FlyStyle::ChaseHomingRolling) rotation_ += sign * kRollTurnPerTick;
    rotation_ = std::fmod(rotation_, 360.0f);
}

// --- transform -------------------------------------------------------------------------------------------------------------
float CustomEnemy::gapTo(float mx, float my) const {
    const float gx = std::max(0.0f, std::fabs(mx - x_) - (spec_.halfWidth + kMarioHalfW));
    const float gy = std::max(0.0f, std::max((y_ - spec_.height) - my, (my - kMarioH) - y_));
    return std::sqrt(gx * gx + gy * gy);
}

bool CustomEnemy::conditionMet(float mx, float my, int mFacing) const {
    const bool marioKnown = std::fabs(mx) < 1.0e8f;
    const double v = spec_.transformConditionValue;
    const bool marioFacesEnemy = mFacing != 0 && ((mFacing > 0 && x_ > mx) || (mFacing < 0 && x_ < mx));
    const bool enemyFacesMario = (faceLeft_ && mx < x_) || (!faceLeft_ && mx > x_);
    switch (spec_.transformCondition) {
        case TransformCondition::None: return false;
        case TransformCondition::AfterHP: return static_cast<double>(hp_) <= v;
        case TransformCondition::AfterFrame: return static_cast<double>(age_) >= v;
        case TransformCondition::Nearer: return marioKnown && static_cast<double>(gapTo(mx, my)) < v;
        case TransformCondition::Farther: return marioKnown && static_cast<double>(gapTo(mx, my)) > v;
        case TransformCondition::FaceEachOther: return marioKnown && mFacing != 0 && marioFacesEnemy && enemyFacesMario;
        case TransformCondition::LookAway: return marioKnown && mFacing != 0 && !marioFacesEnemy;  // Mario looks away from it [guess]
    }
    return false;
}

void CustomEnemy::applyTransform(const CustomEnemySpec& next) {
    const int keepPower = spec_.powerUp;
    const bool keep = spec_.transformKeepPowerUp;
    spec_ = next;
    applyBehaviorPreset(spec_);
    if (keep) spec_.powerUp = keepPower;
    hp_ = maxHp_ = spec_.hp;
    age_ = 0;
    animTick_ = 0;
    originX_ = x_;
    originY_ = y_;
    flyDir_ = 1.0f;
    flyTravel_ = 0.0f;
    waveT_ = 0.0f;
    weaponTimer_ = aiTimer_ = patrolPause_ = transformHold_ = 0;
    jumpCycle_ = hammerMode_ = 0;
    if (jumping_ && spec_.behavior != Behavior::Stand && spec_.behavior != Behavior::Walk) jumping_ = false;
    svx_ = svy_ = 0.0f;
    heading_ = faceLeft_ ? 180.0f : 0.0f;
    events_.transformed = true;
    transformedThisTick_ = true;
}

// --- the tick --------------------------------------------------------------------------------------------------------------
void CustomEnemy::tickImpl(const SolidFn& solid, float floorY, float mx, float my, int mFacing) {
    transformedThisTick_ = false;
    if (mode_ == Mode::Gone) return;
    prevX_ = x_;
    prevY_ = y_;
    ++age_;
    ++animTick_;
    if (mode_ == Mode::Squashed) {
        if (++modeTimer_ >= kSquashTicks) mode_ = Mode::Gone;
        return;
    }
    if (mode_ == Mode::Knocked) {  // falls out of the stage, flipped
        vy_ = std::min(vy_ + spec_.gravity, 4.0f);
        y_ += vy_;
        x_ += vx_;
        if (y_ > floorY + 48.0f) mode_ = Mode::Gone;
        return;
    }
    if (invuln_ > 0) --invuln_;
    if (throwTimer_ > 0) --throwTimer_;

    const bool stunned = frozen_ > 0 || paralyzed_ > 0;
    if (frozen_ > 0) --frozen_;
    else if (paralyzed_ > 0) --paralyzed_;

    if (stunned) {
        if (spec_.behavior != Behavior::Static) grounded_ = fall(solid, floorY);  // a stunned flyer drops
        if (grounded_ && jumping_) land();
    } else if (pushTimer_ > 0) {
        --pushTimer_;
        const int d = pushVx_ < 0 ? -1 : 1;
        if (!wallAhead(solid, d)) x_ += pushVx_;
        if (spec_.behavior != Behavior::Static) grounded_ = fall(solid, floorY);
        if (grounded_ && jumping_) land();
    } else {
        switch (spec_.behavior) {
            case Behavior::Static: break;
            case Behavior::Stand:
            case Behavior::Walk:
                if (jumping_) {
                    jumpMove(solid, floorY);
                    break;
                }
                // Stand / walk state: the jump check comes first, and a jump replaces this tick's walk (FUN_004b2370 l.127214-127259).
                if (grounded_) ++stateTicks_;
                if (grounded_ && jumpTrigger(solid, mx, my)) {
                    startJump(solid);
                    break;
                }
                if (spec_.behavior == Behavior::Walk) {
                    const float bx = x_;
                    walkX(solid, mx);
                    lastWalkDx_ = x_ - bx;
                }
                if (wallJump_) {
                    // The wall handler keeps the walk's vx (it only snaps x to the wall), so the jump carries on toward it.
                    wallJump_ = false;
                    lastWalkDx_ = (faceLeft_ ? -1.0f : 1.0f) * spec_.walkSpeed;
                    startJump(solid);
                    break;
                }
                grounded_ = fall(solid, floorY);
                if (!grounded_) stateTicks_ = 0;  // falling is its own state in 2.1 (9); landing starts the timer again
                break;
            case Behavior::Fly: fly(solid, mx, my); break;
        }
        weaponLogic(mx, my);
    }

    vx_ = x_ - prevX_;
    updateRotation(vx_);

    if (spec_.transformCondition != TransformCondition::None && !spec_.transformId.empty() && templates_ && !stunned) {
        if (conditionMet(mx, my, mFacing)) {
            if (++transformHold_ > spec_.transformDelay) {
                if (const json* tpl = findCustomTemplate(templates_.get(), spec_.transformId)) {
                    CustomEnemySpec next = resolveCustomTemplate(*tpl);
                    applyTransform(next);
                }
            }
        } else {
            transformHold_ = 0;
        }
    }
}

// --- Mario and hits --------------------------------------------------------------------------------------------------------
void CustomEnemy::die(int style, float fromX, bool smoke) {
    if (mode_ != Mode::Alive) return;
    hp_ = 0;
    frozen_ = paralyzed_ = pushTimer_ = 0;
    events_.dropPowerUp = spec_.powerUp;
    if (smoke || spec_.onDie == DieAction::Smoke) {
        events_.smoke = true;
        mode_ = Mode::Gone;
    } else if (spec_.onDie == DieAction::Bobomb) {
        events_.explode = true;
        mode_ = Mode::Gone;
    } else if (style == 0) {
        mode_ = Mode::Squashed;
        modeTimer_ = 0;
    } else {
        mode_ = Mode::Knocked;
        vy_ = -3.0f;
        vx_ = fromX < x_ ? 1.0f : -1.0f;
    }
    if (style != 0 || !spec_.soundDie.empty()) sound(spec_.soundDie, "Kicked");
}

int CustomEnemy::damage() {
    if (invuln_ > 0) return 0;
    hp_ -= kDamagePerHit;
    if (hp_ <= 0) return 2;
    invuln_ = kHitInvulnTicks;
    sound(spec_.soundHit, "HitBlock");
    return 1;
}

HitResult CustomEnemy::applyAction(StompAction a, float fromX) {
    switch (a) {
        case StompAction::None:  // [guess] the default enemy stomp
        case StompAction::Squashed: die(0, fromX); return HitResult::Squashed;
        case StompAction::HurtAttacker: return HitResult::HurtAttacker;
        case StompAction::Paralyzed: paralyzed_ = kParalyzeTicks; return HitResult::Paralyzed;
        case StompAction::Damaged: {
            const int r = damage();
            if (r == 0) return HitResult::Immune;
            if (r == 2) { die(0, fromX); return HitResult::Killed; }
            return HitResult::Damaged;
        }
        case StompAction::DieSmoke: die(0, fromX, true); return HitResult::Killed;
        case StompAction::FlipOver: die(1, fromX); return HitResult::Killed;
    }
    return HitResult::Ignored;
}

CustomEnemyContact CustomEnemy::checkMario(float mx, float my, float mw, float mh, float marioVy, float prevMy, bool marioSpinning) {
    CustomEnemyContact c;
    if (mode_ != Mode::Alive) return c;
    const float ex1 = x_ - spec_.halfWidth, ex2 = x_ + spec_.halfWidth, ey1 = y_ - spec_.height, ey2 = y_;
    const float mx1 = mx - mw * 0.5f, mx2 = mx + mw * 0.5f, my1 = my - mh, my2 = my;
    c.carryDx = x_ - prevX_;
    c.carryDy = y_ - prevY_;
    const float top = ey1;

    // Standing: a solid top (CanPlayerStandOn, or frozen) carries Mario; he must have been on or above the last top.
    const bool solidTop = spec_.canPlayerStandOn || frozen_ > 0;
    const bool xOverlap = mx2 > ex1 && mx1 < ex2;
    if (solidTop && xOverlap && marioVy >= 0.0f) {
        const float prevTop = prevY_ - spec_.height;
        const float slack = std::fabs(c.carryDy);
        if (prevMy <= prevTop + 3.0f && my >= top - slack - 1.0f && my <= top + 6.0f + slack) {
            c.touched = c.standOn = true;
            c.standY = top;
            return c;
        }
    }
    if (!(xOverlap && my2 > ey1 && my1 < ey2)) return c;
    c.touched = true;
    if (frozen_ > 0) return c;  // a frozen one is harmless and solid on top only

    const bool falling = marioVy > 0.0f;
    if (falling && my <= top + 6.0f) {
        StompAction act = marioSpinning ? spec_.onHitSpinJump : spec_.onStomp;
        if (act == StompAction::None && marioSpinning) act = spec_.onStomp;
        const HitResult r = applyAction(act, mx);
        if (r == HitResult::HurtAttacker) {
            c.hurt = spec_.canHurtPlayer;  // no hurt and no bounce when it cannot hurt [guess]
        } else {
            c.stomp = true;
            sound(spec_.soundStomp, "Pressed");
        }
        return c;
    }
    if (spec_.canHurtPlayer && paralyzed_ == 0) c.hurt = true;  // a paralyzed one is harmless [guess]
    return c;
}

HitResult CustomEnemy::hit(HitKind kind, float fromX) {
    if (mode_ != Mode::Alive) return HitResult::Ignored;
    if (kind == HitKind::SpinJump) {
        StompAction act = spec_.onHitSpinJump != StompAction::None ? spec_.onHitSpinJump : spec_.onStomp;
        return applyAction(act, fromX);
    }
    if (kind == HitKind::IceBall) {
        switch (spec_.onHitIceBall) {
            case IceAction::Frozen:
                frozen_ = kFreezeTicks;
                paralyzed_ = 0;
                pushTimer_ = 0;
                sound("", "Freeze");
                return HitResult::Frozen;
            case IceAction::Evaporate:
                sound("", "IceBallBreak");
                return HitResult::Evaporated;
            case IceAction::Immune:
                sound("", "IceBallBreak");
                return HitResult::Immune;
        }
    }
    HitAction a = HitAction::Damaged;
    switch (kind) {
        case HitKind::FireBall: a = spec_.onHitFireBall; frozen_ = 0; break;  // fire thaws it
        case HitKind::Boomerang: a = spec_.onHitBoomerang; break;
        case HitKind::Shell: a = spec_.onHitShell; break;
        case HitKind::Object: a = spec_.onHitObject; break;
        default: break;
    }
    switch (a) {
        case HitAction::Immune:
            sound("", "HitBlock");
            return HitResult::Immune;
        case HitAction::Paralyzed:
            paralyzed_ = kParalyzeTicks;
            return HitResult::Paralyzed;
        case HitAction::Pushed:
            pushTimer_ = kPushTicks;
            pushVx_ = (fromX < x_ ? 1.0f : -1.0f) * kPushSpeed;
            return HitResult::Pushed;
        case HitAction::Damaged: {
            const int r = damage();
            if (r == 0) return HitResult::Immune;
            if (r == 2) { die(1, fromX); return HitResult::Killed; }
            return HitResult::Damaged;
        }
        case HitAction::Kill:  // preset-only value 4: killed outright (FUN_004b5370 default branch, l.129630) [C]
            die(1, fromX);
            return HitResult::Killed;
    }
    return HitResult::Ignored;
}

void CustomEnemy::knockOut(float fromX) {
    if (mode_ != Mode::Alive) return;
    die(1, fromX);
}

}  // namespace mvr
