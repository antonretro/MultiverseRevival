#pragma once
#include <cstdint>
#include <random>
#include <vector>

namespace mvr {

// 6046 Snow (weather area) and its flakes, 5063 EffectSnow.
// Original: Snow (v7.8 class name; props vf2 @ 0x00463150, runtime vf38 @ 0x00463330, spawn FUN_004634d0) and
// EffectSnow (init vf10 @ 0x00443ce0, sway vf38 @ 0x00443ea0, move vf44 @ 0x00443df0, draw vf48 @ 0x00443fa0).
// Demo 2.1: event factory case 0x179e, effect factory 0x13c7 (same init values). Not in the palette, 0 levels.
//   properties   Width, Height (tiles; default 10 / 16). Area x ± W * 8, y - H * 16 .. y              (confirmed)
//   counter      +1 per tick Mario is inside, -1 outside, not clamped; while > 0 one flake on ticks
//                where frame % (rand % 5 + 1) == 0                                                    (confirmed)
//   spawn        x anywhere across the camera, y = camTop - 80 .. camTop - 48;
//                vx = rand%100/100 - 0.5, vy = rand%300/100 + 0.1                                    (confirmed)
//   flake        scale 0.05 + rand%15/100, spin rand%1000/100 - 5 deg/tick, life 800 + rand%80000/100,
//                then alpha -1 per tick; sway s = sin(frame / period + phase), period 10 + rand%500/100,
//                phase rand%360; vx += s*0.03, x += vx*scale*3; vy += s*0.01, y += 2*vy*scale          (confirmed)
//   removed      outside the camera grown by 128 px, or life and alpha both 0                         (confirmed)
//   picture      the original embeds a 32x32 white six-armed flake in the exe; the rebuild draws its own
//                stand-in flake (LevelViewer)                                                          (placed by eye)
class Snow {
public:
    struct Flake {
        float x, y, vx, vy, scale, rot, spin, period, phase;
        int life, alpha;
    };

    Snow(float feetX, float feetY, int widthTiles = 10, int heightTiles = 16);

    bool contains(float x, float y) const { return x >= x_ - w_ * 8.0f && x <= x_ + w_ * 8.0f && y >= y_ - h_ * 16.0f && y <= y_; }
    // marioInside: Mario overlaps the area. frame: the stage's tick counter. Camera rectangle in world pixels.
    void tick(bool marioInside, uint64_t frame, float camL, float camT, float camW, float camH);
    const std::vector<Flake>& flakes() const { return flakes_; }
    int counter() const { return counter_; }

private:
    float x_, y_;
    int w_, h_;
    int counter_ = 0;
    std::vector<Flake> flakes_;
    std::minstd_rand rng_{6046};
};

}  // namespace mvr
