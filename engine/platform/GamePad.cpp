#include "engine/platform/GamePad.h"
#include "engine/platform/Vfs.h"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <filesystem>

namespace mvr {

static_assert(PadButton::Touchpad + 1 == SDL_CONTROLLER_BUTTON_MAX, "PadButton ids follow SDL_GameControllerButton");
static_assert(PadButton::Count <= 32, "pad state is a 32-bit mask");

unsigned StickDir::fromAxes(int x, int y, int deadZone) {
    unsigned bits = 0;
    if (x <= -deadZone) bits |= Left;
    if (x >= deadZone) bits |= Right;
    if (y <= -deadZone) bits |= Up;  // SDL: negative Y is up
    if (y >= deadZone) bits |= Down;
    return bits;
}

bool PadRepeat::isDirection(int b) {
    return b == PadButton::DpadUp || b == PadButton::DpadDown || b == PadButton::DpadLeft || b == PadButton::DpadRight;
}

void PadRepeat::onEvent(const PadEvent& e, uint32_t nowMs) {
    if (e.repeat || !isDirection(e.button)) return;
    if (e.down) {
        button_ = e.button;
        next_ = nowMs + kDelayMs;
    } else if (e.button == button_) {
        button_ = -1;
    }
}

void PadRepeat::poll(uint32_t nowMs, std::vector<PadEvent>& out) {
    if (button_ < 0 || static_cast<int32_t>(nowMs - next_) < 0) return;
    out.push_back({button_, true, true});
    next_ = nowMs + kIntervalMs;
}

namespace {
// Labels per button id, in PadButton order.
const char* const kXbox[PadButton::Count] = {
    "A", "B", "X", "Y", "Back", "Guide", "Start", "LS", "RS", "LB", "RB",
    "D-Up", "D-Down", "D-Left", "D-Right", "Share", "P1", "P2", "P3", "P4", "Touchpad", "LT", "RT"};
const char* const kPlayStation[PadButton::Count] = {
    "Cross", "Circle", "Square", "Triangle", "Share", "PS", "Options", "L3", "R3", "L1", "R1",
    "D-Up", "D-Down", "D-Left", "D-Right", "Mic", "P1", "P2", "P3", "P4", "Touchpad", "L2", "R2"};
const char* const kNintendo[PadButton::Count] = {
    "A", "B", "X", "Y", "-", "Home", "+", "LS", "RS", "L", "R",
    "D-Up", "D-Down", "D-Left", "D-Right", "Capture", "P1", "P2", "P3", "P4", "Touchpad", "ZL", "ZR"};
// SDL's mapping names (SDL_GameControllerGetStringForButton / ForAxis), so config.json reads like gamecontrollerdb.
const char* const kTokens[PadButton::Count] = {
    "a", "b", "x", "y", "back", "guide", "start", "leftstick", "rightstick", "leftshoulder", "rightshoulder",
    "dpup", "dpdown", "dpleft", "dpright", "misc1", "paddle1", "paddle2", "paddle3", "paddle4", "touchpad",
    "lefttrigger", "righttrigger"};
}  // namespace

const char* padButtonLabel(int button, PadStyle style) {
    if (button < 0 || button >= PadButton::Count) return "-";
    switch (style) {
        case PadStyle::PlayStation: return kPlayStation[button];
        case PadStyle::Nintendo: return kNintendo[button];
        default: return kXbox[button];
    }
}

const char* padButtonToken(int button) { return button >= 0 && button < PadButton::Count ? kTokens[button] : ""; }

int padButtonFromToken(const std::string& token) {
    for (int b = 0; b < PadButton::Count; ++b)
        if (token == kTokens[b]) return b;
    return -1;
}

PadStyle padStyleFromType(int type) {
    switch (type) {
        case SDL_CONTROLLER_TYPE_XBOX360: case SDL_CONTROLLER_TYPE_XBOXONE: return PadStyle::Xbox;
        case SDL_CONTROLLER_TYPE_PS3: case SDL_CONTROLLER_TYPE_PS4: case SDL_CONTROLLER_TYPE_PS5: return PadStyle::PlayStation;
        case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO: case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
        case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT: case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
            return PadStyle::Nintendo;
        default: return PadStyle::Generic;
    }
}

void GamePad::init(const std::string& mappingFile) {
    // Nintendo pads: A is the button marked A (SDL2's default, set so it can't change under us).
    SDL_SetHint(SDL_HINT_GAMECONTROLLER_USE_BUTTON_LABELS, "1");
    if (SDL_WasInit(SDL_INIT_GAMECONTROLLER) == 0) SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER);
    std::error_code ec;
    if (!mappingFile.empty() && vfs::exists(mappingFile)) {
        const int n = SDL_GameControllerAddMappingsFromRW(vfs::openRW(mappingFile), 1);
        if (n < 0) SDL_Log("GamePad: %s: %s", mappingFile.c_str(), SDL_GetError());
        else SDL_Log("GamePad: %d mappings from %s", n, mappingFile.c_str());
    }
    // Pads present at start-up also arrive as SDL_CONTROLLERDEVICEADDED; opening them here too is harmless.
    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        if (!SDL_IsGameController(i)) continue;
        const SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(i);
        if (std::any_of(pads_.begin(), pads_.end(), [&](const Pad& p) { return p.id == id; })) continue;
        if (SDL_GameController* c = SDL_GameControllerOpen(i)) pads_.push_back({c, id});
    }
}

