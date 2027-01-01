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
    s.oldFlight = (!s.pictureIds.empty() && s.pictureIds[0].rfind("W_", 0) == 0) || s.pictureId.rfind("W_", 0) == 0;
    using D = CustomEnemySpec;
    s.flySpeed = clampf(num(get("FlySpeed"), s.oldFlight ? 1.0 : D::kDefaultFlySpeed), 0.0, 16.0);
    s.flyDistance = clampf(num(get("FlyDistance"), s.oldFlight ? 0.0 : D::kDefaultFlyDistance), 0.0, 4096.0);
    s.flyWaveFrequency = clampf(num(get("FlyWaveFrequency"), s.oldFlight ? 0.75 : D::kDefaultWaveFrequency), -1024.0, 1024.0);
    s.flyWaveAmount = clampf(num(get("FlyWaveAmount"), s.oldFlight ? 16.0 : D::kDefaultWaveAmount), -1024.0, 1024.0);
    if (s.oldFlight && !get("AIUpdateFrequency")) s.aiUpdateFrequency = 5;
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
    s.shotId = str("MVR_Shot");
    s.runAway = flag(get("MVR_RunAway"), false);
    s.life = std::max(0, static_cast<int>(num(get("MVR_Life"), 0)));
    s.glow = std::clamp(static_cast<int>(num(get("MVR_Glow"), 0)), 0, 255);
    s.blast = flag(get("MVR_Blast"), false);
    s.pictureDrop = clampf(num(get("MVR_PictureDrop"), 0.0), 0.0, 256.0);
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

// ---------------------------------------------------------------------------------------------------------------------------
CustomEnemy::CustomEnemy(float x, float y, CustomEnemySpec spec, std::shared_ptr<const json> templates)
    : spec_(std::move(spec)), templates_(std::move(templates)), x_(x), y_(y), prevX_(x), prevY_(y), originX_(x), originY_(y),
      hp_(spec_.hp), maxHp_(spec_.hp),
      rng_(0x9E3779B9u ^ (static_cast<uint32_t>(static_cast<int>(x)) * 73856093u) ^ (static_cast<uint32_t>(static_cast<int>(y)) * 19349663u)) {}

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
    return spec_.winged || spec_.jumpStyle == JumpStyle::GoombaWinged || spec_.jumpStyle == JumpStyle::KoopaWinged;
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
        if (std::fabs(mx - x_) > 2.0f) faceLeft_ = (mx < x_) != spec_.runAway;
    }
    int dir = faceLeft_ ? -1 : 1;
    switch (spec_.walkStyle) {
        case WalkStyle::Stupid:  // turns at walls, walks off ledges
            if (wallAhead(solid, dir)) { faceLeft_ = !faceLeft_; dir = -dir; }
            x_ += dir * spd;
            break;
        case WalkStyle::NoFall:  // turns at walls and at ledges
            if (wallAhead(solid, dir) || (grounded_ && !groundAhead(solid, dir))) { faceLeft_ = !faceLeft_; dir = -dir; }
            x_ += dir * spd;
            break;
        case WalkStyle::Chase: {
            // Never steps past Mario's x: before, a chaser on top of him shuffled back and forth every AIUpdate ticks (#81, where
            // the Koopa is meant to shadow him) [guess, verify vs 2.1]
            const float step = marioKnown && !spec_.runAway ? std::min(spd, std::fabs(mx - x_)) : spd;
            if (!wallAhead(solid, dir)) x_ += dir * step;
            break;
        }
        case WalkStyle::ChaseSmooth: {
            const float target = dir * spd;
            svx_ += std::clamp(target - svx_, -0.05f, 0.05f);
            const int sd = svx_ < 0 ? -1 : 1;
            if (wallAhead(solid, sd)) svx_ = 0.0f;
            else x_ += svx_;
            break;
        }
    }
}

