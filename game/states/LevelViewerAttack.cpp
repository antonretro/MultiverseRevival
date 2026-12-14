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

// The Batch 3 walkers with no fire code of their own (Monty Mole, Rocky Wrench, Magikoopa, Rex, Chargin' Chuck, Pokey): their
// slot-254 rule is the base one (Rocky Wrench: every kind), so a fireball (kind 2) takes them like the tail does [C]. Shared by
// attackEnemies and the fireball loop (updateFireballs), which handles every other list itself.
int LevelViewer::attackBatch3Walkers(float l, float t, float r, float b, int kind, float fromX) {
    int n = 0;
    const auto feetTouch = [&](float x, float feet) { return x + 8.0f >= l && x - 8.0f <= r && feet >= t && feet - 16.0f <= b; };
    const auto can = [&](hit::Rule rule) { return hit::canBeHit(rule, kind, {}); };
    const auto hitOne = [&](int score) { ++n; playSE("Kicked"); awardKill(score); };
    if (can(hit::Rule::Base))  // a squashed mole stays 30 ticks before it goes: hit it once, not every tick
        for (MontyMole& m : b3_.montyMoles)
            if (!m.gone() && !m.squashed() && feetTouch(m.x(), m.y())) { m.bumpDefeat(); hitOne(200); }
    if (can(hit::Rule::Always))
        for (RockyWrench& w : b3_.rockyWrenches)
            if (!w.gone() && feetTouch(w.x(), w.y())) { w.bumpDefeat(); hitOne(200); }
    if (can(hit::Rule::Base)) {
        for (Magikoopa& m : b3_.magikoopas)
            if (!m.gone() && feetTouch(m.x(), m.y())) { m.bumpDefeat(); hitOne(200); }
        for (RexEnemy& rx : b3_.rexes)
            if (!rx.defeated() && feetTouch(rx.x(), rx.y())) {
                spawnDeathGhost(3083, "Walk", 233 + static_cast<int>((tick_ % 16) / 8), rx.x(), rx.y(), rx.faceLeft(), fromX);
                rx.bumpDefeat();
                ++n;
            }
        // Chargin' Chuck has 75 HP in 2.1 (factory case 0xbd7) and takes hit::bossDamage per hit like a boss (FUN_004a1420) [C];
        // kind 0x10 zeroes it [C]. One hit per 60-tick flash (ChargingChuck::canHurt).
        for (ChargingChuck& cc : b3_.chucks)
            if (!cc.defeated() && (kind == hit::Giant || kind == hit::Explosion || cc.canHurt()) && feetTouch(cc.x(), cc.y())) {
                ++n;
                if (kind == hit::Giant || kind == hit::Explosion) cc.bumpDefeat();  // 0x10 sent: HP zeroed
                else if (!cc.hurt(hit::bossDamage(kind, false))) { playSE("HitBlock"); continue; }  // "HitBlock" while he lives [C]
                spawnDeathGhost(3031, "Run", 0x5c, cc.x(), cc.y(), cc.faceLeft(), fromX);
                score_ += 1900;  // 2000 in all [C]; the ghost gives 100
            }
        for (PokeyEnemy& pk : b3_.pokeys)
            if (!pk.defeated() && feetTouch(pk.x(), pk.y())) { pk.bumpDefeat(); hitOne(200); }
    }
    return n;
}

