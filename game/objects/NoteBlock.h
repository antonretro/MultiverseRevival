#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace mvr {

// Note Block (tile 4), Music Block (tile 168), Marimba Block (tile 256) and the Music Block Tuner (EventObject 6061).
// Status labels: C confirmed from the decomp, I inferred, O ours.
//
// What the Demo 2.1 decomp shows (all addresses Demo 2.1):
//   - Tiles 4 and 0xA8 (168) share one class in the tile table (FUN_00599e90 returns 6 for both; FUN_005999f0 is the
//     "is a note / music block" test) and both are solid (FUN_00599850).                                              (C)
//   - Every hit on such a tile goes through FUN_0058cc60(mover, tx, ty, hitter): Mario's head scan (FUN_00563aa0, every
//     tile column over his head), his sides and other movers (FUN_004818b0 case 6, FUN_004975c0 case 6).             (C)
//   - Tile 4 then plays "HitBlock" (FUN_0051fff0 + FUN_005734f0) and nothing else: a Note Block is silent apart from
//     the bump sound.                                                                                                 (C)
//   - Tile 168 sends a MIDI note instead (BASS_MIDI_StreamEvent on the music-block stream, FUN_0060be00): the key is
//     (octave * 12 + semitone) with semitone = levelHeightInTiles - ty - 3, i.e. one semitone per tile row, higher up
//     is higher; octave = 4 for a hitter whose byte +0x7c is 0, else 2 (+0x7c is the "big" flag: the brick-break test in
//     FUN_004818b0 reads it); length 30, or 60 when byte +0x7d is set (meaning unknown, not modelled).              (C numbers, I meaning of +0x7c)
//   - The instrument is a General MIDI program set on the stream (FUN_005578b0 maps an object type to a program); the
//     Tuner (class MusicBlockTuner, id 0x17AD = 6061, holds one string) is edited from the 128 General MIDI names
//     "Piano 1" ... "Gun Shot" (list in the function @004293c0).                                                      (C names)
// What the decomp does not give us, so it is ours:
//   - Landing bounce: vy = -7.4 (-10.7 with jump held), the Spring's numbers (nearest confirmed bounce).               (I)
//     Rechecked 2026-12: a fall onto tile 4/0xA8 with open space above (@005706bd) only calls the lander's vtable +8 with
//     code 3 at the block; no vy constant sits there, so the Spring numbers stay. "Marimba" appears in Demo 2.1 only as
//     General MIDI name #12 in the Tuner list (@004293c0); v7.8 / v5.22 have no note, music or marimba strings.
//   - Which blocks a Tuner tunes: the nearest Tuner at or to the left of the block (any row), none = Piano 1.        (O)
//   - The Tuner's property name: "Instrument" (a name or a number); "Name" and "Program" are read too.               (O)
//   - Marimba Block 256: the editor names it so (v7.8 tile table) and the wiki dates it to 7.29; it plays like a Music
//     Block with the Marimba (program 12) and ignores the Tuner. In Demo 2.1 tile 0x100 is plain solid ground.        (I)
//   - Side hit: block bump and sound; in the air Mario is also shoved back 1.2 px/tick.                               (O)
//   - The block dips 2 px when landed on, goes up when hit from below (same 8-tick motion as a brick bump).           (I)
//   - Tiles 164-167 ("Jump1-4") and 169-171 ("Music Block2-4") are in the original's tile table (docs/data/tile_names.txt) but
//     not in the Demo 2.1 class table (FUN_00599e90 has only 4 and 0xA8), so they come from a newer build. We treat 164-167
//     as Note Blocks and 169-171 as Music Blocks, solid like their siblings; the Spring-based landing bounce applies.   (I)
//   - Red blocks (Music 168 and 169-171) launch Mario 1.5x higher than tan ones (no warp: nothing points to one).      (I, coordinator decision)
//   - Enemies standing on any note block hop off it (vy -6, x1.5 on red); items are not moved.                        (I)
//   - Custom Block BounceOnHit (900-907) waits for the Custom Blocks feature (E2).                                     (TODO)
enum class NoteKind { None, Note, Music, Marimba };