// Straight, Wave and Patrol as Demo 2.1 does them [C]: the entry FUN_004b1790 case 0x58 sets the first speed and the facing, the
// tick FUN_004b2e90 steers. FlyAngle 0 = left, 90 = up. Nothing here looks at walls.
void CustomEnemy::flyAsOriginal() {
    const float freq = spec_.flyWaveFrequency, deg = kPi / 180.0f;
    float angle = spec_.flyAngle;
    if (spec_.flyStyle == FlyStyle::Wave && freq != 0.0f) angle += std::sin(waveT_ / freq) * spec_.flyWaveAmount;
    float vx = -std::cos(angle * deg) * spec_.flySpeed, vy = -std::sin(angle * deg) * spec_.flySpeed;
    if (waveT_ == 0.0f && spec_.ableToFlip && std::fabs(vx) > 0.001f) faceLeft_ = vx < 0.0f;
    waveT_ += 1.0f;
    if (spec_.flyStyle == FlyStyle::Patrol) {
        // r = how far out it is (0 start .. 1 end): slow near both ends, full speed between.
        const float dx = x_ - originX_, dy = y_ - originY_;
        const float r = std::sqrt(dx * dx + dy * dy) / (spec_.flyDistance > 0.0f ? spec_.flyDistance : 0.0001f);
        float k = 1.0f;
        if (patrolOut_) {
            if (r < 0.1f) k = std::max(r, 0.01f) * 10.0f;
            else if (r >= 0.99f) { patrolOut_ = false; k = -0.1f; }
            else if (r > 0.9f) k = (1.0f - r) * 10.0f;
        } else {
            if (r > 0.9f) k = -std::max(1.0f - r + 0.01f, 0.01f) * 10.0f;
            else if (r <= 0.01f) { patrolOut_ = true; k = 0.1f; }
            else k = r < 0.1f ? -r * 10.0f : -1.0f;
        }
        vx *= k;
        vy *= k;
        if (spec_.ableToFlip && std::fabs(vx) > 0.001f) faceLeft_ = vx < 0.0f;
    }
    x_ += vx;
    y_ += vy;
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
    if (!spec_.oldFlight && (spec_.flyStyle == FlyStyle::Straight || spec_.flyStyle == FlyStyle::Wave || spec_.flyStyle == FlyStyle::Patrol)) {
        flyAsOriginal();
        return;
    }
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

void CustomEnemy::jumpLogic() {
    if (spec_.jumpStyle == JumpStyle::CopyPlayer) {  // #81: hops the moment Mario hops, then flies his vertical speed until he lands [guess]
        if (spec_.behavior != Behavior::Walk && spec_.behavior != Behavior::Stand) return;
        if (grounded_ && marioWasGround_ && !marioOnGround_ && marioVy_ < 0.0f) {
            copyJump_ = true;
            sound(spec_.soundJump, "JumpSmall");
        }
        if (marioOnGround_ || (grounded_ && marioVy_ >= 0.0f)) copyJump_ = false;  // he landed, or it landed first
        marioWasGround_ = marioOnGround_;
        if (copyJump_) {
            vy_ = marioVy_ - spec_.gravity;  // fall() adds the gravity back: this tick it moves exactly as he did
            grounded_ = false;
        }
        return;
    }
    if (spec_.jumpStyle == JumpStyle::None || !grounded_) return;
    if (spec_.behavior != Behavior::Walk && spec_.behavior != Behavior::Stand) return;
    if (jumpTimer_ > 0) { --jumpTimer_; return; }
    int interval = 90;  // [guess] Goomba hops
    float mult = 1.0f;
    switch (spec_.jumpStyle) {
        case JumpStyle::Goomba:
        case JumpStyle::GoombaWinged: interval = 90; break;
        case JumpStyle::Koopa:
        case JumpStyle::KoopaWinged: interval = 0; break;  // bounces again the moment it lands
        case JumpStyle::BowserJr: interval = 120; mult = 1.0f; break;
        case JumpStyle::HammerBro: interval = 150; mult = 1.0f; break;
        case JumpStyle::None:
        case JumpStyle::CopyPlayer: return;
    }
    vy_ = -spec_.jumpSpeed * mult;
    grounded_ = false;
    jumpTimer_ = interval;
    sound(spec_.soundJump, "JumpSmall");
}

void CustomEnemy::weaponLogic(float mx, float my) {
    if (spec_.weapon == Weapon::None && spec_.shotId.empty()) return;
    const int period = spec_.weaponInterval > 0 ? spec_.weaponInterval * 60 : 30;  // seconds [guess]; 0 = every half second [guess]
    if (++weaponTimer_ < period) return;
    weaponTimer_ = 0;
    if (percent() >= spec_.weaponChance) return;
    const bool marioKnown = std::fabs(mx) < 1.0e8f;
    if (marioKnown && spec_.behavior != Behavior::Walk) faceLeft_ = mx < x_;  // shooters that stand or fly face Mario
    FireRequest f;
    f.weapon = spec_.weapon;
    f.dir = faceLeft_ != spec_.runAway ? -1 : 1;
    f.templateId = spec_.shotId;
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
        case TransformCondition::PlayerAbove: return marioKnown && my < y_ - std::max(0.0, v);
        case TransformCondition::PlayerBelow: return marioKnown && my > y_ + std::max(0.0, v);
        case TransformCondition::LookAway: return marioKnown && mFacing != 0 && !marioFacesEnemy;  // Mario looks away from it [guess]
    }
    return false;
}

