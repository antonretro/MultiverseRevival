#include "game/objects/PipePlant.h"
#include "game/editor/LevelBot.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <queue>
#include <unordered_map>
#include "engine/assets/AbilityFlag.h"
#include "game/player/PowerUp.h"
#include "game/states/LevelViewer.h"

namespace mvr {

namespace {
constexpr int T = Level::kTileSize;
constexpr float kInf = 1e30f;
constexpr int kVariantCount = 8;
// Cell bits of the bot's map.
constexpr uint8_t kBlock = 1, kHold = 2, kHurt = 4, kVine = 8;
// Mario's box for the map (Player kHalfWidth 6; 16 / 32 px tall) [C Player].
constexpr float kHalfW = 6.0f;
// Physics the jump arcs are simulated with (game/physics/Physics.h, all [C] there): rise gravity 0.375 x 0.33 while Jump is held
// (27 ticks at most), the speed halves on release, then 0.33 a tick down to 4; a jump starts 0.25 faster per speed tier (> 1, > 1.5).
constexpr float kRiseG = 0.375f * 0.33f, kFallG = 0.33f, kMaxFall = 4.0f, kRunAccel = 0.075f;
constexpr int kHoldMax = 27;

float jumpBase(const std::string& character) {
    if (character == "Luigi") return -4.5f;
    if (character == "Toad" || character == "YellowToad") return -3.5f;
    return -4.0f;
}

// One list per enemy kind, read the same way: whatever the class has (x() / x, halfWidth() / width(), height(), alive() / active,
// harmful(), stompable(), vx()). A class without a position is left out.
template <class E>
void addThreats(std::vector<LevelBot::Threat>& out, const std::vector<E>& list, const char* name, bool stompable, bool shot = false) {
    for (const E& e : list) {
        if constexpr (requires { e.gone(); }) { if (e.gone()) continue; }
        if constexpr (requires { e.alive(); }) { if (!e.alive()) continue; }
        else if constexpr (requires { e.active(); }) { if (!e.active()) continue; }
        else if constexpr (requires { e.active; }) { if (!e.active) continue; }
        if constexpr (requires { e.harmful(); }) { if (!e.harmful()) continue; }
        LevelBot::Threat t;
        t.name = name;
        if constexpr (requires { e.x(); e.y(); }) { t.x = e.x(); t.y = e.y(); }
        else if constexpr (requires { e.x; e.y; }) { t.x = e.x; t.y = e.y; }
        else continue;
        if constexpr (requires { e.halfWidth(); }) t.hw = e.halfWidth();
        else if constexpr (requires { e.width(); }) t.hw = e.width() * 0.5f;
        if constexpr (requires { e.height(); }) t.h = e.height();
        if constexpr (requires { e.vx(); }) t.vx = e.vx();
        else if constexpr (requires { e.vx; }) t.vx = e.vx;
        if constexpr (requires { e.stompable(); }) t.stompable = e.stompable() && stompable;
        else t.stompable = stompable;
        t.shot = shot;
        if (shot) t.stompable = false;
        out.push_back(t);
    }
}

bool isGoalType(int type) { return type == 6001 || type == 6029 || type == 6028 || type == 6006; }

int stageIndexOf(const std::string& name, int from) {
    if (name.empty()) return -1;
    if (LevelViewer::isMainStageName(name)) return 0;
    for (int s = 1; s < LevelViewer::kStageCount; ++s)
        if (name == LevelViewer::stageName(s)) return s;
    (void)from;
    return -1;
}

// One stage's raw JSON as the bot can read it (the open one, the main stage kept aside, or a stored sub-stage).
const nlohmann::json* stageJson(LevelViewer& v, int s) {
    if (s == v.stage()) return &v.level().raw;
    if (s == 0) return &v.mainStageView().raw;
    const nlohmann::json& subs = v.subStagesView();
    if (!subs.is_array()) return nullptr;
    for (const auto& j : subs)
        if (j.is_object() && j.value("Name", std::string()) == LevelViewer::stageName(s)) return &j;
    return nullptr;
}

struct StageExit { int dest; bool back; };  // back = a return pipe (goes to the stage it was entered from)
void stageExits(const nlohmann::json& j, int self, std::vector<StageExit>& out, bool& goal) {
    goal = false;
    auto each = [&](const char* list, const std::function<void(const nlohmann::json&)>& f) {
        if (auto it = j.find(list); it != j.end() && it->is_array())
            for (const auto& o : *it) if (o.is_object()) f(o);
    };
    each("EventObject", [&](const nlohmann::json& o) {
        const int type = o.value("Type", 0);
        if (isGoalType(type)) goal = true;
        if (type == 6056) {
            if (o.value("IsEndOfStage", false)) goal = true;
            const int d = stageIndexOf(o.value("StageName", std::string()), self);
            if (d >= 0 && d != self) out.push_back({d, false});
        }
        if (type == 6023) {
            if (o.value("IsEndOfStage", false)) goal = true;
            const int d = stageIndexOf(o.value("StageName", std::string()), self);
            if (d >= 0 && d != self) out.push_back({d, false});
        }
    });
    each("MapObject", [&](const nlohmann::json& o) {
        if (o.value("Type", 0) != 1001 && o.value("Type", 0) != 1009) return;  // upright and side pipes
        const std::string name = o.value("StageName", std::string());
        if (o.value("PipeType", 0) == 5) goal = true;  // an End pipe
        const int d = stageIndexOf(name, self);
        if (d >= 0 && d != self) out.push_back({d, false});
        else if (name.empty() && (o.value("PipeType", 0) == 1 || o.value("PipeType", 0) == 4)) out.push_back({-1, true});
    });
}
}  // namespace

// ================================================================ what the bot reads

std::vector<LevelBot::Threat> LevelBot::threats(const LevelViewer& v) {
    std::vector<Threat> out;
    for (const Enemy& e : v.enemies()) {
        if (!e.active() || e.state() == Enemy::State::Gone || e.state() == Enemy::State::KnockedAway || e.state() == Enemy::State::Squashed) continue;
        if (!e.harmful()) continue;
        if (e.state() == Enemy::State::Shell) continue;  // a still shell: harmless to touch from the side (it is kicked)
        Threat t;
        static const char* names[] = {"Goomba", "Koopa", "Red Koopa", "Buzzy Beetle", "Spiny", "Piranha Plant", "Bullet Bill", "Spike Top"};
        const size_t k = static_cast<size_t>(e.kind());
        t.name = k < 8 ? names[k] : "enemy";
        t.x = e.x(); t.y = e.y(); t.hw = e.halfWidth(); t.h = e.height(); t.vx = e.vx();
        t.stompable = e.stompable() && e.kind() != Enemy::Kind::Piranha;
        out.push_back(t);
    }
    for (const CustomEnemy& ce : v.batch3().customEnemies) {
        if (!ce.alive() || !ce.spec().canHurtPlayer || ce.frozen() || ce.paralyzed()) continue;
        Threat t;
        t.name = "Custom Enemy";
        t.x = ce.x(); t.y = ce.y(); t.hw = ce.halfWidth(); t.h = ce.height(); t.vx = ce.vx();
        if (ce.spec().jumpStyle != JumpStyle::None && ce.spec().gravity > 0.01f) {  // a hopper: its whole hop counts
            const float hop = std::min(64.0f, ce.spec().jumpSpeed * ce.spec().jumpSpeed / (2.0f * ce.spec().gravity));
            if (std::fabs(ce.vy()) > 0.01f) t.y += std::min(hop, 12.0f);  // in the air: its feet go back down
            t.h += hop;
        }
        t.stompable = ce.spec().onStomp != StompAction::HurtAttacker;
        out.push_back(t);
        // a fireball shooter: its next shots, from its weapon timer (CustomEnemy::weaponLogic: every Interval s, 0 = 30 ticks)
        if (ce.spec().weapon == Weapon::FireBall) {
            const int period = ce.spec().weaponInterval > 0 ? ce.spec().weaponInterval * 60 : 30;
            const bool facesMario = ce.spec().behavior != Behavior::Walk;
            const int dir = facesMario ? (v.playerX() < ce.x() ? -1 : 1) : (ce.faceLeft() ? -1 : 1);
            for (int n = 0, d = std::max(1, period - ce.weaponTimer()); n < 3 && d < 90; ++n, d += period) {
                Threat s;
                s.name = "fireball";
                s.x = ce.x() + dir * ce.halfWidth() + ce.vx() * d;
                s.y = ce.y() + 2.0f; s.hw = 5.0f; s.h = 34.0f; s.vx = 4.0f * dir;  // it drops to the floor, then bounces ~20 px
                s.stompable = false; s.shot = true; s.delay = d;
                out.push_back(s);
            }
        }
    }
    const Batch1State& b1 = v.batch1();
    addThreats(out, b1.dryBones, "Dry Bones", true);
    for (const DryBone& d : b1.dryBones)  // a pile gets up again (245 ticks): near the end it counts as a Dry Bones that cannot be stomped
        if ((d.state() == DryBone::State::Pile && d.timer() > DryBone::kShakeFrom - 60) || d.state() == DryBone::State::Rebuild) {
            LevelBot::Threat t;
            t.name = "Dry Bones";
            t.x = d.x(); t.y = d.y(); t.hw = 8.0f; t.h = 24.0f; t.stompable = false;
            out.push_back(t);
        }
    addThreats(out, b1.hammerBros, "Hammer Bro", true);
    addThreats(out, b1.hammers, "hammer", false, true);
    addThreats(out, b1.spinySpikes, "spike", false, true);
    addThreats(out, b1.fireBros, "Fire Bro", true);
    for (const Fireball& f : b1.fireBalls) {  // the Fire Bros' / Custom Enemies' fireballs: y is the centre, they bounce a little
        if (!f.alive()) continue;
        Threat t;
        t.name = "fireball";
        // hit box x-4..x+4, y-8..y (LevelViewerBatch1); it bounces about 20 px off the floor, so the whole bounce counts
        t.x = f.x(); t.y = f.y() + 10.0f; t.hw = 5.0f; t.h = 38.0f; t.vx = f.vx();
        t.stompable = false; t.shot = true;
        out.push_back(t);
    }
    addThreats(out, b1.boomerangBros, "Boomerang Bro", true);
    addThreats(out, b1.boomerangs, "boomerang", false, true);
    addThreats(out, b1.sledgeBros, "Sledge Bro", true);
    addThreats(out, b1.heavyBros, "Heavy Bro", true);
    addThreats(out, b1.bloopers, "Blooper", false);
    addThreats(out, b1.cheepCheeps, "Cheep Cheep", true);
    addThreats(out, b1.lakitus, "Lakitu", true);
    addThreats(out, b1.podoboos, "Podoboo", false, true);
    addThreats(out, b1.thwomps, "Thwomp", false);
    const Batch2State& b2 = v.batch2();
    addThreats(out, b2.bowsers, "Bowser", false);
    addThreats(out, b2.flames, "fire breath", false, true);
    addThreats(out, b2.chomps, "Chain Chomp", false);
    const Batch3State& b3 = v.batch3();
    addThreats(out, b3.wigglers, "Wiggler", true);
    addThreats(out, b3.bobombs, "Bob-omb", true);
    addThreats(out, b3.bowserJrs, "Bowser Jr.", true);
    addThreats(out, b3.boomBooms, "Boom Boom", true);
    addThreats(out, b3.dryBowsers, "Dry Bowser", false);
    addThreats(out, b3.dryFlames, "fire breath", false, true);
    addThreats(out, b3.boos, "Boo", false);
    addThreats(out, b3.stretches, "Stretch", false);
    for (const EerieEnemy& e : b3.eeries) {  // ghosts: fly straight or in a wave (45 px up and down), cannot be stomped
        Threat t;
        t.name = "Eerie";
        const bool wave = e.moveType() != 0;
        t.x = e.x(); t.hw = 9.0f;
        t.y = e.y() + (wave ? 18.0f : 9.0f); t.h = wave ? 36.0f : 18.0f;  // y is the centre of a 16 px box (ghostTouch)
        t.vx = (e.facingRight() ? 1.0f : -1.0f) * (wave ? EerieEnemy::kWaveSpeed : EerieEnemy::kStraightSpeed);
        t.stompable = false;
        out.push_back(t);
    }
    addThreats(out, b3.montyMoles, "Monty Mole", true);
    addThreats(out, b3.rockyWrenches, "Rocky Wrench", true);
    addThreats(out, b3.magikoopas, "Magikoopa", true);
    addThreats(out, b3.fishBones, "Fish Bone", false);
    addThreats(out, b3.rexes, "Rex", true);
    addThreats(out, b3.chucks, "Chargin' Chuck", true);
    addThreats(out, b3.rugbyBalls, "football", false, true);
    addThreats(out, b3.boulders, "boulder", false);
    addThreats(out, b3.pokeys, "Pokey", false);
    for (const VariantEnemy& e : b3.variants) {  // Goombrat / Goombud walk; the Aggressive / Jumping Piranhas rise out of a pipe
        if (e.gone() || e.stomped()) continue;
        Threat t;
        if (e.isPiranha()) {
            if (e.rise() <= 0.5f) continue;  // down in its pipe
            t.name = "Piranha Plant";
            t.y = e.y;  // while it is out at all, its whole reach over the pipe counts (it is still rising or about to sink)
            t.h = VariantEnemy::kPipeHeight + 2.0f;
            t.hw = 9.0f;
            t.stompable = false;
        } else {
            t.name = e.type == 3074 ? "Goombud" : "Goombrat";
            t.y = e.y;
            t.h = e.boxHeight();
            t.vx = e.walking() ? (e.faceLeft() ? -VariantEnemy::kWalkSpeed : VariantEnemy::kWalkSpeed) : 0.0f;
        }
        t.x = e.x;
        if (!e.isPiranha()) t.hw = e.halfWidth();
        out.push_back(t);
    }
    addThreats(out, b3.banzaiBills, "Banzai Bill", true);
    return out;
}

bool LevelBot::tileHurts(const LevelViewer& v, int tx, int ty) {
    const int id = v.level().tileAt(tx, ty);
    if (id == 66 || id == 136) return true;  // spike, death block (the ids deathCause always named)
    const float cx = tx * T + T * 0.5f, cy = ty * T + T * 0.5f;
    for (const WaterRect& r : v.batch2().hurt) if (r.contains(cx, cy)) return true;
    for (const WaterRect& r : v.batch2().lava) if (r.contains(cx, cy)) return true;
    return false;
}

std::vector<LevelBot::Mark> LevelBot::marks(LevelViewer& v) {
    std::vector<Mark> out;
    const auto& raw = v.level().raw;
    if (auto it = raw.find("EventObject"); it != raw.end() && it->is_array())
        for (const auto& o : *it) {
            if (!o.is_object()) continue;
            const int type = o.value("Type", 0);
            const float x = static_cast<float>(o.value("X", 0.0)), y = static_cast<float>(o.value("Y", 0.0));
            if (isGoalType(type)) out.push_back({x, y - 8, 'G'});
            else if (type == 6056) out.push_back({x, y < 32 ? 8.0f : y - 8, o.value("StageName", std::string()).empty() ? 'b' : 'B'});
            else if (type == 6019) out.push_back({x, y - 8, 'V'});
            else if (type == 6023) out.push_back({x, y - 8, 'D'});
            else if (type == 6003) out.push_back({x, y, 'L'});
        }
    if (auto it = raw.find("MapObject"); it != raw.end() && it->is_array())
        for (const auto& o : *it)
            if (o.is_object() && (o.value("Type", 0) == 1001 || o.value("Type", 0) == 1009) && (o.contains("StageName") || o.contains("PipeType")))
                out.push_back({o.value("X", 0) * 16.0f + 8, o.value("Y", 0) * 16.0f + 8, 'P'});
    for (const StageGizmo& g : v.batch3().gizmos)
        if (g.active && g.type == 6065) out.push_back({g.left() + 4, g.top() + 4, 'C'});
    for (const Threat& t : threats(v))
        if (t.delay == 0) out.push_back({t.x, t.y - 8, t.stompable ? 'e' : 'X'});
    return out;
}

// ================================================================ the stage map

void LevelBot::begin(const BotSettings& s, int attempt) {
    static const Variant kVariants[kVariantCount] = {{16, 2, true, 0}, {26, 2, true, -3}, {34, 3, true, 3}, {20, 3, false, -6},
                                                     {30, 2, true, 6}, {38, 3, true, 0}, {12, 2, true, -2}, {24, 3, true, 8}};
    *this = LevelBot();
    set_ = s;
    attempt_ = attempt;
    var_ = kVariants[(attempt + s.skill * 2) % kVariantCount];
    if (s.skill == 0) var_.lookahead = 1;       // Rookie: sees one tile ahead, so it reacts late
    else if (s.skill == 2) var_.lookahead = 3;  // Expert: three tiles
    var_.jumpEnemies = var_.jumpEnemies && s.stomp;
    rng_ = 777u + static_cast<uint32_t>(attempt) * 101u;
}

bool LevelBot::blocks(int x, int y) const {
    if (x < 0 || x >= w_) return true;
    if (y < 0 || y >= h_) return false;
    return (cell_[static_cast<size_t>(y) * w_ + x] & kBlock) != 0;
}

bool LevelBot::holds(int x, int y) const {
    if (x < 0 || x >= w_ || y < 0 || y >= h_) return false;
    return (cell_[static_cast<size_t>(y) * w_ + x] & kHold) != 0;
}

bool LevelBot::canStand(int x, int y, bool big) const {
    if (x < 0 || x >= w_ || y < 0 || y + 1 >= h_) return false;
    if (blocks(x, y) || (big && blocks(x, y - 1))) return false;
    if (!holds(x, y + 1)) return false;
    if (cell_[static_cast<size_t>(y + 1) * w_ + x] & kHurt) return false;
    if (cell_[static_cast<size_t>(y) * w_ + x] & kHurt) return false;
    return true;
}

// Every tile as the bot sees it right now: solid / semi-solid / slope from the engine's own collision, the crates (solid boxes
// Mario can stand on), vines, spikes and lava. Nothing that moves by itself (lifts, Custom Enemy tops).
void LevelBot::rasterize(LevelViewer& v, std::vector<uint8_t>& out) const {
    const int w = v.level().widthTiles, h = v.level().heightTiles;
    out.assign(static_cast<size_t>(w) * h, 0);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const TileCollision c = v.beatCollision(x, y);
            uint8_t b = 0;
            if (c == TileCollision::Solid) b = kBlock | kHold;
            else if (c == TileCollision::SemiSolid) b = kHold;
            else if (c != TileCollision::None && c != TileCollision::Hidden) b = kHold;  // slopes: a surface to stand on
            if (tileHurts(v, x, y)) b |= kHurt;
            out[static_cast<size_t>(y) * w + x] = b;
        }
    auto box = [&](float l, float t, float r, float bt, uint8_t bits) {
        const int x0 = std::max(0, static_cast<int>(std::floor((l + 1) / T))), x1 = std::min(w - 1, static_cast<int>(std::floor((r - 1) / T)));
        const int y0 = std::max(0, static_cast<int>(std::floor((t + 1) / T))), y1 = std::min(h - 1, static_cast<int>(std::floor((bt - 1) / T)));
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) out[static_cast<size_t>(y) * w + x] |= bits;
    };
    for (const StageGizmo& g : v.batch3().gizmos)
        if (g.active && g.type == 6065) box(g.left(), g.top(), g.right(), g.bottom(), kBlock | kHold);
    // (lifts and Custom Enemies with a top move: they are left out of the map, so it is not rebuilt as they go; standing on one,
    // think() steers from where Mario is)
    for (const VineLadder& vl : v.batch1().vines) {
        const int x = static_cast<int>(std::floor(vl.x() / T));
        const int y0 = std::max(0, static_cast<int>(std::floor(vl.top() / T))), y1 = std::min(h - 1, static_cast<int>(std::floor((vl.y() - 1) / T)));
        if (x >= 0 && x < w)
            for (int y = y0; y <= y1; ++y) out[static_cast<size_t>(y) * w + x] |= kVine;
    }
}

