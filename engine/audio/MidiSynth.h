#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace mvr {

// Music library MIDI player (ours): a Standard MIDI File rendered through a SoundFont 2 bank into PCM, so a .mid plays
// like any other BGM track (decoded whole, looped sample-exact by Audio). The original only uses its sound font for the
// music blocks (BASSMIDI + Resources/Soundfont/default.SF2, see NoteSynth.h); playing whole MIDI songs is ours.
//
// SoundFont support: presets / instruments / zones with key and velocity ranges, global zones, sample offsets and loop
// modes, root key / tuning / scale tuning, attenuation (x0.4 like FluidSynth), pan, volume envelope (delay, attack,
// hold, decay, sustain, release, key-scaled hold / decay), exclusive classes, a static low-pass filter (initialFilterFc /
// Q). Not done: modulation envelope, LFOs, chorus / reverb, custom modulators (the default velocity / volume curves are
// used).
// MIDI support: format 0 / 1, tempo map, note on / off, program + bank select (channel 10 = drum bank 128), volume,
// expression, pan, sustain pedal, pitch bend + RPN 0 range, reset / all notes off.
// Loop points, first found wins: CC111 (RPG Maker: loop start, the end of the song is the loop end), markers
// "loopStart" / "loopEnd" (any case, also "LoopStart"), "[" / "]" (FF style).

class SoundFont {
public:
    // nullptr when the file is not a usable SF2.
    static std::shared_ptr<SoundFont> load(const std::vector<uint8_t>& bytes);
    struct Data;
    std::shared_ptr<Data> d;
    int presetCount() const;
    std::string name() const;
};

struct MidiRender {
    std::vector<int16_t> pcm;  // interleaved stereo at the requested rate
    int64_t frames = 0;
    int64_t loopBegin = 0, loopEnd = 0;  // frames; loopEnd 0 = loop the whole thing
    bool hasLoopMarkers = false;
};

// true when the bytes start like a MIDI file ("MThd" or an RMID wrapper).
bool isMidi(const std::vector<uint8_t>& bytes);
// Renders a song a piece at a time (the game plays while a worker thread renders). Layout of the main track:
//   looping songs : [0, loopEnd) = intro + one loop body (loopBegin..loopEnd); totalFrames() == loopEnd.
//   other songs   : the song plus a 2 s release tail; loopBegin 0, loopEnd = the song's end (the tail plays when the
//                   track is not looped, e.g. a jingle).
// After the main track a looping song has a "seam": the first seamFrames() of the body as heard after the loop jump
// (with the notes still ringing from the end of the body). Audio plays it instead of the start of the body after a jump.
class MidiRenderer {
public:
    MidiRenderer();
    ~MidiRenderer();
    bool open(const std::vector<uint8_t>& midi, std::shared_ptr<SoundFont> sf, int rate, int maxSeconds = 600);
    int64_t totalFrames() const;
    int64_t loopBegin() const;
    int64_t loopEnd() const;
    bool hasLoopMarkers() const;
    int64_t seamFrames() const;  // 0 for songs without loop markers
    // Next up to n frames (stereo int16) of the main track / the seam; returns frames written, 0 when that part is done.
    int renderMain(int16_t* out, int n);
    int renderSeam(int16_t* out, int n);

private:
    struct Impl;
    std::unique_ptr<Impl> d_;
};

// The whole song in one go (tools): the main track with the seam spliced over the start of the loop body.
MidiRender renderMidi(const std::vector<uint8_t>& midi, std::shared_ptr<SoundFont> sf, int rate, int maxSeconds = 600);

}  // namespace mvr
