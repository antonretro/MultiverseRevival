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
    if (group == "Enemy") return type == 3006 || type == 3007 || type == 3024 || type == 3025 || type == 3015;
    if (group == "EventObject") return type == 6018 || type == 6019 || type == 6021 || type == 6022;
    return false;
}

void LevelViewer::spawnBatch1() {
    b1_ = Batch1State{};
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
                case 3024: b1_.thwomps.emplace_back(x, y, static_cast<int>(num(o, "Direction", 0))); break;
                case 3025:
                    b1_.dryBones.emplace_back(x, y);
                    b1_.dryBones.back().setLevelBottom(bottom);
                    break;
                case 3015:
                    b1_.hammerBros.emplace_back(x, y, 3015 + seed++);
                    b1_.hammerBros.back().setLevelBottom(bottom);
                    break;
                default: break;
            }
        }
    }
    if (auto it = level_.raw.find("EventObject"); it != level_.raw.end() && it->is_array()) {
        for (const auto& o : *it) {
            if (!o.is_object()) continue;
            const int type = o.value("Type", 0);
            const float x = static_cast<float>(num(o, "X", 0)), y = static_cast<float>(num(o, "Y", 0));
            switch (type) {
                case 6018: b1_.flags.emplace_back(x, y, static_cast<int>(num(o, "Direction", 0))); break;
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
    if (b.vine < 0) {
        b.climbMoving = false;
        if (!input_.up || b.regrab > 0) return false;
        for (size_t i = 0; i < b.vines.size(); ++i)
            if (b.vines[i].touches(px - Player::kHalfWidth, py - ph, px + Player::kHalfWidth, py)) {
                b.vine = static_cast<int>(i);
                player_.spawn(b.vines[i].x(), py);
                prevJumpHeld_ = input_.jump;
                return true;
            }
        return false;
    }
    const VineLadder& v = b.vines[static_cast<size_t>(b.vine)];
    if (input_.jump && !prevJumpHeld_) {  // let go with a hop
        const int dir = (input_.right ? 1 : 0) - (input_.left ? 1 : 0);
        if (dir != 0) player_.push(dir * 1.5f, -3.5f);
        else player_.bounce(true);
        b.vine = -1;
        b.regrab = 12;
        b.climbMoving = false;
        prevJumpHeld_ = input_.jump;
        return true;
    }
    const float dy = static_cast<float>((input_.down ? 1 : 0) - (input_.up ? 1 : 0));
    float ny = py + dy * VineLadder::kClimbSpeed;
    ny = std::max(ny, v.top());
    if (ny > v.y()) {  // slid off the bottom
        b.vine = -1;
        b.regrab = 12;
        b.climbMoving = false;
        player_.spawn(px, py);
        return false;
    }
    player_.spawn(v.x(), ny);
    b.climbMoving = dy != 0;
    if (b.climbMoving) animClock_ += 0.15f;
    prevJumpHeld_ = input_.jump;
    return true;
}

void LevelViewer::updateBatch1() {
    Batch1State& b = b1_;
    auto collide = [this](int tx, int ty) { return collisionAt(tx, ty); };
    const float px = player_.x(), py = player_.y(), ph = player_.height();
    const float ml = px - Player::kHalfWidth, mr = px + Player::kHalfWidth, mt = py - ph, mb = py;
    const bool alive = dyingTicks_ == 0;
    const float stageH = static_cast<float>(level_.heightTiles * T);
    const float nearL = static_cast<float>(camX_) - 4 * T, nearR = static_cast<float>(camX_) + screenLayout().worldW + 4 * T;
    auto hazard = [&] {
        hurtPlayer();
        return dyingTicks_ > 0;
    };
    // A stomp lands when Mario falls onto the top half (the walkers' rule, Enemy.cpp).
    auto fromAbove = [&](float ey, float eh) { return player_.vy() > 0 && prevPY_ <= ey - eh * 0.5f; };
    // Fireballs knock out what they touch.
    auto fireballHit = [&](float ex, float ey, float halfW, float h) -> bool {
        for (Fireball& f : fireballs_)
            if (f.alive() && std::fabs(ex - f.x()) < halfW + 4 && f.y() > ey - h - 4 && f.y() < ey + 4) { f.pop(); return true; }
        return false;
    };

    // Checkpoints: the respawn point once touched (CheckPointFlag::vf32; confirmed).
    const bool classic = player_.classicPack();
    for (CheckPointFlag& f : b.flags)
        if (alive && f.touches(ml, mt, mr, mb, classic)) {
            if (f.x() != spawnX_ || f.y() != spawnY_) playSE("CheckPoint");  // sound name confirmed (vf32)
            spawnX_ = f.x();
            spawnY_ = f.y();
            f.touch();
        }

    for (FireBar& fb : b.fireBars) {
        fb.tick();
        if (!alive) continue;
        for (const FireBar::Ball& ball : fb.balls())
            if (boxesOverlap(ml, mt, mr, mb, ball.x - 4, ball.y - FireBar::kBallSize, ball.x + 4, ball.y) && hazard()) return;
    }
    for (Podoboo& p : b.podoboos) {
        p.tick(stageH, static_cast<uint64_t>(tick_));
        if (alive && p.y() <= stageH + 16 &&
            boxesOverlap(ml, mt, mr, mb, p.x() - Podoboo::kHalfWidth, p.y() - Podoboo::kHeight, p.x() + Podoboo::kHalfWidth, p.y()) && hazard())
            return;
    }
    for (Thwomp& t : b.thwomps) {
        if (t.x() < nearL - 4 * T || t.x() > nearR + 4 * T) continue;
        t.tick(collide, stageGravity_, ml, mt, mr, mb);
        float l, tp, r, bt;
        t.box(l, tp, r, bt);
        if (alive && boxesOverlap(ml, mt, mr, mb, l, tp, r, bt) && hazard()) return;
    }

    for (DryBone& d : b.dryBones) {
        if (d.state() == DryBone::State::Gone || d.x() < nearL || d.x() > nearR) continue;
        d.tick(collide, stageGravity_);
        if (!alive || d.state() == DryBone::State::KnockedAway || d.state() == DryBone::State::Gone) continue;
        if (fireballHit(d.x(), d.y(), d.halfWidth(), d.height())) {
            d.knockAway(d.x() - 1);
            score_ += 200;
            playSE("Kicked");  // vf45 case 0x38 with source 3: "Kicked" (confirmed)
            continue;
        }
        if (!boxesOverlap(ml, mt, mr, mb, d.x() - d.halfWidth(), d.y() - d.height(), d.x() + d.halfWidth(), d.y()) || !d.harmful()) continue;
        if (starTicks_ > 0) { d.knockAway(px); score_ += 200; playSE("Kicked"); continue; }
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
        if (starTicks_ > 0) { h.knockAway(px); score_ += 1000; playSE("Kicked"); continue; }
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
        if (alive && boxesOverlap(ml, mt, mr, mb, h.x() - ThrownHammer::kHalfWidth, h.y() - ThrownHammer::kHalfHeight,
                                  h.x() + ThrownHammer::kHalfWidth, h.y() + ThrownHammer::kHalfHeight)) {
            h.pop();
            if (hazard()) return;
        }
    }
    b.hammers.erase(std::remove_if(b.hammers.begin(), b.hammers.end(), [](const ThrownHammer& h) { return !h.alive(); }), b.hammers.end());
    b.dryBones.erase(std::remove_if(b.dryBones.begin(), b.dryBones.end(), [](const DryBone& d) { return d.state() == DryBone::State::Gone; }), b.dryBones.end());
    b.hammerBros.erase(std::remove_if(b.hammerBros.begin(), b.hammerBros.end(), [](const HammerBro& h) { return h.gone(); }), b.hammerBros.end());
}

void LevelViewer::drawBatch1(int cx, int cy) {
    const Batch1State& b = b1_;
    // Any sheet frame at a feet-anchored point, optionally mirrored.
    auto blit = [&](const SpriteSheet* sh, SDL_Texture* tex, int fi, float x, float y, bool fx, bool fy) {
        if (!sh || !tex || fi < 0 || fi >= static_cast<int>(sh->frames.size())) return;
        const SpriteFrame& f = sh->frames[static_cast<size_t>(fi)];
        const float ox = fx ? f.w - f.ox : f.ox;
        SDL_Rect src{f.x, f.y, f.w, f.h};
        const WorldDst dst = worldDst(x - ox, y - f.oy, f.w, f.h, cx, cy);
        if (dst.ix + dst.iw < -32 || dst.ix > screenLayout().worldW + 32 || dst.iy > screenLayout().worldH + 32 || dst.iy + dst.ih < -32) return;
        drawTextureEx(renderer_, tex, &src, dst, 0, (fx ? SDL_FLIP_HORIZONTAL : 0) | (fy ? SDL_FLIP_VERTICAL : 0));
    };
    auto sprite = [&](const char* sheetName, int fi, float x, float y, bool fx = false, bool fy = false) {
        const SpriteSheet* sh = nullptr;
        SDL_Texture* tex = nullptr;
        if (sheetWithFrame(sheetName, fi, sh, tex)) blit(sh, tex, fi, x, y, fx, fy);
    };

    // MapObject.sprite things: vines, checkpoint flags, signs.
    for (const VineLadder& v : b.vines)
        for (int i = 0; i < v.length(); ++i) sprite("MapObject", v.frame(i), v.x(), v.rowY(i));
    for (const CheckPointFlag& f : b.flags) {
        int fi = f.frame(tick_);
        if (fi < 0 && !playing_) fi = 36;  // invisible in play, but the editor needs something to select
        sprite("MapObject", fi, f.x(), f.y());
    }
    for (const SignArrow& s : b.startSigns) sprite("MapObject", SignArrow::kStartFrame, s.x, s.y);
    for (const SignArrow& s : b.signs) {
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

    // Enemy.sprite things.
    for (const Thwomp& t : b.thwomps) sprite("Enemy", t.frame(), t.x(), t.y());
    for (const Podoboo& p : b.podoboos) sprite("Enemy", p.frame(), p.x(), p.y(), false, p.flipped());
    for (const DryBone& d : b.dryBones) {
        if (d.state() == DryBone::State::Gone) continue;
        sprite("Enemy", d.frame(tick_), d.x() + d.shake(), d.y(), d.flipX(), d.flipY());
    }
    for (const HammerBro& h : b.hammerBros) {
        if (h.gone()) continue;
        sprite("Enemy", h.frame(tick_), h.x(), h.y(), h.facing() > 0, h.knockedAway());
    }

    // Bullet.sprite things: Fire Bar balls, hammers.
    if (const SpriteSheet* bullets = objectSheet("Bullet")) {
        SDL_Texture* btex = textures_->get(bullets->image);
        for (const FireBar& fb : b.fireBars)
            for (const FireBar::Ball& ball : fb.balls()) blit(bullets, btex, fb.frame(tick_), ball.x, ball.y, false, false);
        for (const HammerBro& h : b.hammerBros)
            if (!h.gone() && h.holding()) blit(bullets, btex, 6, h.handX(), h.handY(), false, false);
        for (const ThrownHammer& h : b.hammers) blit(bullets, btex, h.frame(), h.x(), h.y(), false, false);
    }
}

}  // namespace mvr