// A jump (vy0 < 0) or a walk off a ledge (vy0 = 0) from feet (x0, feet0), at horizontal speed vx, Jump held `hold` ticks. True
// with the place it lands (a node index, or -2 = out of the bottom of the stage, landX = where); false = it hit something that
// hurts or never landed.
bool LevelBot::simulate(float x0, float feet0, float vx, float vy0, int hold, int dir, bool big, int& landNode, float& landX, int& ticks) const {
    (void)dir;
    ++sims_;
    const float hgt = big ? 30.0f : 15.0f;
    float x = x0, y = feet0, vy = vy0;
    bool rising = vy0 < 0;
    int held = 0;
    auto hitBox = [&](float l, float t, float r, float b, bool solidOnly) {
        const int cx0 = static_cast<int>(std::floor(l / T)), cx1 = static_cast<int>(std::floor((r - 0.01f) / T));
        const int cy0 = static_cast<int>(std::floor(t / T)), cy1 = static_cast<int>(std::floor((b - 0.01f) / T));
        for (int cy = cy0; cy <= cy1; ++cy)
            for (int cx = cx0; cx <= cx1; ++cx) {
                if (blocks(cx, cy)) return 1;
                if (!solidOnly && cx >= 0 && cy >= 0 && cx < w_ && cy < h_ && (cell_[static_cast<size_t>(cy) * w_ + cx] & kHurt)) return 2;
            }
        return 0;
    };
    for (ticks = 1; ticks < 150; ++ticks) {
        if (rising) {
            if (held < hold && held < kHoldMax) { vy += kRiseG; ++held; }
            else { vy *= 0.5f; rising = false; }
            if (vy >= 0) rising = false;
        } else vy = std::min(vy + kFallG, kMaxFall);
        // across
        const float nx = x + vx;
        if (hitBox(nx - kHalfW, y - hgt, nx + kHalfW, y, true)) {
            // against a wall: stopped, but Left / Right is still held, so it goes on over the top once it clears it
            if (vx != 0.0f) vx = (vx > 0 ? 1.0f : -1.0f) * std::min(std::fabs(vx), 0.6f);
        } else x = nx;
        // up / down
        const float ny = y + vy;
        if (vy < 0) {
            if (hitBox(x - kHalfW, ny - hgt, x + kHalfW, ny - hgt + 1, true)) { vy = 0; rising = false; }
            else y = ny;
        } else {
            const int r0 = static_cast<int>(std::floor(y / T)), r1 = static_cast<int>(std::floor(ny / T));
            bool landed = false;
            for (int r = r0 + (std::fmod(y, static_cast<float>(T)) == 0.0f ? 1 : 1); r <= r1 && !landed; ++r) {
                if (r * T < y - 0.01f) continue;
                const int cx0 = static_cast<int>(std::floor((x - kHalfW) / T)), cx1 = static_cast<int>(std::floor((x + kHalfW - 0.01f) / T));
                for (int cx = cx0; cx <= cx1; ++cx)
                    if (holds(cx, r) && !blocks(cx, r - 1)) { landed = true; y = static_cast<float>(r * T); break; }
            }
            if (landed) {
                landNode = nodeAt(x, y, true);
                landX = x;
                return landNode >= 0;
            }
            y = ny;
        }
        if (const int hh = hitBox(x - kHalfW + 2, y - hgt + 2, x + kHalfW - 2, y - 1, false); hh == 2) return false;
        if (y - hgt > h_ * T + 8) { landNode = -2; landX = x; return true; }
    }
    return false;
}

