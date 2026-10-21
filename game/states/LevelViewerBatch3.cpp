// LevelViewer: "batch 3" objects: Enemy Generator (6012), Loop Handler (6014), Loop Flag (6015). (Grinder V1, 3027, is the
// V2 saw: LevelViewerObjects.cpp.) Behaviour and its evidence labels live in game/objects/{EnemyGenerator,LoopHandler,
// LoopFlag,GrinderV1}.h; this file places the objects from the level data and runs them against Mario and the stage.
#include "game/states/LevelViewer.h"
#include <algorithm>
#include <cmath>
#include "engine/platform/Window.h"

namespace mvr {

static constexpr int T = Level::kTileSize;

bool enemyKind(int type, Enemy::Kind& kind);  // LevelViewer.cpp: the enemies the game can make

bool LevelViewer::isBatch3Object(const std::string& group, int type) {
    return group == "EventObject" && (type == 6012 || type == 6014 || type == 6015);
}

void LevelViewer::spawnBatch3() {
    b3_.reset();
    auto it = level_.raw.find("EventObject");
    if (it == level_.raw.end() || !it->is_array()) return;
    auto num = [](const nlohmann::json& o, const char* key, int def) {
        auto f = o.find(key);
        return f != o.end() && f->is_number() ? f->get<int>() : def;
    };
    for (const auto& o : *it) {
        if (!o.is_object()) continue;
        const int type = o.value("Type", 0);
        const float x = static_cast<float>(o.value("X", 0.0)), y = static_cast<float>(o.value("Y", 0.0));
        if (type == 6012) {
            EnemyGenerator::Params p;
            p.enemyType = num(o, "EnemyType", -1);
            p.generateType = num(o, "GenerateType", -1);
            p.interval = num(o, "Interval", 1);
            p.chance = num(o, "Chance", 100);
            p.maxCount = num(o, "MaxCount", 3);
            p.range = num(o, "Range", 0);
            p.position = num(o, "GeneratePosition", 0);
            b3_.generators.emplace_back(x, y, p);
        } else if (type == 6014) {
            b3_.handlers.emplace_back(x, y, num(o, "NextPage", -1), num(o, "RequiredCorrectWayCount", 0));
        } else if (type == 6015) {
            b3_.flags.emplace_back(x, y);
        }
    }
}

void LevelViewer::updateBatch3() {
    if (dyingTicks_ > 0) return;
    const float px = player_.x(), py = player_.y(), ph = player_.height();
    const float ml = px - Player::kHalfWidth, mr = px + Player::kHalfWidth, mt = py - ph, mb = py;
    const float camL = static_cast<float>(camX_), camT = static_cast<float>(camY_);
    const float camR = camL + screenLayout().worldW, camB = camT + screenLayout().worldH;
    const float stageW = static_cast<float>(level_.widthTiles * T);

    // Enemy Generators.
    for (EnemyGenerator& g : b3_.generators) {
        const int id = g.spawnId();
        Enemy::Kind kind;
        if (!enemyKind(id, kind)) { g.tick(1 << 20, 99); continue; }  // not an enemy we can make yet: runs, spawns nothing
        const int pos = g.params().position;
        if ((pos == 0 || pos == 3) && g.params().range != 1 && (g.x() < camL - 256 || g.x() > camR + 256)) continue;  // ours
        int alive = 0;
        for (const Enemy& e : enemies_)
            if (e.type() == id && e.state() != Enemy::State::Gone) ++alive;
        const int rollA = static_cast<int>(objRand()), rollB = static_cast<int>(objRand());
        if (!g.tick(static_cast<int>(objRand()), alive)) {
            g.place(camL, camT, camR, camB, stageW, rollA, rollB);  // keeps a Range 1 generator on the camera
            continue;
        }
        g.place(camL, camT, camR, camB, stageW, rollA, rollB);
        enemies_.emplace_back(kind, g.spawnX(), g.spawnY());
        enemies_.back().setType(id);
        enemies_.back().setLevelBottom(static_cast<float>(level_.heightTiles * T));
        enemies_.back().activate(px);
    }

    // Loop Flags hand themselves to a Loop Handler, Loop Handlers send Mario back when the way was wrong.
    for (size_t i = 0; i < b3_.flags.size(); ++i) {
        LoopFlag& f = b3_.flags[i];
        if (!f.tick(f.touches(ml, mt, mr, mb))) continue;
        const int h = f.findHandler(b3_.handlers);
        if (h >= 0) b3_.handlers[static_cast<size_t>(h)].addFlag(static_cast<int>(i));
    }
    for (LoopHandler& h : b3_.handlers) {
        if (!h.tick(h.touches(ml, mt, mr, mb))) continue;
        ++b3_.loops;
        const float dx = h.shift();
        player_.spawn(px + dx, py);
        camX_ = prevCamX_ = std::clamp(camX_ + dx, 0.0, std::max(0.0, static_cast<double>(stageW - screenLayout().worldW)));
        break;
    }
}

}  // namespace mvr
