#pragma once
#include <cstdint>
#include <functional>

namespace mvr {

// Fixed-timestep loop. Game logic always runs at exactly 60 ticks per second,
// matching the original FrameSkipper (interval 1/60 s, constant @ 0x00787298 in v5.22).
// Rendering runs as often as the display allows; `alpha` (0..1) is how far we are
// between the last two ticks, for optional interpolation on high-refresh screens.
class GameLoop {
public:
    static constexpr double kTickSeconds = 1.0 / 60.0;
    static constexpr int kMaxTicksPerFrame = 5;  // avoid a "spiral of death" after a long stall

    struct Callbacks {
        std::function<bool()> pollEvents;          // return false to quit
        std::function<void()> tick;                // one 1/60 s game step
        std::function<void(double alpha)> render;  // draw a frame
    };

    void run(const Callbacks& cb);
    // Options > Frame rate "60" (ours): every frame shows the newest tick (alpha 1), so the picture changes 60 times a
    // second, once per tick, even on a 144 Hz screen. Off: frames between ticks are interpolated by alpha.
    void setOneFramePerTick(bool on) { oneFramePerTick_ = on; }
    bool oneFramePerTick() const { return oneFramePerTick_; }
    // Options > VSync off (ours): at most this many frames a second (0 = no limit), waiting between frames so the CPU
    // does not spin. With VSync on the screen paces frames and this is 0.
    void setFrameCap(int fps) { frameCap_ = fps > 0 ? fps : 0; }
    uint64_t tickCount() const { return ticks_; }
    // --record (ours): one tick, then one frame, no clock: every game tick becomes exactly one video frame however slow the
    // capture is.
    void setLockstep(bool on) { lockstep_ = on; }
    // Last frame's time (ms) in poll / ticks / render (render includes the wait for the screen), and its tick count. For the
    // 3DS stats line.
    struct Timing { double pollMs = 0, tickMs = 0, renderMs = 0; int steps = 0; };
    static Timing& lastTiming() { static Timing t; return t; }

private:
    uint64_t ticks_ = 0;
    bool oneFramePerTick_ = false;
    bool lockstep_ = false;
    int frameCap_ = 0;
};

}  // namespace mvr