int LevelBot::nodeAt(float x, float y, bool onGround) const {
    if (w_ <= 0) return -1;
    const int tx = static_cast<int>(std::floor(x / T)), ty = static_cast<int>(std::floor((y - 1) / T));
    if (ty < 0 || ty >= h_) return -1;
    auto ok = [&](int cx) { return cx >= 0 && cx < w_ && stand_[static_cast<size_t>(ty) * w_ + cx] != 0; };
    if (ok(tx)) return ty * w_ + tx;
    if (!onGround) return -1;
    // over an edge: the box (12 px) still rests on the cell beside
    const float fx = x - tx * T;
    if (fx < kHalfW + 1 && ok(tx - 1)) return ty * w_ + tx - 1;
    if (fx > T - kHalfW - 1 && ok(tx + 1)) return ty * w_ + tx + 1;
    return -1;
}

uint64_t LevelBot::hashCells(const std::vector<uint8_t>& c) {
    uint64_t hsh = 1469598103934665603ull;
    for (size_t i = 0; i < c.size(); ++i) hsh = (hsh ^ (c[i] + i * 31u)) * 1099511628211ull;
    return hsh;
}

// the pending map's arrays <-> the live ones (canStand / simulate / the move loop read the members)
void LevelBot::swapPending() {
    std::swap(cell_, pend_.cell);
    std::swap(stand_, pend_.stand);
    std::swap(out_, pend_.out);
    std::swap(w_, pend_.w);
    std::swap(h_, pend_.h);
}

void LevelBot::build(LevelViewer& v) {
    beginBuild(v);
    buildSlice(1 << 30);
    finishBuild(v);
}

void LevelBot::beginBuild(LevelViewer& v) {
    pend_.active = true;
    pend_.stage = v.stage();
    pend_.big = v.playerBig() ? 1 : 0;
    pend_.next = 0;
    pend_.w = v.level().widthTiles;
    pend_.h = v.level().heightTiles;
    rasterize(v, pend_.cell);
    swapPending();
    const bool big = pend_.big == 1;
    const size_t n = static_cast<size_t>(w_) * h_;
    stand_.assign(n, 0);
    for (int y = 0; y < h_; ++y)
        for (int x = 0; x < w_; ++x)
            if (canStand(x, y, big)) stand_[static_cast<size_t>(y) * w_ + x] = 1;
            else if ((cell_[static_cast<size_t>(y) * w_ + x] & kVine) && set_.vines && !blocks(x, y)) stand_[static_cast<size_t>(y) * w_ + x] = 2;  // on a vine
    out_.assign(n, {});
    swapPending();
}

void LevelBot::finishBuild(LevelViewer& v) {
    swapPending();  // the new map goes live; the old one is dropped
    pend_.cell.clear();
    pend_.stand.clear();
    pend_.out.clear();
    pend_.active = false;
    stage_ = pend_.stage;
    builtBig_ = pend_.big;
    solidHash_ = hashCells(cell_);
    const size_t n = static_cast<size_t>(w_) * h_;
    if (penalty_.size() != n) penalty_.assign(n, 0.0f);
    planCosts(v);
    lastNode_ = -1;
    curEdge_ = -1;
}

bool LevelBot::buildSlice(int simBudget) {
    swapPending();
    const int sims0 = sims_;
    const bool big = pend_.big == 1;
    const size_t n = static_cast<size_t>(w_) * h_;
    const float base = jumpBase(set_.character);
    static const float kSpeeds[] = {0.0f, 0.6f, 1.2f, 1.8f, 2.4f, 3.0f};
    static const int kHolds[] = {2, 8, 16, kHoldMax};
    for (; pend_.next < n && sims_ - sims0 < simBudget; ++pend_.next) {
        {
            const size_t i = pend_.next;
            const int x = static_cast<int>(i % static_cast<size_t>(w_)), y = static_cast<int>(i / static_cast<size_t>(w_));
            if (!stand_[i]) continue;
            std::vector<Edge>& es = out_[i];
            auto add = [&](int to, float cost, Move m, int dir, int hold, float landX) {
                if (to < 0 || to == static_cast<int>(i)) return;
                if (m == Move::Jump || m == Move::Drop)  // aim for the landing tile itself, not its corner (it would stop short)
                    landX = std::clamp(landX, (to % w_) * T + 2.0f, (to % w_ + 1) * T - 2.0f);
                for (Edge& e : es)
                    if (e.to == to) {
                        if (cost < e.cost) e = Edge{to, cost, m, static_cast<int8_t>(dir), static_cast<uint8_t>(hold), landX};
                        return;
                    }
                es.push_back(Edge{to, cost, m, static_cast<int8_t>(dir), static_cast<uint8_t>(hold), landX});
            };
            const float cx = x * T + T * 0.5f, feet = static_cast<float>((y + 1) * T);
            if (stand_[i] == 2) {  // on a vine: up, down, step off to either side
                if (y > 0 && stand_[i - w_]) add(static_cast<int>(i - w_), 1.2f, Move::Climb, 0, 0, cx);
                if (y + 1 < h_ && stand_[i + w_]) add(static_cast<int>(i + w_), 1.0f, Move::Climb, 0, 0, cx);
                for (int d = -1; d <= 1; d += 2) {
                    int ln = -1, tk = 0;
                    float lx = 0;
                    if (simulate(cx, feet, 1.5f * d, -3.5f, 0, d, big, ln, lx, tk) && ln >= 0) add(ln, 2.0f + tk / 20.0f, Move::Jump, d, 0, lx);
                }
                continue;
            }
            for (int d = -1; d <= 1; d += 2) {
                const int nx = x + d;
                if (nx >= 0 && nx < w_ && stand_[static_cast<size_t>(y) * w_ + nx] == 1) add(y * w_ + nx, 1.0f, Move::Walk, d, 0, nx * T + T * 0.5f);
                // a step up / down one tile on a slope or stair needs no real jump: the jump arcs below cover it
            }
            // how far it can run up before the jump (the tiles it can stand on behind it)
            auto runway = [&](int d) {
                int k = 0;
                while (k < 6 && x - d * (k + 1) >= 0 && x - d * (k + 1) < w_ && stand_[static_cast<size_t>(y) * w_ + x - d * (k + 1)] == 1) ++k;
                return (k + 0.5f) * T;
            };
            for (int d = -1; d <= 1; d += 2) {
                const float room = runway(d);
                const float maxV = std::min(3.0f, std::sqrt(2.0f * kRunAccel * room) + 0.4f);
                for (float sp : kSpeeds) {
                    if (sp == 0.0f && d > 0) continue;
                    if (sp > maxV + 0.01f || (!set_.run && sp > 1.5f)) continue;
                    const float vy0 = base - (sp > 1.5f ? 0.5f : sp > 1.0f ? 0.25f : 0.0f);
                    for (int hold : kHolds) {
                        int ln = -1, tk = 0;
                        float lx = 0;
                        if (!simulate(cx, feet, sp * d, vy0, hold, d, big, ln, lx, tk)) continue;
                        if (ln == -2) continue;  // a pit (bottom warps are their own triggers below)
                        add(ln, 2.0f + tk / 16.0f + (sp > 1.9f ? 1.0f : 0.0f), Move::Jump, sp == 0.0f ? 0 : d, hold, lx);
                    }
                }
                // walk off the edge
                const int nx = x + d;
                if (nx >= 0 && nx < w_ && !blocks(nx, y) && !(big && blocks(nx, y - 1)) && !holds(nx, y + 1)) {
                    for (float sp : {0.6f, 1.5f, 2.6f}) {
                        if (sp > maxV + 0.01f || (!set_.run && sp > 1.5f)) continue;
                        int ln = -1, tk = 0;
                        float lx = 0;
                        const float sx = d > 0 ? (x + 1) * T + kHalfW + 0.5f : x * T - kHalfW - 0.5f;
                        if (!simulate(sx, feet, sp * d, 0.0f, 0, d, big, ln, lx, tk) || ln < 0) continue;
                        add(ln, 1.5f + tk / 16.0f, Move::Drop, d, 0, lx);
                    }
                }
            }
            // onto a vine within reach (straight up / one tile beside)
            if (set_.vines)
                for (int dx = -1; dx <= 1; ++dx)
                    for (int dy = 0; dy <= 3; ++dy) {
                        const int vx = x + dx, vy = y - dy;
                        if (vx < 0 || vx >= w_ || vy < 0) continue;
                        if (stand_[static_cast<size_t>(vy) * w_ + vx] == 2) { add(vy * w_ + vx, 2.0f + dy, Move::Climb, dx, 0, vx * T + T * 0.5f); dy = 99; }
                    }
        }
    }
    const bool done = pend_.next >= n;
    swapPending();
    return done;
}

