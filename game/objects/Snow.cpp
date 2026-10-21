#include "game/objects/Snow.h"
#include <algorithm>
#include <cmath>

namespace mvr {

Snow::Snow(float feetX, float feetY, int widthTiles, int heightTiles)
    : x_(feetX), y_(feetY), w_(std::max(1, widthTiles)), h_(std::max(1, heightTiles)) {}

void Snow::tick(bool marioInside, uint64_t frame, float camL, float camT, float camW, float camH) {
    auto rnd = [this] { return static_cast<int>(rng_() & 0x7fff); };  // rand(): 0..32767 like the MSVC CRT
    counter_ += marioInside ? 1 : -1;
    if (counter_ > 0 && frame % static_cast<uint64_t>(rnd() % 5 + 1) == 0) {
        Flake f{};
        f.x = camL + static_cast<float>(rng_() % std::max(1u, static_cast<unsigned>(camW)));
        f.y = camT - 48 + static_cast<float>(rnd() % 33) - 32;
        f.vx = rnd() % 100 / 100.0f - 0.5f;
        f.vy = rnd() % 300 / 100.0f + 0.1f;
        f.scale = 0.05f + rnd() % 15 / 100.0f;
        f.spin = rnd() % 1000 / 100.0f - 5.0f;
        f.life = 800 + rnd() % 80000 / 100;
        f.alpha = 255;
        f.period = 10.0f + rnd() % 500 / 100.0f;
        f.phase = static_cast<float>(rnd() % 360);
        flakes_.push_back(f);
    }
    for (Flake& f : flakes_) {
        const float s = std::sin(static_cast<float>(frame) / f.period + f.phase);
        f.vx += s * 0.03f;
        f.x += f.vx * f.scale * 3.0f;
        f.vy += s * 0.01f;
        f.y += 2.0f * f.vy * f.scale;
        f.rot += f.spin;
        if (f.life > 0) --f.life;
        else if (f.alpha > 0) --f.alpha;
    }
    flakes_.erase(std::remove_if(flakes_.begin(), flakes_.end(),
                                 [&](const Flake& f) {
                                     return (f.life == 0 && f.alpha == 0) || f.x < camL - 128 || f.x > camL + camW + 128 ||
                                            f.y < camT - 128 || f.y > camT + camH + 128;
                                 }),
                  flakes_.end());
}

}  // namespace mvr
