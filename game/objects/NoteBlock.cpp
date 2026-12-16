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

int noteKey(int levelHeightTiles, int ty, bool big) { return noteKeyAt(levelHeightTiles, ty, big ? 2 : 4); }

int noteKeyAt(int levelHeightTiles, int ty, int octave) {
    // The octave can come from a downloaded level's Tuner text: clamp it before the multiply (a MIDI key is 0..127 anyway).
    octave = std::clamp(octave, 0, 10);
    return std::clamp(octave * 12 + (levelHeightTiles - ty - 3), 0, 127);
}

int hitterProgram(int objectType) {
    // Demo 2.1 FUN_005578b0 (object type -> General MIDI program), every case of the switch, gotos and fall-throughs
    // resolved (E:/mvr_tmp/b65/n5/parse_table.py) [C]. Anything else returns -1.
    static constexpr int kTable[][2] = {
        {2001, 115}, {2002, 80}, {2003, 18}, {2004, 71}, {2005, 8}, {2018, 106}, {2019, 113}, {2021, 16}, {2023, 126},
        {2026, 21}, {2027, 26}, {2029, 40}, {2030, 45}, {2031, 38}, {2032, 36}, {2033, 14}, {2034, 13}, {2035, 19},
        {2037, 119}, {2038, 124}, {2039, 121}, {2042, 42}, {2047, 75}, {2048, 87}, {2049, 87}, {2050, 61}, {2051, 50},
        {2052, 7}, {2800, 19}, {2990, 19}, {3001, 1}, {3002, 12}, {3003, 45}, {3004, 11}, {3008, 30}, {3015, 29},
        {3017, 98}, {3018, 56}, {3020, 4}, {3021, 5}, {3022, 55}, {3023, 37}, {3024, 116}, {3025, 73}, {3026, 47},
        {3028, 115}, {3029, 78}, {3030, 81}, {3031, 104}, {3032, 66}, {3035, 105}, {3036, 27}, {3039, 14}, {3041, 52},
        {3042, 58}, {3043, 6}, {3044, 101}, {3045, 127}, {3051, 115}, {3054, 96}, {3060, 44}, {3068, 106}, {3070, 104},
        {3071, 71}, {3072, 70}, {3073, 57}, {3074, 13}, {3075, 117}, {3076, 45}, {3077, 58}, {3078, 54}, {3079, 83},
        {3080, 25}, {3081, 25}, {3084, 3}, {6006, 29}, {6007, 10}, {6013, 47}, {6017, 9}, {6020, 68}, {6021, 56},
        {6024, 118}, {6026, 66}, {6032, 67}, {6036, 122}, {6041, 10}, {6051, 120}, {6052, 79}, {6054, 114}, {6065, 20},
        {7001, 114}, {7002, 114}, {7003, 114}, {7004, 114}, {7005, 114}, {7006, 114}, {7800, 114}, {7990, 114},
        {8001, 63}, {8003, 97}, {8004, 21}, {8005, 62}, {8006, 61}, {8007, 60}};
    for (const auto& e : kTable)
        if (e[0] == objectType) return e[1];
    return -1;
}

void parseTunerOctaves(const std::string& text, std::vector<std::pair<int, int>>& programOctave) {
    size_t a = 0;
    while (a <= text.size()) {
        size_t b = text.find(',', a);
        if (b == std::string::npos) b = text.size();
        const std::string pair = text.substr(a, b - a);
        const size_t bar = pair.find('|');
        if (bar != std::string::npos && pair.find('|', bar + 1) == std::string::npos) {  // exactly two parts
            // strtol, not atoi (out-of-range text is undefined for atoi); clamped to what a key can use. -1 stays -1 (= default).
            auto num = [](const std::string& s) {
                const long v = std::strtol(s.c_str(), nullptr, 10);
                return static_cast<int>(std::clamp(v, -1000L, 1000L));
            };
            const int program = num(pair.substr(0, bar)), octave = std::clamp(num(pair.substr(bar + 1)), -1, 10);
            programOctave.erase(std::remove_if(programOctave.begin(), programOctave.end(),
                                               [&](const std::pair<int, int>& p) { return p.first == program; }),
                                programOctave.end());
            programOctave.emplace_back(program, octave);
        }
        a = b + 1;
    }
}

int tunedOctave(const std::vector<std::pair<int, int>>& programOctave, int program, int fallback) {
    for (const auto& p : programOctave)
        if (p.first == program) return p.second == -1 ? fallback : p.second;
    return fallback;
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
        if (t.program >= 0 && t.x <= blockX + 8.0f && (!best || t.x > best->x)) best = &t;
    return best ? best->program : -1;
}

}  // namespace mvr