// Where the stage is left / won, and what each place costs from there (a shortest-path pass over the moves, run backwards).
void LevelBot::planCosts(LevelViewer& v) {
    const size_t n = static_cast<size_t>(w_) * h_;
    trigs_.clear();
    trig_.assign(n, -1);
    cost_.assign(n, kInf);
    const bool big = builtBig_ == 1;
    // ---- the stage graph: how many stage changes from each stage to one with a goal
    std::array<int, LevelViewer::kStageCount> hops;
    hops.fill(1000);
    std::array<std::vector<StageExit>, LevelViewer::kStageCount> exits;
    std::array<bool, LevelViewer::kStageCount> hasGoal{};
    for (int s = 0; s < LevelViewer::kStageCount; ++s)
        if (const nlohmann::json* j = (s == stage_ || v.stageExists(s)) ? stageJson(v, s) : nullptr) {
            bool g = false;
            stageExits(*j, s, exits[static_cast<size_t>(s)], g);
            hasGoal[static_cast<size_t>(s)] = g;
            if (g) hops[static_cast<size_t>(s)] = 0;
        }
    for (int round = 0; round < LevelViewer::kStageCount; ++round)
        for (int s = 0; s < LevelViewer::kStageCount; ++s)
            for (const StageExit& e : exits[static_cast<size_t>(s)])
                if (e.dest >= 0) hops[static_cast<size_t>(s)] = std::min(hops[static_cast<size_t>(s)], hops[static_cast<size_t>(e.dest)] + 1);
    goalHere_ = hasGoal[static_cast<size_t>(stage_)];
    const int backTo = prevStages_.empty() ? -1 : prevStages_.back();
    auto destCost = [&](int d) -> float {
        if (d < 0 || d == stage_) return kInf;
        if (hops[static_cast<size_t>(d)] < 1000) return 4000.0f * (hops[static_cast<size_t>(d)] + 1);
        return 40000.0f;  // a stage it knows no way to the goal from: only when there is nothing better
    };
    auto seed = [&](int node, float c, Act act, float x) {
        if (node < 0 || static_cast<size_t>(node) >= n || !stand_[static_cast<size_t>(node)]) return;
        if (trig_[static_cast<size_t>(node)] >= 0 && trigs_[static_cast<size_t>(trig_[static_cast<size_t>(node)])].cost <= c) return;
        if (trig_[static_cast<size_t>(node)] >= 0) trigs_[static_cast<size_t>(trig_[static_cast<size_t>(node)])] = Trigger{node, c, act, x};
        else { trig_[static_cast<size_t>(node)] = static_cast<int>(trigs_.size()); trigs_.push_back(Trigger{node, c, act, x}); }
    };
    auto nodeOf = [&](int x, int y) { return (x < 0 || y < 0 || x >= w_ || y >= h_) ? -1 : y * w_ + x; };
    const auto& raw = v.level().raw;
    bool endOverhead = false;  // a boundary at the top of the stage that ends it
    // goals of this stage
    if (auto it = raw.find("EventObject"); it != raw.end() && it->is_array())
        for (const auto& o : *it) {
            if (!o.is_object()) continue;
            const int type = o.value("Type", 0);
            const float ox = static_cast<float>(o.value("X", 0.0)), oy = static_cast<float>(o.value("Y", 0.0));
            if (isGoalType(type)) {
                const int c = static_cast<int>(std::floor(ox / T)), r = static_cast<int>(std::floor((oy - 1) / T));
                for (int dx = -1; dx <= 1; ++dx)
                    for (int dy = -10; dy <= 2; ++dy) seed(nodeOf(c + dx, r + dy), 0.0f + std::abs(dx) * 0.5f, Act::Goal, ox);
            }
            if (type == 6056 && set_.pipes) {  // a boundary warp to another stage (or the stage's end)
                const std::string name = o.value("StageName", std::string());
                const int d = stageIndexOf(name, stage_);
                const float c = o.value("IsEndOfStage", false) ? 0.0f : destCost(d);
                if (c >= kInf) continue;
                const float half = std::max(1.0, o.value("Width", 16.0)) * T * 0.5f;
                const bool top = o.value("Direction", 0) != 1;
                endOverhead = endOverhead || (top && o.value("IsEndOfStage", false));
                const int x0 = std::max(0, static_cast<int>(std::floor((ox - half) / T))), x1 = std::min(w_ - 1, static_cast<int>(std::floor((ox + half) / T)));
                for (int x = x0; x <= x1; ++x) {
                    if (top) {
                        for (int y = 0; y <= 2; ++y) seed(nodeOf(x, y), c + 50.0f, Act::JumpTop, ox);
                        // the top of a vine that reaches up there
                        for (int y = 0; y < h_; ++y) {
                            const int nd = nodeOf(x, y);
                            if (nd >= 0 && stand_[static_cast<size_t>(nd)] == 2) { if (y <= 3) seed(nd, c + 20.0f + y, Act::ClimbTop, ox); break; }
                        }
                    }
                }
                if (!top)  // falling out of the bottom there: the walk-off / jump edges that leave the stage
                    for (size_t i = 0; i < n; ++i) {
                        if (stand_[i] != 1) continue;
                        const int x = static_cast<int>(i % w_), y = static_cast<int>(i / w_);
                        if (x < x0 - 1 || x > x1 + 1) continue;
                        for (int d = -1; d <= 1; d += 2) {
                            const int nx = x + d;
                            if (nx < 0 || nx >= w_ || blocks(nx, y) || holds(nx, y + 1)) continue;
                            int ln = -1, tk = 0;
                            float lx = 0;
                            if (simulate((x + 0.5f) * T + d * 10.0f, (y + 1.0f) * T, 1.0f * d, 0.0f, 0, d, big, ln, lx, tk) && ln == -2 && lx >= ox - half && lx <= ox + half)
                                seed(static_cast<int>(i), c + 30.0f, d > 0 ? Act::FallOut : Act::FallOut, (x + d * 1.5f) * T);
                        }
                    }
            }
            if (type == 6023 && set_.doors) {
                const int d = stageIndexOf(o.value("StageName", std::string()), stage_);
                const float c = o.value("IsEndOfStage", false) ? 0.0f : destCost(d);
                if (c < kInf) seed(nodeOf(static_cast<int>(std::floor(ox / T)), static_cast<int>(std::floor((oy - 1) / T))), c, Act::DoorUp, ox);
            }
        }
    // pipes to other stages
    if (set_.pipes)
        if (auto it = raw.find("MapObject"); it != raw.end() && it->is_array())
            for (const auto& o : *it) {
                if (!o.is_object()) continue;
                const bool side = o.value("Type", 0) == 1009;  // a pipe entered by walking into its mouth
                if (!side && o.value("Type", 0) != 1001) continue;
                const std::string name = o.value("StageName", std::string());
                int d = stageIndexOf(name, stage_);
                if (name.empty() && (o.value("PipeType", 0) == 1 || o.value("PipeType", 0) == 4)) d = backTo;
                float c = destCost(d);
                if (o.value("PipeType", 0) == 5) c = 0.0f;
                if (o.value("PipeType", 0) == 6 && endOverhead) c = 60.0f;  // a Cannon pipe shoots up into the way out (Yonder 3-3)
                // Classic 1-2, 2-2, 4-2, 7-2: the way out is a side pipe to another level file (CommonExit, where the flagpole is).
                if (side && d < 0 && !name.empty()) c = 0.0f;
                if (c >= kInf) continue;
                const int x = o.value("X", 0), y = o.value("Y", 0);
                int dir = side ? (o.value("UpToDown", true) && !pipeplant::runsLeft(o) ? 2 : 5) : o.value("Direction", 0);
                if (dir == 0) dir = o.value("UpToDown", true) ? 1 : 4;
                if (dir == 1) { seed(nodeOf(x, y - 1), c, Act::PipeDown, (x + 1) * T); seed(nodeOf(x + 1, y - 1), c, Act::PipeDown, (x + 1) * T); }
                else if (dir == 2) seed(nodeOf(x - 1, y + 1), c, Act::WalkRight, x * T);
                else if (dir == 5 || dir == 3) seed(nodeOf(x + 1, y + 1), c, Act::WalkLeft, (x + 1) * T);
                else if (dir == 4)
                    for (int k = 1; k <= 5; ++k) {
                        bool clear = true;
                        for (int yy = y + 1; yy < y + k + (big ? 0 : 0); ++yy) clear = clear && !blocks(x, yy) && !blocks(x + 1, yy);
                        if (!clear) break;
                        seed(nodeOf(x, y + k), c + k, Act::PipeUp, (x + 1) * T);
                        seed(nodeOf(x + 1, y + k), c + k, Act::PipeUp, (x + 1) * T);
                    }
            }
    // the fallback under everything: further right is better (a level with no goal it can find: run to the end)
    std::vector<float> c0(n, kInf);
    for (size_t i = 0; i < n; ++i)
        if (stand_[i]) c0[i] = 100000.0f + (w_ - static_cast<int>(i % w_)) * 6.0f;
    for (const Trigger& t : trigs_) c0[static_cast<size_t>(t.node)] = std::min(c0[static_cast<size_t>(t.node)], t.cost);
    // backwards Dijkstra over the moves
    std::vector<std::vector<std::pair<int, float>>> rev(n);
    for (size_t i = 0; i < n; ++i)
        for (const Edge& e : out_[i]) rev[static_cast<size_t>(e.to)].push_back({static_cast<int>(i), e.cost + penalty_[i]});
    using QE = std::pair<float, int>;
    std::priority_queue<QE, std::vector<QE>, std::greater<QE>> q;
    for (size_t i = 0; i < n; ++i)
        if (c0[i] < kInf) { cost_[i] = c0[i]; q.push({c0[i], static_cast<int>(i)}); }
    while (!q.empty()) {
        const auto [c, u] = q.top();
        q.pop();
        if (c > cost_[static_cast<size_t>(u)]) continue;
        for (const auto& [from, ec] : rev[static_cast<size_t>(u)]) {
            const float nc = c + ec;
            if (nc < cost_[static_cast<size_t>(from)]) { cost_[static_cast<size_t>(from)] = nc; q.push({nc, from}); }
        }
    }
    char buf[96];
    float best = kInf;
    for (const Trigger& t : trigs_) best = std::min(best, t.cost);
    std::snprintf(buf, sizeof buf, "stage %d: %s, %d targets", stage_, goalHere_ ? "goal here" : "via an exit", static_cast<int>(trigs_.size()));
    targetText_ = buf;
}

