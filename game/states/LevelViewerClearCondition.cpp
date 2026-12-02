// Clear conditions in play (ours, 1.0; rules in game/levels/ClearCondition.h): the events that feed the progress, Mario's
// live state, and the goal check every goal (flagpole, Goal Box, Magic Orb, axe, goal post) asks before it clears.
#include "game/states/LevelViewer.h"
#include "game/states/Batch3State.h"
#include "engine/audio/Audio.h"

namespace mvr {

std::vector<clearcond::Condition> LevelViewer::clearConditions() const {
    // The list belongs to the whole level: a sub-stage reads the main stage's.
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
    // Enemy-class enemies (Goombas, Koopas, Buzzies, Piranhas, Bullet Bills ...): any way they go down counts once
    // (stomp, fire, shell, star, a block bumped from below).
    if (ccDefeated_.size() != enemies_.size()) ccDefeated_.resize(enemies_.size(), 0);
    for (size_t i = 0; i < enemies_.size(); ++i) {
        const Enemy::State s = enemies_[i].state();
        if (ccDefeated_[i] || (s != Enemy::State::KnockedAway && s != Enemy::State::Squashed)) continue;
        ccDefeated_[i] = 1;
        cc_.defeat(enemies_[i].type());
    }
    // Custom Enemies (3068): one that is no longer alive went down (stomp, fire, star ...).
    if (ccCustomDown_.size() != b3_.customEnemies.size()) ccCustomDown_.assign(b3_.customEnemies.size(), 0);
    for (size_t i = 0; i < b3_.customEnemies.size(); ++i) {
        if (ccCustomDown_[i] || b3_.customEnemies[i].alive()) continue;
        ccCustomDown_[i] = 1;
        cc_.defeat(3068);
    }
}

}  // namespace mvr