void CustomEnemy::applyTransform(const CustomEnemySpec& next) {
    const int keepPower = spec_.powerUp;
    const bool keep = spec_.transformKeepPowerUp;
    spec_ = next;
    if (keep) spec_.powerUp = keepPower;
    hp_ = maxHp_ = spec_.hp;
    age_ = 0;
    animTick_ = 0;
    originX_ = x_;
    originY_ = y_;
    flyDir_ = 1.0f;
    flyTravel_ = 0.0f;
    waveT_ = 0.0f;
    patrolOut_ = true;
    jumpTimer_ = weaponTimer_ = aiTimer_ = patrolPause_ = transformHold_ = 0;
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
    if (age_ == 0 && spec_.blast && mode_ == Mode::Alive) events_.blast = true;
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
    if (spec_.life > 0 && age_ >= spec_.life) { mode_ = Mode::Gone; return; }
    if (invuln_ > 0) --invuln_;
    if (throwTimer_ > 0) --throwTimer_;

    const bool stunned = frozen_ > 0 || paralyzed_ > 0;
    if (frozen_ > 0) --frozen_;
    else if (paralyzed_ > 0) --paralyzed_;

    if (stunned) {
        if (spec_.behavior != Behavior::Static) grounded_ = fall(solid, floorY);  // a stunned flyer drops
    } else if (pushTimer_ > 0) {
        --pushTimer_;
        const int d = pushVx_ < 0 ? -1 : 1;
        if (!wallAhead(solid, d)) x_ += pushVx_;
        if (spec_.behavior != Behavior::Static) grounded_ = fall(solid, floorY);
    } else {
        switch (spec_.behavior) {
            case Behavior::Static: break;
            case Behavior::Stand:
                jumpLogic();
                grounded_ = fall(solid, floorY);
                break;
            case Behavior::Walk:
                walkX(solid, mx);
                jumpLogic();
                grounded_ = fall(solid, floorY);
                break;
            case Behavior::Fly:
                if (shot_ && spec_.flyStyle == FlyStyle::Straight && (stuck_ > 0 || wallAhead(solid, faceLeft_ ? -1 : 1))) {
                    if (++stuck_ > kStuckTicks || !spec_.canPlayerStandOn) mode_ = Mode::Gone;
                    break;
                }
                fly(solid, mx, my);
                break;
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
    // From above = his feet were still over its middle, as for every other enemy (LevelViewer fromAbove). One that cannot hurt him
    // throws him up as soon as HIS middle is over its middle: TheLBcats' video of Honeycomb Hustle & Buzzle (8.3, 60 fps), where he
    // bounces at the top of a jump with his feet 27 px below the top of a 40 px barrel.
    const float middle = y_ - spec_.height * 0.5f;
    const float limit = std::max(top + 6.0f, spec_.canHurtPlayer ? middle : middle + mh * 0.5f);
    if (falling && std::min(my, prevMy) <= limit) {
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
    if (spec_.canHurtPlayer && paralyzed_ == 0 && stuck_ == 0) c.hurt = true;  // a paralyzed one is harmless [guess]
    return c;
}

HitResult CustomEnemy::hit(HitKind kind, float fromX) {
    if (mode_ != Mode::Alive) return HitResult::Ignored;
    if (stuck_ > 0) return HitResult::Ignored;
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
    }
    return HitResult::Ignored;
}

void CustomEnemy::knockOut(float fromX) {
    if (mode_ != Mode::Alive) return;
    die(1, fromX);
}

}  // namespace mvr