// ================================================================ playing

std::string LevelBot::debugLine() const {
    char buf[200];
    const char* mv = "-";
    if (curEdgeFrom_ >= 0 && curEdge_ >= 0 && static_cast<size_t>(curEdgeFrom_) < out_.size() && static_cast<size_t>(curEdge_) < out_[static_cast<size_t>(curEdgeFrom_)].size()) {
        static const char* names[] = {"walk", "jump", "drop", "climb", "leave"};
        mv = names[static_cast<int>(out_[static_cast<size_t>(curEdgeFrom_)][static_cast<size_t>(curEdge_)].move)];
    }
    const float c = (lastNode_ >= 0 && static_cast<size_t>(lastNode_) < cost_.size()) ? cost_[static_cast<size_t>(lastNode_)] : -1.0f;
    std::snprintf(buf, sizeof buf, "node %d,%d cost %.0f move %s land %.0f wait %d detour %d | %s", lastNode_ >= 0 ? lastNode_ % std::max(1, w_) : -1,
                  lastNode_ >= 0 ? lastNode_ / std::max(1, w_) : -1, c, mv, landX_, waitTicks_, detour_, targetText_.c_str());
    return buf;
}

// The old reactive runner: hold a direction, jump walls / pits / enemies. Used when the map knows no way on from here.
PlayerInput LevelBot::runner(LevelViewer& v, int tick, int dirWanted) {
    PlayerInput in;
    const float x = v.playerX(), y = v.playerY();
    const int d = dirWanted < 0 ? -1 : 1;
    const int tx = static_cast<int>(std::floor(x / T)), fy = static_cast<int>(std::floor((y - 1) / T));
    auto solid = [&](int cx, int cy) { return v.beatCollision(cx, cy) == TileCollision::Solid; };
    auto ground = [&](int cx, int cy) { const TileCollision c = v.beatCollision(cx, cy); return c == TileCollision::Solid || c == TileCollision::SemiSolid; };
    in.run = set_.run;
    in.right = d > 0;
    in.left = d < 0;
    if (x * d > bestX_ * d + 1.0f || bestX_ < -1e8f) { bestX_ = x; stuckTicks_ = 0; }
    else ++stuckTicks_;
    const bool onGround = v.playerOnGround();
    bool wall = false, pit = false, enemy = false;
    int wallH = 0;
    for (int k = 1; k <= var_.lookahead && !wall; ++k)
        if (solid(tx + d * k, fy) || (v.playerBig() && solid(tx + d * k, fy - 1))) {
            wall = true;
            for (int hh = 0; hh < 8 && solid(tx + d * k, fy - hh); ++hh) ++wallH;
        }
    if (!wall && onGround) {
        bool supported = false;
        for (int dy = 1; dy <= 2 && !supported; ++dy) supported = ground(tx + d, fy + dy);
        if (!supported && ground(tx, fy + 1)) {
            const float edge = d > 0 ? (tx + 1) * 16.0f - x : x - tx * 16.0f;
            pit = edge < 9.0f + static_cast<float>(var_.edgeBias);
        }
    }
    if (var_.jumpEnemies) {
        const float reach = set_.skill == 0 ? 30.0f : set_.skill == 2 ? 56.0f : 44.0f;
        for (const Threat& t : threats(v))
            if (t.delay == 0 && (t.x - x) * d > 0 && (t.x - x) * d - t.hw < reach && std::fabs(t.y - y) < 24.0f + t.h * 0.5f) enemy = true;
    }
    auto may = [&](bool wanted, int bit) { return wanted && (!set_.cardsOnly || v.hasAbility(bit)); };
    if (onGround && (wall || pit || enemy) && jumpLeft_ <= 0) {
        jumpLeft_ = (wallH >= 3 || pit) ? var_.holdFrames + 12 : var_.holdFrames;
        spinJump_ = enemy && may(set_.spin, ability::SpinJump);
    }
    if (jumpLeft_ > 0) { in.jump = true; in.spin = spinJump_; --jumpLeft_; }
    else spinJump_ = false;
    if (!onGround && may(set_.pound, ability::GroundPound))
        for (const Enemy& e : v.enemies())
            if (e.state() == Enemy::State::Walk && std::fabs(e.x() - x) < 10.0f && e.y() - y > 6.0f && e.y() - y < 64.0f) in.down = true;
    if (!onGround && may(set_.wall, ability::WallJump) && solid(tx + d, fy) && ((tick / 3) % 6) == 0) in.jump = true;
    if (stuckTicks_ > 220) {  // last-resort wiggle
        const int m = (stuckTicks_ / 40) % 4;
        if (m == 0) in.jump = (stuckTicks_ % 24) < 14;
        else if (m == 1) { in.right = d < 0; in.left = d > 0; }
        else if (m == 2) { in.right = (next() & 1) != 0; in.left = !in.right; in.jump = (next() & 3) == 0; }
    }
    return in;
}