int LevelViewer::attackEnemies(float l, float t, float r, float b, int kind, float fromX, bool allLists) {
    // allLists false: only the Batch 3 lists (Star Mario: the others have their own star code, with their own scores).
    int n = 0;
    const auto touch = [&](float x, float feet, float halfW, float h) { return x + halfW >= l && x - halfW <= r && feet >= t && feet - h <= b; };
    const auto can = [&](hit::Rule rule, const hit::Target& tg = {}) { return hit::canBeHit(rule, kind, tg); };
    const auto hitOne = [&](int score) { ++n; playSE("Kicked"); awardKill(score); };

    // The main walkers (Goomba, Koopas, Buzzy, Spiny, Piranha, Bullet Bill, Spike Top). Held enemies are Mario's own; a frozen
    // one is an ice block, and Frozen Ice takes only kinds 5 and 0xd (FUN_004f5a70, HitRules FrozenIce) [C].
    // Not fed yet [I]: the Koopa fresh-shell window and the Buzzy spin window (Target.freshShell / spinningShell) have no
    // Revival state that matches them, so those shells are hit as plain shells.
    for (Enemy& e : enemies_) {
        if (!allLists) break;
        if (!e.active() || e.state() == Enemy::State::Gone || e.state() == Enemy::State::KnockedAway ||
            e.state() == Enemy::State::Squashed || e.held() || e.frozen())
            continue;
        if (e.piranhaSink() >= e.height() - 1.0f) continue;  // a plant all the way down its pipe is out of reach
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
        if (!allLists || !can(rule)) return;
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
    if (allLists && can(hit::Rule::Base))
        for (HeavyBrothers& h : b1_.heavyBros)
            if (!h.body.gone() && !h.body.knockedAway() && feetTouch(h.body.x(), h.body.y())) { h.body.knockAway(fromX); hitOne(200); }
    if (allLists && can(hit::Rule::DryBone))
        for (DryBone& d : b1_.dryBones)
            if (d.state() != DryBone::State::KnockedAway && d.state() != DryBone::State::Gone && feetTouch(d.x(), d.y())) {
                d.knockAway(fromX);
                hitOne(200);
            }
    for (ChainChomp& c : b2_.chomps) {
        if (!allLists) break;
        hit::Target tg;
        tg.onStake = c.chained();
        if (c.gone() || c.dying() || !can(hit::Rule::ChainChomp, tg) || !feetTouch(c.x(), c.y())) continue;
        c.knockAway(fromX);
        hitOne(200);
    }

    n += attackBatch3Walkers(l, t, r, b, kind, fromX);
    for (VariantEnemy& ve : b3_.variants) {
        if (ve.gone() || !ve.walks() || !feetTouch(ve.x, ve.y)) continue;  // plants in pipes: Piranha rule, left to their own code
        if (!can(hit::ruleForType(ve.type))) continue;
        spawnDeathGhost(ve.type, "Walk", (ve.type == 3060 ? 203 : 208) + static_cast<int>((tick_ / 16) & 1), ve.x, ve.y, ve.faceLeft(), fromX);
        ve.bumpDefeat();
        ++n;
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

    // Hazards with no knocked-away state of their own. Demo 2.1: Thwomp (FUN_004801b0), Podoboo (FUN_0046f070), Boulder
    // (FUN_004a26f0), Roto Disc (FUN_00499820) and Stretch (FUN_00494c90) pass message 0x4a to the base enemy handler
    // FUN_005aabf0, which knocks them away (FUN_005ab5e0) [C]; Rugby Ball's own FUN_004a3cc0 does it too, vy -5.0 and vx 0.5
    // away from the attacker [C]. Here the object leaves its list and its picture falls as a death ghost, the same as the
    // Batch3 walkers above. Banzai Bill (kinds 7 / 0x10) is below; its ghost is drawn 4x (DeathGhost::scale).
    const auto knockOut = [&](auto& list, hit::Rule rule, auto alive, auto box, auto ghost) {
        if (!can(rule)) return;
        for (size_t i = 0; i < list.size();) {
            float bl = 0, bt = 0, br = 0, bb = 0;
            box(list[i], bl, bt, br, bb);
            if (alive(list[i]) && br >= l && bl <= r && bb >= t && bt <= b) {
                ghost(list[i]);
                list.erase(list.begin() + static_cast<std::ptrdiff_t>(i));
                ++n;
            } else {
                ++i;
            }
        }
    };
    const auto feetBox = [](float halfW, float h) {
        return [halfW, h](const auto& o, float& bl, float& bt, float& br, float& bb) {
            bl = o.x() - halfW; br = o.x() + halfW; bt = o.y() - h; bb = o.y();
        };
    };
    const auto always = [](const auto&) { return true; };
    if (allLists) knockOut(b1_.thwomps, hit::Rule::Thwomp, always,
             [](const Thwomp& o, float& bl, float& bt, float& br, float& bb) { o.box(bl, bt, br, bb); },
             [&](const Thwomp& o) { spawnDeathGhost(3024, "Idle", o.frame(), o.x(), o.y(), o.direction() != 3, fromX); });
    if (allLists) knockOut(b1_.podoboos, hit::Rule::Podoboo, always, feetBox(Podoboo::kHalfWidth, Podoboo::kHeight),
             [&](const Podoboo& o) { spawnDeathGhost(3007, "Idle", o.frame(), o.x(), o.y(), true, fromX); });
    knockOut(b3_.boulders, hit::Rule::Boulder, [](const BoulderEnemy& o) { return !o.gone(); }, feetBox(8.0f, 16.0f),
             [&](const BoulderEnemy& o) { spawnDeathGhost(3075, "Idle", 0xb5, o.x(), o.y(), false, fromX); });
    if (allLists) knockOut(rotoDiscs_, hit::Rule::RotoDisc, always, feetBox(8.0f, 16.0f),
             [&](const RotoDisc& o) { spawnDeathGhost(3064, "Idle", o.frame(tick_), o.x(), o.y(), false, fromX); });
    // Stretch: marked Gone, not erased here, so the clear-condition scan sees it go down (scanDown counts list elements).
    if (can(hit::Rule::Stretch))
        for (StretchEnemy& o : b3_.stretches)
            if (o.emerged() && touch(o.x(), o.y(), 8.0f, 16.0f)) {
                spawnDeathGhost(3044, "Idle", 172, o.x(), o.y(), player_.x() > o.x(), fromX);
                o.knockOut();
                ++n;
            }
    // Banzai Bill (FUN_0049c240 -> FUN_00479500, the Bullet Bill handler, passes 0x4a to the base) [C]: hammer and Giant only.
    // Its picture is the Bullet Bill frame drawn 4x (drawBatch3), so the ghost falls at 4x too.
    knockOut(b3_.banzaiBills, hit::Rule::BanzaiBill, [](const BanzaiBill& o) { return !o.stomped(); },
             feetBox(BanzaiBill::kHalfWidth, BanzaiBill::kHeight), [&](const BanzaiBill& o) {
                 spawnDeathGhost(3019, "Idle", 85, o.x(), o.y(), true, fromX);
                 b3_.deathGhosts.back().scale = 4.0f;
                 cc_.defeat(3069);  // "Defeat N enemies": the scan counts banzaiBills, and an erased one only shrinks the list
             });
    knockOut(b3_.rugbyBalls, hit::Rule::RugbyBall, [](const RugbyBallEnemy& o) { return !o.gone(); }, feetBox(6.0f, 8.0f),
             [&](const RugbyBallEnemy& o) {
                 spawnDeathGhost(3076, "PassinBall", 20, o.x(), o.y(), false, fromX);
                 auto& g = b3_.deathGhosts.back();
                 g.vy = -5.0f;
                 g.vx = o.x() > fromX ? 0.5f : -0.5f;
             });

    // Bosses (Bowser and Dry Bowser FUN_00470ae0, Bowser Jr FUN_00485140, Boom Boom FUN_00490260): message 0x4a calls the
    // boss's damage function (slot 221: HP -= hit::bossDamage, flash, down below 1 HP) [C]; kind 0x10 zeroes the HP first, so
    // Giant Mario's touch or a Bob-omb blast defeats any boss at once [C]. Other kinds (tail, hammer, Skewer) take 17 of 2.1's
    // HP (Bowser 100, Bowser Jr 50), x100 on Revival's scale (Bowser.h / Bosses.h: 10000 / 5000). A flashing boss (Bowser.h / Bosses.h kFlash) is skipped:
    // a tail swing or an extended Skewer touches him for many ticks, one hit each flash. Boom Boom: Revival keeps v7.8's stomp
    // counter (Bosses.h), not 2.1's 75 HP, so only kind 0x10 reaches him here [I: no shared scale yet].
    if (allLists) {
        const bool zero = kind == hit::Giant || kind == hit::Explosion;  // the blast sends 0x10 too (bosses refuse its 0xc gate)
        const int dmg = hit::bossDamage(kind, false) * 100;  // Bowser::hurt halves it himself with PowerUp
        for (std::vector<Bowser>* list : {&b2_.bowsers, &b3_.dryBowsers}) {
            const hit::Rule rule = list == &b3_.dryBowsers ? hit::Rule::DryBowser : hit::Rule::Bowser;
            for (Bowser& bw : *list) {
                if (!bw.harmful() || bw.held() || !can(rule) || (!zero && bw.flash() > 0)) continue;
                if (!touch(bw.x(), bw.y(), bw.halfWidth(), bw.height())) continue;
                ++n;
                if (bw.hurt(zero ? bw.hp() * 2 + 2 : dmg)) { playSE("Kicked"); score_ += 5000; }  // more than his HP, PowerUp halving included
                else playSE("HitBlock");  // vf161: "HitBlock" while he lives
            }
        }
        for (BowserJr& bj : b3_.bowserJrs) {
            if (bj.defeated() || !can(hit::Rule::BowserJunior) || (!zero && bj.flash() > 0)) continue;
            if (!touch(bj.x(), bj.y(), BowserJr::kHalfWidth, BowserJr::kHeight)) continue;
            ++n;
            if (zero ? bj.knockOut() : bj.hurt(dmg)) { playSE("Kicked"); score_ += BowserJr::kDeathPoints; }
            else playSE("HitBlock");
        }
        if (zero && can(hit::Rule::BoomBoom))  // he refuses the blast's 0xc gate (HitRules)
            for (BoomBoom& bb : b3_.boomBooms)
                if (!bb.defeated() && touch(bb.x(), bb.y(), BoomBoom::kHalfWidth, BoomBoom::kHeight) && bb.knockOut()) {
                    ++n; playSE("Kicked"); score_ += BoomBoom::kKillPoints;
                }
    }
    return n;
}

}  // namespace mvr
