// LevelViewer: "batch 1" objects, the most-used ones the first rebuild lacked: Fire Bar (3006), Podoboo (3007), Thwomp
// (3024), Dry Bone (3025), Hammer Bro (3015), Checkpoint (6018), Vine (6019), Start Point Sign (6021), Sign (6022).
// Behaviour and its evidence labels live in game/objects/{FireBar,Podoboo,Thwomp,DryBone,HammerBro,VineLadder,
// CheckPointFlag}.h; this file places the objects from the level data, runs their contact rules against Mario and draws
// them. (10 / 30 / 50 Coin are Item::Kind::BigCoin: see Item.h and LevelViewer::collectV78Item.)
#include "game/states/LevelViewer.h"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include "engine/audio/Audio.h"
#include "engine/platform/Window.h"
#include "engine/render/TextureCache.h"

namespace mvr {

static constexpr int T = Level::kTileSize;

static bool boxesOverlap(float l1, float t1, float r1, float b1, float l2, float t2, float r2, float b2) {
    return l1 <= r2 && l2 <= r1 && t1 <= b2 && t2 <= b1;
}

bool LevelViewer::isBatch1Object(const std::string& group, int type) {
    if (group == "Enemy") return type == 3006 || type == 3007 || type == 3024 || type == 3025 || type == 3015 || type == 3030 || type == 3029 || type == 3023 || (type >= 3010 && type <= 3014) || type == 3016 || type == 3077 || type == 3078 || type == 3079 || type == 3061;
    if (group == "EventObject") return type == 6018 || type == 6019 || type == 6021 || type == 6022;
    if (group == "Vehicle") return type == 8002;
    return false;
}

// 2019 FUN_005755a0 [C], tile classes FUN_0048ed90: class 1 (brick 1, flip block 0x98) breaks and only a big Thwomp goes on through it;
// class 2 (used 5, hard 6) breaks under a big one, which stops; the ON/OFF switch 0xb0 is pressed once; class 4 ("?") is hit;
// the cloud block 0x66 breaks, a big one goes through. Everything else stops it. A brick with something in it gives that and stays.
Thwomp::Hit LevelViewer::thwompHits(int tx, int ty, bool big, bool& pressed) {
    using Hit = Thwomp::Hit;
    if (tx < 0 || ty < 0 || tx >= level_.widthTiles || ty >= level_.heightTiles || solidCovers(tx, ty)) return Hit::Stop;
    const uint16_t id = level_.tileAt(tx, ty);
    switch (id) {
        case 1:
            hitBlock(tx, ty, true, 3024);
            return big && level_.tileAt(tx, ty) == 0 ? Hit::Through : Hit::Stop;
        case 0x98:
        case 0x66:
            shatterTile(tx, ty);
            return big ? Hit::Through : Hit::Stop;
        case 5:
        case 6:
            if (big) shatterTile(tx, ty);
            return Hit::Stop;
        case 0xb0:
            if (!pressed) hitBlock(tx, ty, true, 3024);
            pressed = true;
            return Hit::Stop;
        case 2:
        case 4: hitBlock(tx, ty, true, 3024); return Hit::Stop;
        default: return Hit::Stop;
    }
}

void LevelViewer::spawnBatch1() {
    b1_ = Batch1State{};
    // Rebuild after the batch reset so editor refreshes cannot duplicate a cloud.
    const int width = level_.widthTiles;
    for (const auto& item : looseItems_) {
        const auto& [index, type, still, winged] = item;
        if (type != 2020 || index < 0 || width <= 0 || index / width >= level_.heightTiles) continue;
        b1_.clouds.emplace_back((index % width) * T + T / 2.0f, (index / width + 1) * T);
        b1_.clouds.back().waitForRider();
    }
    auto num = [](const nlohmann::json& o, const char* key, double def) {
        auto it = o.find(key);
        return it != o.end() && it->is_number() ? it->get<double>() : def;
    };
    const float bottom = static_cast<float>(level_.heightTiles * T);
    const bool classic = player_.classicPack();
    if (auto it = level_.raw.find("Enemy"); it != level_.raw.end() && it->is_array()) {
        unsigned seed = 3007;
        for (const auto& o : *it) {
            if (!o.is_object()) continue;
            const int type = o.value("Type", 0);
            const float x = static_cast<float>(num(o, "X", 0)), y = static_cast<float>(num(o, "Y", 0));
            switch (type) {
                case 3006:
                    b1_.fireBars.emplace_back(x, y, static_cast<int>(num(o, "Length", 6)), static_cast<float>(num(o, "Speed", 1.7307692766189575)),
                                              static_cast<float>(num(o, "InitialAngle", 45)));
                    break;
                case 3007: b1_.podoboos.emplace_back(x, y, classic, seed++); break;
                case 3024: b1_.thwomps.emplace_back(x, y, static_cast<int>(num(o, "Direction", 0)), o.contains("PowerUp") && (o["PowerUp"].is_boolean() ? o["PowerUp"].get<bool>() : num(o, "PowerUp", 0) != 0)); break;
                case 3025:
                    b1_.dryBones.emplace_back(x, y);
                    b1_.dryBones.back().setLevelBottom(bottom);
                    break;
                case 3015:
                    b1_.hammerBros.emplace_back(x, y, 3015 + seed++);
                    b1_.hammerBros.back().setLevelBottom(bottom);
                    break;
                case 3030:
                    b1_.fireBros.emplace_back(x, y, 3030 + seed++);
                    b1_.fireBros.back().setLevelBottom(bottom);
                    break;
                case 3029:
                    b1_.boomerangBros.emplace_back(x, y, 3029 + seed++);
                    b1_.boomerangBros.back().setLevelBottom(bottom);
                    break;
                case 3023:
                    b1_.sledgeBros.emplace_back(x, y, 3023 + seed++);
                    b1_.sledgeBros.back().setLevelBottom(bottom);
                    break;
                case 3077:
                case 3078:
                case 3079:
                    b1_.heavyBros.emplace_back(type, x, y, static_cast<unsigned>(type + seed++));
                    b1_.heavyBros.back().body.setLevelBottom(bottom);
                    break;
                case 3010:
                    b1_.bloopers.emplace_back(x, y);
                    b1_.bloopers.back().setLevelBottom(bottom);
                    break;
                case 3011:
                case 3012:
                case 3013:
                case 3014:
                    b1_.cheepCheeps.emplace_back(x, y, type);
                    b1_.cheepCheeps.back().markPlaced();
                    b1_.cheepCheeps.back().setLevelBottom(bottom);
                    break;
                case 3016:
                    b1_.lakitus.emplace_back(x, y);
                    b1_.lakitus.back().setLevelBottom(bottom);
                    b1_.lakitus.back().setThrowType(static_cast<int>(num(o, "ThrowType", Lakitu::kDefaultThrow)));
                    break;
                case 3061: {  // Angry Sun (game/objects/AngrySun.h): the parity notes' keys, units [guess]
                    AngrySun::Config c;
                    c.firstDelay = static_cast<int>(num(o, "DelayUntilFirstDive", c.firstDelay));
                    c.delayAfter = static_cast<int>(num(o, "DelayAfterDive", c.delayAfter));
                    c.delayBefore = static_cast<int>(num(o, "DelayBeforeDive", c.delayBefore));
                    c.diveDuration = static_cast<int>(num(o, "DiveDuration", c.diveDuration));
                    c.diveDepth = static_cast<float>(num(o, "DiveDepth", c.diveDepth));
                    c.circleRadius = static_cast<float>(num(o, "CirclingRadius", c.circleRadius));
                    if (auto f = o.find("StartFromLeft"); f != o.end() && f->is_boolean()) c.startLeft = f->get<bool>();
                    b1_.suns.emplace_back(x, y, c);
                    break;
                }
                default: break;
            }
        }
    }
    if (auto it = level_.raw.find("Vehicle"); it != level_.raw.end() && it->is_array()) {
        for (const auto& o : *it) {
            if (!o.is_object()) continue;
            const int type = o.value("Type", 0);
            const float x = static_cast<float>(num(o, "X", 0)), y = static_cast<float>(num(o, "Y", 0));
            if (type == 8002) b1_.clouds.emplace_back(x, y);
        }
    }
    if (auto it = level_.raw.find("MapObject"); it != level_.raw.end() && it->is_array()) {
        for (const auto& o : *it) {
            if (!o.is_object()) continue;
            if (o.value("Type", 0) == 1008) {
                const float cx = static_cast<float>(num(o, "X", 0) * T + T / 2);
                const float cy = static_cast<float>((num(o, "Y", 0) + 1) * T);
                b1_.flags.emplace_back(cx, cy, 0);
                if (cx == spawnX_ && cy == spawnY_) b1_.flags.back().activate();
            }
        }
    }
    if (auto it = level_.raw.find("EventObject"); it != level_.raw.end() && it->is_array()) {
        for (const auto& o : *it) {
            if (!o.is_object()) continue;
            const int type = o.value("Type", 0);
            const float x = static_cast<float>(num(o, "X", 0)), y = static_cast<float>(num(o, "Y", 0));
            switch (type) {
                case 6018:
                    b1_.flags.emplace_back(x, y, static_cast<int>(num(o, "Direction", 0)), static_cast<int>(num(o, "BonusType", 0)));
                    if (x == spawnX_ && y == spawnY_) b1_.flags.back().activate();
                    break;
                case 6019: b1_.vines.emplace_back(x, y, static_cast<int>(num(o, "Length", 3))); break;
                case 6021: b1_.startSigns.push_back({x, y, 0}); break;
                case 6022: b1_.signs.push_back({x, y, static_cast<int>(num(o, "SignDirection", 0)) & 7}); break;
                default: break;
            }
        }
    }
}

// Mario hanging on a vine. Replaces his physics tick while it returns true.
bool LevelViewer::climbVine() {
    Batch1State& b = b1_;
    if (b.regrab > 0) --b.regrab;
    if (b.vines.empty() || dyingTicks_ > 0 || frozenTicks_ > 0) { b.vine = -1; b.climbMoving = false; return false; }
    const float px = player_.x(), py = player_.y(), ph = player_.height();
    // N-17: the climb never puts Mario inside a solid tile (a ? block a vine grew out of, a block a placed vine runs through).
    // Mario's box at feet (x, feet) against solid tiles (one-way, hidden and empty tiles do not count).
    const auto inSolid = [&](float x, float feet) {
        const float hw = player_.halfWidth();
        const int c0 = static_cast<int>(std::floor((x - hw) / T)), c1 = static_cast<int>(std::floor((x + hw - 0.01f) / T));
        const int r0 = static_cast<int>(std::floor((feet - ph) / T)), r1 = static_cast<int>(std::floor((feet - 0.01f) / T));
        for (int r = r0; r <= r1; ++r)
            for (int c = c0; c <= c1; ++c)
                if (collisionFor(c, r, kMoverPlayer) == TileCollision::Solid) return true;
        return false;
    };
    if (b.vine < 0) {
        b.climbMoving = false;
        if (!input_.up || b.regrab > 0) return false;
        for (size_t i = 0; i < b.vines.size(); ++i)
            if (b.vines[i].touches(px - player_.halfWidth(), py - ph, px + player_.halfWidth(), py) &&
                !inSolid(b.vines[i].x(), py)) {  // the grab snaps him onto the vine's line: not into a block beside it
                b.vine = static_cast<int>(i);
                // Facing is set once, on the grab: toward the vine (state 0x22 entry, ControllableObject.c:3881-3889 [C]: +0xc0 =
                // "left" when the vine is at or left of him), and Left / Right do not turn him while he climbs [C: no other write].
                // The x snap onto the vine's centre line is ours (the decomp writes no x on the grab) [I].
                player_.setFacing(b.vines[i].x() <= px ? -1 : 1);
                player_.spawn(b.vines[i].x(), py);
                prevJumpHeld_ = input_.jump;
                return true;
            }
        return false;
    }
    const VineLadder& v = b.vines[static_cast<size_t>(b.vine)];
    if (input_.jump && !prevJumpHeld_) {  // Demo 2.1 FUN_005e4a60: Jump pressed -> state 7, the plain jump, from vx 0 [C]
        player_.boostJump(0, 0);
        player_.bounce(true);
        b.vine = -1;
        b.regrab = 12;
        b.climbMoving = false;
        prevJumpHeld_ = input_.jump;
        return true;
    }
    const float dy = static_cast<float>((input_.down ? 1 : 0) - (input_.up ? 1 : 0));
    // Down is faster than up; slower in a style with UseClimbBackForVine (theme +0x18a) [C].
    const auto cb = themeSettings_.raw().find("UseClimbBackForVine");
    const bool back = cb != themeSettings_.raw().end() && (cb->is_boolean() ? cb->get<bool>() : cb->is_number() && cb->get<double>() != 0);
    float ny = py + dy * (dy <= 0 ? VineLadder::kClimbSpeed : back ? VineLadder::kDownSpeedBack : VineLadder::kDownSpeed);
    // Sky stage: Up with the top of his box above y 32 and a SkyStageName -> GameStateEnterSky (SkyExit.h SkyStage) [C].
    const bool blocked = dy != 0 && inSolid(v.x(), std::max(ny, v.top()));
    if (!blocked && skyEnterTicks_ == 0 && skyIntroTicks_ < 0 &&
        SkyStage::shouldEnter(input_.up, std::max(ny, v.top()) - ph, !level_.raw.value("SkyStageName", std::string()).empty())) {
        skyEnterTicks_ = 1;
        skyVine_ = b.vine;
        b.vine = -1;
        b.climbMoving = true;
        return true;
    }
    // Top: feet stop at the vine's top so he can step or hop onto a platform there (ours; the original's top-of-vine rule
    // was not found in the decomp, so this stays as it was).
    ny = std::max(ny, v.top());
    // N-17: climbing never enters a solid tile. Down onto a block (the ? block the vine grew from, or one a vine passes):
    // he stops on its top and lets go there, standing on it. Up under a block: he stays where he is.
    if (blocked) {
        if (dy > 0) {
            const float onTop = std::floor(ny / T) * T;
            player_.spawn(v.x(), inSolid(v.x(), onTop) ? py : onTop);
            b.vine = -1;
            b.regrab = 12;
            b.climbMoving = false;
            prevJumpHeld_ = input_.jump;
            return false;
        }
        ny = py;
    }
    if (ny > v.y()) {  // slid off the bottom
        b.vine = -1;
        b.regrab = 12;
        b.climbMoving = false;
        player_.spawn(px, py);
        return false;
    }
    player_.spawn(v.x(), ny);
    b.climbMoving = ny != py;
    prevJumpHeld_ = input_.jump;
    return true;
}

void LevelViewer::updateBatch1() {
    Batch1State& b = b1_;
    auto collide = [this](int tx, int ty) { return collisionAt(tx, ty); };
    const float px = player_.x(), py = player_.y(), ph = player_.height();
    // fl / ft / fr: the terrain box (flags, Thwomp sensing, Lakitu's cloud); ml / mt / mr: the hurt box for enemies and hazards.
    const float fl = px - player_.halfWidth(), fr = px + player_.halfWidth(), ft = py - ph, mb = py;
    float ml, mt, mr;
    hurtBox(ml, mt, mr);
    const bool alive = dyingTicks_ == 0;
    const float stageH = static_cast<float>(level_.heightTiles * T);
    const float nearL = static_cast<float>(camX_) - 4 * T, nearR = static_cast<float>(camX_) + screenLayout().worldW + 4 * T;
    auto hazard = [&] {
        hurtPlayer();
        return dyingTicks_ > 0;
    };
    // A stomp lands when Mario falls onto the top half (the walkers' rule, Enemy.cpp).
    // A stomp in the main enemy loop this tick already bounced Mario (vy < 0): he was still falling onto these (stomp chain).
    auto fromAbove = [&](float ey, float eh) { return (player_.vy() > 0 || stompTick_ == tick_) && prevPY_ <= ey - eh * 0.5f; };
    // Fireballs knock out what they touch.
    auto fireballHit = [&](float ex, float ey, float halfW, float h) -> bool {
        for (Fireball& f : fireballs_)
            if (f.alive() && std::fabs(ex - f.x()) < halfW + 4 && f.y() > ey - h - 4 && f.y() < ey + 4) { f.pop(); return true; }
        return false;
    };

    // Checkpoints: the respawn point once touched (CheckPointFlag::vf32; confirmed).
    const bool classic = player_.classicPack();
    for (CheckPointFlag& f : b.flags) {
        f.tick();
        if (alive && !f.touched() && f.touches(fl, ft, fr, mb, classic)) {
            if (!classic && (f.x() != spawnX_ || f.y() != spawnY_)) playSE("CheckPoint");  // sound name confirmed (vf32)
            spawnX_ = f.x();
            spawnY_ = f.y();
            rememberCheckpoint();
            f.touch();
            checkpointBonus(f.bonus());
            // The touched flag's colours follow who touched it (Demo 2.1 FUN_004e6ca0 switch on the toucher's type; confirmed):
            // Luigi 7002 / 7006 -> 158, Toad 7003 -> 162, Peach 7004 -> 188, a costume 7800.. -> 166, else 42. Yellow Toad
            // (ours, not in the Demo) takes the yellow 166 run.
            f.setToucherBase(costume_ >= 0                ? CheckPointFlag::kTouchedCostume
                             : character_ == "Luigi"      ? CheckPointFlag::kTouchedLuigi
                             : character_ == "Toad"       ? CheckPointFlag::kTouchedToad
                             : character_ == "Peach"      ? CheckPointFlag::kTouchedPeach
                             : character_ == "YellowToad" ? CheckPointFlag::kTouchedCostume
                                                          : CheckPointFlag::kTouchedMario);
        }
    }

    for (FireBar& fb : b.fireBars) {
        fb.tick();
        if (!alive) continue;
        for (const FireBar::Ball& ball : fb.balls())
            if (boxesOverlap(ml, mt, mr, mb, ball.x - 4, ball.y - FireBar::kBallSize, ball.x + 4, ball.y) && hazard()) return;
    }
    for (Podoboo& p : b.podoboos) {
        const bool wasInLava = lavaAt(p.x(), p.y());
        p.tick(stageH, stageTick_);
        // Sparks behind it (FUN_0046f370 [C]: one every int(3 - speed / 2) + 1 ticks, within 8 px) and the splash as it goes
        // through the lava's surface (FUN_00564970 [C]; the Classic pack has none).
        if (!classic && p.vy() != 0 && p.y() <= stageH + 16) {
            const int every = static_cast<int>(3.0f - std::fabs(p.vy()) * 0.5f) + 1;
            if (every > 0 && stageTick_ % static_cast<uint64_t>(every) == 0) {
                const uint32_t h = static_cast<uint32_t>(stageTick_) * 2654435761u ^ static_cast<uint32_t>(static_cast<int>(p.x())) * 40503u;
                const float jx = static_cast<float>(h >> 8 & 15) - 8.0f, jy = static_cast<float>(h >> 16 & 15) - 8.0f;
                spawnPiece(FxKind::FireDust, std::trunc(p.x() + jx), std::trunc(p.y() - Podoboo::kHeight * 0.5f + jy - p.vy()), 0, 0);
            }
            if (lavaAt(p.x(), p.y()) != wasInLava) spawnPiece(FxKind::FireSplash, std::trunc(p.x()), std::trunc(p.y()), 0, 0);
        }
        if (alive && p.y() <= stageH + 16 &&
            boxesOverlap(ml, mt, mr, mb, p.x() - Podoboo::kHalfWidth, p.y() - Podoboo::kHeight, p.x() + Podoboo::kHalfWidth, p.y()) && hazard())
            return;
    }
    for (Thwomp& t : b.thwomps) {
        if (t.x() < nearL - 4 * T || t.x() > nearR + 4 * T) continue;
        bool pressed = false;
        t.tick(collide, stageGravity_, fl, ft, fr, mb, [&](int tx, int ty) { return thwompHits(tx, ty, t.big(), pressed); });
        float l, tp, r, bt;
        t.box(l, tp, r, bt);
        if (alive && boxesOverlap(ml, mt, mr, mb, l, tp, r, bt) && hazard()) return;
    }

    for (DryBone& d : b.dryBones) {
        if (d.takeScatter()) { scatterBones(d.x(), d.y(), d.facesRight(), false); playSE("BreakBlock"); }
        if (d.state() == DryBone::State::Gone || d.x() < nearL || d.x() > nearR) continue;
        d.tick(collide, stageGravity_);
        if (!alive || d.state() == DryBone::State::KnockedAway || d.state() == DryBone::State::Gone) continue;
        if (fireballHit(d.x(), d.y(), d.halfWidth(), d.height())) {
            if (d.fireproof()) {
                playSE("HitBlock");  // the fireball fizzles, as on a Buzzy (row 172)
                spawnEffect(FxKind::FireBoom, d.x(), d.y() - d.height() * 0.5f);
            } else {
                d.knockAway(d.x() - 1);
                score_ += 200;
                playSE("Kicked");  // vf45 case 0x38 with source 3: "Kicked" (confirmed)
                continue;
            }
        }
        if (!boxesOverlap(ml, mt, mr, mb, d.x() - d.halfWidth(), d.y() - d.height(), d.x() + d.halfWidth(), d.y()) || !d.harmful()) continue;
        if (starTicks_ > 0) { d.knockAway(px); awardKill(200); playSE("Kicked"); continue; }
        if (fromAbove(d.y(), d.height())) {
            d.stomp();
            player_.bounce(input_.jump);
            score_ += 100;
            playSE("BreakBlock");  // vf45 case 0x38: "BreakBlock" (confirmed)
        } else if (hazard()) return;
    }

    for (HammerBro& h : b.hammerBros) {
        if (h.gone() || h.x() < nearL || h.x() > nearR) continue;
        if (h.tick(collide, stageGravity_, px)) b.hammers.emplace_back(h.handX(), h.handY(), h.facing());
        if (!alive || h.knockedAway()) continue;
        if (fireballHit(h.x(), h.y(), h.halfWidth(), h.height())) {
            h.knockAway(h.x() - 1);
            score_ += 1000;
            playSE("Kicked");
            continue;
        }
        if (!boxesOverlap(ml, mt, mr, mb, h.x() - h.halfWidth(), h.y() - h.height(), h.x() + h.halfWidth(), h.y())) continue;
        if (starTicks_ > 0) { h.knockAway(px); awardKill(1000); playSE("Kicked"); continue; }
        if (fromAbove(h.y(), h.height())) {
            h.knockAway(px);
            player_.bounce(input_.jump);
            score_ += 1000;
            playSE("Pressed");
        } else if (hazard()) return;
    }
    for (ThrownHammer& h : b.hammers) {
        h.tick(stageGravity_);
        if (h.x() < nearL - 4 * T || h.x() > nearR + 4 * T || h.y() > stageH + 32) { h.pop(); continue; }
        // Crates: the enemies' ThrownHammer (0xfa3, and Dry Bowser's bones) vf359 @00452b10 sends attack kind 7 to the events list
        // objects it meets [C]: class 2, 2 damage, not Metal (LevelViewer::attackCrates); it flies on [I].
        attackCrates(h.x() - ThrownHammer::kHalfWidth, h.y() - ThrownHammer::kHalfHeight, h.x() + ThrownHammer::kHalfWidth,
                     h.y() + ThrownHammer::kHalfHeight, 7);
        if (alive && boxesOverlap(ml, mt, mr, mb, h.x() - ThrownHammer::kHalfWidth, h.y() - ThrownHammer::kHalfHeight,
                                  h.x() + ThrownHammer::kHalfWidth, h.y() + ThrownHammer::kHalfHeight)) {
            h.pop();
            if (hazard()) return;
        }
    }
    // Spiny spike bursts (SpinySpike.h): fired by Spinys, straight lines, hurt on touch, gone off screen.
    for (Enemy& e : enemies_) {
        if (e.kind() != Enemy::Kind::Spiny) continue;
        const int burst = e.takeSpikeBurst();
        if (!burst) continue;
        for (const auto& v : SpinySpike::burst(burst == 2)) b.spinySpikes.emplace_back(e.x(), e.y() - e.height() * 0.5f, v[0], v[1]);  // sound id 0x44 not mapped
    }
    for (SpinySpike& s : b.spinySpikes) {
        s.tick();
        if (s.x() < nearL - 4 * T || s.x() > nearR + 4 * T || s.y() < -4 * T || s.y() > stageH + 32) { s.pop(); continue; }
        if (alive && boxesOverlap(ml, mt, mr, mb, s.x() - SpinySpike::kHalf, s.y() - SpinySpike::kHalf, s.x() + SpinySpike::kHalf, s.y() + SpinySpike::kHalf)) {
            s.pop();
            if (hazard()) return;
        }
    }
    b.spinySpikes.erase(std::remove_if(b.spinySpikes.begin(), b.spinySpikes.end(), [](const SpinySpike& s) { return !s.alive(); }), b.spinySpikes.end());
    b.hammers.erase(std::remove_if(b.hammers.begin(), b.hammers.end(), [](const ThrownHammer& h) { return !h.alive(); }), b.hammers.end());
    b.dryBones.erase(std::remove_if(b.dryBones.begin(), b.dryBones.end(), [](const DryBone& d) { return d.state() == DryBone::State::Gone; }), b.dryBones.end());
    b.hammerBros.erase(std::remove_if(b.hammerBros.begin(), b.hammerBros.end(), [](const HammerBro& h) { return h.gone(); }), b.hammerBros.end());

    // 3030 Fire Bro
    for (FireBrothers& fb : b.fireBros) {
        if (fb.gone() || fb.x() < nearL || fb.x() > nearR) continue;
        if (fb.tick(collide, stageGravity_, px)) {
            b.fireBalls.emplace_back(fb.handX(), fb.handY(), fb.facing());
            playSE("FireBall");
        }
        if (!alive || fb.knockedAway()) continue;
        if (fireballHit(fb.x(), fb.y(), fb.halfWidth(), fb.height())) {
            fb.knockAway(fb.x() - 1);
            score_ += 1000;
            playSE("Kicked");
            continue;
        }
        if (!boxesOverlap(ml, mt, mr, mb, fb.x() - fb.halfWidth(), fb.y() - fb.height(), fb.x() + fb.halfWidth(), fb.y())) continue;
        if (starTicks_ > 0) { fb.knockAway(px); awardKill(1000); playSE("Kicked"); continue; }
        if (fromAbove(fb.y(), fb.height())) {
            fb.knockAway(px);
            player_.bounce(input_.jump);
            score_ += 1000;
            playSE("Pressed");
        } else if (hazard()) return;
    }
    for (Fireball& f : b.fireBalls) {
        f.tick(collide, stageGravity_);
        if (f.x() < nearL - 4 * T || f.x() > nearR + 4 * T || f.y() > stageH + 32) { f.pop(); continue; }
        if (alive && boxesOverlap(ml, mt, mr, mb, f.x() - 4, f.y() - 8, f.x() + 4, f.y())) {
            f.pop();
            if (hazard()) return;
        }
    }
    b.fireBalls.erase(std::remove_if(b.fireBalls.begin(), b.fireBalls.end(), [](const Fireball& f) { return !f.alive(); }), b.fireBalls.end());
    b.fireBros.erase(std::remove_if(b.fireBros.begin(), b.fireBros.end(), [](const FireBrothers& fb) { return fb.gone(); }), b.fireBros.end());

    // 3029 Boomerang Bro
    for (BoomerangBrothers& bb : b.boomerangBros) {
        if (bb.gone() || bb.x() < nearL || bb.x() > nearR) continue;
        if (bb.tick(collide, stageGravity_, px)) {
            b.boomerangs.emplace_back(bb.handX(), bb.handY(), bb.facing(), 0.0f);
            playSE("Boomerang");
        }
        if (!alive || bb.knockedAway()) continue;
        if (fireballHit(bb.x(), bb.y(), bb.halfWidth(), bb.height())) {
            bb.knockAway(bb.x() - 1);
            score_ += 1000;
            playSE("Kicked");
            continue;
        }
        if (!boxesOverlap(ml, mt, mr, mb, bb.x() - bb.halfWidth(), bb.y() - bb.height(), bb.x() + bb.halfWidth(), bb.y())) continue;
        if (starTicks_ > 0) { bb.knockAway(px); awardKill(1000); playSE("Kicked"); continue; }
        if (fromAbove(bb.y(), bb.height())) {
            bb.knockAway(px);
            player_.bounce(input_.jump);
            score_ += 1000;
            playSE("Pressed");
        } else if (hazard()) return;
    }
    for (Boomerang& bm : b.boomerangs) {
        bm.tick();
        if (bm.spinSound()) playSE("BoomerangSpin");
        if (bm.x() < nearL - 4 * T || bm.x() > nearR + 4 * T || bm.y() > stageH + 32) { bm.pop(); continue; }
        if (alive && boxesOverlap(ml, mt, mr, mb, bm.x() - 6, bm.y() - 6, bm.x() + 6, bm.y() + 6)) {
            bm.pop();
            if (hazard()) return;
        }
    }
    b.boomerangs.erase(std::remove_if(b.boomerangs.begin(), b.boomerangs.end(), [](const Boomerang& bm) { return !bm.alive(); }), b.boomerangs.end());
    b.boomerangBros.erase(std::remove_if(b.boomerangBros.begin(), b.boomerangBros.end(), [](const BoomerangBrothers& bb) { return bb.gone(); }), b.boomerangBros.end());

    // 3023 Sledge Bro
    for (SledgeBrothers& sb : b.sledgeBros) {
        if (sb.gone() || sb.x() < nearL || sb.x() > nearR) continue;
        const SledgeBrothers::Output out = sb.tick(collide, stageGravity_, px);
        if (out.throwHammer) {
            b.hammers.emplace_back(sb.handX(), sb.handY(), sb.facing());
            playSE("Hammer");
        }
        if (out.quake) {
            playSE("Cannon");
            if (player_.onGround()) player_.bounce(false);
            b3_.quakeTimer = std::max(b3_.quakeTimer, 16);  // the landing shakes the screen (Options > Screen shake)
        }
        if (!alive || sb.knockedAway()) continue;
        if (fireballHit(sb.x(), sb.y(), sb.halfWidth(), sb.height())) {
            sb.knockAway(sb.x() - 1);
            score_ += 1000;
            playSE("Kicked");
            continue;
        }
        if (!boxesOverlap(ml, mt, mr, mb, sb.x() - sb.halfWidth(), sb.y() - sb.height(), sb.x() + sb.halfWidth(), sb.y())) continue;
        if (starTicks_ > 0) { sb.knockAway(px); awardKill(1000); playSE("Kicked"); continue; }
        if (fromAbove(sb.y(), sb.height())) {
            sb.knockAway(px);
            player_.bounce(input_.jump);
            score_ += 1000;
            playSE("Pressed");
        } else if (hazard()) return;
    }
    b.sledgeBros.erase(std::remove_if(b.sledgeBros.begin(), b.sledgeBros.end(), [](const SledgeBrothers& sb) { return sb.gone(); }), b.sledgeBros.end());

    // 3077 Heavy Boomerang Bro, 3078 Heavy Fire Bro, 3079 Heavy Ice Bro: the Sledge Bro body that throws its own
    // projectile (HeavyBrothers.h). Two stomps defeat one [guess]; fireballs and star kill it at once.
    for (HeavyBrothers& hb : b.heavyBros) {
        SledgeBrothers& sb = hb.body;
        if (sb.gone() || sb.x() < nearL || sb.x() > nearR) continue;
        const SledgeBrothers::Output out = sb.tick(collide, stageGravity_, px);
        if (hb.throwsNow(out.throwHammer)) {  // Fire: 48-tick reload [C] (HeavyBrothers.h)
            switch (hb.kind) {
                case HeavyBrothers::Kind::Boomerang:
                    b.boomerangs.emplace_back(sb.handX(), sb.handY(), sb.facing(), 0.0f);
                    playSE("Boomerang");
                    break;
                case HeavyBrothers::Kind::Fire:
                    b.fireBalls.emplace_back(sb.handX(), sb.handY(), sb.facing());
                    playSE("FireBall");
                    break;
                case HeavyBrothers::Kind::Ice:
                    iceBalls_.emplace_back(sb.handX(), sb.handY(), sb.facing());
                    break;
            }
        }
        if (out.quake) {
            playSE("Cannon");
            if (player_.onGround()) player_.bounce(false);
            b3_.quakeTimer = std::max(b3_.quakeTimer, 16);  // the landing shakes the screen (Options > Screen shake)
        }
        if (!alive || sb.knockedAway()) continue;
        if (fireballHit(sb.x(), sb.y(), sb.halfWidth(), sb.height())) {
            sb.knockAway(sb.x() - 1);
            score_ += 1000;
            playSE("Kicked");
            continue;
        }
        if (!boxesOverlap(ml, mt, mr, mb, sb.x() - sb.halfWidth(), sb.y() - sb.height(), sb.x() + sb.halfWidth(), sb.y())) continue;
        if (starTicks_ > 0) { sb.knockAway(px); awardKill(1000); playSE("Kicked"); continue; }
        if (fromAbove(sb.y(), sb.height())) {
            player_.bounce(input_.jump);
            if (hb.stomp(px)) score_ += 1000;
            playSE("Pressed");
        } else if (hazard()) return;
    }
    b.heavyBros.erase(std::remove_if(b.heavyBros.begin(), b.heavyBros.end(), [](const HeavyBrothers& hb) { return hb.body.gone(); }), b.heavyBros.end());

    // 3010 Blooper
    for (Blooper& bl : b.bloopers) {
        if (bl.gone() || bl.x() < nearL || bl.x() > nearR) continue;
        bl.tick(collide, stageGravity_, px, py);
        if (!alive || bl.knockedAway()) continue;
        if (fireballHit(bl.x(), bl.y(), bl.halfWidth(), bl.height())) {
            bl.knockAway(bl.x() - 1);
            score_ += 1000;
            playSE("Kicked");
            continue;
        }
        if (!boxesOverlap(ml, mt, mr, mb, bl.x() - bl.halfWidth(), bl.y() - bl.height(), bl.x() + bl.halfWidth(), bl.y())) continue;
        if (starTicks_ > 0) { bl.knockAway(px); awardKill(1000); playSE("Kicked"); continue; }
        if (hazard()) return;  // cannot be stomped
    }
    b.bloopers.erase(std::remove_if(b.bloopers.begin(), b.bloopers.end(), [](const Blooper& bl) { return bl.gone(); }), b.bloopers.end());

    // 3011 / 3012 swim, 3013 / 3014 leap. Keep airborne fish ticking past the
    // horizontal bounds so they retire and release the generator's MaxCount.
    for (CheepCheep& cc : b.cheepCheeps) {
        if (cc.gone() || (!cc.flyingType() && (cc.x() < nearL || cc.x() > nearR))) continue;
        if (cc.flyingType()) {
            if (cc.awaitingView(static_cast<float>(camX_), static_cast<float>(camY_),
                                static_cast<float>(camX_ + screenLayout().worldW),
                                static_cast<float>(camY_ + screenLayout().worldH))) continue;
            cc.setLevelBottom(static_cast<float>(camY_ + screenLayout().worldH));
            if (cc.waitingToLeap()) {
                if (objRand() % 16 == 0) {
                    const unsigned offset = objRand();
                    cc.launch(static_cast<float>(camX_) + screenLayout().worldW * 0.5f, offset, objRand());
                }
                continue;
            }
        }
        cc.tick(collide, stageGravity_, [this](float wx, float wy) { return objectInWater(wx, wy); });  // out of water it falls (B6)
        if (!alive || cc.knockedAway() || cc.gone()) continue;
        if (fireballHit(cc.x(), cc.y(), cc.halfWidth(), cc.height())) {
            cc.knockAway(cc.x() - 1);
            score_ += 200;
            playSE("Kicked");
            continue;
        }
        if (!boxesOverlap(ml, mt, mr, mb, cc.x() - cc.halfWidth(), cc.y() - cc.height(), cc.x() + cc.halfWidth(), cc.y())) continue;
        if (starTicks_ > 0) { cc.knockAway(px); awardKill(200); playSE("Kicked"); continue; }
        if (fromAbove(cc.y(), cc.height())) {
            cc.knockAway(px);
            player_.bounce(input_.jump);
            score_ += 200;
            playSE("Pressed");
        } else if (hazard()) return;
    }
    b.cheepCheeps.erase(std::remove_if(b.cheepCheeps.begin(), b.cheepCheeps.end(), [](const CheepCheep& cc) { return cc.gone(); }), b.cheepCheeps.end());

    // 3016 Lakitu
    for (Lakitu& lk : b.lakitus) {
        if (lk.gone() || lk.x() < nearL || lk.x() > nearR) continue;
        const Lakitu::Output out = lk.tick(stageGravity_, px, lk.knockedAway() ? 0 : countOut(lk.throwId()));
        if (out.throwId > 0) spawnThrown(out.throwId, lk.x(), lk.y() - 8.0f, 0.0f, out.throwVy, px < lk.x());
        if (out.dropCloud) {
            b.clouds.emplace_back(out.cloudX, out.cloudY);
        }
        if (!alive || lk.knockedAway()) continue;
        if (fireballHit(lk.x(), lk.y(), lk.halfWidth(), lk.height())) {
            lk.knockAway(lk.x() - 1);
            score_ += 800;
            playSE("Kicked");
            continue;
        }
        if (!boxesOverlap(ml, mt, mr, mb, lk.x() - lk.halfWidth(), lk.y() - lk.height(), lk.x() + lk.halfWidth(), lk.y())) continue;
        if (starTicks_ > 0) { lk.knockAway(px); awardKill(800); playSE("Kicked"); continue; }
        if (fromAbove(lk.y(), lk.height())) {
            lk.knockAway(px);
            player_.bounce(input_.jump);
            score_ += 800;
            playSE("Pressed");
        } else if (hazard()) return;
    }
    b.lakitus.erase(std::remove_if(b.lakitus.begin(), b.lakitus.end(), [](const Lakitu& lk) { return lk.gone(); }), b.lakitus.end());

    // 3061 Angry Sun: screen-fixed, dives in a U; hurts on touch, cannot be stomped; a Starman or a sliding shell knocks it out,
    // fireballs do not hurt it (AngrySun.h, [I]).
    for (AngrySun& sun : b.suns) {
        sun.tick(static_cast<float>(camX_), static_cast<float>(camY_), static_cast<float>(screenLayout().worldW),
                 static_cast<float>(screenLayout().worldH));
        if (!alive || !sun.harmful()) continue;
        const float sl = sun.x() - sun.halfWidth(), st = sun.y() - sun.height(), sr = sun.x() + sun.halfWidth(), sbot = sun.y();
        bool shelled = false;
        for (const Enemy& e : enemies_)
            if (e.state() == Enemy::State::ShellSliding &&
                boxesOverlap(sl, st, sr, sbot, e.x() - e.halfWidth(), e.y() - e.height(), e.x() + e.halfWidth(), e.y())) { shelled = true; break; }
        if (shelled) { sun.knockAway(sun.x() - 1); awardKill(AngrySunTuning::kScore); playSE("Kicked"); continue; }
        if (!boxesOverlap(ml, mt, mr, mb, sl, st, sr, sbot)) continue;
        if (starTicks_ > 0) { sun.knockAway(px); awardKill(AngrySunTuning::kScore); playSE("Kicked"); continue; }
        if (hazard()) return;
    }
    b.suns.erase(std::remove_if(b.suns.begin(), b.suns.end(), [](const AngrySun& s) { return s.gone(); }), b.suns.end());

    // 8002 Lakitu's Cloud
    for (LakituCloud& c : b.clouds) {
        const bool touch = alive && boxesOverlap(fl, ft, fr, mb, c.x() - c.halfWidth(), c.y() - c.height(), c.x() + c.halfWidth(), c.y());
        const float mx = (input_.right ? 1.5f : 0.0f) - (input_.left ? 1.5f : 0.0f);
        const float my = (input_.down ? 1.5f : 0.0f) - (input_.up ? 1.5f : 0.0f);
        const float cloudX = c.x();
        c.tick(touch, mx, my);
        if (touch) {
            if (flagX_ >= 0 && !flagCanJumpOver_)  // the invisible walls over the flagpole stop a ridden cloud too
                c.setX(goalseq::poleWallX(cloudX, c.x(), c.y(), player_.halfWidth(), flagX_, flagBaseY_ - goalseq::kPoleHeight));
            player_.spawn(c.x(), c.y());
            player_.push(0.0f, 0.0f);
        }
    }
    b.clouds.erase(std::remove_if(b.clouds.begin(), b.clouds.end(), [](const LakituCloud& c) { return c.expired(); }), b.clouds.end());
}

void LevelViewer::drawBatch1(int cx, int cy, bool vinesOnly) {
    const Batch1State& b = b1_;
    // Any sheet frame at a feet-anchored point, optionally mirrored.
    auto blit = [&](const SpriteSheet* sh, SDL_Texture* tex, int fi, float x, float y, bool fx, bool fy, double angle = 0.0) {
        if (!sh || !tex || fi < 0 || fi >= static_cast<int>(sh->frames.size())) return;
        const SpriteFrame& f = sh->frames[static_cast<size_t>(fi)];
        const float ox = fx ? f.w - f.ox : f.ox;
        SDL_Rect src{f.x, f.y, f.w, f.h};
        const WorldDst dst = worldDst(x - ox, y - f.oy, f.w, f.h, cx, cy);
        if (dst.ix + dst.iw < -32 || dst.ix > screenLayout().worldW + 32 || dst.iy > screenLayout().worldH + 32 || dst.iy + dst.ih < -32) return;
        drawTextureEx(renderer_, tex, &src, dst, angle, (fx ? SDL_FLIP_HORIZONTAL : 0) | (fy ? SDL_FLIP_VERTICAL : 0));
    };
    auto sprite = [&](const char* sheetName, int fi, float x, float y, bool fx = false, bool fy = false) {
        const SpriteSheet* sh = nullptr;
        SDL_Texture* tex = nullptr;
        if (sheetWithFrame(sheetName, fi, sh, tex)) blit(sh, tex, fi, x, y, fx, fy);
    };

    // MapObject.sprite things: vines, checkpoint flags, signs.
    if (vinesOnly) {  // Vine: priority 14, below the main tile layer (15), so blocks and ground cover it
        const auto& view = screenLayout();
        for (const VineLadder& v : b.vines) {
            if (v.right() < cx - T || v.left() > cx + view.worldW + T) continue;
            // Keep a tile of overscan for sprite anchors and interpolation.
            const int first = std::max(0, static_cast<int>(std::floor((cy - v.top()) / T)) - 1);
            const int end = std::min(v.length(), static_cast<int>(std::ceil((cy + view.worldH - v.top()) / T)) + 1);
            for (int i = first; i < end; ++i) sprite("MapObject", v.frame(i), v.x(), v.rowY(i));
        }
        return;
    }
    // Each list in its Demo 2.1 band only (objBand_, LevelViewer.h): flags, signs, Thwomp / Podoboo (36) Low; enemies Enemy (59);
    // hammers, fireballs, boomerangs High (70); Fire Bar balls Top (75).
    for (const CheckPointFlag& f : band(b.flags, ObjBand::Low)) {
        if (playing_ && player_.classicPack()) continue;
        int fi = f.frame(tick_);
        if (fi < 0 && !playing_) fi = 36;  // invisible in play, but the editor needs something to select
        // A style sheet without the Demo's per-character runs (the 132-frame 7.8 / 2019 sheets) shows its own touched flag
        // (42..45) rather than borrowing another data folder's picture (ours).
        if (fi >= 100) {
            const SpriteSheet* own = objectSheet("MapObject");
            if (!own || fi >= static_cast<int>(own->frames.size())) fi = CheckPointFlag::kTouchedMario + (fi - f.touchedBase());
        }
        // A pack that ships this frame upside down (the SML2 Up-To-Date bell) is drawn the right way up at draw time
        // (engine/assets/PackArtFixes.h; his Data files stay untouched).
        const SpriteSheet* fsh = nullptr;
        SDL_Texture* ftex = nullptr;
        if (sheetWithFrame("MapObject", fi, fsh, ftex)) blit(fsh, ftex, fi, f.x(), f.y(), false, packArtFlipV("MapObject", fi));
    }
    for (const SignArrow& s : band(b.startSigns, ObjBand::Low)) sprite("MapObject", SignArrow::kStartFrame, s.x, s.y);
    for (const SignArrow& s : band(b.signs, ObjBand::Low)) {
        const SpriteSheet* sh = nullptr;
        SDL_Texture* tex = nullptr;
        if (!sheetWithFrame("MapObject", SignArrow::kFrame, sh, tex)) continue;
        const SpriteFrame& f = sh->frames[SignArrow::kFrame];
        // Turn around the sprite's own origin: SDL turns around the rectangle's centre, so shift the rectangle.
        const double a = s.angle() * 3.14159265358979 / 180.0, c = std::cos(a), sn = std::sin(a);
        const double vx = f.w / 2.0 - f.ox, vy = f.h / 2.0 - f.oy;
        const double centreX = s.x + vx * c - vy * sn, centreY = s.y + vx * sn + vy * c;
        SDL_Rect src{f.x, f.y, f.w, f.h};
        drawTextureEx(renderer_, tex, &src, worldDst(centreX - f.w / 2.0, centreY - f.h / 2.0, f.w, f.h, cx, cy), s.angle(), SDL_FLIP_NONE);
    }

    // A style's own E_<Name> sheet animation first (EnemySpriteVersion 2; the SM64 style's 64 models), else the
    // Enemy.sprite frame below (ours: these classes drew only Enemy.sprite frames before).
    // GH-15 review: a sheet without the state's animation draws its "Idle" (never a flicker to the 8-bit sheet while the
    // style has the enemy's own art). `at` is the animation's timer: 7.8 passes each enemy's own count (FUN_005349d0 loops
    // timer % (frames * delay) / delay; FUN_00534d20 plays once and holds the last frame [C], _global.c:150613 / 150793),
    // so an animation starts on its first frame when its state starts; -1 = the global tick. `fy`: upside down, the flag
    // 7.8 sets when a shell / fireball / star knocks an enemy away (EnemyObjectBase.c:1839, state 0x2e [C]).
    auto enemyAnim = [&](int type, const char* anim, float x, float y, bool fx = false, bool fy = false, int64_t at = -1,
                         bool once = false, float scale = 1.0f) {
        const ESheet* es = enemySheet(type);
        const SpriteAnimation* a = es ? es->sheet.animation(anim) : nullptr;
        if ((!a || a->frames.empty()) && es) { a = es->sheet.animation("Idle"); once = false; at = -1; }
        if (!a || a->frames.empty()) return false;
        const uint64_t delay = a->delay > 0 ? static_cast<uint64_t>(a->delay) : 6, n = a->frames.size();
        const uint64_t t = at >= 0 ? static_cast<uint64_t>(at) : tick_;
        const size_t idx = static_cast<size_t>(once ? std::min<uint64_t>(t / delay, n - 1) : (t % (n * delay)) / delay);
        if (fy) blit(&es->sheet, es->tex, a->frames[idx], x, y, fx, true);
        else drawFrame(&es->sheet, es->tex, a->frames[idx], x, y, cx, cy, fx, 0, scale);
        return true;
    };

    // Enemy.sprite things.
    for (const Thwomp& t : band(b.thwomps, ObjBand::Low)) { const auto lerpHere = lerpScope(b.thwomps, t);
        // E_Thwomp names (CandyArcade / NSMB sheets): Idle, Near, Anger; Horz* sideways (direction 1 / 3), Up* rising (2).
        const bool side = t.direction() == 1 || t.direction() == 3, up = t.direction() == 2;
        const std::string anim = t.angry() ? (side ? "HorzAnger" : up ? "UpAnger" : "Anger")
                                 : side ? "HorzNear" : t.nearMario() ? (up ? "UpNear" : "Near") : "Idle";
        // Mirrored unless it slams right: Thwomp update sets the facing flag (+0xf0) to Direction != 3 every tick (Demo 2.1
        // _vtables/Thwomp.c:750 [C]; draw check: all 59 Thwomps of direction 0 / 2 drawn flipped, the 3 of direction 3 not).
        const bool fx = t.direction() != 3;
        if (enemyAnim(3024, anim.c_str(), t.x(), t.y(), fx, false, -1, false, t.scale())) continue;
        const SpriteSheet* sh = nullptr;
        SDL_Texture* tex = nullptr;
        if (!t.big()) sprite("Enemy", t.frame(), t.x(), t.y(), fx);
        else if (sheetWithFrame("Enemy", t.frame(), sh, tex)) drawFrame(sh, tex, t.frame(), t.x(), t.y(), cx, cy, fx, 0, t.scale());
    }
    // Always mirrored across x as well (the facing flag +0xf0 the shared enemy draw passes; draw check: all 56 Podoboo
    // frames in 2.1's first frames have flip x, 48 falling = x + y, 8 rising = x only [I]).
    for (const Podoboo& p : band(b.podoboos, ObjBand::Low)) { const auto lerpHere = lerpScope(b.podoboos, p); sprite("Enemy", p.frame(), p.x(), p.y(), true, p.flipped()); }
    for (const DryBone& d : band(b.dryBones, ObjBand::Enemy)) { const auto lerpHere = lerpScope(b.dryBones, d);
        if (d.state() == DryBone::State::Gone || d.state() == DryBone::State::KnockedAway) continue;  // only its bones fly (picture -1 [C])
        // E_DryBone sheet (EnemySpriteVersion 2): Demo 2.1 FUN_004838a0 [C] plays "Walk" (looped) while walking, "Stomped"
        // once as it falls apart and holds it as the pile, and "Falter" in the last 10 ticks before it stands up again;
        // the stand-up (our Rebuild) plays "Falter" once [I: which flag picks Falter there]. Before, Dry Bones always drew
        // Enemy.sprite frames 53..58, which in an HD style's Enemy sheet are other enemies.
        if (const ESheet* es = enemySheet(3025)) {
            const char* anim = "Walk";
            int elapsed = d.timer();
            bool once = false;
            if (d.state() == DryBone::State::Pile) {
                once = true;
                if (d.timer() > DryBone::kPileTicks - 10) { anim = "Falter"; elapsed = d.timer() - (DryBone::kPileTicks - 10); }
                else anim = "Stomped";
            } else if (d.state() == DryBone::State::Rebuild) {
                once = true;
                anim = "Falter";
                elapsed = d.timer() + 10;
            }
            const SpriteAnimation* a = es->sheet.animation(anim);
            // A sheet without this animation: "Falter" falls back to the held last "Stomped" frame, then a missing one to a
            // still "Walk" frame (last for the pile, first for standing up), and only then to the Enemy sheet (ours).
            const bool isWalk = anim[0] == 'W', isFalter = anim[0] == 'F';
            int still = -1;  // -1 = play `a` as chosen; 0 / 1 = hold its first / last frame
            if ((!a || a->frames.empty()) && isFalter) {
                a = es->sheet.animation("Stomped");
                still = 1;
            }
            if ((!a || a->frames.empty()) && !isWalk) {
                a = es->sheet.animation("Walk");
                still = d.state() == DryBone::State::Rebuild ? 0 : 1;
            }
            if (a && !a->frames.empty()) {
                const uint64_t delay = a->delay > 0 ? static_cast<uint64_t>(a->delay) : 6, n = a->frames.size();
                const size_t at = still >= 0 ? static_cast<size_t>(still ? n - 1 : 0)
                                  : once ? static_cast<size_t>(std::min<uint64_t>(n - 1, static_cast<uint64_t>(std::max(0, elapsed)) / delay))
                                         : static_cast<size_t>((tick_ % (n * delay)) / delay);
                // Knocked away (upside down): turned 180 degrees, which is flip X + flip Y (drawFrame has no flip Y).
                const bool upside = d.flipY();
                drawFrame(&es->sheet, es->tex, a->frames[at], d.x() + d.shake(), d.y(), cx, cy, upside ? !d.flipX() : d.flipX(), upside ? 180.0 : 0.0);
                continue;
            }
        }
        sprite("Enemy", d.frame(tick_), d.x() + d.shake(), d.y(), d.flipX(), d.flipY());
    }
    // The Bros in an E_ style (GH-15 / A-27, A-28: NSMB / NSMBWii / NSMBU drew them from the 8-bit Enemy.sprite): their
    // E_<Name>Bros sheet, named animation by state as 7.8 picks it (HammerBrothers.c:762-795, FireBrothers.c:302-336,
    // SledgeBrothers.c:382-432 [C]): knocked away "Die"; a weapon in hand "AimWeapon" (Fire Bro "ThrowFire"); the Sledge Bro
    // "ThrowWeapon" for the 16 ticks after a throw; else "Idle". Art faces right like every enemy sheet (Enemy::flipX).
    // Timers (GH-15 review, 7.8 [C]): "AimWeapon" plays once on the throw count (HammerBrothers.c:776-789: FUN_00534d20 with
    // WeaponOwner +0x4 while 0 < it < the animation's length), so it starts on its first frame when the Bro picks the weapon
    // up; "Die" loops on the state timer +0xc0 (reset when knocked away), upside down. "ThrowFire" / "ThrowWeapon" the same
    // way as "AimWeapon" [I: not traced separately]. "Idle" stays on the global tick (7.8: the state timer; same look).
    auto broAnim = [&](int type, const char* hold, bool knocked, int knockAge, bool holding, int counter, bool sledge,
                       float x, float y, bool left) {
        if (knocked) return enemyAnim(type, "Die", x, y, left, true, knockAge);
        if (holding) return enemyAnim(type, hold, x, y, left, false, counter - 1, true);
        if (sledge && counter >= 16 && counter < 32) return enemyAnim(type, "ThrowWeapon", x, y, left, false, counter - 16, true);
        return enemyAnim(type, "Idle", x, y, left);
    };
    for (const HammerBro& h : band(b.hammerBros, ObjBand::Enemy)) { const auto lerpHere = lerpScope(b.hammerBros, h);
        if (h.gone()) continue;
        if (!broAnim(3015, "AimWeapon", h.knockedAway(), h.knockAge(), h.holding(), h.throwCounter(), false, h.x(), h.y(), h.facing() < 0))
            sprite("Enemy", h.frame(tick_), h.x(), h.y(), h.facing() < 0, h.knockedAway());  // art faces right (see Enemy::flipX)
    }
    for (const FireBrothers& fb : band(b.fireBros, ObjBand::Enemy)) { const auto lerpHere = lerpScope(b.fireBros, fb);
        if (fb.gone()) continue;
        if (!broAnim(3030, "ThrowFire", fb.knockedAway(), fb.knockAge(), fb.holding(), fb.throwCounter(), false, fb.x(), fb.y(), fb.facing() < 0))
            sprite("Enemy", fb.frame(tick_), fb.x(), fb.y(), fb.facing() < 0, fb.knockedAway());
    }
    for (const BoomerangBrothers& bb : band(b.boomerangBros, ObjBand::Enemy)) { const auto lerpHere = lerpScope(b.boomerangBros, bb);
        if (bb.gone()) continue;
        if (!broAnim(3029, "AimWeapon", bb.knockedAway(), bb.knockAge(), bb.holding(), bb.throwCounter(), false, bb.x(), bb.y(), bb.facing() < 0))
            sprite("Enemy", bb.frame(tick_), bb.x(), bb.y(), bb.facing() < 0, bb.knockedAway());
    }
    for (const SledgeBrothers& sb : band(b.sledgeBros, ObjBand::Enemy)) { const auto lerpHere = lerpScope(b.sledgeBros, sb);
        if (sb.gone()) continue;
        if (!broAnim(3023, "AimWeapon", sb.knockedAway(), sb.knockAge(), sb.holding(), sb.throwCounter(), true, sb.x(), sb.y(), sb.facing() < 0))
            sprite("Enemy", sb.frame(tick_), sb.x(), sb.y(), sb.facing() < 0, sb.knockedAway());
    }
    for (const HeavyBrothers& hb : band(b.heavyBros, ObjBand::Enemy)) { const auto lerpHere = lerpScope(b.heavyBros, hb);
        if (hb.body.gone()) continue;
        // Each heavy brother has a sheet and pictures of its own [C] (they were all drawn as the Sledge Bro).
        const SledgeBrothers& sb = hb.body;
        if (!broAnim(hb.type(), hb.holdAnimation(), sb.knockedAway(), sb.knockAge(), sb.holding(), sb.throwCounter(), true, sb.x(), sb.y(), sb.facing() < 0))
            sprite("Enemy", hb.frame(tick_), hb.body.x(), hb.body.y(), hb.body.facing() < 0, hb.body.knockedAway());
    }
    // GH-15: Blooper / Cheep Cheep / Lakitu in an E_ style draw their E_ sheet, named animation as 7.8 picks it [C]:
    // Bloober.c:372-395 "Swim" while it pushes up (our pulse, Enemy frame 60), else "Idle"; CheepCheep.c:494-505 "Idle";
    // Lakitu.c:552-570 "Hide" for ticks 1-16 of the throw count (our frame 70), else "Idle", and the "Cloud" animation
    // drawn first at the same spot while it rides (Lakitu.c:170-180); knocked away "Die" for all three. E_ art faces right
    // (Enemy::flipX). The legacy fish also face right (Demo 2.1 BonusUnderwater2 frame 61 is mirrored moving left).
    for (const Blooper& bl : band(b.bloopers, ObjBand::Enemy)) { const auto lerpHere = lerpScope(b.bloopers, bl);
        if (bl.gone()) continue;
        const bool drawn = bl.knockedAway() ? enemyAnim(3010, "Die", bl.x(), bl.y(), false, true, bl.knockAge())
                                            : enemyAnim(3010, bl.isPulsing() ? "Swim" : "Idle", bl.x(), bl.y());
        // Demo 2.1 Classic underwater captures mirror both legacy poses (59/60).
        if (!drawn) sprite("Enemy", bl.frame(tick_), bl.x(), bl.y(), true, bl.knockedAway());
    }
    for (const CheepCheep& cc : band(b.cheepCheeps, ObjBand::Enemy)) { const auto lerpHere = lerpScope(b.cheepCheeps, cc);
        if (cc.gone()) continue;
        const int fish = cc.type() == 3012 || cc.type() == 3014 ? 3012 : 3011;  // the red ones: E_RedCheepCheep [C]
        const bool drawn = cc.knockedAway() ? enemyAnim(fish, "Die", cc.x(), cc.y(), cc.facing() < 0, true, cc.knockAge())
                                            : enemyAnim(fish, "Idle", cc.x(), cc.y(), cc.facing() < 0);
        if (!drawn) sprite("Enemy", cc.frame(tick_), cc.x(), cc.y(), cc.facing() < 0, cc.knockedAway());
    }
    for (const Lakitu& lk : band(b.lakitus, ObjBand::Enemy)) { const auto lerpHere = lerpScope(b.lakitus, lk);
        if (lk.gone()) continue;
        const bool left = lk.facing() < 0;
        if (const ESheet* les = enemySheet(3016)) {
            // The cloud only from its own "Cloud" animation (enemyAnim would fall back to "Idle": a second Lakitu).
            if (const SpriteAnimation* ca = les->sheet.animation("Cloud"); !lk.knockedAway() && ca && !ca->frames.empty())
                enemyAnim(3016, "Cloud", lk.x(), lk.y(), left);
            const bool drawn = lk.knockedAway() ? enemyAnim(3016, "Die", lk.x(), lk.y(), left, true, lk.knockAge())
                                                : enemyAnim(3016, lk.frame(tick_) == 70 ? "Hide" : "Idle", lk.x(), lk.y(), left);
            if (drawn) continue;
        }
        sprite("Enemy", lk.frame(tick_), lk.x(), lk.y(), left, lk.knockedAway());
    }
    for (const LakituCloud& c : band(b.clouds, ObjBand::Enemy)) { const auto lerpHere = lerpScope(b.clouds, c);
        const SpriteSheet* sh = nullptr;
        SDL_Texture* tex = nullptr;
        if (sheetWithFrame("Vehicle", c.frame(tick_), sh, tex))
            blit(sh, tex, c.frame(tick_), c.x(), c.y(), false, false);
        else if (const ESheet* les = enemySheet(3016)) {
            if (const SpriteAnimation* ca = les->sheet.animation("Cloud"); ca && !ca->frames.empty())
                enemyAnim(3016, "Cloud", c.x(), c.y(), false);
        }
    }
    // Small original stand-ins for styles with no shared enemy or projectile art.
    auto hazardRect = [&](const WorldDst& pos, int x, int y, int w, int h, unsigned rgb) {
        SDL_Rect rect{pos.ix + x, pos.iy + y, w, h};
        SDL_SetRenderDrawColor(renderer_, (rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255, 255);
        SDL_RenderFillRect(renderer_, &rect);
    };
    for (const AngrySun& sun : band(b.suns, ObjBand::Enemy)) {  // Enemy.sprite 196 / 197 [doc]; upside down while knocked out
        if (playing_ && !sun.awake()) continue;
        const float x = playing_ ? sun.x() : sun.placedX(), y = playing_ ? sun.y() : sun.placedY();
        const int frame = playing_ ? sun.frame() : 196;
        const SpriteSheet* sh = nullptr;
        SDL_Texture* tex = nullptr;
        if (sheetWithFrame("Enemy", frame, sh, tex)) {
            blit(sh, tex, frame, x, y, false, playing_ && sun.knockedAway());
        } else {
            // A standalone style can lack the shared sun frames. Keep its 20x22 hazard visible.
            const auto pos = worldDst(x - 10, y - 22, 20, 22, cx, cy);
            for (int i = 0; i < 8; ++i) {
                const double a = i * 0.785398 + (tick_ % 120) * 0.05236;
                hazardRect(pos, 8 + int(9 * std::cos(a)), 9 + int(9 * std::sin(a)), 4, 4, 0xef552b);
            }
            hazardRect(pos, 2, 3, 16, 16, 0x321837);
            hazardRect(pos, 3, 4, 14, 14, 0xffad24);
            hazardRect(pos, 5, 6, 10, 10, 0xffe26a);
            for (int dx : {6, 12}) hazardRect(pos, dx, 8, 2, 5, 0x321837);
        }
    }

    // Bullet.sprite things: Fire Bar balls, hammers, fireballs, boomerangs.
    // Fire Bar balls 75 (Demo 2.1 arm pieces, docs/layer_order.md); everything else here is a projectile, 70.
    const SpriteSheet* bullets = (inBand(ObjBand::High) || inBand(ObjBand::Top)) ? objectSheet("Bullet") : nullptr;
    SDL_Texture* btex = bullets ? textures_->get(bullets->image) : nullptr;
    if (inBand(ObjBand::High) && (!btex || bullets->frames.size() < 16)) {
        for (const ThrownHammer& h : b.hammers) {
            if (btex && size_t(h.frame()) < bullets->frames.size()) continue;
            const auto pos = worldDst(h.x() - 6, h.y() - 6, 12, 12, cx, cy);
            hazardRect(pos, 4, 4, 4, 8, 0x291738);
            hazardRect(pos, 5, 4, 2, 7, 0xf59c36);
            hazardRect(pos, 0, 0, 12, 6, 0x291738);
            hazardRect(pos, 1, 1, 10, 4, 0x9976b2);
            hazardRect(pos, 1, 1, 10, 1, 0xffffde);
        }
        for (const Fireball& f : b.fireBalls) {
            if (btex && size_t(f.frame(tick_)) < bullets->frames.size()) continue;
            const auto pos = worldDst(f.x() - 4, f.y() - 4, 8, 8, cx, cy);
            hazardRect(pos, 0, 1, 8, 6, 0x291738);
            hazardRect(pos, 1, 0, 6, 8, 0x291738);
            hazardRect(pos, 1, 1, 6, 6, f.ricochets() ? 0xf23583 : 0xff6727);
            hazardRect(pos, 2, 2, 3, 3, 0xfff69a);
        }
    }
    if (btex) {
        // Continuous bars rotate frame zero by 30 degrees per tick. Cycling
        // through the other frames belongs to stepped mode (Demo FUN_0044fe40).
        const double spin = static_cast<double>(tick_ % 12) * 30.0;
        for (const FireBar& fb : band(b.fireBars, ObjBand::Top))
            for (const FireBar::Ball& ball : fb.balls()) blit(bullets, btex, 0, ball.x, ball.y, false, false, spin);
        if (!inBand(ObjBand::High)) return;
        for (const HammerBro& h : b.hammerBros)
            if (const auto lerpHere = lerpScope(b.hammerBros, h); !h.gone() && h.holding()) blit(bullets, btex, 6, h.handX(), h.handY(), false, false);
        for (const SledgeBrothers& sb : b.sledgeBros)
            if (const auto lerpHere = lerpScope(b.sledgeBros, sb); !sb.gone() && sb.holding()) blit(bullets, btex, 6, sb.handX(), sb.handY(), false, false);
        for (const HeavyBrothers& hb : b.heavyBros) {  // the held item is the Bro's own projectile [guess: frames as the normal Bros]
            const auto lerpHere = lerpScope(b.heavyBros, hb);
            if (hb.body.gone() || !hb.body.holding()) continue;
            const int f = hb.kind == HeavyBrothers::Kind::Boomerang ? 21 : hb.kind == HeavyBrothers::Kind::Fire ? 0 : IceBall::kFrame;
            blit(bullets, btex, f, hb.body.handX(), hb.body.handY(), false, false);
        }
        for (const ThrownHammer& h : b.hammers) { const auto lerpHere = lerpScope(b.hammers, h); blit(bullets, btex, h.frame(), h.x(), h.y(), false, false); }
        for (const SpinySpike& s : b.spinySpikes) {  // frame 14 rotated to its heading (vf52 table)
            const auto lerpHere = lerpScope(b.spinySpikes, s);
            if (SDL_Texture* st = textures_->get(bullets->image); st && SpinySpike::kFrame < static_cast<int>(bullets->frames.size())) {
                const SpriteFrame& f = bullets->frames[SpinySpike::kFrame];
                SDL_Rect src{f.x, f.y, f.w, f.h};
                const WorldDst dst = worldDst(s.x() - f.w * 0.5f, s.y() - f.h * 0.5f, f.w, f.h, cx, cy);
                drawTextureEx(renderer_, st, &src, dst, s.angle(), SDL_FLIP_NONE);
            }
        }
        for (const FireBrothers& fb : b.fireBros)
            if (const auto lerpHere = lerpScope(b.fireBros, fb); !fb.gone() && fb.holding()) blit(bullets, btex, 0, fb.handX(), fb.handY(), false, false);
        for (const Fireball& f : b.fireBalls) { const auto lerpHere = lerpScope(b.fireBalls, f); blit(bullets, btex, f.frame(tick_), f.x(), f.y(), false, false); }
        for (const BoomerangBrothers& bb : b.boomerangBros)
            if (const auto lerpHere = lerpScope(b.boomerangBros, bb); !bb.gone() && bb.holding()) blit(bullets, btex, 21, bb.handX(), bb.handY(), false, false);
        for (const Boomerang& bm : b.boomerangs) { const auto lerpHere = lerpScope(b.boomerangs, bm); blit(bullets, btex, bm.frame(), bm.x(), bm.y(), false, false); }
    }
}

}  // namespace mvr