void GamePad::shutdown() {
    for (Pad& p : pads_) SDL_GameControllerClose(p.handle);
    pads_.clear();
    state_ = 0;
}

uint32_t GamePad::combined() const {
    uint32_t s = 0;
    for (const Pad& p : pads_) {
        uint32_t b = p.buttons;
        if (p.axes[SDL_CONTROLLER_AXIS_TRIGGERLEFT] >= kTriggerThreshold) b |= 1u << PadButton::LeftTrigger;
        if (p.axes[SDL_CONTROLLER_AXIS_TRIGGERRIGHT] >= kTriggerThreshold) b |= 1u << PadButton::RightTrigger;
        if (useAxis) {
            const unsigned d = StickDir::fromAxes(p.axes[SDL_CONTROLLER_AXIS_LEFTX], p.axes[SDL_CONTROLLER_AXIS_LEFTY]);
            if (d & StickDir::Left) b |= 1u << PadButton::DpadLeft;
            if (d & StickDir::Right) b |= 1u << PadButton::DpadRight;
            if (d & StickDir::Up) b |= 1u << PadButton::DpadUp;
            if (d & StickDir::Down) b |= 1u << PadButton::DpadDown;
        }
        s |= b;
    }
    return s;
}

void GamePad::emitChanges(std::vector<PadEvent>& out) {
    const uint32_t now = combined();
    const uint32_t changed = now ^ state_;
    for (int b = 0; b < PadButton::Count; ++b)
        if ((changed >> b) & 1u) out.push_back({b, ((now >> b) & 1u) != 0});
    state_ = now;
}

bool GamePad::handleEvent(const SDL_Event& e, std::vector<PadEvent>& out) {
    auto find = [&](SDL_JoystickID id) -> Pad* {
        for (Pad& p : pads_)
            if (p.id == id) return &p;
        return nullptr;
    };
    switch (e.type) {
        case SDL_CONTROLLERDEVICEADDED: {
            const SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(e.cdevice.which);
            if (find(id)) return true;
            if (SDL_GameController* c = SDL_GameControllerOpen(e.cdevice.which)) {
                pads_.push_back({c, id});
                SDL_Log("GamePad: connected %s", SDL_GameControllerName(c) ? SDL_GameControllerName(c) : "?");
            }
            return true;
        }
        case SDL_CONTROLLERDEVICEREMOVED: {
            const auto it = std::find_if(pads_.begin(), pads_.end(), [&](const Pad& p) { return p.id == e.cdevice.which; });
            if (it != pads_.end()) {
                SDL_GameControllerClose(it->handle);
                pads_.erase(it);
                emitChanges(out);  // its held buttons are released
            }
            return true;
        }
        case SDL_CONTROLLERBUTTONDOWN: case SDL_CONTROLLERBUTTONUP: {
            Pad* p = find(e.cbutton.which);
            if (!p || e.cbutton.button >= SDL_CONTROLLER_BUTTON_MAX) return true;
            const uint32_t bit = 1u << e.cbutton.button;
            if (e.type == SDL_CONTROLLERBUTTONDOWN) {
                p->buttons |= bit;
                style_ = padStyleFromType(SDL_GameControllerGetType(p->handle));
            } else {
                p->buttons &= ~bit;
            }
            emitChanges(out);
            return true;
        }
        case SDL_CONTROLLERAXISMOTION: {
            Pad* p = find(e.caxis.which);
            if (!p || e.caxis.axis >= SDL_CONTROLLER_AXIS_MAX) return true;
            p->axes[e.caxis.axis] = e.caxis.value;
            const uint32_t before = state_;
            emitChanges(out);
            if (state_ & ~before) style_ = padStyleFromType(SDL_GameControllerGetType(p->handle));
            return true;
        }
        case SDL_CONTROLLERDEVICEREMAPPED:
            return true;
        default:
            return false;
    }
}

void GamePad::releaseAll(std::vector<PadEvent>& out) {
    for (Pad& p : pads_) {
        p.buttons = 0;
        std::fill(std::begin(p.axes), std::end(p.axes), 0);
    }
    emitChanges(out);
}

static float stickValue(int v) {
    const int a = std::abs(v);
    if (a < StickDir::kDeadZone) return 0.0f;
    const float t = static_cast<float>(a - StickDir::kDeadZone) / static_cast<float>(32767 - StickDir::kDeadZone);
    return std::min(1.0f, t) * (v < 0 ? -1.0f : 1.0f);
}

float GamePad::stickX(int stick) const {
    float best = 0;
    for (const Pad& p : pads_) {
        const float v = stickValue(p.axes[stick == 0 ? SDL_CONTROLLER_AXIS_LEFTX : SDL_CONTROLLER_AXIS_RIGHTX]);
        if (std::fabs(v) > std::fabs(best)) best = v;
    }
    return best;
}

float GamePad::stickY(int stick) const {
    float best = 0;
    for (const Pad& p : pads_) {
        const float v = stickValue(p.axes[stick == 0 ? SDL_CONTROLLER_AXIS_LEFTY : SDL_CONTROLLER_AXIS_RIGHTY]);
        if (std::fabs(v) > std::fabs(best)) best = v;
    }
    return best;
}

}  // namespace mvr
