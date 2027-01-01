// 3068 Custom Enemy: the level side. The enemy itself (every template key, movement, hits, weapons, transforms, sounds) is the pure
// class in game/objects/CustomEnemy.h; this file feeds it Mario, solid tiles and Mario's projectiles, and turns its events into the
// level's own projectiles, sounds and Mario reactions. Labels: CustomEnemy.h and docs/object_index.md "B12 custom enemy (3068)".
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include "engine/audio/Audio.h"
#include "engine/platform/Window.h"
#include "game/objects/HitRules.h"
#include "game/states/LevelViewer.h"

namespace mvr {

static constexpr int T = Level::kTileSize;

void LevelViewer::updateCustomEnemies() {
    auto& list = b3_.customEnemies;
    if (list.empty()) return;
    const float px = player_.x(), py = player_.y(), ph = player_.height();
    const float mw = player_.halfWidth() * 2.0f;
    const float stageH = static_cast<float>(level_.heightTiles * T);
    const float nearL = static_cast<float>(camX_) - 6 * T, nearR = static_cast<float>(camX_) + screenLayout().worldW + 6 * T;
    auto solid = [this](int tx, int ty) {
        for (const auto& es : b3_.enemyStops)
            if (es.contains(tx, ty)) return true;
        return collisionAt(tx, ty) == TileCollision::Solid;
    };
    auto oneWayTop = [this](int tx, int ty) { return collisionAt(tx, ty) == TileCollision::SemiSolid; };

    std::vector<CustomEnemy> thrown;  // MVR_Shot: joins the list after the loop
    struct Blast { float x, y, hw, h; };
    std::vector<Blast> blasts;        // MVR_Blast: after the loop, it reaches into the same list
    for (CustomEnemy& ce : list) {
        if (ce.gone()) continue;
        if (!ce.inPlay()) continue;  // no template, no picture: nothing to touch either (CustomEnemy.h inPlay)
        if (ce.shot() && (ce.x() < nearL || ce.x() > nearR || ce.y() < -8 * T)) ce.vanish();
        if (ce.x() < nearL || ce.x() > nearR) continue;  // asleep far from the screen (the other batch-3 enemies do the same) [guess range]
        ce.setPlatformTest(oneWayTop);
        ce.setMarioMotion(player_.onGround(), player_.vy());
        ce.tick(solid, stageH, px, py, player_.facing());
        if (ce.justParalyzed()) paralyzeSparks(ce.x(), ce.y(), ce.halfWidth(), ce.height());
        if (!ce.alive()) {
            // dying: events below
        } else {
            const float ex = ce.x(), ey = ce.y(), hw = ce.halfWidth(), h = ce.height();
            auto score = [&](HitResult r) {
                if (r == HitResult::Killed) score_ += 200;
                else if (r == HitResult::Damaged) score_ += 100;
            };
            // Mario's fireballs.
            for (Fireball& f : fireballs_)
                if (f.alive() && std::fabs(ex - f.x()) < hw + 4 && f.y() > ey - h - 4 && f.y() < ey + 4) {
                    const HitResult r = ce.hit(HitKind::FireBall, f.x());
                    if (r != HitResult::Ignored) { f.pop(); score(r); }
                    if (!ce.alive()) break;
                }
            // Mario's ice balls (the Ice form).
            if (ce.alive())
                for (IceBall& b : marioIceBalls_)
                    if (b.alive() && std::fabs(ex - b.x()) < hw + 4 && b.y() > ey - h - 8 && b.y() - 8 < ey) {
                        const HitResult r = ce.hit(HitKind::IceBall, b.x());
                        if (r != HitResult::Ignored) { b.pop(); score_ += 100; }
                        break;
                    }
            // Mario's boomerang.
            if (ce.alive())
                for (Boomerang& b : boomerangs_)
                    if (b.alive() && std::fabs(ex - b.x()) < hw + 6 && b.y() > ey - h - 6 && b.y() < ey + 6) {
                        const HitResult r = ce.hit(HitKind::Boomerang, b.x());
                        if (r != HitResult::Ignored) { b.pop(); score(r); }
                        break;
                    }
            // Mario's hammer (Object).
            if (ce.alive())
                for (ThrownHammer& hm : marioHammers_)
                    if (hm.alive() && std::fabs(ex - hm.x()) < hw + ThrownHammer::kHalfWidth &&
                        hm.y() + ThrownHammer::kHalfHeight > ey - h && hm.y() - ThrownHammer::kHalfHeight < ey) {
                        const HitResult r = ce.hit(HitKind::Object, hm.x());
                        if (r != HitResult::Ignored) { hm.pop(); score(r); }
                        break;
                    }
            // Sliding shells (Shell).
            if (ce.alive())
                for (const Enemy& s : enemies_) {
                    if (s.state() != Enemy::State::ShellSliding) continue;
                    if (std::fabs(ex - s.x()) < hw + s.halfWidth() && s.y() > ey - h && s.y() - s.height() < ey) {
                        score(ce.hit(HitKind::Shell, s.x()));
                        break;
                    }
                }
        }

        // Mario: stand on it, stomp it, or get hurt (a star knocks it out).
        if (ce.alive()) {
            const CustomEnemyContact c = ce.checkMario(px, py, mw, ph, player_.vy(), prevPY_, player_.spinJump() || player_.spinning());  // spinning(): the propeller's only
            if (starTicks_ > 0 && c.touched && !c.standOn && ce.alive()) {
                ce.knockOut(px);
                awardKill(200);  // star kills share Mario's combo chain (Contact.h)
            } else if (c.standOn) {
                player_.shift(c.carryDx, 0.0f);
                player_.standOn(c.standY);
            } else if (c.stomp) {
                player_.bounce(input_.jump);
                score_ += 100;
            } else if (c.hurt) {
                hurtPlayer();
            }
        }

        // What it did: sounds, shots, effects.
        CustomEnemyEvents ev = ce.takeEvents();
        for (const std::string& s : ev.sounds) playSE(s.c_str());
        if (ev.blast) blasts.push_back({ce.x(), ce.y(), ce.halfWidth(), ce.height()});
        for (const FireRequest& f : ev.fires) {
            if (const nlohmann::json* tpl = f.templateId.empty() ? nullptr : findCustomTemplate(b3_.customTemplates.get(), f.templateId)) {
                CustomEnemySpec spec = resolveCustomTemplate(*tpl);
                spec.shotId.clear();  // what is thrown throws nothing itself: a template that names itself would fill the level
                spec.weapon = Weapon::None;
                spec.flyAngle = (f.dir < 0) == spec.oldFlight ? 180.0f : 0.0f;  // 0 = left in the original, right in the Wonder library
                thrown.emplace_back(f.x, f.y + spec.height * 0.5f, std::move(spec), b3_.customTemplates);
                thrown.back().setFaceLeft(f.dir < 0);
                thrown.back().setShot();
                continue;
            }
            switch (f.weapon) {
                case Weapon::Hammer: b1_.hammers.emplace_back(f.x, f.y, f.dir); break;
                case Weapon::FireBall: b1_.fireBalls.emplace_back(f.x, f.y, f.dir); break;
                case Weapon::IceBall: iceBalls_.emplace_back(f.x, f.y, f.dir); break;
                case Weapon::Bobomb:  // a lit Bob-omb lobbed out [closest existing thing]
                    b3_.bobombs.emplace_back(f.x, f.y, true, f.dir < 0);
                    b3_.bobombs.back().throwBomb(f.dir * 1.5f, -3.0f);
                    break;
                case Weapon::Shell: {  // a green shell sliding away [closest existing thing]
                    enemies_.emplace_back(Enemy::Kind::GreenKoopa, f.x, f.y);
                    Enemy& sh = enemies_.back();
                    sh.setType(3002);
                    sh.activate(player_.x());
                    sh.stomp(0.0f);
                    sh.kick(f.x - f.dir * 5.0f);
                    break;
                }
                case Weapon::FlyingFireBall:  // Bowser's flame: flies straight, a little toward the target height [closest existing thing]
                    b3_.dryFlames.emplace_back(f.x, f.y, f.dir, f.targetY);
                    break;
                case Weapon::FanBurst:
                    for (int dy : {-1, 0, 1})
                        b1_.fireBalls.push_back(Fireball::straight(f.x, f.y, f.dir * 2.5f, dy * 1.2f));
                    break;
                case Weapon::Ricochet:
                    b1_.fireBalls.push_back(Fireball::superBall(f.x, f.y, f.dir));
                    break;
                case Weapon::None: break;
            }
        }
        if (ev.explode) {  // OnDie Bobomb: a Bob-omb whose fuse is out
            b3_.bobombs.emplace_back(ce.x(), ce.y(), true, true);
            b3_.bobombs.back().setFuse(1);
        }
        // ev.smoke: no smoke puff exists in the level yet (the enemy just vanishes) [not built]. ev.dropPowerUp: not dropped [not built].
    }
    list.erase(std::remove_if(list.begin(), list.end(), [](const CustomEnemy& e) { return e.gone(); }), list.end());
    for (const Blast& bl : blasts) {  // ours: ON/OFF blocks flip, creatures it touches are hit; Mario is safe
        pressOnOff();
        attackEnemies(bl.x - bl.hw, bl.y - bl.h, bl.x + bl.hw, bl.y, hit::Explosion, bl.x);
        for (CustomEnemy& ce : list)  // attackEnemies has no list of these
            if (ce.alive() && ce.inPlay() && !ce.spec().blast && std::fabs(ce.x() - bl.x) < ce.halfWidth() + bl.hw && ce.y() >= bl.y - bl.h &&
                ce.y() - ce.height() <= bl.y)
                ce.hit(HitKind::Object, bl.x);
    }
    constexpr size_t kMaxThrown = 64;
    size_t flying = static_cast<size_t>(std::count_if(list.begin(), list.end(), [](const CustomEnemy& e) { return e.shot(); }));
    for (CustomEnemy& t : thrown)
        if (flying++ < kMaxThrown) list.push_back(std::move(t));
}

// The extras around the picture: wings (a stand-in, off: Demo 2.1 draws none), the HP bar.
void LevelViewer::drawCustomEnemyExtras(const CustomEnemy& ce, int cx, int cy) {
    auto rect = [&](float x, float y, float w, float h, Uint8 r, Uint8 g, Uint8 b) {
        const WorldDst d = worldDst(x, y, w, h, cx, cy);
        SDL_Rect rc{d.ix, d.iy, std::max(d.iw, 1), std::max(d.ih, 1)};
        SDL_SetRenderDrawColor(renderer_, r, g, b, 255);
        SDL_RenderFillRect(renderer_, &rc);
    };
    const float hw = ce.halfWidth(), h = ce.height();
    // Demo 2.1 draws NO wings on a Custom Enemy: "Splunkin Groveyard" has 3068s with Winged true and WingPosition 2 (Double), and
    // the original's frame shows the plain picture (side-by-side capture, 2026-12-08) [C, measured]. Our stand-in wings drew big
    // white feathers around them (Anthony). Off by default; kDrawCustomEnemyWings keeps the old drawing for later versions.
    constexpr bool kDrawCustomEnemyWings = false;
    if (kDrawCustomEnemyWings && ce.winged() && ce.alive()) {
        // E_Wing.sprite of the style (NSMB, NSMB Wii: v7.8 / Classic 2019 GameThemes), else our own data/ours E_Wing (same layout, drawn
        // in the same pale-feather style). Frames flap in order; the picture faces right, the left wing is its mirror.
        const ESheet* ws = sharedSheet("E_Wing");
        if (ws) {
            const int n = static_cast<int>(ws->sheet.frames.size());
            const int wings = ce.spec().wingPosition == 2 ? 2 : 1;
            for (int i = 0; i < wings; ++i) {
                const int fi = (static_cast<int>(tick_ / (n > 4 ? 3 : 6)) + i * (n / 2)) % n;
                const float ay = ce.y() - h * (i == 0 ? 0.6f : 0.35f);
                drawFrame(&ws->sheet, ws->tex, fi, ce.x() + hw * 0.5f, ay, cx, cy, false);
                drawFrame(&ws->sheet, ws->tex, fi, ce.x() - hw * 0.5f, ay, cx, cy, true);
            }
        } else if (playing_) noteFallback("MISSING_ART", "Custom Enemy wings: no E_Wing sheet in the style, the data or data/ours");
    }
    if (ce.spec().showHPBar && ce.alive()) {  // ours: a small bar over its head
        const float w = std::clamp(hw * 2.0f, 12.0f, 32.0f);
        const float bx = ce.x() - w * 0.5f, by = ce.y() - h - 6.0f;
        rect(bx - 1, by - 1, w + 2, 4, 0, 0, 0);
        rect(bx, by, w, 2, 90, 20, 20);
        rect(bx, by, w * ce.hpRatio(), 2, 60, 220, 60);
    }
}

}  // namespace mvr
