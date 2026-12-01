#pragma once
// Wii controllers -> the game's pad buttons (engine/platform/GamePad.h ids), the pointer's clicks and the controller style.
// Pure logic with our own bit names (no libogc), so the PC test (tests/wii_input_test.cpp) checks the mapping;
// platform/wii/WiiInput.cpp fills Raw from WPAD / PAD each frame. All of it is ours (the original is PC only).
//
//   Wii Remote sideways (NES style, D-pad on the left): D-pad moves, 2 = A (jump), 1 = B (run), + = Start (pause),
//     - = Back (menu). The D-pad is turned a quarter: the Remote's Up points left.
//   Wii Remote pointed at the screen (menus / editor): the pointer is the mouse, A = left click, B = right click (erase),
//     the D-pad reads upright.
//   Wii Remote + Nunchuk (held upright): stick / D-pad move, A = A (jump), B = B (run), Z = X (run), C = Y.
//   Classic Controller (Pro): by label like a Switch pad; L / R shoulders, ZL / ZR triggers, left stick moves.
//   GameCube pad: A, B, X, Y by label, Z = RB, L / R = triggers, Start = Start, stick moves.
//   Home (Remote or Classic) = quit to the Homebrew Channel (through SDL_QUIT, so settings are saved).
#include <cstdint>
#include "engine/platform/GamePad.h"

namespace mvr::wii {

namespace Remote {
enum : uint32_t {
    Up = 1u << 0, Down = 1u << 1, Left = 1u << 2, Right = 1u << 3, A = 1u << 4, B = 1u << 5, One = 1u << 6, Two = 1u << 7,
    Plus = 1u << 8, Minus = 1u << 9, Home = 1u << 10, Z = 1u << 11, C = 1u << 12  // Z / C: the Nunchuk's
};
}
namespace Classic {
enum : uint32_t {
    Up = 1u << 0, Down = 1u << 1, Left = 1u << 2, Right = 1u << 3, A = 1u << 4, B = 1u << 5, X = 1u << 6, Y = 1u << 7,
    L = 1u << 8, R = 1u << 9, ZL = 1u << 10, ZR = 1u << 11, Plus = 1u << 12, Minus = 1u << 13, Home = 1u << 14
};
}
namespace Cube {
enum : uint32_t {
    Up = 1u << 0, Down = 1u << 1, Left = 1u << 2, Right = 1u << 3, A = 1u << 4, B = 1u << 5, X = 1u << 6, Y = 1u << 7,
    Z = 1u << 8, L = 1u << 9, R = 1u << 10, Start = 1u << 11
};
}

// One frame of every controller, combined over the four slots (all controllers act as one player, like GamePad).
// Sticks are -1..1 with +y = up.
struct Raw {
    uint32_t remote = 0;
    bool nunchuk = false;
    float nx = 0, ny = 0;
    bool classic = false;
    uint32_t classicButtons = 0;
    float cx = 0, cy = 0;
    uint32_t cube = 0;
    float gx = 0, gy = 0;
    bool pointer = false;  // the Remote points at the screen and the current screen takes a pointer (not while playing)
};

struct Mapped {
    uint32_t pad = 0;  // bit per PadButton id
    bool clickLeft = false, clickRight = false;
    bool home = false;
};

constexpr float kStickDir = 0.5f;  // a stick past half way is a d-pad direction (ours)

inline uint32_t bit(int padButton) { return 1u << padButton; }

inline uint32_t stickBits(float x, float y) {
    uint32_t b = 0;
    if (x <= -kStickDir) b |= bit(PadButton::DpadLeft);
    if (x >= kStickDir) b |= bit(PadButton::DpadRight);
    if (y >= kStickDir) b |= bit(PadButton::DpadUp);
    if (y <= -kStickDir) b |= bit(PadButton::DpadDown);
    return b;
}

inline Mapped mapInput(const Raw& in) {
    using namespace PadButton;
    Mapped m;
    const uint32_t r = in.remote;
    // Sideways unless the Remote is held upright: pointing at the screen, or with a Nunchuk in the other hand.
    const bool upright = in.pointer || in.nunchuk;
    if (upright) {
        if (r & Remote::Up) m.pad |= bit(DpadUp);
        if (r & Remote::Down) m.pad |= bit(DpadDown);
        if (r & Remote::Left) m.pad |= bit(DpadLeft);
        if (r & Remote::Right) m.pad |= bit(DpadRight);
    } else {
        if (r & Remote::Up) m.pad |= bit(DpadLeft);
        if (r & Remote::Down) m.pad |= bit(DpadRight);
        if (r & Remote::Left) m.pad |= bit(DpadDown);
        if (r & Remote::Right) m.pad |= bit(DpadUp);
    }
    if (r & Remote::Two) m.pad |= bit(A);
    if (r & Remote::One) m.pad |= bit(B);
    if (r & Remote::Plus) m.pad |= bit(Start);
    if (r & Remote::Minus) m.pad |= bit(Back);
    if (in.pointer) {
        m.clickLeft = (r & Remote::A) != 0;
        m.clickRight = (r & Remote::B) != 0;
    } else {
        if (r & Remote::A) m.pad |= bit(A);
        if (r & Remote::B) m.pad |= bit(B);
    }
    if (in.nunchuk) {
        if (r & Remote::Z) m.pad |= bit(X);
        if (r & Remote::C) m.pad |= bit(Y);
        m.pad |= stickBits(in.nx, in.ny);
    }
    if (in.classic) {
        const uint32_t c = in.classicButtons;
        const struct { uint32_t from; int to; } cmap[] = {
            {Classic::Up, DpadUp}, {Classic::Down, DpadDown}, {Classic::Left, DpadLeft}, {Classic::Right, DpadRight},
            {Classic::A, A}, {Classic::B, B}, {Classic::X, X}, {Classic::Y, Y}, {Classic::L, LeftShoulder},
            {Classic::R, RightShoulder}, {Classic::ZL, LeftTrigger}, {Classic::ZR, RightTrigger}, {Classic::Plus, Start},
            {Classic::Minus, Back}};
        for (const auto& e : cmap)
            if (c & e.from) m.pad |= bit(e.to);
        m.pad |= stickBits(in.cx, in.cy);
        if (c & Classic::Home) m.home = true;
    }
    {
        const uint32_t g = in.cube;
        const struct { uint32_t from; int to; } gmap[] = {
            {Cube::Up, DpadUp}, {Cube::Down, DpadDown}, {Cube::Left, DpadLeft}, {Cube::Right, DpadRight}, {Cube::A, A},
            {Cube::B, B}, {Cube::X, X}, {Cube::Y, Y}, {Cube::Z, RightShoulder}, {Cube::L, LeftTrigger},
            {Cube::R, RightTrigger}, {Cube::Start, Start}};
        for (const auto& e : gmap)
            if (g & e.from) m.pad |= bit(e.to);
        m.pad |= stickBits(in.gx, in.gy);
    }
    if (r & Remote::Home) m.home = true;
    return m;
}

// The style for button prompts: the controller that pressed something new this frame (else `last`).
inline PadStyle styleFor(const Raw& now, const Raw& before, PadStyle last) {
    if (now.classicButtons & ~before.classicButtons) return PadStyle::WiiClassic;
    if (now.cube & ~before.cube) return PadStyle::GameCube;
    if (now.remote & ~before.remote) return now.nunchuk ? PadStyle::WiiNunchuk : PadStyle::WiiRemote;
    return last;
}

}  // namespace mvr::wii
