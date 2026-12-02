// LevelViewer: doors (EventObject 6023), keys (Item 2025) and P-switches (EventObject 6020).
//
// Evidence
//   Door       EventObject 6023, class 0x1787. Properties Locked (+0xf4), PairIndex (+0xfc), ResetStage (+0x100),
//              PSwitchDoor (+0x101), StageName (Door::vfunction2 @ 0x004ff820). Pairing: FUN_00468fb0 walks the stage's
//              event list and takes the first other door with the same PairIndex. Entering: GameStateEnterDoor; on a
//              key unlock the door calls event 0x5c, clears Locked on itself and on its pair and plays "DoorUnlock"
//              (Door::vfunction32 @ 0x004fff60); "DoorLocked" / "DoorOpen" are the other two names (Game.c preload).
//              Door frames: MapObject.sprite 57 (closed), 60 (locked), 61 (opened with a key), 120/124 (P door frame
//              when its switch is off, locked/open), 121/125/126 (P door, switch on) — Door::vfunction223 @ 0x004ffbd0.
//   Key        Item 2025 (DoorKey). Item.sprite frames 22-25. Collecting one adds a key to Mario (the original keeps them
//              on the Player, Player::vf22; the HUD counter is kept). Up at a locked door sends a key flying to that
//              door (KeyFlight in game/objects/DoorKey.h: 16-tick hop, 60-tick travel [C]); on arrival the pair unlocks and
//              "DoorUnlock" plays. Which key / which door is picked ("the door touched") is [I].
//   KeyCoin    Item 2024 (DoorKeyCoin): a coin (vfunction45 @ 0x00500740 plays "Coin", case 0x24). Mapped to Coin.
//   P-Switch   EventObject 6020. Event 0x38 sets the stage P timer (+0x11c) to 0x2d0 = 720 ticks and plays "Cannon"
//              (PSwitch::vfunction204 @ 0x0059dd20); the timer counts down once per tick (FUN_0047fd30 @ 0x0047fd30).
//              MapObject.sprite 54/55 (idle) and 56 (pressed) — PSwitch::vfunction223 @ 0x0059e120.
// The P timer also freezes spinning coins (Item draw in LevelViewer::drawItems) and conveyor belts. P Blocks (tiles 81 ->
// 80 while the timer runs) are swapped by pressPBlocks / releasePBlocks below (B14, rule [guess] in StageTiles.h).
// ResetStage reloads the stage in the original; ours is a full respawn (inferred).
#include "game/states/LevelViewer.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include "engine/audio/Audio.h"
#include "engine/render/TextureCache.h"