inline NoteKind noteKind(uint16_t tile) {
    switch (tile) {
        case 4: return NoteKind::Note;
        case 164: case 165: case 166: case 167: return NoteKind::Note;   // "Jump1-4" in the tile table (tan bouncy blocks) [I]
        case 168: return NoteKind::Music;
        case 169: case 170: case 171: return NoteKind::Music;           // "Music Block2-4" (red) [I]
        case 256: return NoteKind::Marimba;
        default: return NoteKind::None;
    }
}

namespace note {
constexpr float kBounce = -7.4f, kBounceHeld = -10.7f;  // I (Spring DAT_007eb4f0 / DAT_007eb4f8)
constexpr float kMusicBoost = 1.5f;                     // I: red Music blocks (168-171) launch 1.5x higher than tan ones (coordinator decision)
constexpr float kEnemyBounce = -6.0f;                   // I: an enemy standing on / landing on a block hops (smaller than Mario's -7.4)
constexpr float kSideShove = 1.2f;                      // O
constexpr int kAnimTicks = 8;                           // I
constexpr int kDip = 2;                                 // px, I
constexpr int kLength = 30;                             // C: the key-down length in ticks (60 with byte +0x7d)
constexpr int kVelocity = 100;                          // O (the velocity byte is the stream's, not found)
constexpr int kMarimba = 12;                            // General MIDI program "Marimba" (list index, C)
}  // namespace note

// True for the red blocks: Music Block 168-171 (not the Marimba Block). They launch 1.5x higher (I).
inline bool isRedNote(uint16_t tile) { return tile == 168 || (tile >= 169 && tile <= 171); }

// MIDI key of a hit (C): octave * 12 + (levelHeightTiles - ty - 3), octave 4 for small Mario, 2 for big (I).
int noteKey(int levelHeightTiles, int ty, bool big);
int noteKeyAt(int levelHeightTiles, int ty, int octave);  // same, with the octave given (a Tuner's "Octave" entry)

// N-5 (12-16): the INSTRUMENT is the hitter's: FUN_0058cc60 @0058cd92 calls FUN_005578b0(hitter+0x34), the hitter's object
// type, and plays that General MIDI program on the MIDI channel of the same number (BASS_MIDI_StreamEvent(chan = program,
// MIDI_EVENT_PROGRAM, program); the stream has 128 channels, FUN_0060b7d0 BASS_MIDI_StreamCreate(0x80, ...)) [C]. Mario, Luigi,
// the Toads and Peach (7001-7006, read from Demo 2.1's Mario object at run time) are 114, Steel Drums. -1 = a type the
// table does not list: 2.1 sends its note to channel -1, which BASS refuses, so it is silent [C table, I silence].
constexpr int kPlayerHitterType = 7001;
int hitterProgram(int objectType);
// A program whose channel is the 10th of its 16 (9, 25, 41, ...) is a GM drum channel in BASSMIDI: it plays the drum kit.
inline bool drumChannel(int program) { return program >= 0 && program % 16 == 9; }

// General MIDI programs by the Tuner's names (C list). -1 when the text is not one (case is ignored; a plain number
// 0..127 is taken as the program).
int programByName(const std::string& text);
const char* programName(int program);  // "" outside 0..127

struct NoteTuner {
    float x = 0, y = 0;
    int program = -1;  // ours (MVR-only "Instrument" / "Name" / "Program"); -1 = none, the hitter's instrument plays
};

// The program a Music Block at world x is forced to by OUR Tuner instrument: the nearest Tuner at or left of it (+ half
// a tile) that has one, else -1 (the hitter's instrument, as in 2.1) (O; no archive level uses it).
int tunedProgram(const std::vector<NoteTuner>& tuners, float blockX);

// Demo 2.1's Tuner (MusicBlockTuner 0x17ad) has ONE property, "Octave" (FUN_004ffbf0), a string like "1|1,127|1": pairs
// "program|octave" split at ',' then '|'; a pair of exactly two parts sets the stage's octave for that program
// (FUN_004ffd60, map at the stage + 0x13c), for EVERY music block in the stage, wherever the Tuner stands. A hit looks the
// hitter's program up there; not found or -1 -> 4 small / 2 big [C]. Later pairs and Tuners overwrite earlier ones [I].
void parseTunerOctaves(const std::string& text, std::vector<std::pair<int, int>>& programOctave);
int tunedOctave(const std::vector<std::pair<int, int>>& programOctave, int program, int fallback);

}  // namespace mvr
