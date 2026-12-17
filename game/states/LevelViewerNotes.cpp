// LevelViewer: Note Block (tile 4), Music Block (168), Marimba Block (256) and the Music Block Tuner (6061).
// The rules, numbers and their evidence labels (confirmed / inferred / ours) are in game/objects/NoteBlock.h; this file
// reads the Tuners, bounces Mario off a block he lands on, bonks him from the side and plays the note.
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include "engine/audio/Audio.h"
#include "game/states/LevelViewer.h"

namespace mvr {

static constexpr int T = Level::kTileSize;

void LevelViewer::spawnNotes() {
    notes_.reset();
    auto it = level_.raw.find("EventObject");
    if (it == level_.raw.end() || !it->is_array()) return;
    for (const nlohmann::json& o : *it) {
        if (!o.is_object() || o.value("Type", 0) != 6061) continue;
        NoteTuner t;
        t.x = static_cast<float>(o.value("X", 0.0));
        t.y = static_cast<float>(o.value("Y", 0.0));
        if (auto oc = o.find("Octave"); oc != o.end() && oc->is_string())  // 2.1's one Tuner property (NoteBlock.h) [C]
            parseTunerOctaves(oc->get<std::string>(), notes_.octaves);
        for (const char* key : {"Instrument", "Name", "Program"}) {
            auto p = o.find(key);
            if (p == o.end()) continue;
            int program = -1;
            if (p->is_string()) program = programByName(p->get<std::string>());
            else if (p->is_number_integer()) program = p->get<int>();
            if (program >= 0 && program < 128) { t.program = program; break; }
        }
        notes_.tuners.push_back(t);
    }
}

// One hit on a note / music / marimba block. dir: -1 from below, 0 from the side, +1 landed on. hitterType: the map type of
// what hit it (the player = 7001; a shell its enemy's type), which picks the instrument as in 2.1 (NoteBlock.h, N-5).
void LevelViewer::noteHit(int tx, int ty, int dir, int hitterType) {
    const NoteKind kind = noteKind(level_.tileAt(tx, ty));
    if (kind == NoteKind::None) return;
    int program = 0, key = 0;
    if (kind == NoteKind::Note) {
        playSE("HitBlock");  // FUN_0058cc60: tile 4 plays only this (confirmed)
    } else {
        // Instrument: ours first (Marimba Block, a Tuner "Instrument"), else the hitter's program (2.1) [C].
        const int tuned = kind == NoteKind::Marimba ? note::kMarimba : tunedProgram(notes_.tuners, tx * T + T / 2.0f);
        program = tuned >= 0 ? tuned : hitterProgram(hitterType);
        // Octave: the stage's Tuner "Octave" entry for this program, else 4 small / 2 big (+0x7c of the hitter: only the
        // player is ever big; a shell is "small") [C].
        const bool big = hitterType == kPlayerHitterType && player_.big();
        key = noteKeyAt(level_.heightTiles, ty, tunedOctave(notes_.octaves, program, big ? 2 : 4));
        // A program 2.1 has no entry for (-1) sends to channel -1, which BASS refuses: no sound [I]. Velocity: 2.1 uses the
        // music-block stream's byte (+0x50, value not found) and scales the font by the music volume; ours 100 and the
        // MUSIC volume (playNote) [O / C].
        if (!scenery_ && program >= 0)
            Audio::get().playNote(program, key, note::kLength * 1000 / 60, note::kVelocity);  // silent behind the title (setScenery; playNote ignores the SE mute)
    }
    ++notes_.hits;
    if (notes_.log.size() < 256) notes_.log.push_back({kind, tx, ty, key, program, dir});
    notes_.anims.erase(std::remove_if(notes_.anims.begin(), notes_.anims.end(), [&](const NoteState::Anim& a) { return a.tx == tx && a.ty == ty; }),
                       notes_.anims.end());
    notes_.anims.push_back({tx, ty, 0, dir > 0 ? 1 : -1});
    if (dir < 0)  // anything standing on the block is knocked off, like a brick bump
        knockEnemiesOnBlock(tx, ty);
}

// Enemies that stand on a note block hop off it [I]: feet on the block's top, over its columns, on the ground.
void LevelViewer::bounceEnemies() {
    for (Enemy& e : enemies_) {
        if (e.state() != Enemy::State::Walk || e.kind() == Enemy::Kind::Piranha || !e.standing()) continue;
        const int ty = static_cast<int>(std::lround(e.y() / T));
        if (std::fabs(e.y() - ty * T) >= 1.0f) continue;
        const int tx = static_cast<int>(std::floor(e.x() / T));
        if (noteKind(level_.tileAt(tx, ty)) == NoteKind::None || solidCovers(tx, ty)) continue;  // under a Solid 1027: gone (2.1)
        e.bounce(note::kEnemyBounce * (isRedNote(level_.tileAt(tx, ty)) ? note::kMusicBoost : 1.0f));
    }
}

void LevelViewer::updateNotes() {
    bounceEnemies();
    for (NoteState::Anim& a : notes_.anims) ++a.t;
    notes_.anims.erase(std::remove_if(notes_.anims.begin(), notes_.anims.end(), [](const NoteState::Anim& a) { return a.t >= note::kAnimTicks; }),
                       notes_.anims.end());
    if (notes_.sideCooldown > 0) --notes_.sideCooldown;
    if (dyingTicks_ > 0) return;

    const float px = player_.x(), py = player_.y();
    // Landing: standing on a block bounces him (-7.4, -10.7 with jump held; inferred from the Spring).
    if (player_.onGround() && player_.vy() >= 0) {
        const int ty = static_cast<int>(std::lround(py / T));
        if (std::fabs(py - ty * T) < 1.0f) {
            int best = -1;
            for (int tx = static_cast<int>(std::floor((px - player_.halfWidth() + 1) / T)); tx <= static_cast<int>(std::floor((px + player_.halfWidth() - 1) / T)); ++tx)
                if (noteKind(level_.tileAt(tx, ty)) != NoteKind::None && !solidCovers(tx, ty) &&
                    (best < 0 || std::fabs(px - (tx * T + T / 2.0f)) < std::fabs(px - (best * T + T / 2.0f))))
                    best = tx;
            if (best >= 0) {
                noteHit(best, ty, 1);
                const float boost = isRedNote(level_.tileAt(best, ty)) ? note::kMusicBoost : 1.0f;  // [I]
                player_.push(player_.vx(), (input_.jump ? note::kBounceHeld : note::kBounce) * boost);
                return;
            }
        }
    }
    // Side: pushing into a block bumps it (and shoves Mario back when he is in the air; ours).
    if (notes_.sideCooldown == 0 && input_.left != input_.right) {
        const int dir = input_.right ? 1 : -1;
        const int tx = static_cast<int>(std::floor((px + dir * (player_.halfWidth() + 1)) / T));
        for (float y : {py - 3.0f, py - player_.height() + 2.0f}) {
            const int ty = static_cast<int>(std::floor(y / T));
            if (noteKind(level_.tileAt(tx, ty)) == NoteKind::None || solidCovers(tx, ty)) continue;
            noteHit(tx, ty, 0);
            notes_.sideCooldown = 12;
            if (!player_.onGround()) player_.push(-dir * note::kSideShove, player_.vy());
            break;
        }
    }
}

}  // namespace mvr