// Collect: the nearest coin / ? block / brick with something in it / power-up that is a short detour (cheap to reach, and from
// there the way on costs about the same). Distances come from a small forward search over the same moves, so it never picks
// one across a pit or far back.
void LevelBot::pickDetour(LevelViewer& v, int here) {
    detour_ = -1;
    if (here < 0 || cost_.empty() || cost_[static_cast<size_t>(here)] >= kInf) return;
    const size_t n = static_cast<size_t>(w_) * h_;
    // forward distances from here, up to a budget
    std::vector<float> dist(n, kInf);
    using QE = std::pair<float, int>;
    std::priority_queue<QE, std::vector<QE>, std::greater<QE>> q;
    dist[static_cast<size_t>(here)] = 0;
    q.push({0.0f, here});
    while (!q.empty()) {
        const auto [c, u] = q.top();
        q.pop();
        if (c > dist[static_cast<size_t>(u)] || c > 24.0f) continue;
        for (const Edge& e : out_[static_cast<size_t>(u)]) {
            const float nc = c + e.cost;
            if (nc < dist[static_cast<size_t>(e.to)]) { dist[static_cast<size_t>(e.to)] = nc; q.push({nc, e.to}); }
        }
    }
    const float hereCost = cost_[static_cast<size_t>(here)];
    float best = kInf;
    int bestNode = -1, bestKind = 0;
    float bx = 0, by = 0;
    const std::vector<Threat> th = threats(v);
    auto consider = [&](int node, int kind, float budget, float ox, float oy, int key) {
        if (node < 0 || static_cast<size_t>(node) >= n || dist[static_cast<size_t>(node)] >= kInf) return;
        const float nx = (node % w_) * T + T * 0.5f, ny = static_cast<float>((node / w_ + 1) * T);
        for (const Threat& t : th)  // never next to an enemy for a coin
            if (t.delay == 0 &&std::fabs(t.x - nx) < 40.0f + t.hw && std::fabs(t.y - ny) < 40.0f) return;
        if (std::find(detourDone_.begin(), detourDone_.end(), key) != detourDone_.end()) return;
        const float extra = dist[static_cast<size_t>(node)] + cost_[static_cast<size_t>(node)] - hereCost;
        if (cost_[static_cast<size_t>(node)] >= kInf || extra > budget) return;
        const float score = extra - budget * 0.5f;
        if (score < best) { best = score; bestNode = node; bestKind = kind; bx = ox; by = oy; }
    };
    // a place to stand under (x, y) with nothing in between, up to `rows` below
    auto under = [&](int tx, int ty, int rows) {
        for (int k = 1; k <= rows; ++k) {
            const int yy = ty + k;
            if (yy >= h_ || tx < 0 || tx >= w_) return -1;
            if (stand_[static_cast<size_t>(yy) * w_ + tx] == 1) return yy * w_ + tx;
            if (blocks(tx, yy)) return -1;
        }
        return -1;
    };
    for (const Item& it : v.items()) {
        if (it.state() == Item::State::Gone) continue;
        const int tx = static_cast<int>(std::floor(it.x() / T)), ty = static_cast<int>(std::floor((it.y() - 1) / T));
        const int key = 1000000 + ty * 4096 + tx;
        if (it.kind() == Item::Kind::Coin || it.kind() == Item::Kind::BigCoin) {
            if (it.state() != Item::State::Active) continue;
            const int node = (ty >= 0 && ty < h_ && tx >= 0 && tx < w_ && stand_[static_cast<size_t>(ty) * w_ + tx] == 1) ? ty * w_ + tx : under(tx, ty, 3);
            consider(node, 1, 7.0f, it.x(), it.y(), key);
        } else if (it.kind() != Item::Kind::PoisonMushroom && it.kind() != Item::Kind::RottenMushroom && it.kind() != Item::Kind::Key) {
            const int node = (ty >= 0 && ty < h_ && tx >= 0 && tx < w_ && stand_[static_cast<size_t>(ty) * w_ + tx] == 1) ? ty * w_ + tx : under(tx, ty, 3);
            consider(node, 3, 18.0f, it.x(), it.y(), 3000000 + static_cast<int>(&it - v.items().data()));
        }
    }
    // ? blocks (tile 2), and bricks (1) with an Item-list entry; hidden blocks are a secret, left alone
    std::vector<int> stocked;
    const auto& raw = v.level().raw;
    if (auto it = raw.find("Item"); it != raw.end() && it->is_array())
        for (const auto& o : *it) if (o.is_object() && o.contains("Index")) stocked.push_back(o.value("Index", -1));
    const int px = static_cast<int>(v.playerX() / T), py = static_cast<int>(v.playerY() / T);
    for (int ty = std::max(0, py - 8); ty < std::min(h_, py + 4); ++ty)
        for (int tx = std::max(0, px - 8); tx < std::min(w_, px + 9); ++tx) {
            const int id = v.level().tileAt(tx, ty);
            const bool q2 = id == 2, brick = id == 1 && std::find(stocked.begin(), stocked.end(), ty * w_ + tx) != stocked.end();
            if (!q2 && !brick) continue;
            const int node = under(tx, ty, 4);
            consider(node, 2, 10.0f, tx * T + T * 0.5f, static_cast<float>(ty * T), 2000000 + ty * 4096 + tx);
        }
    if (bestNode < 0) return;
    detour_ = bestNode;
    detourKind_ = bestKind;
    detourX_ = bx;
    detourY_ = by;
    detourTicks_ = 0;
    // distances to the detour spot (backwards from it)
    detourDist_.assign(n, kInf);
    std::vector<std::vector<std::pair<int, float>>> rev(n);
    for (size_t i = 0; i < n; ++i)
        if (dist[i] < kInf)
            for (const Edge& e : out_[i]) rev[static_cast<size_t>(e.to)].push_back({static_cast<int>(i), e.cost});
    detourDist_[static_cast<size_t>(bestNode)] = 0;
    q.push({0.0f, bestNode});
    while (!q.empty()) {
        const auto [c, u] = q.top();
        q.pop();
        if (c > detourDist_[static_cast<size_t>(u)]) continue;
        for (const auto& [from, ec] : rev[static_cast<size_t>(u)]) {
            const float nc = c + ec;
            if (nc < detourDist_[static_cast<size_t>(from)]) { detourDist_[static_cast<size_t>(from)] = nc; q.push({nc, from}); }
        }
    }
}

