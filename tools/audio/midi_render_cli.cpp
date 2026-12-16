// Renders a .mid through a .sf2 with the game's own MidiSynth (engine/audio/MidiSynth.cpp), so tools hear exactly what
// the engine would play. Used by tools/audio/make_base_audio.py.
//   build: g++ -O2 -std=c++20 -I. tools/audio/midi_render_cli.cpp engine/audio/MidiSynth.cpp -o midi_render_cli.exe
//   run:   midi_render_cli <in.mid> <font.sf2> <out.wav> [rate=44100]
// Prints "frames=<n> loopBegin=<n> loopEnd=<n> markers=<0|1> presets=<n>". Exit code 2 when the font does not load.
#include "engine/audio/MidiSynth.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <vector>

static std::vector<uint8_t> readAll(const char* p) {
    std::ifstream f(p, std::ios::binary);
    return std::vector<uint8_t>(std::istreambuf_iterator<char>(f), {});
}

static void put32(std::ofstream& f, uint32_t v) { f.write(reinterpret_cast<const char*>(&v), 4); }
static void put16(std::ofstream& f, uint16_t v) { f.write(reinterpret_cast<const char*>(&v), 2); }

int main(int argc, char** argv) {
    if (argc < 4) { std::fprintf(stderr, "usage: midi_render_cli in.mid font.sf2 out.wav [rate]\n"); return 1; }
    const int rate = argc > 4 ? std::atoi(argv[4]) : 44100;
    auto sf = mvr::SoundFont::load(readAll(argv[2]));
    if (!sf) { std::fprintf(stderr, "soundfont did not load\n"); return 2; }
    const auto midi = readAll(argv[1]);
    if (!mvr::isMidi(midi)) { std::fprintf(stderr, "not a midi\n"); return 3; }
    mvr::MidiRender r = mvr::renderMidi(midi, sf, rate);
    std::ofstream f(argv[3], std::ios::binary);
    const uint32_t bytes = static_cast<uint32_t>(r.pcm.size() * 2);
    f.write("RIFF", 4); put32(f, 36 + bytes); f.write("WAVEfmt ", 8); put32(f, 16); put16(f, 1); put16(f, 2);
    put32(f, rate); put32(f, rate * 4); put16(f, 4); put16(f, 16); f.write("data", 4); put32(f, bytes);
    f.write(reinterpret_cast<const char*>(r.pcm.data()), bytes);
    std::printf("frames=%lld loopBegin=%lld loopEnd=%lld markers=%d presets=%d\n", static_cast<long long>(r.frames),
                static_cast<long long>(r.loopBegin), static_cast<long long>(r.loopEnd), r.hasLoopMarkers ? 1 : 0,
                sf->presetCount());
    return 0;
}
