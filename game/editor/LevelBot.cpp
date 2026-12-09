#include "game/editor/LevelBot.h"
#include <algorithm>
#include <cmath>
#include "engine/assets/AbilityFlag.h"
#include "game/states/LevelViewer.h"

namespace mvr {

namespace {
constexpr int T = Level::kTileSize;
// holdFrames, lookahead, jumpEnemies, edgeBias (pixels: jump this much earlier (+) / later (-) at a pit edge)
constexpr int kVariantCount = 8;
}  // namespace

void LevelBot::begin(const BotSettings& s, int attempt) {
    static const Variant kVariants[kVariantCount] = {{16, 2, true, 0}, {26, 2, true, -3}, {34, 3, true, 3}, {20, 3, false, -6},
                                                     {30, 2, true, 6}, {38, 3, true, 0}, {12, 2, true, -2}, {24, 3, true, 8}};
    *this = LevelBot();
    set_ = s;
    var_ = kVariants[(attempt + s.skill * 2) % kVariantCount];
    if (s.skill == 0) var_.lookahead = 1;       // Rookie: sees one tile ahead, so it reacts late
    else if (s.skill == 2) var_.lookahead = 3;  // Expert: three tiles
    var_.jumpEnemies = var_.jumpEnemies && s.stomp;
    rng_ = 777u + static_cast<uint32_t>(attempt) * 101u;
}

int LevelBot::pickTarget(float x, float y) const {
    int best = -1;
    float bd = 1e9f;
    for (size_t i = 0; i < targets_.size(); ++i) {
        const BotTarget& t = targets_[i];
        if (t.used >= 2) continue;
        const float d = std::fabs(t.x - x) + 0.5f * std::fabs(t.y - y) + 200.0f * static_cast<float>(t.used);
        if (d < bd) { bd = d; best = static_cast<int>(i); }
    }
    return best;
}

static std::vector<BotTarget> targetsOf(LevelViewer& v, const BotSettings& s) {
    std::vector<BotTarget> out;
    const auto& raw = v.level().raw;
    if (auto it = raw.find("EventObject"); it != raw.end() && it->is_array())
        for (const auto& o : *it) {
            if (!o.is_object()) continue;
            const int type = o.value("Type", 0);
            const float x = static_cast<float>(o.value("X", 0.0)), y = static_cast<float>(o.value("Y", 0.0));
            if (type == 6019 && s.vines) { BotTarget t; t.kind = BotTarget::Vine; t.x = x; t.y = y; t.top = y - 16.0f * std::max(1, o.value("Length", 3)); out.push_back(t); }
            else if (type == 6023 && s.doors) { BotTarget t; t.kind = BotTarget::Door; t.x = x; t.y = y; out.push_back(t); }
        }
    if (s.pipes)
        if (auto it = raw.find("MapObject"); it != raw.end() && it->is_array())
            for (const auto& o : *it) {
                if (!o.is_object() || o.value("Type", 0) != 1001) continue;
                const int tx = o.value("X", 0), ty = o.value("Y", 0), len = std::max(1, o.value("Length", 2)), dir = o.value("Direction", 0);
                BotTarget t;
                if (dir == 1) { t.kind = BotTarget::PipeDown; t.x = tx * 16.0f + 16.0f; t.y = ty * 16.0f; out.push_back(t); }
                else if (dir == 2) { t.kind = BotTarget::PipeRight; t.x = tx * 16.0f - 10.0f; t.y = (ty + 2) * 16.0f; out.push_back(t); }
                else if (dir == 5) { t.kind = BotTarget::PipeLeft; t.x = (tx + len) * 16.0f + 10.0f; t.y = (ty + 2) * 16.0f; out.push_back(t); }
            }
    return out;
}

PlayerInput LevelBot::think(LevelViewer& v, int tick) {
    PlayerInput in;
    const float x = v.playerX(), y = v.playerY();
    const int tx = static_cast<int>(std::floor(x / T)), fy = static_cast<int>(std::floor((y - 1) / T));
    auto solid = [&](int cx, int cy) { return v.beatCollision(cx, cy) == TileCollision::Solid; };
    auto ground = [&](int cx, int cy) { const TileCollision c = v.beatCollision(cx, cy); return c == TileCollision::Solid || c == TileCollision::SemiSolid; };
    in.run = set_.run;
    in.right = true;
    if (v.stage() != lastStage_) { lastStage_ = v.stage(); bestX_ = -1e9f; stuckTicks_ = 0; targets_ = targetsOf(v, set_); cur_ = -1; phase_ = 0; afterVine_ = 0; }
    if (x > bestX_ + 1.0f) { bestX_ = x; stuckTicks_ = 0; if (cur_ < 0) phase_ = 0; }
    else ++stuckTicks_;
    const bool onGround = v.playerOnGround();

    // ---- a chosen target (vine / pipe / door), after the bot has made no progress for a while
    if (cur_ < 0 && stuckTicks_ > 50 && afterVine_ <= 0) {
        cur_ = pickTarget(x, y);
        curTicks_ = 0; phase_ = 0; phaseTicks_ = 0; noRise_ = 0; lastY_ = y;
        if (cur_ >= 0) ++targets_[static_cast<size_t>(cur_)].used;
    }
    if (afterVine_ > 0) { --afterVine_; stuckTicks_ = 0; }
    if (cur_ >= 0) {
        BotTarget& t = targets_[static_cast<size_t>(cur_)];
        ++curTicks_;
        const float dx = t.x - x;
        const float h = v.playerBig() ? 32.0f : 16.0f;
        if (t.kind == BotTarget::Vine) {
            const bool touching = x + 6 >= t.x - 8 && x - 6 <= t.x + 8 && y - h <= t.y - 4 && y >= t.top;
            if (phase_ == 0) {
                in.right = dx > 4; in.left = dx < -4;
                in.run = std::fabs(dx) > 40;
                in.up = std::fabs(dx) < 10;
                if (onGround && std::fabs(dx) < 10 && !touching) in.jump = (curTicks_ % 20) < 12;
                if (touching && v.stage() == lastStage_ && std::fabs(dx) < 10) { phase_ = 1; phaseTicks_ = 0; lastY_ = y; noRise_ = 0; }
            } else {
                in.right = false; in.left = false; in.run = false;
                in.up = true;
                ++phaseTicks_;
                if (y < lastY_ - 0.2f) { lastY_ = y; noRise_ = 0; } else ++noRise_;
                if (noRise_ > 12 || y <= t.top + 2.0f) { in.up = false; in.right = true; in.jump = true; afterVine_ = 90; cur_ = -1; phase_ = 0; }
            }
            if (curTicks_ > 400) { cur_ = -1; phase_ = 0; }
            return in;
        }
        if (t.kind == BotTarget::Door) {
            in.right = dx > 3; in.left = dx < -3; in.run = std::fabs(dx) > 40;
            if (std::fabs(dx) <= 6) { in.up = true; in.right = false; in.left = false; ++phaseTicks_; }
            if (phaseTicks_ > 45 || curTicks_ > 400) { cur_ = -1; phaseTicks_ = 0; }
            return in;
        }
        if (t.kind == BotTarget::PipeDown) {
            in.right = dx > 3; in.left = dx < -3; in.run = std::fabs(dx) > 40;
            if (std::fabs(dx) <= 6 && onGround) { in.down = true; in.right = false; in.left = false; ++phaseTicks_; }
            if (phaseTicks_ > 45 || curTicks_ > 400) { cur_ = -1; phaseTicks_ = 0; }
            return in;
        }
        const bool intoRight = t.kind == BotTarget::PipeRight;
        in.right = intoRight;
        in.left = !intoRight;
        in.run = false;
        if ((intoRight && x < t.x - 4) || (!intoRight && x > t.x + 4)) { in.right = x < t.x; in.left = x > t.x; in.run = true; }
        if (curTicks_ > 300) cur_ = -1;
        return in;
    }

    // ---- the ordinary runner
    if (v.playerInWater()) {
        if (set_.swim) in.jump = (tick % 20) < 6 || (tick % 7) == 0;
        return in;
    }
    bool wall = false, pit = false, enemy = false;
    int wallH = 0;
    for (int d = 1; d <= var_.lookahead && !wall; ++d)
        if (solid(tx + d, fy) || (v.playerBig() && solid(tx + d, fy - 1))) {
            wall = true;
            for (int hh = 0; hh < 8 && solid(tx + d, fy - hh); ++hh) ++wallH;
        }
    if (!wall && onGround) {
        bool supported = false;
        for (int dy = 1; dy <= 2 && !supported; ++dy) supported = ground(tx + 1, fy + dy);
        const bool groundHere = ground(tx, fy + 1);
        if (!supported && groundHere) {
            const float edge = (tx + 1) * 16.0f - x;
            pit = edge < 9.0f + static_cast<float>(var_.edgeBias);
        }
    }
    if (var_.jumpEnemies) {
        const float reach = set_.skill == 0 ? 30.0f : set_.skill == 2 ? 56.0f : 44.0f;
        for (const Enemy& e : v.enemies())
            if (e.state() == Enemy::State::Walk && e.x() > x && e.x() - x < reach && std::fabs(e.y() - y) < 24.0f) enemy = true;
        // Custom Enemies (3068) hurt too: the bot jumped straight into Splunkin Groveyard's pumpkins (ours, b6).
        for (const CustomEnemy& ce : v.batch3().customEnemies)
            if (ce.alive() && ce.spec().canHurtPlayer && ce.x() > x && ce.x() - ce.halfWidth() - x < reach &&
                std::fabs(ce.y() - y) < 24.0f + ce.height() * 0.5f)
                enemy = true;
    }
    // Extra moves: only when allowed in the panel, and (cards only) only where the level's ability cards turn them on.
    auto may = [&](bool wanted, int bit) { return wanted && (!set_.cardsOnly || v.hasAbility(bit)); };
    if (onGround && (wall || pit || enemy) && jumpLeft_ <= 0) {
        jumpLeft_ = (wallH >= 3 || pit) ? var_.holdFrames + 12 : var_.holdFrames;
        spinJump_ = enemy && may(set_.spin, ability::SpinJump);  // a spin jump bounces off what a stomp would not (Spiny)
    }
    if (jumpLeft_ > 0) { in.jump = true; in.spin = spinJump_; --jumpLeft_; }
    else spinJump_ = false;
    if (!onGround && may(set_.pound, ability::GroundPound))  // Down in the air above a walking enemy: ground pound
        for (const Enemy& e : v.enemies())
            if (e.state() == Enemy::State::Walk && std::fabs(e.x() - x) < 10.0f && e.y() - y > 6.0f && e.y() - y < 64.0f) in.down = true;
    if (!onGround && may(set_.wall, ability::WallJump) && solid(tx + 1, fy) && ((tick / 3) % 6) == 0) in.jump = true;  // sliding down a wall: kick off it
    if (stuckTicks_ > 220) {  // last-resort wiggle
        const int m = (stuckTicks_ / 40) % 4;
        if (m == 0) in.jump = (stuckTicks_ % 24) < 14;
        else if (m == 1) { in.right = false; in.left = true; }
        else if (m == 2) { in.right = (next() & 1) != 0; in.left = !in.right; in.jump = (next() & 3) == 0; }
    }
    return in;
}

std::string LevelBot::deathCause(LevelViewer& v, float x, float y) {
    const float worldH = static_cast<float>(v.level().heightTiles * T);
    if (y > worldH - 20) return "fell into a pit";
    const Enemy* best = nullptr;
    float bd = 1e9f;
    for (const Enemy& e : v.enemies()) {
        const float d = std::fabs(e.x() - x) + std::fabs(e.y() - y);
        if (d < bd) { bd = d; best = &e; }
    }
    if (best && bd < 40.0f) {
        static const char* names[] = {"Goomba", "Green Koopa", "Red Koopa", "Buzzy Beetle", "Spiny", "Piranha Plant", "Bullet Bill", "Spike Top"};
        const size_t k = static_cast<size_t>(best->kind());
        return std::string("an enemy (") + (k < 8 ? names[k] : "?") + ")";
    }
    for (const CustomEnemy& ce : v.batch3().customEnemies)
        if (std::fabs(ce.x() - x) + std::fabs(ce.y() - y) < 40.0f)
            return std::string("a custom enemy (") + (ce.spec().templateId.empty() ? "unnamed" : ce.spec().templateId) + ")";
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