namespace mvr {

namespace fs = std::filesystem;
static constexpr int T = Level::kTileSize;
static constexpr int kPSwitchTicks = 0x2d0;  // 720 ticks (confirmed)
static constexpr float kDoorHalfWidth = 8.0f;
static constexpr float kDoorHeight = 32.0f;

bool LevelViewer::doorUnlocked(int stage, int pair) const {
    for (const auto& u : unlockedDoors_)
        if (u.first == stage && u.second == pair) return true;
    return false;
}

// The original's HUD collectible bar (FUN_00481300) draws a stage counter from Stage+0x338. Keys are the stage's
// collectible here, so the bar shows keys held / locked pairs still closed (our stand-in for the flying key).
int LevelViewer::lockedDoorPairs() const {
    std::vector<int> pairs;
    for (const DoorInfo& d : doors_)
        if (d.locked && !doorUnlocked(stage_, d.pair) &&
            std::find(pairs.begin(), pairs.end(), d.pair) == pairs.end())
            pairs.push_back(d.pair);
    return static_cast<int>(pairs.size());
}

void LevelViewer::spawnDoors() {
    doors_ = parseDoors(level_.raw);
    pSwitches_ = parsePSwitches(level_.raw);
    doorCooldown_ = 0;
    pSwitchTicks_ = 0;  // GameStateStageIntro clears the stage P timer @0x11c (confirmed)
    pSwitchArmed_ = true;
    pBlocks_.release();  // a new level's tiles are fresh: forget the old turned indices without reverting them
}

// P Block swap (B14). Rule in StageTiles.h (PBlockSystem): inactive 81 -> solid 80 for the P timer, then back.
void LevelViewer::pressPBlocks() {
    const int w = level_.widthTiles;
    for (size_t i : pBlocks_.press(level_.tiles))
        setTile(static_cast<int>(i % w), static_cast<int>(i / w), PBlockSystem::kSolid);
}

void LevelViewer::releasePBlocks() {
    const int w = level_.widthTiles;
    for (size_t i : pBlocks_.release())
        if (level_.tiles[i] == PBlockSystem::kSolid)
            setTile(static_cast<int>(i % w), static_cast<int>(i / w), PBlockSystem::kInactive);
}

void LevelViewer::resetDoors() {
    cc_ = {};  // clear conditions start again with every attempt (new level, lost life, play-test)
    ccDown_.clear();
    ccNotMetTicks_ = ccBuzzCooldown_ = 0;
    ccMetMask_ = 0;
    keys_ = 0;
    keyFlights_.clear();
    unlockedDoors_.clear();
    resetBlockTiles();  // Donut and Flip timers start over (B15); the tiles themselves come back from pristineTiles_
    releasePBlocks();  // back to inactive before the timer is cleared (the tiles are still this level's)
    pSwitchTicks_ = 0;
    pSwitchArmed_ = true;
    pSwitches_ = parsePSwitches(level_.raw);  // the stage restarts: switches back where placed, not pressed
    heldPSwitch_ = -1;
    doorCooldown_ = 0;
    prevUp_ = false;
}

// The StageName of a pipe or door ("Main", "Sub1".."Sub4", or this level file's own name).
int LevelViewer::findStageIndex(const std::string& name) const {
    if (name.empty()) return -1;
    if (isMainStageName(name)) return 0;  // "MainStage" (what the editor writes) or "Main"
    for (int s = 1; s < kStageCount; ++s)
        if (name == stageName(s) && stageExists(s)) return s;
    if (current_ < levelFiles_.size() && fs::path(levelFiles_[current_]).stem().string() == name) return 0;
    return -1;
}

// A stage's raw object lists, whether it is open or waiting in mainStage_ / subStages_.
const nlohmann::json* LevelViewer::stageObjectsJson(int stage) const {
    if (stage == stage_) return &level_.raw;
    if (stage == 0) return mainStage_.raw.is_object() ? &mainStage_.raw : nullptr;
    if (stage < 0 || stage >= kStageCount) return nullptr;
    const std::string name = stageName(stage);
    if (subStages_.is_array())
        for (const auto& s : subStages_)
            if (s.is_object() && s.value("Name", std::string()) == name) return &s;
    return nullptr;
}

bool LevelViewer::findDoorInStage(int stage, int pair, float excludeX, float excludeY, float& outX, float& outY) const {
    const nlohmann::json* raw = stageObjectsJson(stage);
    if (!raw) return false;
    for (const DoorInfo& d : parseDoors(*raw)) {
        if (d.pair != pair) continue;
        if (std::fabs(d.x - excludeX) < 0.01f && std::fabs(d.y - excludeY) < 0.01f) continue;
        outX = d.x;
        outY = d.y;
        return true;
    }
    return false;
}

void LevelViewer::updateDoors() {
    if (pSwitchTicks_ > 0 && --pSwitchTicks_ == 0) releasePBlocks();  // the P timer ran out
    if (doorCooldown_ > 0) --doorCooldown_;

    // P-Switch (Door.h PSwitchInfo): carried like the POW, falls and bounces (CarryBody), pressed once by a stomp.
    if (heldPSwitch_ >= static_cast<int>(pSwitches_.size()) || (heldPSwitch_ >= 0 && !pSwitches_[static_cast<size_t>(heldPSwitch_)].carried))
        heldPSwitch_ = -1;
    const float hw = player_.halfWidth(), px = player_.x(), py = player_.y(), ph = player_.height();
    if (heldPSwitch_ >= 0) {
        PSwitchInfo& hs = pSwitches_[static_cast<size_t>(heldPSwitch_)];
        const float handX = px + player_.facing() * (hw + 8.0f);  // hand spot ours, as the POW's
        if (!canCarry()) {
            const float f = static_cast<float>(player_.facing());
            if (input_.down) { hs.x = handX; hs.y = py; hs.release(0.0f, 0.0f); }  // 0x6a place
            else if (input_.up) hs.release(f * 1.0f, -8.0f);                         // 0x6b kick up
            else { hs.release(f * 3.3f, -2.0f); kickPoseTicks_ = 8; }               // 0x37 kick
            playSE("Kicked");
            heldPSwitch_ = -1;
            carryCooldown_ = 16;
        } else {
            hs.x = handX;
            hs.y = py;
        }
    }
    const CarryBody::SolidFn solid = [this](int tx, int ty) {
        const TileCollision c = collisionAt(tx, ty);
        return c == TileCollision::Solid || c == TileCollision::SemiSolid;
    };
    const float stageH = static_cast<float>(level_.heightTiles * Level::kTileSize);
    for (size_t i = 0; i < pSwitches_.size(); ++i) {
        PSwitchInfo& s = pSwitches_[i];
        if (s.carried) continue;
        const bool overX = px - hw <= s.x + 8.0f && s.x - 8.0f <= px + hw;
        if (dyingTicks_ == 0 && overX && !s.pressed) {
            // Stomp: falling, feet within the top few pixels of the 16 px switch (0x38) [I band]. Once per switch [C].
            if (player_.vy() > 0.0f && py >= s.y - 16.0f && py <= s.y - 16.0f + 6.0f) {
                s.pressed = true;
                pSwitchTicks_ = kPSwitchTicks;
                pressPBlocks();
                playSE("Cannon");  // PSwitch::vfunction53 case 0x38 / vfunction204 (confirmed)
                continue;
            }
            // Pick up from the side, like a shell (card CarryObject 0x1) [I: the P-Switch answers the carry messages].
            if (!holding() && carryCooldown_ == 0 && !s.airborne() && canCarry() && py > s.y - 16.0f + 2.0f && py - ph < s.y) {
                s.hold();
                heldPSwitch_ = static_cast<int>(i);
                continue;
            }
        }
        if (s.move(stageGravity_, stageH, solid)) s.bounce();
    }
}

// Up on a door. Locked doors need a key (spent on the pair); P doors need the stage P timer. Pairing and the
// sub-stage travel follow Door / GameStateEnterDoor; the key inventory and the exact frame of the teleport are ours.
bool LevelViewer::enterDoor() {
    if (!playing_ || !input_.up || prevUp_ || doorCooldown_ > 0 || dyingTicks_ > 0) return false;
    const float px = player_.x(), py = player_.y();
    for (size_t i = 0; i < doors_.size(); ++i) {
        const DoorInfo& d = doors_[i];
        if (std::fabs(px - d.x) > kDoorHalfWidth + player_.halfWidth()) continue;
        if (py < d.y - kDoorHeight || py > d.y + 2.0f) continue;

        const bool locked = d.locked && !doorUnlocked(stage_, d.pair);
        if (d.pSwitchDoor && pSwitchTicks_ <= 0) {
            playSE("DoorLocked");  // Game.c preload (confirmed name)
            prevUp_ = true;
            doorCooldown_ = 20;
            return true;
        }
        if (locked && keys_ > 0) {
            // The key leaves Mario and flies to THIS door (the one he touched [I]); the pair unlocks when it arrives
            // (KeyFlight, DoorKey.h). One key per door pair at a time.
            bool flying = false;
            for (const KeyFlight& f : keyFlights_) flying = flying || (f.stage() == stage_ && f.pair() == d.pair);
            if (!flying) {
                --keys_;
                keyFlights_.emplace_back(px, py - 16.0f, d.x, d.y - 16.0f, d.pair, stage_, d.stage.empty() ? -1 : findStageIndex(d.stage));
            }
            prevUp_ = true;
            doorCooldown_ = 20;
            return true;
        }
        if (locked && keys_ <= 0) {
            playSE("DoorLocked");
            prevUp_ = true;
            doorCooldown_ = 20;
            return true;
        }

        int destStage = stage_;
        float tx = 0, ty = 0;
        bool found = false;
        if (!d.stage.empty()) {
            const int s = findStageIndex(d.stage);
            if (s >= 0) {
                destStage = s;
                found = findDoorInStage(destStage, d.pair, -1e9f, -1e9f, tx, ty);
            }
        } else {
            found = findDoorInStage(stage_, d.pair, d.x, d.y, tx, ty);
            // A door without StageName can still be the return end of a door elsewhere that names this stage.
            if (!found) {
                for (int s = 0; s < kStageCount && !found; ++s) {
                    if (s == stage_ || !stageExists(s)) continue;
                    const nlohmann::json* raw = stageObjectsJson(s);
                    if (!raw) continue;
                    for (const DoorInfo& o : parseDoors(*raw)) {
                        if (o.pair != d.pair || findStageIndex(o.stage) != stage_) continue;
                        destStage = s;
                        tx = o.x;
                        ty = o.y;
                        found = true;
                        break;
                    }
                }
            }
        }

        playSE("DoorOpen");  // GameStateEnterDoor (confirmed name)
        if (!found) {
            // "Error: Lost doors (Critical)" in the original; the door animates but does not move Mario.
            prevUp_ = true;
            doorCooldown_ = 20;
            return true;
        }

        stats::bump(stats::Doors);
        if (destStage != stage_) {
            const bool big = player_.big();
            const powerup::Form form = form_;
            keepPower_ = true;
            switchStage(destStage);
            spawnX_ = tx;
            spawnY_ = ty;
            keepPower_ = true;
            player_.setBig(big);
            setForm(form);
            respawn();
            player_.setBig(big);
            setForm(form);
        } else if (d.resetStage) {
            // ResetStage reloads the stage in the original (GameStateEnterDoor's ResetDoor path, inferred). Keeping
            // the spawn point as it was so the door does not become a checkpoint.
            const float sx = spawnX_, sy = spawnY_;
            spawnX_ = tx;
            spawnY_ = ty;
            keepPower_ = true;
            respawn();
            spawnX_ = sx;
            spawnY_ = sy;
        } else {
            player_.spawn(tx, ty);
            prevPX_ = player_.x();
            prevPY_ = player_.y();
            followCamera(true);
        }
        prevUp_ = true;
        doorCooldown_ = 20;
        return true;
    }
    return false;
}

// Keys in flight (Door::vf38 state 0x5d, DoorKey::vf133): on arrival both doors of the pair unlock and "DoorUnlock" plays.
void LevelViewer::updateKeyFlights() {
    for (KeyFlight& f : keyFlights_) {
        if (!f.tick()) continue;
        if (f.stage() == stage_) {
            unlockDoorPair(stage_, f.pair());
            for (DoorInfo& d : doors_) if (d.pair == f.pair()) d.locked = false;
        } else {
            unlockDoorPair(f.stage(), f.pair());
        }
        // the far end of the pair (another stage) opens too: Door::vf38 clears +0xfc on the paired door
        if (f.farStage() >= 0 && f.farStage() != f.stage()) unlockDoorPair(f.farStage(), f.pair());
        // A door without StageName can be the return end of a door elsewhere that names this stage: that one opens too
        // (the same search enterDoor does for the far end).
        for (int s = 0; s < kStageCount; ++s) {
            if (s == f.stage() || !stageExists(s)) continue;
            const nlohmann::json* raw = stageObjectsJson(s);
            if (!raw) continue;
            for (const DoorInfo& o : parseDoors(*raw))
                if (o.pair == f.pair() && findStageIndex(o.stage) == f.stage()) unlockDoorPair(s, f.pair());
        }
        playSE("DoorUnlock");
    }
    keyFlights_.erase(std::remove_if(keyFlights_.begin(), keyFlights_.end(), [](const KeyFlight& f) { return f.arrived(); }),
                      keyFlights_.end());
}

void LevelViewer::drawKeyFlights(int cx, int cy) {
    if (keyFlights_.empty()) return;
    const SpriteSheet* sheet = nullptr;
    SDL_Texture* tex = nullptr;
    const int fi = KeyFlight::spriteFrame(static_cast<int>(tick_));
    if (!sheetWithFrame("Item", fi, sheet, tex)) return;
    for (const KeyFlight& f : keyFlights_)
        if (f.stage() == stage_) drawFrame(sheet, tex, fi, f.x(), f.y(), cx, cy);
}

void LevelViewer::drawDoors(int cx, int cy) {
    if (doors_.empty() && pSwitches_.empty()) return;
    const SpriteSheet* mo = objectSheet("MapObject");
    SDL_Texture* tex = mo ? sheetTexture("MapObject", mo) : nullptr;
    if (!mo || !tex) return;
    for (size_t i = 0; i < doors_.size(); ++i) {
        const DoorInfo& d = doors_[i];
        const bool opened = doorUnlocked(stage_, d.pair);
        int frame;
        if (d.pSwitchDoor) {
            if (pSwitchTicks_ <= 0) frame = d.locked ? 124 : 120;       // the switch is off: frame / locked frame
            else frame = d.locked && !opened ? 125 : opened ? 126 : 121;  // the switch is on: P door
        } else if (d.locked && !opened) {
            frame = 60;  // red keyhole
        } else if (opened) {
            frame = 61;  // green keyhole (opened with a key)
        } else {
            frame = 57;  // closed green door
        }
        drawFrame(mo, tex, frame, d.x, d.y, cx, cy);
    }
    for (const PSwitchInfo& s : pSwitches_) {
        const int frame = s.pressed ? 56 : 54 + static_cast<int>((tick_ / 12) % 2);  // a pressed switch stays flat [I]
        drawFrame(mo, tex, frame, s.x, s.y, cx, cy);
    }
}

}  // namespace mvr
