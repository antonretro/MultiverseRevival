// One attack (Demo 2.1 message 0x4a with an attack kind) against every enemy list, gated by Demo 2.1's per-class
// "can be hit" rule (slot 254, game/objects/HitRules.h). docs/interaction_matrix.md has the table this follows.
//
// Demo 2.1 [C]: an attacker collects the objects its box touches, asks each one canBeHit(kind) and sends 0x4a when it says
// yes; the base reaction FUN_005ab5e0 knocks the enemy away (vy -3.0, pushed away from the source). The Skewer tip
// (FUN_00498050) does this for every type 3000-3999 it touches; Giant Mario's touch (FUN_00590150) for each object it
// overlaps; the Raccoon tail (FUN_004584b0) for the enemy, item and map object lists. Revival keeps each list's own
// knocked-away picture (knockAway / death ghost / bumpDefeat), the same reactions the kicked-shell loop uses.
#include "engine/audio/Audio.h"
#include "game/objects/HitRules.h"
#include "game/states/LevelViewer.h"

#include <cmath>

namespace mvr {

int LevelViewer::attackEnemies(float l, float t, float r, float b, int kind, float fromX, bool withMain) {
    int n = 0;
    const auto touch = [&](float x, float feet, float halfW, float h) { return x + halfW >= l && x - halfW <= r && feet >= t && feet - h <= b; };
    const auto can = [&](hit::Rule rule, const hit::Target& tg = {}) { return hit::canBeHit(rule, kind, tg); };
    const auto hitOne = [&](int score) { ++n; playSE("Kicked"); awardKill(score); };

    // The main walkers (Goomba, Koopas, Buzzy, Spiny, Piranha, Bullet Bill, Spike Top). Held enemies are Mario's own; a frozen
    // one is an ice block, and Frozen Ice takes only kinds 5 and 0xd (FUN_004f5a70, HitRules FrozenIce) [C].
    // Not fed yet [I]: the Koopa fresh-shell window and the Buzzy spin window (Target.freshShell / spinningShell) have no
    // Revival state that matches them, so those shells are hit as plain shells.
    for (Enemy& e : enemies_) {
        if (!withMain) break;
        if (!e.active() || e.state() == Enemy::State::Gone || e.state() == Enemy::State::KnockedAway ||
            e.state() == Enemy::State::Squashed || e.held() || e.frozen())
            continue;
        if (!touch(e.x(), e.y(), e.halfWidth(), e.height())) continue;
        hit::Target tg;
        tg.winged = e.winged();
        tg.muncher = e.kind() == Enemy::Kind::Piranha && e.type() == 3020;
        if (!can(hit::ruleForType(e.type()), tg)) continue;
        e.knockAway(fromX);
        hitOne(200);
    }

    const auto feetTouch = [&](float x, float feet) { return touch(x, feet, 8.0f, 16.0f); };
    const auto each = [&](auto& list, hit::Rule rule) {
        if (!can(rule)) return;
        for (auto& e : list)
            if (!e.gone() && !e.knockedAway() && feetTouch(e.x(), e.y())) { e.knockAway(fromX); hitOne(200); }
    };
    each(b1_.hammerBros, hit::Rule::Base);
    each(b1_.fireBros, hit::Rule::Base);
    each(b1_.boomerangBros, hit::Rule::Base);
    each(b1_.sledgeBros, hit::Rule::Base);
    each(iceBros_, hit::Rule::Base);
    each(b1_.bloopers, hit::Rule::Base);
    each(b1_.cheepCheeps, hit::Rule::Base);
    each(b1_.lakitus, hit::Rule::Lakitu);
    if (can(hit::Rule::Base))
        for (HeavyBrothers& h : b1_.heavyBros)
            if (!h.body.gone() && !h.body.knockedAway() && feetTouch(h.body.x(), h.body.y())) { h.body.knockAway(fromX); hitOne(200); }
    if (can(hit::Rule::DryBone))
        for (DryBone& d : b1_.dryBones)
            if (d.state() != DryBone::State::KnockedAway && d.state() != DryBone::State::Gone && feetTouch(d.x(), d.y())) {
                d.knockAway(fromX);
                hitOne(200);
            }
    for (ChainChomp& c : b2_.chomps) {
        hit::Target tg;
        tg.onStake = c.chained();
        if (c.gone() || c.dying() || !can(hit::Rule::ChainChomp, tg) || !feetTouch(c.x(), c.y())) continue;
        c.knockAway(fromX);
        hitOne(200);
    }

    const auto defeat = [&](auto& list, hit::Rule rule) {
        if (!can(rule)) return;
        for (auto& e : list)
            if (!e.gone() && feetTouch(e.x(), e.y())) { e.bumpDefeat(); hitOne(200); }
    };
    if (can(hit::Rule::Base))  // a squashed mole stays 30 ticks before it goes: hit it once, not every tick
        for (MontyMole& m : b3_.montyMoles)
            if (!m.gone() && !m.squashed() && feetTouch(m.x(), m.y())) { m.bumpDefeat(); hitOne(200); }
    defeat(b3_.rockyWrenches, hit::Rule::Always);
    defeat(b3_.magikoopas, hit::Rule::Base);
    for (VariantEnemy& ve : b3_.variants) {
        if (ve.gone() || !ve.walks() || !feetTouch(ve.x, ve.y)) continue;  // plants in pipes: Piranha rule, left to their own code
        if (!can(hit::ruleForType(ve.type))) continue;
        spawnDeathGhost(ve.type, "Walk", (ve.type == 3060 ? 203 : 208) + static_cast<int>((tick_ / 16) & 1), ve.x, ve.y, ve.faceLeft(), fromX);
        ve.bumpDefeat();
        ++n;
    }
    if (can(hit::Rule::Base)) {
        for (RexEnemy& rx : b3_.rexes)
            if (!rx.defeated() && feetTouch(rx.x(), rx.y())) {
                spawnDeathGhost(3083, "Walk", 233 + static_cast<int>((tick_ % 16) / 8), rx.x(), rx.y(), rx.faceLeft(), fromX);
                rx.bumpDefeat();
                ++n;
            }
        for (ChargingChuck& cc : b3_.chucks)
            if (!cc.defeated() && feetTouch(cc.x(), cc.y())) {
                spawnDeathGhost(3031, "Run", 0x5c, cc.x(), cc.y(), cc.faceLeft(), fromX);
                cc.bumpDefeat();
                ++n;
            }
        for (PokeyEnemy& pk : b3_.pokeys)
            if (!pk.defeated() && feetTouch(pk.x(), pk.y())) { pk.bumpDefeat(); hitOne(200); }
    }
    if (can(hit::Rule::Wiggler))
        for (Wiggler& w : b3_.wigglers)
            if (w.active() && feetTouch(w.x(), w.y())) {
                for (const auto& seg : w.segments())
                    b3_.deathGhosts.push_back({3039, "Walk", 0x8d, seg.x, seg.y, seg.x >= fromX ? 1.0f : -1.0f, -3.0f, w.isFaceLeft(), 0});
                spawnDeathGhost(3039, "Walk", 0x8c, w.x(), w.y(), !w.isFaceLeft(), fromX);
                w.knockOut();
                ++n;
            }
    if (can(hit::Rule::Boo))
        for (BooEnemy& boo : b3_.boos)
            if (!boo.defeated() && feetTouch(boo.x(), boo.y())) {
                spawnDeathGhost(3033, "Idle", 0x7a, boo.x(), boo.y(), player_.x() > boo.x(), fromX);
                boo.knockOut();
                ++n;
            }
    if (can(hit::Rule::FishBone))
        for (FishBone& fb : b3_.fishBones)
            if (!fb.gone() && feetTouch(fb.x(), fb.y())) {
                spawnDeathGhost(3034, "Swim", 0x7c, fb.x(), fb.y(), !(fb.charging() && player_.x() > fb.x()), fromX);
                fb.knockOut();
                ++n;
            }
    if (can(hit::Rule::Bobomb))
        for (Bobomb& bo : b3_.bobombs)
            if (!bo.defeated() && feetTouch(bo.x(), bo.y()) && bo.knockAway(fromX)) hitOne(200);
    return n;
}

}  // namespace mvr
