#pragma once
#include <vector>
#include "game/objects/NoteBlock.h"

namespace mvr {

// Play-state data of the note / music / marimba blocks (rules and evidence: game/objects/NoteBlock.h; the viewer side is
// game/states/LevelViewerNotes.cpp). No SDL here so test programs can include it.
struct NoteState {
    struct Anim { int tx, ty, t, dir; };  // dir -1 = hit from below / side (up), +1 = landed on (dip)
    struct Hit { NoteKind kind; int tx, ty, key, program, dir; };

    std::vector<NoteTuner> tuners;
    std::vector<std::pair<int, int>> octaves;  // program -> octave, from every Tuner's "Octave" (2.1, stage-wide)
    std::vector<Anim> anims;
    std::vector<Hit> log;  // every hit since the level started (tests read it; capped)
    int hits = 0;
    int sideCooldown = 0;

    void reset() { tuners.clear(); octaves.clear(); anims.clear(); log.clear(); hits = 0; sideCooldown = 0; }

    // Vertical offset of a block's drawing, px (negative = up).
    int offset(int tx, int ty) const {
        for (const Anim& a : anims)
            if (a.tx == tx && a.ty == ty) {
                const int k = a.t < note::kAnimTicks / 2 ? a.t : note::kAnimTicks - a.t;
                return a.dir < 0 ? -k / 2 * 2 : (k > 0 ? note::kDip : 0);
            }
        return 0;
    }
};

}  // namespace mvr
