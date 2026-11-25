// midi2wav: renders a MIDI through a SoundFont with the game's own synth (engine/audio/MidiSynth.cpp).
// Usage: midi2wav <in.mid> <font.sf2> <out.wav> [rate]  -- prints frames and loop points (ms).
#include "engine/audio/MidiSynth.h"
#include <cstdio>
#include <fstream>
#include <iterator>
static std::vector<uint8_t> slurp(const char* p) { std::ifstream f(p, std::ios::binary); return {std::istreambuf_iterator<char>(f), {}}; }
int main(int argc, char** argv) {
    if (argc < 4) { std::puts("midi2wav <in.mid> <font.sf2> <out.wav> [rate]"); return 2; }
    const int rate = argc > 4 ? std::atoi(argv[4]) : 44100;
    auto sf = mvr::SoundFont::load(slurp(argv[2]));
    if (!sf) { std::puts("bad sf2"); return 1; }
    auto r = mvr::renderMidi(slurp(argv[1]), sf, rate);
    if (r.pcm.empty()) { std::puts("bad midi"); return 1; }
    std::ofstream o(argv[3], std::ios::binary);
    auto w32 = [&](uint32_t v) { o.write(reinterpret_cast<char*>(&v), 4); };
    auto w16 = [&](uint16_t v) { o.write(reinterpret_cast<char*>(&v), 2); };
    const uint32_t bytes = uint32_t(r.pcm.size() * 2);
    o.write("RIFF", 4); w32(36 + bytes); o.write("WAVEfmt ", 8); w32(16); w16(1); w16(2); w32(rate); w32(rate * 4); w16(4); w16(16);
    o.write("data", 4); w32(bytes); o.write(reinterpret_cast<const char*>(r.pcm.data()), bytes);
    std::printf("presets %d frames %lld loop %lld..%lld ms markers %d\n", sf->presetCount(), (long long)r.frames,
                (long long)(r.loopBegin * 1000 / rate), (long long)(r.loopEnd * 1000 / rate), int(r.hasLoopMarkers));
}
