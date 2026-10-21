#include "engine/audio/NoteSynth.h"

#include <algorithm>
#include <cmath>

namespace mvr {

namespace {

constexpr float kPi = 3.14159265f;

// One timbre: relative amplitudes of harmonics 1..5, a partial that is not a harmonic (bells, wood), the attack and the
// decay time constant in seconds (0 = held), and the level a held note settles on.
struct Timbre {
    float h[5];
    float inharmonic, inharmonicRatio;
    float attack, decay, sustain;
};

Timbre timbreOf(int program) {
    switch (std::clamp(program, 0, 127) / 8) {
        case 0: return {{1.0f, 0.5f, 0.25f, 0.12f, 0.06f}, 0, 1, 0.003f, 0.9f, 0.0f};         // pianos
        case 1: return {{1.0f, 0.0f, 0.0f, 0.0f, 0.0f}, 0.45f, 3.9f, 0.002f, 0.35f, 0.0f};  // chromatic percussion: bell / wood
        case 2: return {{1.0f, 0.7f, 0.5f, 0.3f, 0.2f}, 0, 1, 0.01f, 0.0f, 1.0f};             // organs
        case 3: return {{1.0f, 0.6f, 0.3f, 0.15f, 0.08f}, 0, 1, 0.002f, 0.5f, 0.0f};         // guitars
        case 4: return {{1.0f, 0.5f, 0.2f, 0.1f, 0.05f}, 0, 1, 0.003f, 0.45f, 0.0f};         // basses
        case 5: return {{1.0f, 0.6f, 0.4f, 0.3f, 0.2f}, 0, 1, 0.08f, 0.0f, 0.9f};            // strings
        case 6: return {{1.0f, 0.5f, 0.35f, 0.2f, 0.1f}, 0, 1, 0.07f, 0.0f, 0.85f};          // ensembles
        case 7: return {{1.0f, 0.8f, 0.6f, 0.45f, 0.3f}, 0, 1, 0.04f, 0.0f, 0.9f};           // brass
        case 8: return {{1.0f, 0.4f, 0.6f, 0.2f, 0.1f}, 0, 1, 0.04f, 0.0f, 0.9f};            // reeds
        case 9: return {{1.0f, 0.15f, 0.05f, 0.0f, 0.0f}, 0, 1, 0.05f, 0.0f, 0.9f};          // pipes
        case 10: return {{1.0f, 0.5f, 0.33f, 0.25f, 0.2f}, 0, 1, 0.01f, 0.0f, 0.9f};         // synth leads
        case 11: return {{1.0f, 0.4f, 0.3f, 0.2f, 0.1f}, 0, 1, 0.2f, 0.0f, 0.8f};            // synth pads
        case 12: return {{1.0f, 0.3f, 0.2f, 0.1f, 0.0f}, 0.3f, 2.01f, 0.05f, 0.0f, 0.7f};    // synth effects
        case 13: return {{1.0f, 0.5f, 0.3f, 0.1f, 0.05f}, 0, 1, 0.002f, 0.35f, 0.0f};        // ethnic
        case 14: return {{1.0f, 0.0f, 0.0f, 0.0f, 0.0f}, 0.5f, 2.76f, 0.001f, 0.2f, 0.0f};  // percussive
        default: return {{1.0f, 0.2f, 0.0f, 0.0f, 0.0f}, 0.3f, 1.7f, 0.01f, 0.3f, 0.0f};    // sound effects
    }
}

}  // namespace

float noteFrequency(int note) { return 440.0f * std::pow(2.0f, (note - 69) / 12.0f); }

std::vector<int16_t> renderNote(int program, int note, int lengthMs, int velocity, int rate) {
    const Timbre t = timbreOf(program);
    const float f = noteFrequency(std::clamp(note, 0, 127));
    const float release = 0.06f;
    const float hold = std::max(0.02f, lengthMs / 1000.0f);
    const int n = static_cast<int>((hold + release) * rate);
    // Marimba / xylophone (program 12, 13) are woodier than the rest of the family.
    const bool wood = program == 12 || program == 13;
    const float decay = wood ? 0.22f : t.decay;
    float norm = 0;
    for (float a : t.h) norm += a;
    norm += t.inharmonic;
    std::vector<int16_t> out(static_cast<size_t>(n));
    const float gain = 0.5f * std::clamp(velocity, 0, 127) / 127.0f / std::max(1.0f, norm * 0.55f);
    for (int i = 0; i < n; ++i) {
        const float s = static_cast<float>(i) / rate;
        float env = std::min(1.0f, s / std::max(0.0005f, t.attack));
        env *= decay > 0 ? std::exp(-s / decay) * (1.0f - t.sustain) + t.sustain : t.sustain;
        if (s > hold) env *= std::max(0.0f, 1.0f - (s - hold) / release);
        float v = 0;
        for (int k = 0; k < 5; ++k)
            if (t.h[k] != 0) v += t.h[k] * std::sin(2 * kPi * f * (k + 1) * s);
        if (t.inharmonic != 0) v += t.inharmonic * std::sin(2 * kPi * f * t.inharmonicRatio * s) * std::exp(-s / 0.08f);
        out[static_cast<size_t>(i)] = static_cast<int16_t>(std::clamp(v * env * gain, -1.0f, 1.0f) * 32000.0f);
    }
    return out;
}

}  // namespace mvr
