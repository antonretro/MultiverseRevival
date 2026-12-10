// Clear conditions in play (ours, 1.0; rules in game/levels/ClearCondition.h): the events that feed the progress, Mario's
// live state, and the goal check every goal (flagpole, Goal Box, Magic Orb, axe, goal post) asks before it clears.
#include "game/states/LevelViewer.h"
#include "game/states/Batch1State.h"
#include "game/states/Batch2State.h"
#include "game/states/Batch3State.h"
#include "engine/audio/Audio.h"

namespace mvr {

namespace {
// Whether one enemy is down (defeated, knocked away, squashed, dying ...), whatever its class calls it.
bool downNow(const Enemy& e) { return e.state() == Enemy::State::KnockedAway || e.state() == Enemy::State::Squashed; }
bool downNow(const CustomEnemy& e) { return !e.alive(); }
// A shell or a block bump takes a Goombrat / Goombud without a stomp, and a Dry Bones has none of the usual names: both
// used to go uncounted.
bool downNow(const VariantEnemy& e) { return e.stomped() || e.gone(); }
bool downNow(const DryBone& e) { return e.state() == DryBone::State::KnockedAway || e.state() == DryBone::State::Gone; }
template <class T>
bool downNow(const T& e) {
    if constexpr (requires { e.defeated(); }) return e.defeated();
    else if constexpr (requires { e.knockedAway(); }) return e.knockedAway();
    else if constexpr (requires { e.isDead(); }) return e.isDead();
    else if constexpr (requires { e.dying(); e.gone(); }) return e.dying() || e.gone();
    else if constexpr (requires { e.squashed(); e.gone(); }) return e.squashed() || e.gone();
    else if constexpr (requires { e.stomped(); }) return e.stomped();
    else if constexpr (requires { e.gone(); }) return e.gone();
    else return false;  // a class with no way to be defeated (it never counts)
}
// The carried shell's enemy type, -1 hands empty. Carrying (LevelViewer::heldEnemy, claude/objects-b6) is read only
// when the viewer has it, so this file builds with or without that branch merged.
template <class V>
int heldType(const V& v) {
    if constexpr (requires { v.heldEnemy(); v.enemies(); }) {
        const int i = v.heldEnemy();
        return i >= 0 && i < static_cast<int>(v.enemies().size()) ? v.enemies()[static_cast<size_t>(i)].type() : -1;
    } else {
        return -1;
    }
}
// The enemy's type id: its own when it keeps one, else the list's.
int typeOf(const CustomEnemy&, int listType) { return listType; }
template <class T>
int typeOf(const T& e, int listType) {
    if constexpr (requires { e.type(); }) return static_cast<int>(e.type());
    else if constexpr (requires { e.type + 0; }) return static_cast<int>(e.type);
    else return listType;
}
// One list: per type, how many are down now against last tick. A list that shrank lost down ones (the dead are
// erased once gone), so the count never rises again for them; a new one down adds a defeat.
template <class V>
void scanDown(LevelViewer::DownTrack& t, const V& list, int listType, clearcond::Progress& p) {
    std::map<int, int> down, size;
    for (const auto& e : list) {
        const int ty = typeOf(e, listType);
        ++size[ty];
        if (downNow(e)) ++down[ty];
    }
    for (auto& [ty, was] : t.down) {
        const int lost = t.size[ty] - (size.count(ty) ? size[ty] : 0);
        if (lost > 0) was -= std::min(lost, was);
    }
    for (const auto& [ty, n] : down) {
        const int before = t.down.count(ty) ? t.down[ty] : 0;
        for (int k = before; k < n; ++k) p.defeat(ty);
    }
    t.down = std::move(down);
    t.size = std::move(size);
}
}  // namespace

std::vector<clearcond::Condition> LevelViewer::clearConditions() const {
    // The list belongs to the whole level: a sub-stage reads the main stage's.
    if (ignoreClearConditions_) return {};  // the level bot with "goals must be met" off
    return clearcond::parse(stage_ != 0 ? mainStage_.raw : level_.raw);
}

clearcond::Live LevelViewer::clearLive() const {
    clearcond::Live l;
    l.form = !player_.big() ? -1 : static_cast<int>(form_);  // Form::None (0) while big = Super
    if (b3_.helmetWorn >= 0 && b3_.helmetWorn < static_cast<int>(b3_.helmets.size()))
        l.helmet = static_cast<int>(b3_.helmets[static_cast<size_t>(b3_.helmetWorn)].kind());
    if (b3_.yoshiRider >= 0) l.vehicle = 1;
    else if (b3_.shoeRider >= 0) l.vehicle = 8004;
    else if (b3_.clownRider >= 0) l.vehicle = 8003;
    l.timeLeft = timeLeft_;
    l.held = heldType(*this);  // a carried Koopa / Buzzy shell ("Carry objects" card)
    return l;
}

bool LevelViewer::goalAllowed() {
    const std::vector<clearcond::Condition> list = clearConditions();
    if (list.empty() || clearcond::allMet(list, cc_, clearLive())) {
        ccGoalLive_ = clearLive();  // for the STAGE CLEAR rows
        return true;
    }
    // Mario Maker 2's "not met": a buzzer and the first unmet goal in words; the goal stays (try again).
    if (ccBuzzCooldown_ <= 0) {
        playSE("DoorLocked");  // the locked-door thunk: the closest buzzer the game has [ours]
        ccBuzzCooldown_ = 60;
        for (const clearcond::Condition& c : list)
            if (!clearcond::met(c, cc_, clearLive())) {
                ccNotMetText_ = "Clear condition not met: " + clearcond::describe(c);
                break;
            }
        ccNotMetTicks_ = 150;
    }
    return false;
}

void LevelViewer::updateClearConditions() {
    if (ccBuzzCooldown_ > 0) --ccBuzzCooldown_;
    if (ccNotMetTicks_ > 0) --ccNotMetTicks_;
    if (dyingTicks_ > 0 || goal_ != Goal::None) return;
    cc_.ground(player_.onGround());
    // A counted goal reached (37 -> 50 coins): a chime once (MM2 plays one when the condition is met) [ours: HPMaxGet].
    {
        const std::vector<clearcond::Condition> list = clearConditions();
        unsigned mask = 0;
        for (size_t i = 0; i < list.size(); ++i)
            if (clearcond::counts(list[i].type) && clearcond::met(list[i], cc_, clearLive())) mask |= 1u << i;
        if (mask & ~ccMetMask_) playSE("HPMaxGet");
        ccMetMask_ = mask;
    }
    // "Defeat N enemies": every enemy list, every way they go down (stomp, fire, shell, star, spin, ground pound, a
    // block bumped from below ...), seen from the enemies themselves so no kill path can be missed.
    auto& d = ccDown_;
    scanDown(d[&enemies_], enemies_, 0, cc_);
    scanDown(d[&b3_.customEnemies], b3_.customEnemies, 3068, cc_);
    scanDown(d[&b1_.dryBones], b1_.dryBones, 3025, cc_);
    scanDown(d[&b1_.hammerBros], b1_.hammerBros, 3015, cc_);
    scanDown(d[&b1_.fireBros], b1_.fireBros, 3030, cc_);
    scanDown(d[&b1_.boomerangBros], b1_.boomerangBros, 3029, cc_);
    scanDown(d[&b1_.sledgeBros], b1_.sledgeBros, 3023, cc_);
    scanDown(d[&b1_.heavyBros], b1_.heavyBros, 3077, cc_);
    scanDown(d[&b1_.bloopers], b1_.bloopers, 3010, cc_);
    scanDown(d[&b1_.cheepCheeps], b1_.cheepCheeps, 3011, cc_);
    scanDown(d[&b1_.lakitus], b1_.lakitus, 3016, cc_);
    scanDown(d[&b2_.bowsers], b2_.bowsers, 3008, cc_);
    scanDown(d[&b2_.chomps], b2_.chomps, 3021, cc_);
    scanDown(d[&b3_.wigglers], b3_.wigglers, 3039, cc_);
    scanDown(d[&b3_.bobombs], b3_.bobombs, 3022, cc_);
    scanDown(d[&b3_.bowserJrs], b3_.bowserJrs, 3032, cc_);
    scanDown(d[&b3_.boomBooms], b3_.boomBooms, 3042, cc_);
    scanDown(d[&b3_.dryBowsers], b3_.dryBowsers, 3082, cc_);
    scanDown(d[&b3_.boos], b3_.boos, 3033, cc_);
    scanDown(d[&b3_.stretches], b3_.stretches, 3044, cc_);
    scanDown(d[&b3_.eeries], b3_.eeries, 3085, cc_);
    scanDown(d[&b3_.montyMoles], b3_.montyMoles, 3035, cc_);
    scanDown(d[&b3_.rockyWrenches], b3_.rockyWrenches, 3036, cc_);
    scanDown(d[&b3_.magikoopas], b3_.magikoopas, 3041, cc_);
    scanDown(d[&b3_.fishBones], b3_.fishBones, 3034, cc_);
    scanDown(d[&b3_.rexes], b3_.rexes, 3083, cc_);
    scanDown(d[&b3_.chucks], b3_.chucks, 3031, cc_);
    scanDown(d[&b3_.pokeys], b3_.pokeys, 3080, cc_);
    scanDown(d[&b3_.variants], b3_.variants, 3060, cc_);
    scanDown(d[&b3_.banzaiBills], b3_.banzaiBills, 3069, cc_);
    scanDown(d[&iceBros_], iceBros_, 3054, cc_);
}

}  // namespace mvr