PlayerInput LevelBot::think(LevelViewer& v, int tick) {
    PlayerInput in;
    const float x = v.playerX(), y = v.playerY();
    const bool onGround = v.playerOnGround(), big = v.playerBig();
    const bool climbing = v.batch1().vine >= 0;
    const bool perched = !onGround && !climbing && v.playerVy() == 0.0f;  // standing on something that is not ground (a Dry Bones pile, a shell...)
    // ---- the map: built whole on the first tick; after that a new stage, a size change or changed tiles / crates start a
    // rebuild that runs a slice a tick (kSimsPerTick jump arcs, a few ms), the old plan in use until it is done
    if (stage_ < 0) build(v);
    else if (v.stage() != stage_ && !(pend_.active && pend_.stage == v.stage())) {
        prevStages_.push_back(stage_);
        penalty_.clear();
        bestCost_ = kInf;
        noBetter_ = 0;
        detour_ = -1;
        detourDone_.clear();
        waitTicks_ = 0;
        beginBuild(v);
    } else if (!pend_.active && (big ? 1 : 0) != builtBig_) beginBuild(v);
    else if (!pend_.active && tick % 20 == 0) {  // crates pushed, blocks broken: rebuild when the tiles changed
        std::vector<uint8_t> now;
        rasterize(v, now);
        if (hashCells(now) != solidHash_) beginBuild(v);
    }
    if (pend_.active && buildSlice(kSimsPerTick)) finishBuild(v);
    if (v.stage() != stage_) return in;  // just came into a new stage (out of a pipe / door): still mapping it, stand still
    if (shotCool_ > 0) --shotCool_;
    in.run = set_.run;

    // ---- where it stands, and the move from here
    int here = climbing ? nodeAt(x, y, false) : (onGround ? nodeAt(x, y, true) : -1);
    if (climbing && here < 0) {  // on a vine: the vine cell beside the feet
        const int tx = static_cast<int>(std::floor(x / T)), ty = static_cast<int>(std::floor((y - 1) / T));
        for (int dy = 0; dy <= 1 && here < 0; ++dy)
            if (tx >= 0 && tx < w_ && ty - dy >= 0 && ty - dy < h_ && stand_[static_cast<size_t>(ty - dy) * w_ + tx] == 2) here = (ty - dy) * w_ + tx;
    }
    if (onGround && !wasGround_) { airborne_ = false; jumpHeld_ = 0; }
    wasGround_ = onGround;

    // progress: the cost of where it stands; no better for a long time -> the move it keeps making costs more (backtrack)
    if (here >= 0 && here != lastNode_) { lastNode_ = here; nodeTicks_ = 0; }
    else ++nodeTicks_;
    if (here >= 0 && cost_[static_cast<size_t>(here)] < bestCost_ - 0.5f) { bestCost_ = cost_[static_cast<size_t>(here)]; noBetter_ = 0; }
    else ++noBetter_;
    if (noBetter_ > 300 && lastNode_ >= 0) {
        penalty_[static_cast<size_t>(lastNode_)] += 60.0f;
        planCosts(v);
        bestCost_ = cost_[static_cast<size_t>(lastNode_)];
        noBetter_ = 0;
        detour_ = -1;
    }

    // ---- collect: pick a short detour now and then
    if (set_.collect && onGround && here >= 0 && detour_ < 0 && tick % 15 == 0) pickDetour(v, here);
    if (detour_ >= 0) {
        ++detourTicks_;
        bool done = detourTicks_ > 300;
        if (detourKind_ == 2) {  // a block: done once it is spent
            const int tx = static_cast<int>(detourX_ / T), ty = static_cast<int>(detourY_ / T);
            const int id = v.level().tileAt(tx, ty);
            if (id != 1 && id != 2) done = true;
            if (id == 1 && v.level().tileAt(tx, ty) == 1 && detourTicks_ > 200) done = true;
        } else {  // a coin / power-up: done once there is none at that spot
            bool still = false;
            for (const Item& it : v.items())
                if (it.state() != Item::State::Gone && std::fabs(it.x() - detourX_) < 24.0f && std::fabs(it.y() - detourY_) < 40.0f) {
                    still = true;
                    if (detourKind_ == 3) { detourX_ = it.x(); detourY_ = it.y(); }
                }
            if (!still) done = true;
        }
        if (done) {
            const int tx = static_cast<int>(std::floor(detourX_ / T)), ty = static_cast<int>(std::floor((detourY_ - (detourKind_ == 2 ? 0 : 1)) / T));
            detourDone_.push_back((detourKind_ == 1 ? 1000000 : detourKind_ == 2 ? 2000000 : 0) + ty * 4096 + tx);
            if (detourKind_ == 2) {  // the power-up that came out of it is next (it walks; follow it)
                detour_ = -1;
                if (set_.collect && here >= 0) pickDetour(v, here);
            } else detour_ = -1;
            if (detourKind_ == 1) ++coinsSeen_;
        }
    }

    // ---- attack with the power-up (fireballs / ice / hammers / boomerang ahead, the tail up close)
    const int form = v.playerForm();
    const bool thrower = form == static_cast<int>(powerup::Form::Fire) || form == static_cast<int>(powerup::Form::Ice) ||
                         form == static_cast<int>(powerup::Form::Hammer) || form == static_cast<int>(powerup::Form::Boomerang) ||
                         form == static_cast<int>(powerup::Form::Penguin);
    const bool tail = form == static_cast<int>(powerup::Form::Raccoon) || form == static_cast<int>(powerup::Form::Tanooki);
    std::vector<Threat> th = threats(v);
    // a piranha down in its pipe comes up again after a while: from a little before that, its whole height counts, so the bot
    // does not jump over the pipe just as it rises
    for (const VariantEnemy& e : v.batch3().variants) {
        if (!e.isPiranha() || e.gone()) continue;
        if (e.rise() <= 0.5f && e.risesWithin(50)) {
            Threat t;
            t.name = "Piranha Plant";
            t.x = e.x; t.y = e.y; t.hw = 9.0f; t.h = VariantEnemy::kPipeHeight + 2.0f; t.stompable = false;
            th.push_back(t);
        }
    }
    // a detour (coin / block) with an enemy coming close: let it go
    if (detour_ >= 0)
        for (const Threat& t : th)
            if (!t.shot && std::fabs(t.x - x) < 36.0f + t.hw && std::fabs(t.y - y) < 40.0f) {
                detourDone_.push_back((detourKind_ == 1 ? 1000000 : detourKind_ == 2 ? 2000000 : 0) +
                                      static_cast<int>(std::floor((detourY_ - (detourKind_ == 2 ? 0 : 1)) / T)) * 4096 + static_cast<int>(std::floor(detourX_ / T)));
                detour_ = -1;
                break;
            }
    const std::vector<float>& field = (detour_ >= 0 && detourDist_.size() == cost_.size()) ? detourDist_ : cost_;
    const int face = v.player().facing() >= 0 ? 1 : -1;
    bool attack = false;
    if (set_.collect && (thrower || tail) && shotCool_ == 0)
        for (const Threat& t : th) {
            const float dx = (t.x - x) * face;
            if (t.shot || dx < 0) continue;
            const bool level = t.y > y - (big ? 32 : 16) - 4 && t.y - t.h < y + 4;
            if (thrower && level && dx < 150.0f) attack = true;
            if (tail && level && dx < 30.0f) attack = true;
        }

    // ---- choose the move (on the ground / on a vine); in the air, follow the move it took
    int dirWanted = 0;
    if (here >= 0 && (onGround || climbing)) {
        const size_t hi = static_cast<size_t>(here);
        const int tg = trig_[hi];
        float best = kInf;
        int be = -1;
        for (size_t k = 0; k < out_[hi].size(); ++k) {
            const Edge& e = out_[hi][k];
            const float c = e.cost + (detour_ >= 0 ? 0.0f : penalty_[hi]) + field[static_cast<size_t>(e.to)];
            if (c < best - 0.01f) { best = c; be = static_cast<int>(k); }
        }
        const bool atDetour = detour_ >= 0 && here == detour_;
        const bool useTrig = detour_ < 0 && tg >= 0 && trigs_[static_cast<size_t>(tg)].cost <= best + 0.01f;
        if (atDetour) {
            // under the block / coin: jump straight up (a power-up / coin on this spot: just walk onto its x)
            const float dx = detourX_ - x;
            in.right = dx > 2; in.left = dx < -2; in.run = false;
            if (detourKind_ != 3 && std::fabs(dx) < 5 && onGround && jumpHeld_ == 0) { in.jump = true; jumpHeld_ = 1; holdWant_ = kHoldMax; airborne_ = true; }
            curEdge_ = -1;
        } else if (useTrig) {
            const Trigger& t = trigs_[static_cast<size_t>(tg)];
            curEdge_ = -1;
            const float dx = t.x - x;
            switch (t.act) {
                case Act::Goal: {
                    dirWanted = dx >= 0 ? 1 : -1; in.right = dx > -8; in.left = dx < -8;
                    // the pole's base block (or a wall) in front: jump onto / at the pole
                    const int gx = static_cast<int>(std::floor((x + dirWanted * (kHalfW + 2.0f)) / T)), gy = static_cast<int>(std::floor((y - 1) / T));
                    if (onGround && std::fabs(dx) > 2.0f && blocks(gx, gy) && jumpHeld_ == 0) { in.jump = true; jumpHeld_ = 1; holdWant_ = kHoldMax; airborne_ = true; landX_ = t.x; }
                    break;
                }
                case Act::PipeDown:
                    in.right = dx > 3; in.left = dx < -3; in.run = false;
                    if (std::fabs(dx) <= 6) { in.down = true; in.right = in.left = false; }
                    break;
                case Act::WalkRight: in.right = true; in.run = false; break;
                case Act::WalkLeft: in.left = true; in.right = false; in.run = false; break;
                case Act::DoorUp:
                    in.right = dx > 3; in.left = dx < -3;
                    if (std::fabs(dx) <= 6) { in.up = true; in.right = in.left = false; }
                    break;
                case Act::PipeUp:
                    in.right = dx > 3; in.left = dx < -3; in.up = true;
                    if (std::fabs(dx) <= 6 && onGround) { in.jump = true; jumpHeld_ = 1; holdWant_ = kHoldMax; airborne_ = true; landX_ = t.x; }
                    break;
                case Act::ClimbTop: in.up = true; in.right = in.left = false; break;
                case Act::JumpTop: in.jump = onGround || jumpHeld_ > 0; jumpHeld_ = 1; holdWant_ = kHoldMax; airborne_ = true; landX_ = x; break;
                case Act::FallOut: in.right = dx > 0; in.left = dx < 0; break;
                default: break;
            }
        } else if (be >= 0) {
            const Edge e = out_[hi][static_cast<size_t>(be)];
            curEdgeFrom_ = here;
            curEdge_ = be;
            landX_ = e.landX;
            dirWanted = e.dir;
            const float cx = (here % w_) * T + T * 0.5f;
            if (e.move == Move::Walk || e.move == Move::Drop) {
                in.right = e.dir > 0; in.left = e.dir < 0;
                in.run = set_.run && e.move == Move::Walk;
                if (e.move == Move::Drop && std::fabs(e.landX - x) < 40) in.run = false;
                if (climbing) { in.jump = true; }  // off the vine sideways
            } else if (e.move == Move::Climb) {
                const float tx = (e.to % w_) * T + T * 0.5f, dx = tx - x;
                in.up = true;
                if (climbing) {
                    in.up = e.to < here;
                    in.down = e.to > here;
                } else {
                    in.right = dx > 4; in.left = dx < -4; in.run = false;
                    if (std::fabs(dx) < 10 && onGround && (e.to / w_) < (here / w_)) { in.jump = true; jumpHeld_ = 1; holdWant_ = 12; airborne_ = true; landX_ = tx; }
                }
            } else {  // a jump: run up to the take-off spot, then go
                const int tx = here % w_, ty = here / w_;
                const bool wallAhead = e.dir != 0 && blocks(tx + e.dir, ty);
                const bool gapAhead = e.dir != 0 && tx + e.dir >= 0 && tx + e.dir < w_ && stand_[static_cast<size_t>(ty) * w_ + tx + e.dir] != 1 && !wallAhead;
                float takeoff = cx;
                if (gapAhead) takeoff = cx + e.dir * std::clamp(3.0f + static_cast<float>(var_.edgeBias) * 0.25f, 0.0f, 4.0f);  // near the edge, never past it
                const float need = std::fabs(e.landX - cx) / 30.0f;  // rough speed the arc wants
                const float vxNow = v.playerVx();
                bool go;
                if (e.dir == 0) go = std::fabs(x - cx) < 5.0f;
                else go = wallAhead ? true : (x - takeoff) * e.dir >= -1.0f;
                if (climbing) go = true;
                in.right = e.dir > 0 || (e.dir == 0 && cx - x > 3);
                in.left = e.dir < 0 || (e.dir == 0 && cx - x < -3);
                in.run = set_.run;
                // (not once it is past the take-off spot with speed toward the gap: backing up there slides it off the edge)
                const bool committed = (x - takeoff) * e.dir > -2.0f && vxNow * e.dir > 0.3f;
                if (go && !committed && e.dir != 0 && gapAhead && std::fabs(vxNow) + 0.4f < std::min(need, 3.0f) && nodeTicks_ < 60 && onGround) {
                    // too slow for this gap: back up a little first, then run at it
                    go = false;
                    if ((x - cx) * e.dir > -6.0f) { in.right = e.dir < 0; in.left = e.dir > 0; }
                }
                if (go && onGround) {
                    in.jump = true;
                    jumpHeld_ = 1;
                    holdWant_ = std::max<int>(1, e.hold);
                    airborne_ = true;
                }
                if (go && climbing) { in.jump = true; in.right = e.dir > 0; in.left = e.dir < 0; }
            }
        } else {
            return runner(v, tick, 1);  // the map has no move from here: the old runner
        }
    } else if (!onGround && !climbing && !perched) {
        // in the air: keep Jump held as long as the move wants, steer toward where it should land
        if (jumpHeld_ > 0 && jumpHeld_ < holdWant_) { in.jump = true; ++jumpHeld_; }
        const float dx = landX_ - x;
        if (curEdge_ >= 0 || jumpHeld_ > 0 || airborne_) {
            // where does it come down at this speed? the first top under the landing spot, then the ticks to fall there
            const float vx = v.playerVx();
            const int lc = static_cast<int>(std::floor(landX_ / T));
            float ly = -1;
            for (int r = std::max(1, static_cast<int>(std::floor(y / T)) - 1); r < h_ && ly < 0; ++r)
                if (holds(lc, r) && !blocks(lc, r - 1)) ly = static_cast<float>(r * T);
            if (ly < 0) {
                in.right = dx > 3; in.left = dx < -3;
                if (std::fabs(dx) < 10 && std::fabs(vx) > 0.6f) { in.right = vx < 0; in.left = vx > 0; }
            } else {
                float sy = y, svy = v.playerVy();
                int k = 0, held = jumpHeld_;
                for (; k < 150; ++k) {
                    if (svy > 0 && sy >= ly) break;
                    if (svy < 0 && held > 0 && held < holdWant_) { svy += kRiseG; if (++held >= holdWant_) svy *= 0.5f; }
                    else svy = std::min(svy + kFallG, kMaxFall);
                    sy += svy;
                }
                const float miss = x + vx * k - landX_;  // > 0: lands right of the spot
                in.right = miss < -6.0f; in.left = miss > 6.0f;
                if (std::fabs(dx) < 10 && std::fabs(vx) > 0.6f) { in.right = vx < 0; in.left = vx > 0; }  // about to overshoot: brake
            }
        } else {
            in.right = true;  // fell off something: keep going
        }
        in.run = set_.run;
        if (here < 0 && lastNode_ < 0) in = runner(v, tick, 1);  // (enemies below still steer it)
    } else {
        // standing where the map has no place (on a lift, a moving top, an enemy): the old runner, toward the cheaper side
        int d = 1;
        const int tx = static_cast<int>(std::floor(x / T)), ty = static_cast<int>(std::floor((y - 1) / T));
        float bl = kInf, br = kInf;
        for (int k = 1; k <= 8; ++k)
            for (int dy = -3; dy <= 6; ++dy) {
                const int yy = ty + dy;
                if (yy < 0 || yy >= h_) continue;
                if (tx - k >= 0 && stand_[static_cast<size_t>(yy) * w_ + tx - k]) bl = std::min(bl, field[static_cast<size_t>(yy) * w_ + tx - k]);
                if (tx + k < w_ && stand_[static_cast<size_t>(yy) * w_ + tx + k]) br = std::min(br, field[static_cast<size_t>(yy) * w_ + tx + k]);
            }
        if (bl < br) d = -1;
        in = runner(v, tick, d);
    }

    // ---- enemies and shots: look a little ahead in time. Would the move it is about to make touch one (other than landing on
    // top of one it may stomp)? Then jump it, back off, or wait, whichever touches nothing; in the air, steer clear.
    const float bodyH = big ? 30.0f : 15.0f;
    const float base = jumpBase(set_.character);
    // first tick (1..n) Mario touches a threat the wrong way, with Left / Right = steer and (jump) Jump pressed now; 0 = none
    auto hitSoon = [&](int steer, bool jump, int n, bool ground) {
        float mx = x, my = y, mvx = v.playerVx(), mvy = ground ? 0.0f : v.playerVy();
        bool air = !ground || jump, rising = false;
        int held = 0, holdFor = jump ? kHoldMax : std::max(0, holdWant_ - jumpHeld_);
        if (jump) { mvy = base - (std::fabs(mvx) > 1.5f ? 0.5f : std::fabs(mvx) > 1.0f ? 0.25f : 0.0f); rising = true; }
        else if (air && mvy < 0 && holdFor > 0) rising = true;
        for (int k = 1; k <= n; ++k) {
            if (air) {
                mvx = std::clamp(mvx + steer * 0.08f, -std::max(1.25f, std::fabs(v.playerVx())), std::max(1.25f, std::fabs(v.playerVx())));
                if (rising && held < holdFor) { mvy += kRiseG; ++held; if (mvy >= 0) rising = false; }
                else { if (rising) { mvy *= 0.5f; rising = false; } mvy = std::min(mvy + kFallG, kMaxFall); }
            } else {
                const float top = set_.run ? 3.0f : 1.5f;
                mvx = steer != 0 ? std::clamp(mvx + steer * kRunAccel, -top, top) : (std::fabs(mvx) < 0.08f ? 0.0f : mvx - (mvx > 0 ? 0.075f : -0.075f));
                // walked off the edge: falls from here on
                const int r = static_cast<int>(std::floor((my + 1.0f) / T));
                bool held2 = false;
                for (int cx = static_cast<int>(std::floor((mx + mvx - kHalfW) / T)); cx <= static_cast<int>(std::floor((mx + mvx + kHalfW - 0.01f) / T)); ++cx)
                    held2 = held2 || holds(cx, r);
                if (!held2) { air = true; mvy = 0.0f; }
            }
            const float pfeet = my;
            mx += mvx;
            my += mvy;
            if (air && mvy > 0) {  // landing on the map (grid) ends the air part
                const int r = static_cast<int>(std::floor(my / T));
                if (static_cast<int>(std::floor(pfeet / T)) < r || std::fmod(pfeet, static_cast<float>(T)) == 0.0f)
                    for (int cx = static_cast<int>(std::floor((mx - kHalfW) / T)); cx <= static_cast<int>(std::floor((mx + kHalfW - 0.01f) / T)); ++cx)
                        if (holds(cx, r) && !blocks(cx, r - 1) && r * T >= pfeet - 0.5f) { my = static_cast<float>(r * T); mvy = 0; air = false; break; }
            }
            for (const Threat& t : th) {
                if (k < t.delay) continue;  // not fired yet
                const float tx = t.x + t.vx * (k - t.delay);
                if (mx + kHalfW <= tx - t.hw + 1 || mx - kHalfW >= tx + t.hw - 1) continue;
                if (my <= t.y - t.h + 1 || my - bodyH >= t.y - 1) continue;
                if (t.stompable && set_.stomp && mvy > 0.0f && pfeet <= t.y - t.h + 5.0f) return 0;  // a stomp: fine (it bounces)
                return k;
            }
        }
        return 0;
    };
    const int moveDir = in.right ? 1 : in.left ? -1 : 0;
    if ((onGround || perched) && !th.empty()) {
        int lookN = set_.skill == 0 ? 14 : set_.skill == 2 ? 34 : 26;
        if (curEdgeFrom_ == here && curEdge_ >= 0 && here >= 0 && out_[static_cast<size_t>(here)][static_cast<size_t>(curEdge_)].move == Move::Drop) lookN += 30;  // a drop: see the landing
        const int h0 = hitSoon(moveDir, in.jump, in.jump ? 70 : lookN, true);
        if (h0 > 0) {
            // the choices, in order of preference: jump forward / up / back (landing on the map), back off, stand still.
            // The first that touches nothing wins; if all touch something, the one that touches it latest (more time to rethink).
            struct Opt { int steer; bool jump; float landX; int score; };
            std::vector<Opt> opts;
            const float jvy = base - (std::fabs(v.playerVx()) > 1.5f ? 0.5f : std::fabs(v.playerVx()) > 1.0f ? 0.25f : 0.0f);
            for (int d : {moveDir, 0, -moveDir}) {
                if (d == -moveDir && d == 0) continue;
                int ln = -1, tk = 0;
                float lx = 0;
                if (!simulate(x, y, v.playerVx() + d * 0.4f, jvy, kHoldMax, d, big, ln, lx, tk) || ln < 0) continue;
                const int hh = hitSoon(d, true, 70, true);
                opts.push_back({d, true, lx + d * 8.0f, hh == 0 ? 1000 : hh});
            }
            if (moveDir != 0) { const int hh = hitSoon(-moveDir, false, lookN, true); opts.push_back({-moveDir, false, 0, hh == 0 ? 999 : hh}); }
            { const int hh = hitSoon(0, false, lookN, true); opts.push_back({0, false, 0, hh == 0 ? 998 : hh}); }
            const Opt* best = nullptr;
            for (const Opt& o : opts)
                if (!best || o.score > best->score) best = &o;
            ++waitTicks_;
            if (best && (waitTicks_ < 240 || best->score >= 998)) {
                in.right = best->steer > 0; in.left = best->steer < 0;
                in.jump = best->jump;
                if (best->jump) {
                    jumpHeld_ = 1;
                    holdWant_ = kHoldMax;
                    airborne_ = true;
                    landX_ = best->landX;
                    curEdge_ = -1;
                    waitTicks_ = 0;
                }
            }
        } else if (!in.jump && waitTicks_ > 0) waitTicks_ = std::max(0, waitTicks_ - 1);
    } else if (!onGround && !climbing && !perched && !th.empty()) {
        const int steer = in.right ? 1 : in.left ? -1 : 0;
        if (hitSoon(steer, false, 40, false) > 0) {
            int bestS = steer, bestH = 0;
            for (int s : {steer, -steer, 0, 1, -1}) {
                const int hh = hitSoon(s, false, 40, false);
                if (hh == 0) { bestS = s; bestH = 999; break; }
                if (hh > bestH) { bestH = hh; bestS = s; }
            }
            in.right = bestS > 0; in.left = bestS < 0;
        }
    }
    if (attack) {  // a fresh press of Run (the throw / tail button)
        if (prevRun_) in.run = false;
        else { in.run = true; shotCool_ = 12; }
    }
    // spin / pound / wall jump where allowed (as the old runner did)
    auto may = [&](bool wanted, int bit) { return wanted && (!set_.cardsOnly || v.hasAbility(bit)); };
    if (!onGround && may(set_.pound, ability::GroundPound))
        for (const Threat& t : th)
            if (t.stompable && std::fabs(t.x - x) < 10.0f && t.y - y > 6.0f && t.y - y < 64.0f) in.down = true;
    if (in.jump && onGround && may(set_.spin, ability::SpinJump))
        for (const Threat& t : th)
            if (!t.stompable && !t.shot && std::fabs(t.x - x) < 60.0f) in.spin = true;
    // raccoon / tanooki: hold Jump while falling over a gap (the tail slows the fall)
    if (tail && !onGround && v.playerVy() > 0.5f && jumpHeld_ >= holdWant_) {
        const int tx = static_cast<int>(std::floor(x / T));
        bool gapBelow = true;
        for (int yy = static_cast<int>(y / T); yy < h_ && gapBelow; ++yy) if (holds(tx, yy)) gapBelow = false;
        if (gapBelow) in.jump = (tick & 1) == 0;
    }
    prevRun_ = in.run ? 1 : 0;
    // a new jump from the ground needs a fresh press: Jump still held from the last one is let go for a tick first
    if (in.jump && onGround && prevJump_) { in.jump = false; jumpHeld_ = 0; }
    prevJump_ = in.jump ? 1 : 0;
    if (in.right && in.left) in.left = false;
    return in;
}

