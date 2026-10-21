#include "game/objects/NoteBlock.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace mvr {

namespace {
// The 128 General MIDI names the original's Tuner list uses (Demo 2.1 @004293c0, confirmed; the index is the program).
const char* const kNames[128] = {
    "Piano 1", "Piano 2", "Piano 3", "Honky Tonk", "Electric Piano 1", "Electric Piano 2", "Harpsichord", "Clavinet",
    "Celesta", "Glockenspiel", "Music Box", "Vibraphone", "Marimba", "Xylophone", "Tubular Bells", "Dulcimer",
    "Organ 1", "Organ 2", "Organ 3", "Church Organ", "Reed Organ", "Accordion", "Harmonica", "Bandoneon",
    "Nylon Guitar", "Steel Guitar", "Jazz Guitar", "Clean Guitar", "Guitar Mutes", "Overdrive Guitar", "Distortion Guitar", "Guitar Harmonics",
    "Acoustic Bass", "Finger Bass", "Pick Bass", "Fretless Bass", "Slap Bass 1", "Slap Bass 2", "Synth Bass 1", "Synth Bass 2",
    "Violin", "Viola", "Cello", "Contrabass", "T Strings", "Pizzicato", "Harp", "Timpani",
    "Strings", "S Strings", "Synth Strings 1", "Synth Strings 2", "Choral Aahs", "Voice Oohs", "Synth Vox", "Orchestra Hit",
    "Trumpet", "Trombone", "Tuba", "Mute Trumpet", "French Horns", "Brass", "Synth Brass 1", "Synth Brass 2",
    "Soprano Sax", "Alto Sax", "Tenor Sax", "Baritone Sax", "Oboe", "English Horn", "Bassoon", "Clarinet",
    "Piccolo", "Flute", "Recorder", "Pan Flute", "Bottle Chiff", "Shakuhachi", "Whistle", "Ocarina",
    "Heavy Square Wave", "Fat Saw Wave ASP", "Synth Calliope", "Chiffer Lead", "Charang", "Solo Vox", "5th Saw Wave", "Bass and Lead",
    "Fantasia", "Warm Pad", "Poly Synth", "Space Voice", "Bowed Glass", "Metal Pad", "Halo Pad", "Sweep Pad",
    "Ice Rain", "Soundtrack", "Crystal", "Atmosphere", "Brightness", "Goblin", "Echo Drops", "Star Theme",
    "Sitar", "Banjo", "Shamisen", "Koto", "Kalimba", "Bagpipe", "Fiddle", "Shenai",
    "Tinker Bell", "Agogo", "Steel Drum", "Wood Block", "Taiko Drum", "Melodic Tom", "Synth Drum", "Reverse Cymbal",
    "Fret Noise", "Breath Noise", "Seashore", "Bird", "Telephone", "Helicopter", "Applause", "Gun Shot"};

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
}  // namespace

int noteKey(int levelHeightTiles, int ty, bool big) {
    const int octave = big ? 2 : 4;
    return std::clamp(octave * 12 + (levelHeightTiles - ty - 3), 0, 127);
}

const char* programName(int program) { return program >= 0 && program < 128 ? kNames[program] : ""; }

int programByName(const std::string& text) {
    if (text.empty()) return -1;
    if (std::all_of(text.begin(), text.end(), [](char c) { return std::isdigit(static_cast<unsigned char>(c)); })) {
        const int n = std::atoi(text.c_str());
        return n >= 0 && n < 128 ? n : -1;
    }
    const std::string t = lower(text);
    for (int i = 0; i < 128; ++i)
        if (lower(kNames[i]) == t) return i;
    return -1;
}

int tunedProgram(const std::vector<NoteTuner>& tuners, float blockX) {
    const NoteTuner* best = nullptr;
    for (const NoteTuner& t : tuners)
        if (t.x <= blockX + 8.0f && (!best || t.x > best->x)) best = &t;
    return best ? best->program : 0;
}

}  // namespace mvr
