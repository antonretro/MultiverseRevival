// LevelViewer: "batch 2" objects: Boss Bridge (6005) + Axe (6006) + Bowser (3008), Bill Blaster (1018), Chain Chomp
// (3021), Princess (6007), Goal Post (6029), Spring (6017), Trampoline (6008), Wall (1020), Water (1023), Pixel Art (6040).
// Behaviour and its evidence labels live in game/objects/{BossBridge,Bowser,BillBlaster,ChainChomp,GoalPost,Princess,
// Spring,PixelArt,MapObjectTiles}.h; this file places the objects from the level data, runs their contact rules against
// Mario, runs the three stage-ending sequences and draws them.
#include "engine/core/Prof.h"
#include "game/states/LevelViewer.h"
#include "game/ui/LevelText.h"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include "engine/audio/Audio.h"
#include "engine/platform/Window.h"
#include "engine/render/TextureCache.h"

namespace mvr {

static constexpr int T = Level::kTileSize;

static bool boxesOverlap(float l1, float t1, float r1, float b1, float l2, float t2, float r2, float b2) {
    return l1 <= r2 && l2 <= r1 && t1 <= b2 && t2 <= b1;
}

bool LevelViewer::isBatch2Object(const std::string& group, int type) {
    if (group == "Enemy") return type == 3008 || type == 3021;
    if (group == "EventObject") return type == 6005 || type == 6006 || type == 6007 || type == 6008 || type == 6017 || type == 6029 || type == 6040;
    if (group == "MapObject") return type == 1014 || type == 1018 || type == 1020 || type == 1026 || type == 1023 || type == 1024 || type == 1025;
    return false;
}

// Cells of the tile-shaped map objects (Bill Blaster stack, Wall, Water); buildStructures draws and solidifies them.
std::vector<MapCell> LevelViewer::batch2Cells(const nlohmann::json& o) const {
    const int type = o.value("Type", 0), x = o.value("X", 0), y = o.value("Y", 0);
    auto tileAt = [this](int tx, int ty) { return tx < 0 || ty < 0 || tx >= level_.widthTiles || ty >= level_.heightTiles ? 0 : static_cast<int>(level_.tileAt(tx, ty)); };
    std::vector<MapCell> cells;
    if (type == 1020) cells = wallCells(x, y, o.value("Width", 1));
    else if (type == 1026) {
        // Demo 2.1 Skewer Sanctum defaults to three columns. Explicit height includes the head.
        const int width = std::min(o.value("Width", 3), std::max(64, level_.widthTiles));
        const int height = std::min(o.value("Height", -1), std::max(64, level_.heightTiles));
        cells = wallCells(x, y, width, height, o.value("IsBodyPartOnly", false));
    }
    else if (type == 1023) waterCells(x, y, tileAt, cells);
    else if (type == 1024) liquidCells(x, y, tileAt, cells, kPoisonTop, kPoisonBody);
    else if (type == 1025) liquidCells(x, y, tileAt, cells, kLavaTop, kLavaBody);
    else if (type == 1014) riverCells(x, y, tileAt, cells);
    // 1018 Bill Blaster is now dynamic (gravity + moving platforms, #54); drawn & collided via b2_.blasters.
    return cells;
}

void LevelViewer::setStructureSolid(int tx, int ty, bool solid) {
    if (tx < 0 || ty < 0 || tx >= level_.widthTiles || ty >= level_.heightTiles) return;
    const size_t i = static_cast<size_t>(ty) * level_.widthTiles + tx;
    if (i < structureSolid_.size()) structureSolid_[i] = solid ? 1 : 0;
}

bool LevelViewer::waterTileAt(float x, float y) const {
    const int tx = static_cast<int>(std::floor(x / Level::kTileSize)), ty = static_cast<int>(std::floor(y / Level::kTileSize));
    if (tx < 0 || ty < 0 || tx >= level_.widthTiles || ty >= level_.heightTiles) return false;
    const uint16_t id = level_.tileAt(tx, ty);
    return id == 85 || id == 101;
}

bool LevelViewer::inBatch2Water(float x, float y) const {
    for (const WaterRect& w : b2_.water)
        if (w.contains(x, y)) return true;
    return false;
}

void LevelViewer::spawnBatch2() {
    for (SDL_Texture* t : b2_.artTextures)
        if (t) SDL_DestroyTexture(t);
    b2_.reset();
    Batch2State& b = b2_;
    // Clamped to +-1e9 (NaN = the default): the int casts of these numbers stay defined for anything an internet level holds.
    auto num = [](const nlohmann::json& o, const char* key, double def) {
        auto it = o.find(key);
        if (it == o.end() || !it->is_number()) return def;
        const double d = it->get<double>();
        return d != d ? def : std::clamp(d, -1.0e9, 1.0e9);
    };
    auto flag = [](const nlohmann::json& o, const char* key, bool def) {
        auto it = o.find(key);
        return it != o.end() && it->is_boolean() ? it->get<bool>() : def;
    };
    auto str = [](const nlohmann::json& o, const char* key) {
        auto it = o.find(key);
        return it != o.end() && it->is_string() ? it->get<std::string>() : std::string();
    };
    const float bottom = static_cast<float>(level_.heightTiles * T);
    const bool classic = player_.classicPack();
    auto tileAt = [this](int tx, int ty) { return tx < 0 || ty < 0 || tx >= level_.widthTiles || ty >= level_.heightTiles ? 0 : static_cast<int>(level_.tileAt(tx, ty)); };

    if (auto it = level_.raw.find("Enemy"); it != level_.raw.end() && it->is_array()) {
        unsigned seed = 3008;
        for (const auto& o : *it) {
            if (!o.is_object()) continue;
            const int type = o.value("Type", 0);
            const float x = static_cast<float>(num(o, "X", 0)), y = static_cast<float>(num(o, "Y", 0));
            if (type == 3008) {
                b.bowsers.emplace_back(x, y, flag(o, "CanFire", false), flag(o, "CanThrowHammer", false), flag(o, "PowerUp", false),
                                       static_cast<int>(num(o, "RealType", 8)), classic, seed++);
                b.bowsers.back().setLevelBottom(bottom);
            } else if (type == 3021) {
                b.chomps.emplace_back(x, y, flag(o, "ChainedToStake", true), flag(o, "PowerUp", false), 3021 + seed++,
                                      flag(o, "Winged", false) || num(o, "Winged", 0) != 0);  // Winged: the sine flutter (vf115)
                b.chomps.back().setLevelBottom(bottom);
            }
        }
    }
    if (auto it = level_.raw.find("EventObject"); it != level_.raw.end() && it->is_array()) {
        unsigned seed = 6005;
        for (const auto& o : *it) {
            if (!o.is_object()) continue;
            const int type = o.value("Type", 0);
            const float x = static_cast<float>(num(o, "X", 0)), y = static_cast<float>(num(o, "Y", 0));
            switch (type) {
                case 6005: {
                    b.bridges.emplace_back(x, y, static_cast<int>(num(o, "Length", 5)), flag(o, "Chain", true), seed++);
                    const BossBridge& br = b.bridges.back();
                    for (int i = 0; i < br.length(); ++i) setStructureSolid(br.tileX() + i, br.tileY(), true);
                    break;
                }
                case 6006: b.axes.push_back({x, y, false, static_cast<int>(num(o, "AxeVersion", 0))}); break;
                case 6007: {
                    Princess p{x, y};
                    p.isReal = flag(o, "IsReal", false);  // files write it only for the real one
                    p.thankWord = str(o, "ThankWord");
                    b.princesses.push_back(p);
                    break;
                }
                case 6008:
                case 6017: {
                    b.springs.emplace_back(type == 6008 ? Spring::Kind::Trampoline : Spring::Kind::Spring, x, y, flag(o, "IsHorizontal", false));
                    // Solid at rest and while it recovers (a tile column; the squash lets Mario sink).
                    const Spring& s = b.springs.back();
                    const int tx = static_cast<int>(std::floor(s.x() / T)), ty = static_cast<int>(std::floor((s.y() - 1) / T));
                    for (int k = 0; k < (type == 6008 ? 2 : 1); ++k) setStructureSolid(tx, ty - k, true);
                    break;
                }
                case 6029: b.goalPosts.emplace_back(x, y); break;
                case 6040:
                    // IsFront defaults to off: the PixelArt ctor (Mario78 PixelArt.c, 0x1798) sets it to 0 [C]; we had it on.
                    // A comma list shows its first picture (PixelArt.h): the whole text matched no picture and drew nothing.
                    b.arts.emplace_back(x + float(num(o, "MVROffsetX", 0)), y + float(num(o, "MVROffsetY", 0)),
                                        PixelArt::firstId(str(o, "PixelArtID")), flag(o, "IsFront", false), static_cast<int>(num(o, "Opacity", 100)),
                                        static_cast<int>(num(o, "Scale", 2)), flag(o, "FlipH", false), flag(o, "FlipV", false),
                                        static_cast<float>(num(o, "Angle", 0)), static_cast<int>(num(o, "Behavior", 0)),
                                        static_cast<int>(num(o, "Brightness", 0)));
                    b.arts.back().setLayer(static_cast<int>(num(o, "Layer", 0)));
                    break;
                default: break;
            }
        }
    }
    // The level's pictures, for Pixel Art 6040 and the gizmos that show them (Animated Pixel Art 6044, Pixel Art Wall 6063):
    // a level with only 6044 waterfalls had none loaded (placeholders).
    // A sub area without a list of its own uses the main area's (it used to draw nothing, unless it had a custom enemy).
    const auto pictures = [&](const nlohmann::json& raw) {
        const auto it = raw.is_object() ? raw.find("Texture") : raw.end();
        if (it == raw.end() || !it->is_array() || it->empty()) return false;
        b.setImages(loadPixelArtImages(*it));
        return true;
    };
    if (!pictures(level_.raw) && stage_ != 0) pictures(mainStage_.raw);
    custom_.load(level_.raw);  // Custom Blocks 900-907 + tile overrides (CustomBlock.h)

    if (auto it = level_.raw.find("MapObject"); it != level_.raw.end() && it->is_array()) {
        unsigned seed = 1018;
        for (const auto& o : *it) {
            if (!o.is_object()) continue;
            const int type = o.value("Type", 0), x = o.value("X", 0), y = o.value("Y", 0);
            if (type == 1018) {
                const int len = blasterLength(x, y, o.value("Height", 2), tileAt);
                b.blasters.emplace_back(x * T + T / 2.0f, static_cast<float>((y + len) * T), len, o.value("FireType", 13), o.value("Interval", 10),
                                        o.value("Chance", 100), o.value("MaxCount", 5), seed++);
                const auto flagOf = [&](const char* k) { const auto it = o.find(k); return it != o.end() && (it->is_boolean() ? it->get<bool>() : it->is_number() && it->get<double>() != 0); };
                const auto mf = o.find("MaxFireCount");
                b.blasters.back().setOptions(flagOf("BetterProjectile"), mf != o.end() && mf->is_number() ? static_cast<int>(mf->get<double>()) : -1);
            } else if (type == 1023) {
                std::vector<MapCell> unused;
                b.water.push_back(waterCells(x, y, tileAt, unused));
            } else if (type == 1024 || type == 1025) {
                // MapObjectWaterBase::vfunction4: offset_0x24 (swim zone) and offset_0x25 (hurt zone) are both 1 for
                // Poison Water and Lava, so each registers both; vfunction9 draws the class's own top / body tiles.
                std::vector<MapCell> unused;
                const bool lava = type == 1025;
                const WaterRect r = liquidCells(x, y, tileAt, unused, lava ? kLavaTop : kPoisonTop,
                                                lava ? kLavaBody : kPoisonBody);
                b.water.push_back(r);
                (lava ? b.lava : b.hurt).push_back(r);
            } else if (type == 1014) {
                // MapObjectRiver::vfunction4 registers the swim / hurt zone only when its own CanSwim / CanHurt is set
                // (defaults 0 in the ctor; the level stores the properties).
                std::vector<MapCell> unused;
                const WaterRect r = riverCells(x, y, tileAt, unused);
                if (flag(o, "CanSwim", false)) b.water.push_back(r);
                if (flag(o, "CanHurt", false)) b.hurt.push_back(r);
            }
        }
    }
}

// The nearest bridge to the axe that is not being cut (GameStateCutBridge::vf3), or -1.
static int nearestBridge(const std::vector<BossBridge>& bridges, const BossBridgeAxe& axe) {
    int best = -1;
    float bestD = 1e30f;
    for (size_t i = 0; i < bridges.size(); ++i) {
        if (bridges[i].cutting()) continue;
        const float cx = (bridges[i].left() + bridges[i].right()) * 0.5f, cy = bridges[i].y();
        const float d = (cx - axe.x) * (cx - axe.x) + (cy - axe.y) * (cy - axe.y);
        if (d < bestD) { bestD = d; best = static_cast<int>(i); }
    }
    return best;
}

void LevelViewer::updateBatch2() {
    Batch2State& b = b2_;
    auto collide = [this](int tx, int ty) { return collisionAt(tx, ty); };
    const float px = player_.x(), py = player_.y(), ph = player_.height();
    // fl / ft / fr: the terrain box (axe, goal, rescue); ml / mt / mr: the hurt box for enemies and hazards.
    const float fl = px - player_.halfWidth(), fr = px + player_.halfWidth(), ft = py - ph, mb = py;
    float ml, mt, mr;
    hurtBox(ml, mt, mr);
    const bool alive = dyingTicks_ == 0;
    const float stageH = static_cast<float>(level_.heightTiles * T);
    const float levelW = static_cast<float>(level_.widthTiles * T);
    auto hazard = [&] {
        hurtPlayer();
        return dyingTicks_ > 0;
    };
    auto fireballHit = [&](float ex, float ey, float halfW, float h) -> bool {
        for (Fireball& f : fireballs_)
            if (f.alive() && std::fabs(ex - f.x()) < halfW + 4 && f.y() > ey - h - 4 && f.y() < ey + 4) { f.pop(); return true; }
        return false;
    };
    const bool started = b.seq != Batch2State::Seq::None;

    // Enemies and items in lava or poison (Demo 2.1 FUN_00564970, GameObjectBase slot 43): an object whose box meets a lava
    // (stage +0x3d0) or poison (+0x3dc) rect gets 0x4e FallIntoLava and sinks (Enemy / Item sinkInLiquid) [C]. Lava and poison
    // are not told apart there [C]. The box's bottom row is left out, so one walking on the ground at the liquid's edge stays
    // dry [I]. The other enemy lists are not done yet (docs/interaction_matrix.md).
    // Before Mario's own check below, which returns while he wades in poison (review).
    if (!b.lava.empty() || !b.hurt.empty()) {
        const auto inLiquid = [&](float l, float t, float r, float bot) {
            for (const auto* zones : {&b.lava, &b.hurt})
                for (const WaterRect& z : *zones)
                    if (l < z.right && r > z.left && t < z.bottom && bot - 1.0f > z.top) return true;
            return false;
        };
        for (Enemy& e : enemies_)
            if (e.active() && !e.sinkingInLiquid() && inLiquid(e.x() - e.halfWidth(), e.y() - e.height(), e.x() + e.halfWidth(), e.y()))
                e.sinkInLiquid();
        for (Item& it : items_)
            if (it.state() == Item::State::Active && !it.sinkingInLiquid() && inLiquid(it.x() - 8.0f, it.y() - 16.0f, it.x() + 8.0f, it.y()))
                it.sinkInLiquid();
    }
    // Liquids that hurt: Poison Water 1024, Lava 1025, and a River 1014 with CanHurt. The zones are pixel rects; test
    // Mario's centre so only a real dip counts. Lava kills outright, poison takes the usual hit (inferred; the original
    // registers the same hurt zone for both, MapObjectWaterBase::vfunction4 @0x00637e20).
    if (alive && !started) {
        const float mx = px, my = py - ph * 0.5f;
        for (const WaterRect& h : b.lava)
            if (h.contains(mx, my)) { hurtPlayer(true); return; }
        for (const WaterRect& h : b.hurt)
            if (h.contains(mx, my)) { hurtPlayer(); return; }
    }

    // Pixel art: behaviours only.
    for (PixelArt& a : b.arts) {
        const auto* im = a.behavior() == 2 ? b.imageFor(a.id()) : nullptr;
        a.tick(px, py - ph * 0.5f, im ? im->height : 16);
    }
    if (started) return;

    // Axe -> cut the nearest bridge (GameStateCutBridge).
    for (BossBridgeAxe& axe : b.axes) {
        if (axe.used || !alive || !axe.touches(fl, ft, fr, mb, axe.big(player_.classicPack()))) continue;
        if (!goalAllowed()) continue;  // a clear condition not met (ours): the axe stays, a buzzer and its words
        axe.used = true;
        b.seq = Batch2State::Seq::Cut;
        b.seqTicks = 0;
        b.cutBridge = nearestBridge(b.bridges, axe);
        b.emptyAnnounced = b.cutBridge < 0;
        b.emptyAt = 0;
        b.walk = false;
        if (b.cutBridge >= 0) {
            BossBridge& br = b.bridges[static_cast<size_t>(b.cutBridge)];
            br.startCut();
            for (Bowser& w : b.bowsers)  // whoever stands on the bridge is held until it is gone
                if (!w.dying() && w.x() >= br.left() - 32 && w.x() <= br.right() + 32) w.hold();
        }
        return;
    }
    // Goal post bar -> HitGoalPost.
    for (GoalPost& g : b.goalPosts) {
        g.tick();
        if (!alive || g.hit()) continue;
        // A clear condition not met (ours): the bar is not taken (touch() would use it up), a buzzer and its words.
        if (fl <= g.x() + 24 && g.x() - 24 <= fr && ft <= g.barY() && g.barY() - 6 <= mb && !goalAllowed()) continue;
        if (!g.touch(fl, ft, fr, mb)) continue;
        score_ += g.score();
        b.seq = Batch2State::Seq::PostHit;
        b.seqTicks = 0;
        b.keepJingle = true;
        // GameStateHitGoalPost entry (Demo 2.1 @00639f10 [C]): the enemies still in play pop away for points (FUN_005ca270),
        // and Mario is set walking right (player vf 0x48(1); 7.8 vf 0x30(1), the same call GameStateCutBridge makes when
        // Mario walks on after the castle jingle) until the 450-tick tally. Before this he stood frozen at the bar while the
        // enemies froze in place (Beta 6 #15).
        b.walk = true;
        goalClearEnemies();
        if (!demo_ && !scenery_) Audio::get().playBGM("HitGoalPost", false);  // not under the title (its demo)  // GameStateHitGoalPost::vf3 (confirmed name)
        return;
    }
    // Princess -> rescue.
    for (Princess& p : b.princesses) {
        if (p.rescued || !alive || !p.touches(fl, ft, fr, mb)) continue;
        startRescue(p);
        return;
    }

    // Bill Blasters: gravity, stacking, solid collision for Mario, and firing (#54).
    const float camL = static_cast<float>(camX_), camR = camL + screenLayout().worldW;
    auto blasterSolid = [this](int tx, int ty) {
        const TileCollision tc = collisionAt(tx, ty);
        return tc == TileCollision::Solid || tc == TileCollision::SemiSolid;
    };
    for (BillBlaster& bb : b.blasters) {
        const float before = bb.bottom();
        bb.tickGravity(blasterSolid, stageGravity_, stageH);
        for (const BillBlaster& other : b.blasters) {
            if (&other == &bb || other.fallen()) continue;
            if (bb.left() < other.right() && bb.right() > other.left() && before <= other.top() + 0.5f && bb.bottom() > other.top())
                bb.landOn(other.top());
        }
    }
    if (alive) {
        for (const BillBlaster& bb : b.blasters) {
            if (bb.fallen()) continue;
            const float cx0 = player_.x(), cy0 = player_.y();
            const SolidHit h = resolveAgainstRect(cx0 - player_.halfWidth(), cy0 - ph, cx0 + player_.halfWidth(), cy0, player_.vy(),
                                                  bb.left(), bb.top(), bb.right(), bb.bottom());
            if (!h.hit) continue;
            if (h.landOn) {
                if (bb.carriedDx() != 0.0f) player_.shift(bb.carriedDx(), 0.0f);
                player_.standOn(h.landY);
            } else if (h.headHit) {
                player_.bumpHead(h.headY);
            } else {
                player_.shift(h.dx, 0.0f);
            }
        }
    }
    for (BillBlaster& bb : b.blasters) {
        if (bb.fallen()) continue;
        const bool inRange = bb.x() >= camL - 128 && bb.x() <= camR + 128;
        const int dir = px < bb.x() ? -1 : 1;
        const int aheadTx = static_cast<int>(std::floor((bb.x() + dir * T) / T)), muzzleTy = static_cast<int>(std::floor(bb.muzzleY() / T));
        const TileCollision ahead = collisionAt(aheadTx, muzzleTy);  // FUN_0048ed90 != 0: any solid class blocks
        const bool blocked = ahead != TileCollision::None && ahead != TileCollision::Hidden;
        const int existing = countOut(bb.id());
        const BillBlaster::Shot s = bb.tick(inRange, blocked, existing, px);
        if (!s.fired) continue;
        if (!spawnThrown(s.id, s.x, s.y, s.dir * (s.id == 3019 ? BillBlaster::kBillSpeed : bb.shotSpeed()), 0.0f, s.dir < 0)) continue;
        if (s.id == 3019 && bb.better()) enemies_.back().setHoming(true);
        playSE(bb.fireSound());  // [C]
    }
    for (Enemy& e : enemies_)  // shots that left the stage
        if (e.kind() == Enemy::Kind::BulletBill && (e.x() < -64 || e.x() > levelW + 64)) e.remove();

    // Bowser.
    for (Bowser& w : b.bowsers) {
        if (w.gone()) continue;
        const Bowser::Output out = w.tick(collide, stageGravity_, px);
        if (out.fire) {
            b.flames.emplace_back(w.fireX(), w.fireY(), w.facing(), w.nextFireTarget());
            playSE("BowserFire");  // FUN_005693a0 (confirmed name)
        }
        if (out.hammer) b1_.hammers.emplace_back(w.handX(), w.handY(), w.facing());
        if (w.dying() || !alive) continue;
        if (fireballHit(w.x(), w.y(), w.halfWidth(), w.height())) {
            if (w.hurt()) { score_ += 5000; playSE("Kicked"); }  // vf161: 5000 points, "Kicked"; "HitBlock" while he lives
            else playSE("HitBlock");
            continue;
        }
        const bool touching = boxesOverlap(ml, mt, mr, mb, w.x() - w.halfWidth(), w.y() - w.height(), w.x() + w.halfWidth(), w.y()) && w.harmful();
        const bool newTouch = touching && !w.starTouch;
        w.starTouch = touching && starTicks_ > 0;
        if (!touching) continue;
        if (starTicks_ > 0) {
            // A star cannot hurt or kill a boss (Revival rule, inferred: no enemy class reads the star timer; fire / the axe beat Bowser).
            // Mario is safe, Bowser just bumps ("HitBlock", once per touch). Contact.h kStarImmune lists the classes.
            if (newTouch && w.flash() == 0) playSE("HitBlock");
        } else if (hazard()) return;
    }
    for (BowserFire& f : b.flames) {
        f.tick();
        if (!f.alive() || !alive) continue;
        if (f.x() < camL - 96 || f.x() > camR + 96) { f.pop(); continue; }
        if (boxesOverlap(ml, mt, mr, mb, f.x() - BowserFire::kHalfWidth, f.y() - BowserFire::kHeight, f.x() + BowserFire::kHalfWidth, f.y())) {
            f.pop();
            if (hazard()) return;
        }
    }
    b.flames.erase(std::remove_if(b.flames.begin(), b.flames.end(), [](const BowserFire& f) { return !f.alive(); }), b.flames.end());
    b.bowsers.erase(std::remove_if(b.bowsers.begin(), b.bowsers.end(), [](const Bowser& w) { return w.gone(); }), b.bowsers.end());

    // Chain Chomps.
    for (ChainChomp& c : b.chomps) {
        if (c.gone() || c.x() < camL - 6 * T || c.x() > camR + 6 * T) continue;
        c.tick(collide, stageGravity_, px, py - ph * 0.5f);
        if (c.takeChainBreak())  // one piece a link, straight where the link was [C]
            for (int i = 0; i < ChainChomp::kLinks; ++i) spawnPiece(FxKind::ChainBits, c.links()[i].x, c.links()[i].y, 0, 0);
        if (c.dying() || !alive) continue;
        fireballHit(c.x(), c.y(), c.halfWidth(), c.height());  // fireballs just burst on it (vf181 lists no fire source)
        // A kicked shell: Demo 2.1 hurt table FUN_0047c570 (ChainChomp vtable 0xbbee04 slot 254) [C] takes source 0xd only
        // while the chomp has no stake (+0x150 null, or the stake's +4 clear); 2019 vf181 has the same rule for its source 9.
        // That 0xd / 9 is the kicked shell is [I]: it is the one source BuzzyBeetle and FrozenIce take and Boo does not. So a
        // shell passes a chomp still on its chain (as before) and knocks out a free one (chain snapped, or ChainedToStake off).
        if (!c.chained()) {
            bool shelled = false;
            for (const Enemy& e : enemies_)
                if (e.state() == Enemy::State::ShellSliding &&
                    boxesOverlap(c.x() - c.halfWidth(), c.y() - c.height(), c.x() + c.halfWidth(), c.y(), e.x() - e.halfWidth(), e.y() - e.height(), e.x() + e.halfWidth(), e.y())) {
                    c.knockAway(e.x());
                    shelled = true;
                    break;
                }
            if (shelled) { awardKill(200); playSE("Kicked"); continue; }
        }
        if (!boxesOverlap(ml, mt, mr, mb, c.x() - c.halfWidth(), c.y() - c.height(), c.x() + c.halfWidth(), c.y())) continue;
        if (starTicks_ > 0) { c.knockAway(px); awardKill(200); playSE("Kicked"); }
        else if (hazard()) return;
    }
    b.chomps.erase(std::remove_if(b.chomps.begin(), b.chomps.end(), [](const ChainChomp& c) { return c.gone(); }), b.chomps.end());

    // Springs and trampolines.
    for (Spring& s : b.springs) {
        const int tx = static_cast<int>(std::floor(s.x() / T)), ty = static_cast<int>(std::floor((s.y() - 1) / T));
        const int cellsN = s.kind() == Spring::Kind::Trampoline ? 2 : 1;
        bool rider = false;
        if (alive && !s.squashing()) {
            const float top = s.y() - cellsN * 16.0f;
            if (!s.horizontal()) {
                rider = player_.onGround() && std::fabs(py - top) < 1.5f && std::fabs(px - s.x()) < Spring::kHalfWidth + player_.halfWidth() - 1;
            } else if (std::fabs(px - s.x()) < Spring::kHalfWidth + player_.halfWidth() + 1 && py > s.y() - 16 && py - ph < s.y()) {
                const int dir = px < s.x() ? -1 : 1;
                rider = (dir < 0 && player_.vx() > 0.2f) || (dir > 0 && player_.vx() < -0.2f);
                if (rider) s.setPushDir(dir);
            }
        }
        const bool wasSquashing = s.squashing();
        const bool launched = s.tick(rider);
        if (!wasSquashing && s.squashing())
            for (int k = 0; k < cellsN; ++k) setStructureSolid(tx, ty - k, false);  // lets him be pressed down
        if (s.squashing() && alive && !s.horizontal()) player_.spawn(px, s.y() - s.height() + 2.0f);  // FUN_00596b80: rider = top + 2
        if (launched) {
            for (int k = 0; k < cellsN; ++k) setStructureSolid(tx, ty - k, true);
            if (alive && !s.horizontal()) {
                player_.spawn(px, py - Spring::kLift);
                const float v = (input_.jump ? Spring::kLaunchHeld : Spring::kLaunch) * (player_.inWater() ? 0.3f : 1.0f);  // vf195: x0.3
                // Compression pins the rider in place. Let a directed running
                // launch reach an adjacent shelf under a low roof (Classic 3-3).
                const int dir = input_.right - input_.left;
                const float launchX = abilityInput(withAlwaysRun(input_)).run && !player_.inWater()
                                    ? dir * player_.properties().maxWalkSpeed : 0.0f;
                player_.push(launchX, v);
                playSE("HitGround");
            } else if (alive) {
                player_.push(s.pushDir() * -Spring::kLaunchHeld * 0.7f, -1.0f);  // ours: sideways shove at about the same speed
                playSE("HitGround");
            }
        }
    }
}

// GameStateRescuePrincess::vf3 [C]: her words, and the view's way to the end of her 256 px page.
void LevelViewer::startRescue(Princess& p) {
    p.rescued = true;
    b2_.seq = Batch2State::Seq::Rescue;
    b2_.seqTicks = 0;
    if (b2_.walk) player_.slide(0);  // walked here after the axe: he stops beside her like in SMB1, he slid into her [ours]
    b2_.walk = false;
    b2_.thanks = p.thankWord;
    b2_.rescueReal = p.isReal;
    b2_.rescueAt = 0;
    b2_.rescuePage = (std::floor(p.x / 256.0f) + 1.0f) * 256.0f;
}

// The three stage-ending sequences. True while one runs (Mario's physics and the world are frozen but for what the
// sequence animates).
bool LevelViewer::runBatch2Sequence() {
    Batch2State& b = b2_;
    auto collide = [this](int tx, int ty) { return collisionAt(tx, ty); };
    ++b.seqTicks;
    PlayerInput in;
    in.right = b.walk;
    // Mario hangs where he took the axe until the castle music starts: GameStateCutBridge::vf4 (2019 = v7.8) only moves the bridge and
    // who stands on it before that [C]. He used to fall on, so an axe taken in a jump beside its ledge dropped him into the lava.
    if (b.seq != Batch2State::Seq::Cut || b.walk) player_.tick(in, collide, stageGravity_);
    updateEffects();  // the goal's pops and score signs (goalClearEnemies) move on; play's own tick does not run here
    // `tally`: the remaining time turns into points one unit a tick before the stage clear, like at the flagpole. [C] The goal
    // post (GameStateHitGoalPost::vfunction4 @005095e0), the goal box and the princess rescue (GameStateRescuePrincess) all call
    // the same per-tick time countdown and wait until the game's Time field is below 1; the bridge cut (GameStateCutBridge) has
    // no such wait. Before this the countdown started at timeLeft 0, so these endings gave no time bonus.
    auto finish = [&](bool tally) {
        b.seq = Batch2State::Seq::None;
        goal_ = Goal::Done;
        goalTicks_ = 0;
        goalCd_ = {};
        if (tally) goalCd_.timeLeft = std::max(0, timeLeft_);
    };
    switch (b.seq) {
        case Batch2State::Seq::Cut: {
            if (b.cutBridge >= 0) {
                BossBridge& br = b.bridges[static_cast<size_t>(b.cutBridge)];
                const int before = br.length();
                const bool ev = br.tick(stageGravity_);
                if (ev && br.age() == 1) playSE("BreakBridge");  // age 0: the chain snaps (vf103, confirmed name)
                if (br.length() < before) setStructureSolid(br.tileX() + br.length(), br.tileY(), false);
                if (br.empty() && !b.emptyAnnounced) {
                    b.emptyAnnounced = true;
                    b.emptyAt = b.seqTicks;
                    playSE("BowserFall");  // GameStateCutBridge::vf4 (confirmed name)
                    for (Bowser& w : b.bowsers) w.release();
                }
            }
            const auto bowserCollide = collide;
            for (Bowser& w : b.bowsers) w.tick(bowserCollide, stageGravity_, player_.x());
            // Ours: an axe taken from the bridge, below its ledge, left him over nothing: he fell out of the picture and the castle ended
            // without him (Classic 8-4). While he hangs there he pulls himself up to the ledge.
            if (b.emptyAnnounced && !b.walk) {
                const int foot = static_cast<int>(player_.y()) / T, column = static_cast<int>(player_.x()) / T;
                const auto solid = [&](int tx, int ty) { return collide(tx, ty) == TileCollision::Solid; };
                const auto ground = [&](int tx) {
                    for (int ty = std::max(0, foot - 1); ty < level_.heightTiles; ++ty) if (solid(tx, ty)) return true;
                    return false;
                };
                if (b.emptyAt == b.seqTicks && !ground(column))
                    for (int tx = column + 1; tx <= column + 2 && b.ledgeX < 0; ++tx)
                        for (int ty = std::max(2, foot - 3); ty <= foot && b.ledgeX < 0; ++ty)
                            if (solid(tx, ty) && !solid(tx, ty - 1) && !solid(tx, ty - 2)) { b.ledgeX = tx * T; b.ledgeY = ty * T; }
                if (b.ledgeX >= 0 && player_.y() > b.ledgeY) player_.shift(0, std::max(-1.0f, b.ledgeY - player_.y()));
            }
            if (b.emptyAnnounced) {
                const int dt = b.seqTicks - b.emptyAt;
                if (dt == BossBridge::kJingleDelay) {
                    if (!demo_ && !scenery_) Audio::get().playBGM("CastleComplete", false);  // not under the title (its demo)  // GameStateCutBridge::vf4 (confirmed name)
                    b.keepJingle = true;
                    b.walk = true;
                    if (b.ledgeX >= 0) player_.shift(std::max(0.0f, b.ledgeX + 4.0f - player_.x() - player_.halfWidth()), 0);
                }
                if (b.walk) {
                    const float hw = player_.halfWidth();
                    // In the Classic levels the camera stop beside the axe keeps 16 px ahead of him (Demo 2.1 and v7.8
                    // GameStateCutBridge::vf4 [C]); he used to walk out of the picture.
                    if (player_.classicPack()) b.stopPush = std::max<double>(b.stopPush, player_.x() + hw + 16.0f);
                    // The stage runs on while he walks, so whoever waits there is met as always and says thanks [C].
                    for (Princess& p : b.princesses)
                        if (!p.rescued && p.touches(player_.x() - hw, player_.y() - player_.height(), player_.x() + hw, player_.y())) {
                            startRescue(p);
                            break;
                        }
                    if (b.seq != Batch2State::Seq::Cut) break;
                }
                if (dt >= BossBridge::kJingleDelay + BossBridge::kEndDelay) finish(false);
            }
            break;
        }
        case Batch2State::Seq::PostHit:
            if (b.seqTicks >= GoalPost::kEndTicks) finish(true);
            break;
        case Batch2State::Seq::Rescue:
            if (!b.thanks.empty()) {
                if (b.seqTicks >= Princess::kRescueTicks) finish(true);
                break;
            }
            if (b.rescueAt == 0 && (b.seqTicks > 0xff || camX_ + screenLayout().worldW >= std::min<double>(b.rescuePage, level_.widthTiles * T)))
                b.rescueAt = b.seqTicks;
            if (!b.rescueReal) {
                if (b.wordTicks() >= rescuewords::kToadEnd) finish(true);
            } else {
                const bool quiet = demo_ || scenery_;
                if (b.wordTicks() == rescuewords::kEndingSong && !quiet) {
                    Audio::get().playBGM("Ending", false);
                    b.keepJingle = true;
                }
                if (b.wordTicks() >= rescuewords::kRealEnd && (quiet || !Audio::get().enabled() || Audio::get().bgmPath("Ending").empty() || Audio::get().bgmFinished() || input_.jump ||
                                                           b.wordTicks() >= rescuewords::kRealLimit))
                    finish(true);  // Jump goes on as well (ours)
            }
            break;
        default: finish(false); break;
    }
    const double before = camX_;
    followCamera();
    if (b.seq == Batch2State::Seq::Cut && b.stopPush >= 0)  // the view's right edge is that stop: the follow alone lags behind it
        camX_ = std::max(camX_, std::min<double>(b.stopPush, level_.widthTiles * T) - screenLayout().worldW);
    // The rescue: one pixel a tick on to the end of her page, never back (GameStateRescuePrincess::vf4 [C]).
    if (b.seq == Batch2State::Seq::Rescue) {
        const double end = std::min<double>(b.rescuePage, level_.widthTiles * T) - screenLayout().worldW;
        camX_ = std::max(before, std::min(before + 1.0, end));
        b.stopPush = std::max<double>(b.stopPush, camX_ + screenLayout().worldW);
    }
    return true;
}

// FUN_005ca270 (Demo 2.1), called by every goal state's entry [C]: each enemy still in play (the enemy list, type 3050 aside;
// ours: spawned, not already squashed / knocked away / gone) scores by the goal combo (goalseq::clearScore, the count starts
// at 0) and is taken away in an EffectPop at the middle of its box. A held shell goes too (it is in the same list [I]).
void LevelViewer::goalClearEnemies() {
    int nth = 0;
    for (size_t i = 0; i < enemies_.size(); ++i) {
        Enemy& e = enemies_[i];
        const Enemy::State st = e.state();
        if (!e.active() || st == Enemy::State::Gone || st == Enemy::State::KnockedAway || st == Enemy::State::Squashed) continue;
        const int pts = goalseq::clearScore(nth++);
        score_ += pts;
        const float cy = e.y() - e.height() * 0.5f;
        spawnEffect(FxKind::Pop, e.x(), cy);
        ScoreFx s;
        s.x = e.x();
        s.y = cy;
        s.points = pts;
        scoreFx_.push_back(s);
        if (heldEnemy_ == static_cast<int>(i)) heldEnemy_ = -1;
        e.remove();
    }
    tongueEnemies_.clear();  // a catch riding Yoshi's tongue is already eaten (scored): it just goes
    tongueVariants_.clear();
}

// --- drawing ---

static SDL_Texture* artTexture(SDL_Renderer* r, Batch2State& b, size_t i) {
    if (i >= b.artTextures.size()) return nullptr;
    if (!b.artTextures[i]) {
        PixelArtImage& im = b.images[i];
        SDL_Surface* s = SDL_CreateRGBSurfaceWithFormatFrom(im.rgba.data(), im.width, im.height, 32, im.width * 4, SDL_PIXELFORMAT_RGBA32);
        if (!s) return nullptr;
        b.artTextures[i] = SDL_CreateTextureFromSurface(r, s);
        SDL_FreeSurface(s);
        if (b.artTextures[i]) SDL_SetTextureBlendMode(b.artTextures[i], SDL_BLENDMODE_BLEND);
    }
    return b.artTextures[i];
}

// A Custom Block (900-907) or an overridden tile (Import TileSet) drawn from its level picture, scaled to one tile (CustomBlock.h).
// A Custom Block with no picture shows a magenta frame so it is not invisible. False: draw the sheet tile as usual.
bool LevelViewer::drawTilePicture(int id, int x, int y) {
    const std::string pic = custom_.pictureFor(id);
    if (!pic.empty()) {
        if (SDL_Texture* tex = artTexture(renderer_, b2_, b2_.imageIndex(pic))) {
            SDL_Rect d{x, y, T, T};
            drawTexture(renderer_, tex, nullptr, &d);
            return true;
        }
    }
    if (!CustomBlocks::isCustom(id)) return false;
    SDL_SetRenderDrawColor(renderer_, 255, 0, 255, 255);
    SDL_Rect r{x + 1, y + 1, T - 2, T - 2};
    SDL_RenderDrawRect(renderer_, &r);
    return true;
}

// Friction below 1 under Mario's feet: slippery like ice (CustomBlock.h) [I].
bool LevelViewer::onSlipperyCustomBlock() const {
    const int tx = static_cast<int>(std::floor(player_.x() / T)), ty = static_cast<int>(std::floor((player_.y() + 1.0f) / T));
    if (tx < 0 || ty < 0 || tx >= level_.widthTiles || ty >= level_.heightTiles) return false;
    const CustomBlockDef* d = custom_.def(level_.tileAt(tx, ty));
    return d && d->friction < 1.0f;
}

// Touch rules of Custom Blocks (CustomBlock.h) [I]: a block Mario touches (standing on it, beside it or under it, 1 px reach) with
// CanKillPlayer kills him, with CanHurtPlayer hurts him; an enemy touching one with CanKillEnemy is knocked out. True when Mario died.
bool LevelViewer::updateCustomBlocks() {
    if (!playing_ || dyingTicks_ > 0) return false;
    auto touching = [&](float l, float t, float r, float b, auto pred) {
        const int x0 = static_cast<int>(std::floor((l - 1) / T)), x1 = static_cast<int>(std::floor((r + 1) / T));
        const int y0 = static_cast<int>(std::floor((t - 1) / T)), y1 = static_cast<int>(std::floor((b + 1) / T));
        for (int ty = y0; ty <= y1; ++ty)
            for (int tx = x0; tx <= x1; ++tx) {
                if (tx < 0 || ty < 0 || tx >= level_.widthTiles || ty >= level_.heightTiles) continue;
                if (const CustomBlockDef* d = custom_.def(level_.tileAt(tx, ty)); d && pred(*d)) return true;
            }
        return false;
    };
    const float ml = player_.x() - player_.halfWidth(), mr = player_.x() + player_.halfWidth() - 0.01f;
    const float mt = player_.y() - player_.height(), mb = player_.y() - 0.01f;
    for (Enemy& e : enemies_) {
        if (e.state() == Enemy::State::Gone || e.state() == Enemy::State::KnockedAway || e.state() == Enemy::State::Squashed) continue;
        if (touching(e.x() - e.halfWidth(), e.y() - e.height(), e.x() + e.halfWidth() - 0.01f, e.y() - 0.01f,
                     [](const CustomBlockDef& d) { return d.canKillEnemy; })) {
            e.knockAway(e.x());
            playSE("Kicked");
        }
    }
    if (touching(ml, mt, mr, mb, [](const CustomBlockDef& d) { return d.canKillPlayer; })) { hurtPlayer(true); return dyingTicks_ > 0; }
    if (touching(ml, mt, mr, mb, [](const CustomBlockDef& d) { return d.canHurtPlayer; })) { hurtPlayer(); return dyingTicks_ > 0; }
    return false;
}

void LevelViewer::drawPixelArt(int cx, int cy, DrawPass pass) {
    Batch2State& b = b2_;
    if (b.arts.empty() || (hiddenKinds() & HidePixelArt)) return;
    const float right = static_cast<float>(cx + screenLayout().worldW + 2), bottom = static_cast<float>(cy + screenLayout().worldH + 2);
    for (const PixelArt& a : b.arts) {
        if (passFor(a.layer(), a.front() ? DrawPass::Front : DrawPass::Back) != pass || !a.visible()) continue;
        if (a.angle() == 0.0f) {  // Skip off-screen pictures before even looking up their ID.
            const float sc = static_cast<float>(a.drawScale());
            const float halfW = b.maxImageWidth * sc * 0.5f;
            if (a.x() - halfW > right || a.y() - b.maxImageHeight * sc > bottom || a.x() + halfW < cx - 2 || a.y() < cy - 2) continue;
        }
        const size_t idx = b.imageIndex(a.id());
        if (idx == b.images.size()) continue;
        const PixelArtImage& im = b.images[idx];
        const int s = a.drawScale();
        const float w = static_cast<float>(im.width * s), h = static_cast<float>(im.height * s);
        const WorldDst dst = worldDst(a.x() - w * 0.5f, a.y() - h, w, h, cx, cy);  // bottom-center origin (SFMB, Beta 5.1 row 48)
        if (dst.ix + dst.iw < 0 || dst.ix > screenLayout().worldW || dst.iy > screenLayout().worldH || dst.iy + dst.ih < 0) continue;
        SDL_Texture* tex = artTexture(renderer_, b, idx);  // after the screen test: off-screen pictures are not made yet
        if (!tex) continue;
        SDL_SetTextureAlphaMod(tex, static_cast<Uint8>(a.alpha()));
        SDL_Rect src{0, 0, im.width, im.height};
        drawTextureEx(renderer_, tex, &src, dst, a.angle(), (a.flipH() ? SDL_FLIP_HORIZONTAL : 0) | (a.flipV() ? SDL_FLIP_VERTICAL : 0));
    }
}

// 6044 shows frame animFrame() of its PixelArtID list; 6063 steps through its list the same way (2.1 PixelArtWall list mode 1). Same drawing as 6040 (scaled picture,
// alpha = Opacity), anchored bottom-centre (6044 at its picture, 6063 at its whole Width x Height block). Returns nothing if the picture does not exist (the placeholder is drawn instead).
void LevelViewer::drawGizmoArt(int cx, int cy, DrawPass pass) {
    Batch2State& b = b2_;
    for (const StageGizmo& g : b3_.gizmos) {
        if (!g.active || (g.type != 6044 && g.type != 6063) || passFor(g.layer, g.front ? DrawPass::Front : DrawPass::Back) != pass) continue;
        const std::string& id = g.currentId();  // 6044 and 6063 both step through their list (GizmosBatch4.h)
        const size_t idx = b.imageIndex(id);
        if (idx == b.images.size()) continue;
        SDL_Texture* tex = artTexture(renderer_, b, idx);
        if (!tex) continue;
        const PixelArtImage& im = b.images[idx];
        const int cols = g.type == 6063 ? std::max(1, g.wTiles) : 1;
        const int rows = g.type == 6063 ? std::max(1, g.hTiles) : 1;
        const float tileW = static_cast<float>(im.width * g.scale);
        const float tileH = static_cast<float>(im.height * g.scale);
        const float share = g.type == 6063 && playing_ ? g.wallAlpha : 1.0f;  // Behavior fade (StageGizmo::tickWallBehavior)
        if (share <= 0.0f) continue;
        SDL_SetTextureAlphaMod(tex, static_cast<Uint8>(std::clamp(g.opacity, 0, 100) * 255 / 100 * share));
        SDL_Rect src{0, 0, im.width, im.height};
        const int flip = (g.flipH ? SDL_FLIP_HORIZONTAL : 0) | (g.flipV ? SDL_FLIP_VERTICAL : 0);
        // 6044 Animated Pixel Art: bottom-center origin (Beta 5.1 row 48). 6063 Pixel Art Wall: bottom-centre of the whole
        // cols x rows block (Demo 2.1, measured; GizmosBatch4.h left() / top()).
        const float ox = g.type == 6044 ? g.x - tileW * 0.5f : g.x - cols * tileW * 0.5f;
        const float oy = g.type == 6044 ? g.y - tileH : g.y - rows * tileH;
        for (int ry = 0; ry < rows; ++ry) {
            for (int rx = 0; rx < cols; ++rx) {
                const WorldDst dst = worldDst(ox + rx * tileW, oy + ry * tileH, tileW, tileH, cx, cy);
                if (dst.ix + dst.iw < 0 || dst.ix > screenLayout().worldW || dst.iy > screenLayout().worldH || dst.iy + dst.ih < 0) continue;
                drawTextureEx(renderer_, tex, &src, dst, 0, flip);
            }
        }
    }
}

SDL_Texture* LevelViewer::sharpPicture(const PixelArtImage& im, SDL_Rect& src) {
    if (im.hdSheet.empty() || !hdTextures_ || !textures_ || !textures_->exists(im.hdSheet)) return nullptr;
    SDL_Texture* t = textures_->get(im.hdSheet);
    int w = 0, h = 0;
    if (t) textureSize(t, &w, &h);
    if (!t || im.hdX > w - im.hdW || im.hdY > h - im.hdH) return nullptr;
    // once, right after it is made (LevelViewer::groundParts)
    if (SDL_ScaleMode m; SDL_GetTextureScaleMode(t, &m) == 0 && m != SDL_ScaleModeLinear) SDL_SetTextureScaleMode(t, SDL_ScaleModeLinear);
    src = {im.hdX, im.hdY, im.hdW, im.hdH};
    return t;
}

// 3068 Custom Enemy: the current picture of its walk / jump / throw / base list drawn over its box (feet at X/Y, box HitBoxWidth x
// HitBoxHeight) [guess for the fit]. Mirrors with the facing when AbleToFlip, spins when rolling, is flat when squashed, flipped
// when knocked out, blue-tinted when frozen, blinks after a hit. False when no picture exists (the placeholder is drawn).
bool LevelViewer::drawCustomEnemyArt(const CustomEnemy& ce, int cx, int cy) {
    Batch2State& b = b2_;
    const std::string id = ce.currentPictureId();
    if (id.empty()) return false;
    const size_t idx = b.imageIndex(id);
    if (idx == b.images.size()) return false;
    SDL_Texture* tex = artTexture(renderer_, b, idx);
    if (!tex) return false;
    const PixelArtImage& im = b.images[idx];
    // Draw at the custom sprite's own pixel size anchored at bottom-center (feet at X/Y), independent of HitBoxWidth/Height (Beta 5.1 row 48).
    // GH-11 [T]: a "PowerUp" custom enemy is drawn twice as big from the same feet, like the other PowerUp enemies (Enemy::setBig).
    // Demo 2.1 draw-queue dump (tools/accuracy/parity/orig_draw.py, 16x24 picture at 450,720): PowerUp on = scale 2.0, anchor
    // (8, 24); off = scale 1.0; same anchor and flip as ours (E:/mvr_tmp/b65/gh11).
    const float big = ce.spec().powerUp != 0 ? 2.0f : 1.0f;
    const float w = static_cast<float>(im.width) * big, h = static_cast<float>(im.height) * big * ce.squashScale();
    const WorldDst dst = worldDst(ce.x() - w * 0.5f, ce.y() - h + ce.spec().pictureDrop * big, w, h, cx, cy);
    if (dst.ix + dst.iw < 0 || dst.ix > screenLayout().worldW || dst.iy > screenLayout().worldH || dst.iy + dst.ih < 0) return true;
    SDL_Rect src{0, 0, im.width, im.height};
    if (SDL_Texture* sharp = sharpPicture(im, src)) tex = sharp;
    if (ce.frozen()) SDL_SetTextureColorMod(tex, 150, 200, 255);
    if (ce.flashing()) SDL_SetTextureAlphaMod(tex, 110);
    // The placed flip (FlipH / FlipV): the picture fills the box, so mirroring it in place keeps the box.
    drawTextureEx(renderer_, tex, &src, dst, ce.rotation(),
                  (ce.flipX() != ce.artFlipH() ? SDL_FLIP_HORIZONTAL : 0) | (ce.flipY() != ce.artFlipV() ? SDL_FLIP_VERTICAL : 0));
    if (ce.frozen()) SDL_SetTextureColorMod(tex, 255, 255, 255);
    if (ce.flashing()) SDL_SetTextureAlphaMod(tex, 255);
    return true;
}

bool LevelViewer::drawCustomIcon(const std::string& templateId, SDL_Rect box) {
    const auto it = level_.raw.find("CustomEnemyTemplate");
    if (it == level_.raw.end()) return false;
    const nlohmann::json* tpl = findCustomTemplate(&*it, templateId);
    if (!tpl) return false;
    const CustomEnemy ce(0.0f, 0.0f, resolveCustomTemplate(*tpl), std::make_shared<const nlohmann::json>(*it));
    const std::string id = ce.currentPictureId();
    if (id.empty()) return false;
    Batch2State& b = b2_;
    size_t idx = b.imageIndex(id);
    if (idx == b.images.size()) {  // a picture drawn since the stage was set up
        const auto tx = level_.raw.find("Texture");
        if (tx == level_.raw.end() || !tx->is_array()) return false;
        for (SDL_Texture* old : b.artTextures)
            if (old) SDL_DestroyTexture(old);
        b.setImages(loadPixelArtImages(*tx));
        idx = b.imageIndex(id);
        if (idx == b.images.size()) return false;
    }
    SDL_Texture* tex = artTexture(renderer_, b, idx);
    if (!tex) return false;
    const PixelArtImage& im = b.images[idx];
    const float scale = std::min(1.0f, std::min(box.w / static_cast<float>(im.width), box.h / static_cast<float>(im.height)));
    const int w = std::max(1, static_cast<int>(im.width * scale)), h = std::max(1, static_cast<int>(im.height * scale));
    SDL_Rect src{0, 0, im.width, im.height};
    const SDL_Rect dst{box.x + (box.w - w) / 2, box.y + (box.h - h) / 2, w, h};
    if (SDL_Texture* sharp = sharpPicture(im, src)) tex = sharp;
    drawTexture(renderer_, tex, &src, &dst);
    return true;
}

bool LevelViewer::drawPixelArtById(const std::string& id, float x, float y, int cx, int cy, bool flipH, double angle, float scaleX, float scaleY) {
    if (id.empty()) return false;
    Batch2State& b = b2_;
    const size_t idx = b.imageIndex(id);
    if (idx == b.images.size()) return false;
    SDL_Texture* tex = artTexture(renderer_, b, idx);
    if (!tex) return false;
    const PixelArtImage& im = b.images[idx];
    const float w = im.width * scaleX, h = im.height * scaleY;
    const WorldDst dst = worldDst(x - w * 0.5f, y - h, w, h, cx, cy);
    if (dst.ix + dst.iw < 0 || dst.ix > screenLayout().worldW || dst.iy > screenLayout().worldH || dst.iy + dst.ih < 0) return true;
    SDL_Rect src{0, 0, im.width, im.height};
    drawTextureEx(renderer_, tex, &src, dst, angle, flipH ? SDL_FLIP_HORIZONTAL : 0);
    return true;
}

void LevelViewer::drawBatch2Front(int cx, int cy) {
    if (hideObjects_) return;
    { MVR_PROF(20, "pixelartF"); drawPixelArt(cx, cy, DrawPass::Front); }
    drawGizmoArt(cx, cy, DrawPass::Front);
    // The original's own words when she has none (Princess.h).
    if (const int t = b2_.wordTicks(); t >= 0) {
        std::string who = character();
        if (who == "YellowToad") who = "TOAD";
        for (char& c : who) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        const auto say = [&](const rescuewords::Line& l) {
            if (t < l.tick) return;
            std::string text = l.text;
            if (const size_t at = text.find("{NAME}"); at != std::string::npos) text.replace(at, 6, who);
            gridFont().draw(renderer_, *textures_, text, screenLayout().worldW - rescuewords::kPage + l.x, rescuewords::kTop + l.y, 0xFFFFFFFF,
                            BitmapFont::Align::Left, BitmapFont::Style::Outline);
        };
        if (b2_.rescueReal) for (const auto& l : rescuewords::kReal) say(l);
        else for (const auto& l : rescuewords::kToad) say(l);
    }
    // The princess's thanks.
    if (b2_.seq == Batch2State::Seq::Rescue && !b2_.thanks.empty()) {
        if (!speechFontTried_) {
            speechFontTried_ = true;
            try { speechFont_ = BitmapFont::load((std::filesystem::path(dataDir_) / "Resources" / "Sprite").string(), true); } catch (...) {}
        }
        if (speechFont_.loaded()) {
            std::string text;  // "\n" in the file is a literal backslash-n (game/ui/LevelText.h); wrapped to the screen
            for (const std::string& l : wrapLevelText(speechFont_, unescapeLevelText(b2_.thanks), screenLayout().worldW - 32))
                text += (text.empty() ? "" : "\n") + l;
            drawLevelMessage(&b2_.thanks, unescapeLevelText(b2_.thanks), -1, -1, false, DialogueView::Kind::Princess, "Princess", false);  // the shared message box (no tail)
            (void)text;
        }
    }
}

void LevelViewer::drawBatch2(int cx, int cy) {
    Batch2State& b = b2_;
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

    // Background pictures (not IsFront) are drawn with the backdrop, before the tiles: LevelViewer::render.

    // Bill Blasters (1018): dynamic tile stacks (#54).
    if (SDL_Texture* tiles = tileLookup_.image.empty() ? nullptr : textures_->get(tileLookup_.image)) {
        for (const BillBlaster& bb : band(b.blasters, ObjBand::Low)) {
            if (bb.fallen()) continue;
            for (int i = 0; i < bb.length(); ++i) {
                int tid = BillBlaster::tileId(i, bb.better());
                if (bb.better() && !spriteHasPixels(tiles, (tid % 16) * T, (tid / 16) * T, T, T)) tid = BillBlaster::tileId(i);  // no red one here
                SDL_Rect src{(tid % 16) * T, (tid / 16) * T, T, T};
                const WorldDst dst = worldDst(bb.left(), bb.top() + i * T, static_cast<float>(T), static_cast<float>(T), cx, cy);
                if (dst.ix + dst.iw < 0 || dst.ix > screenLayout().worldW || dst.iy > screenLayout().worldH || dst.iy + dst.ih < 0) continue;
                drawTexture(renderer_, tiles, &src, dst);
            }
        }
    }

    // MapObject.sprite things.
    for (const BossBridge& br : band(b.bridges, ObjBand::Low)) {
        for (int i = 0; i < br.length(); ++i) sprite("MapObject", BossBridge::kTileFrame, br.x() + i * 16.0f, br.y());
        if (br.chain()) sprite("MapObject", BossBridge::kChainFrame, br.chainX(), br.chainY());
        for (const BossBridge::Piece& p : br.pieces()) sprite("MapObject", p.frame, p.x, p.y);
    }
    for (const BossBridgeAxe& a : band(b.axes, ObjBand::Low))
        if (!a.used) {
            // The big axe only from the style's own sheet (a style without one keeps its small axe).
            bool big = a.big(player_.classicPack());
            if (big) {
                const SpriteSheet* own = objectSheet("MapObject");
                SDL_Texture* ownTex = own ? themedTexture("MapObject", own) : nullptr;
                const size_t bigAt = static_cast<size_t>(BossBridgeAxe::kBigFrame);
                big = ownTex && own->frames.size() > bigAt + 2 &&
                      spriteHasPixels(ownTex, own->frames[bigAt].x, own->frames[bigAt].y, own->frames[bigAt].w, own->frames[bigAt].h);
            }
            sprite("MapObject", a.frame(tick_, big), a.x, a.y);
        }
    for (const Princess& p : band(b.princesses, ObjBand::Low)) { const auto lerpHere = lerpScope(b.princesses, p); sprite("MapObject", p.frame(), p.x, p.y, p.facesLeft(player_.x())); }
    for (const Spring& s : band(b.springs, ObjBand::Low)) { const auto lerpHere = lerpScope(b.springs, s); sprite("MapObject", s.frame(), s.x(), s.y()); }
    // Goal Posts: three priorities, drawn by render through drawGoalPosts.

    // A style's own E_<Name> sheet animation first (EnemySpriteVersion 2; the SM64 style's 64 models), else the
    // Enemy.sprite frame below (ours: these classes drew only Enemy.sprite frames before).
    auto enemyAnim = [&](int type, const char* anim, float x, float y, bool fx = false) {
        const ESheet* es = enemySheet(type);
        const SpriteAnimation* a = es ? es->sheet.animation(anim) : nullptr;
        if (!a || a->frames.empty()) return false;
        const uint64_t delay = a->delay > 0 ? static_cast<uint64_t>(a->delay) : 6, n = a->frames.size();
        drawFrame(&es->sheet, es->tex, a->frames[static_cast<size_t>((tick_ % (n * delay)) / delay)], x, y, cx, cy, fx);
        return true;
    };

    // Enemy.sprite things.
    for (const ChainChomp& c : band(b.chomps, ObjBand::Enemy)) { const auto lerpHere = lerpScope(b.chomps, c);
        if (c.gone()) continue;
        if (c.chained()) {
            if (!enemyAnim(3021, "Stake", c.stakeX(), c.stakeY())) sprite("Enemy", 0x44, c.stakeX(), c.stakeY());  // the stake
            for (int i = ChainChomp::kLinks - 1; i >= 0; --i)
                if (!enemyAnim(3021, "Chain", c.links()[i].x, c.links()[i].y + 4)) sprite("Enemy", 0x43, c.links()[i].x, c.links()[i].y + 4);
        }
        if (!enemyAnim(3021, c.dying() ? "Die" : "Idle", c.x(), c.y(), c.flipX())) sprite("Enemy", c.frame(), c.x(), c.y(), c.flipX(), c.dying());
    }
    for (const Bowser& w : band(b.bowsers, ObjBand::Enemy)) { const auto lerpHere = lerpScope(b.bowsers, w);
        if (w.gone()) continue;
        if (w.flash() > 0 && (w.flash() & 2)) continue;  // blinks while hurt (placed by eye)
        // The style's own E_Bowser sheet first (EnemySpriteVersion 2, like every other E_<Name> enemy): Idle / AimFire while alive,
        // Die or the DieXxx of the enemy he was dressed as once, after the last hit. Its picture is the HD one, which the shared
        // Enemy.sprite frame numbers do not fit (NSMBU / NSMBWii: Enemy.sprite is the 1x 8-bit sheet, so Bowser drew as a jumble
        // of pieces and loose shells). Ours; the Enemy.sprite frame stays for styles without an E_Bowser.
        if (const ESheet* es = enemySheet(3008)) {
            const bool dying = w.state() == Bowser::State::Dying;
            const char* anim = "Idle";
            if (dying) {
                switch (w.realType()) {
                    case 1: anim = "DieGoomba"; break;
                    case 2: anim = "DieKoopa"; break;
                    default: anim = "Die"; break;
                }
            } else if (w.breathing()) anim = "AimFire";
            const SpriteAnimation* a = es->sheet.animation(anim);
            if (dying && (!a || a->frames.empty())) a = es->sheet.animation("Die");
            if (!a || a->frames.empty()) a = es->sheet.animation("Idle");
            if (a && !a->frames.empty()) {
                const uint64_t delay = a->delay > 0 ? static_cast<uint64_t>(a->delay) : 6, n = a->frames.size();
                const uint64_t at = dying ? static_cast<uint64_t>(w.deadAge()) / delay : (static_cast<uint64_t>(w.age()) % (n * delay)) / delay;
                blit(&es->sheet, es->tex, a->frames[static_cast<size_t>(std::min<uint64_t>(at, n - 1))], w.x(), w.y(), w.facing() < 0, w.flipY());
                continue;
            }
        }
        sprite("Enemy", w.frame(), w.x(), w.y(), w.facing() < 0, w.flipY());  // art faces right (see Enemy::flipX)
    }

    // Bullet.sprite things: flames, the hammer in Bowser's hand (projectiles, 70).
    if (const SpriteSheet* bullets = inBand(ObjBand::High) ? objectSheet("Bullet") : nullptr) {
        SDL_Texture* btex = textures_->get(bullets->image);
        // Drawn as in the sheet when it flies right, mirrored to the left (BowserFire::vfunction48, the object's facing [C]).
        for (const BowserFire& f : b.flames) { const auto lerpHere = lerpScope(b.flames, f); blit(bullets, btex, f.frame(), f.x(), f.y(), f.dir() < 0, false); }
        for (const Bowser& w : b.bowsers)
            if (const auto lerpHere = lerpScope(b.bowsers, w); !w.gone() && w.holdingHammer()) blit(bullets, btex, 6, w.handX(), w.handY(), false, false);
    }
}

// Goal Post 6029, Demo 2.1 draw FUN_004ea2f0 [C]: left post (MapObject 77 x 9 + cap 76, x - 16) at 0x20 = 32 (behind the main tiles,
// 33, so behind Mario), right post (79 x 9 + cap 78, x + 16) at 0x47 = 71 (the pipes' priority: over Mario 67), the bar (80) at
// 0x2f = 47 (the items') and only while the post is not hit (state 0). 7.8 GoalPost::vfunction48 has the same split (0x1b / 0x3a /
// 0x29 against Mario 0x28). Mario runs between the posts: behind the right one, in front of the left one.
void LevelViewer::drawGoalPosts(int cx, int cy, int part) {
    for (const GoalPost& g : b2_.goalPosts) {
        auto sprite = [&](int fi, float x, float y) {
            const SpriteSheet* sh = nullptr;
            SDL_Texture* tex = nullptr;
            if (sheetWithFrame("MapObject", fi, sh, tex)) drawFrame(sh, tex, fi, x, y, cx, cy);
        };
        if (part == 1) {
            // Between its last two ticks at this frame's alpha (smooth at any frame rate, with the interpolated camera).
            if (!g.hit()) sprite(80, g.x(), g.y() + (playing_ ? g.drawOffset(alpha_) : g.offset()));
            continue;
        }
        const float px = part == 0 ? g.x() - 16 : g.x() + 16;
        for (int i = 0; i < 9; ++i) sprite(part == 0 ? 77 : 79, px, g.y() - 16.0f * i);
        sprite(part == 0 ? 76 : 78, px, g.y() - GoalPost::kHeight);
    }
}

}  // namespace mvr