// ================================================================ the verdict's words

std::string LevelBot::deathCause(LevelViewer& v, float x, float y) {
    const float worldH = static_cast<float>(v.level().heightTiles * T);
    if (y > worldH - 20) return "fell into a pit";
    const Threat* best = nullptr;
    float bd = 1e9f;
    const std::vector<Threat> th = threats(v);
    for (const Threat& t : th) {
        if (t.delay > 0) continue;  // a shot not fired yet
        const float d = std::fabs(t.x - x) + std::fabs(t.y - t.h * 0.5f - (y - 8));
        if (d < bd) { bd = d; best = &t; }
    }
    if (best && bd < 48.0f) return std::string(best->shot ? "a " : "an enemy (") + best->name + (best->shot ? "" : ")");
    const int tx = static_cast<int>(std::floor(x / T)), ty = static_cast<int>(std::floor((y - 8) / T));
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx) {
            const int id = v.level().tileAt(tx + dx, ty + dy);
            if (id == 66 || id == 136) return id == 66 ? "a spike" : "a death block";
        }
    return "a hazard the bot can't see (boss, bar, Thwomp, lava...)";
}

std::string LevelBot::stuckCause(LevelViewer& v, float x, float y) {
    const int tx = static_cast<int>(std::floor(x / T)), fy = static_cast<int>(std::floor((y - 1) / T));
    if (v.playerInWater()) return "stuck swimming";
    int wallH = 0;
    for (int h = 0; h < 10 && v.beatCollision(tx + 1, fy - h) == TileCollision::Solid; ++h) ++wallH;
    if (wallH >= 3) return "a wall " + std::to_string(wallH) + " tiles high";
    if (wallH > 0) return "a low wall";
    bool ground = false;
    for (int dy = 1; dy <= 3; ++dy) ground = ground || v.beatCollision(tx + 1, fy + dy) != TileCollision::None;
    if (!ground) return "a gap it can't jump";
    return "no way on (a door, key, switch or lift?)";
}

}  // namespace mvr
