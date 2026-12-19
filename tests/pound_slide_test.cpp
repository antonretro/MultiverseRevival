// Compile with game/player/Player.cpp and the regular physics library.
#include "game/player/Player.h"
#include <cstdio>
using namespace mvr;

int main() {
    using C = TileCollision;
    for (const auto tile : {C::Solid, C::SlopeSteepUp, C::SlopeSteepDown,
                            C::SlopeGentleUpLow, C::SlopeGentleDownHigh}) {
        for (bool held : {false, true}) {
            Player p;
            p.spawn(88.f, 52.f);
            p.setSlopeSlide(false);
            auto ground = [=](int x, int y) { return x == 5 && y == 5 ? tile : C::None; };
            if (p.beginPoundSlide()) return 1;
            for (int t=0; t<50 && !p.onGround(); ++t) p.tick({}, ground, .3f);
            if (!p.onGround() || p.slopeSliding()) return 2;
            const bool slope = tile != C::Solid;
            if (p.beginPoundSlide() != slope) return 3;
            const float x = p.x();
            PlayerInput input{};
            input.down = held;
            p.tick(input, ground, .3f);
            const int dir = (tile==C::SlopeSteepUp || tile==C::SlopeGentleUpLow) ? -1 : 1;
            if (slope && (!p.slopeSliding() || (p.x()-x)*dir<=0)) return 4;
            if (!slope && (p.slopeSliding() || p.x()!=x)) return 5;
            input.jump = true;
            p.tick(input, ground, .3f);
            if (p.slopeSliding()) return 6;
        }
    }
    std::puts("10 landing checks passed");
}

