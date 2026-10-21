#pragma once
#include <cstdint>
#include <vector>

namespace mvr {

// A small software synth for the music blocks. The original plays General MIDI notes through BASSMIDI with the
// Resources/Soundfont/default.SF2 sound font (Demo 2.1: BASS_MIDI_StreamEvent in FUN_0058cc60 / FUN_0060be00, confirmed).
// We have no MIDI player (SDL_mixer's MIDI is off), so a note is rendered here: a few harmonics with an envelope that
// follows the instrument family (program / 8). The pitches and the program numbers are the original's; the timbres are
// ours (an approximation, not the sound font).
// Status: ours.

// One mono 16-bit note at `rate` Hz. program 0..127 (General MIDI), note 0..127, lengthMs the key-down time (a short
// release follows), velocity 0..127.
std::vector<int16_t> renderNote(int program, int note, int lengthMs, int velocity, int rate);

// Frequency of a MIDI note (A4 = 69 = 440 Hz).
float noteFrequency(int note);

}  // namespace mvr
