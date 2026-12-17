#include "engine/platform/GamePad.h"
#include "engine/platform/Vfs.h"
#include <SDL.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>

namespace mvr {

static_assert(PadButton::Touchpad + 1 == SDL_CONTROLLER_BUTTON_MAX, "PadButton ids follow SDL_GameControllerButton");
static_assert(PadButton::Count <= 32, "pad state is a 32-bit mask");
static bool openedIsRemote(SDL_GameController* c);  // N-25: GamePad::isTvRemote on an opened controller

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
        start_ = nowMs;
    } else if (e.button == button_) {
        button_ = -1;
    }
}

void PadRepeat::poll(uint32_t nowMs, std::vector<PadEvent>& out) {
    if (button_ < 0 || static_cast<int32_t>(nowMs - next_) < 0) return;
    out.push_back({button_, true, true});
    const uint32_t held = nowMs - start_;
    next_ = nowMs + (held >= kFastestAfterMs ? kFastestMs : held >= kFastAfterMs ? kFastMs : kIntervalMs);
}

namespace {
// Labels per button id, in PadButton order.
const char* const kXbox[PadButton::Count] = {
    "A", "B", "X", "Y", "Back", "Guide", "Start", "LS", "RS", "LB", "RB",
    "D-Up", "D-Down", "D-Left", "D-Right", "Share", "P1", "P2", "P3", "P4", "Touchpad", "LT", "RT"};
const char* const kPlayStation[PadButton::Count] = {
    "\xEE\x84\x80", "\xEE\x84\x81", "\xEE\x84\x82", "\xEE\x84\x83", "Share", "PS", "Options", "L3", "R3", "L1", "R1",  // cross circle square triangle shapes
    "D-Up", "D-Down", "D-Left", "D-Right", "Mic", "P1", "P2", "P3", "P4", "Touchpad", "L2", "R2"};
const char* const kNintendo[PadButton::Count] = {
    "A", "B", "X", "Y", "-", "Home", "+", "LS", "RS", "L", "R",
    "D-Up", "D-Down", "D-Left", "D-Right", "Capture", "P1", "P2", "P3", "P4", "Touchpad", "ZL", "ZR"};
// Wii (platform/wii/WiiInput.cpp says which button feeds which id). "-" = that controller has no such button.
const char* const kWiiRemote[PadButton::Count] = {
    "2", "1", "B", "A", "-", "Home", "+", "-", "-", "-", "-",
    "D-Up", "D-Down", "D-Left", "D-Right", "-", "-", "-", "-", "-", "-", "-", "-"};
const char* const kWiiNunchuk[PadButton::Count] = {
    "A", "B", "Z", "C", "-", "Home", "+", "-", "-", "-", "-",
    "D-Up", "D-Down", "D-Left", "D-Right", "-", "-", "-", "-", "-", "-", "-", "-"};
const char* const kWiiClassic[PadButton::Count] = {
    "a", "b", "x", "y", "-", "Home", "+", "-", "-", "L", "R",
    "D-Up", "D-Down", "D-Left", "D-Right", "-", "-", "-", "-", "-", "-", "ZL", "ZR"};
const char* const kGameCube[PadButton::Count] = {
    "A", "B", "X", "Y", "-", "-", "Start", "-", "-", "-", "Z",
    "D-Up", "D-Down", "D-Left", "D-Right", "-", "-", "-", "-", "-", "-", "L", "R"};
const char* const kN3ds[PadButton::Count] = {
    "A", "B", "X", "Y", "SELECT", "HOME", "START", "Circle Pad", "C-Stick", "L", "R",
    "D-Up", "D-Down", "D-Left", "D-Right", "Misc", "P1", "P2", "P3", "P4", "Touch", "ZL", "ZR"};
const char* const kWiiU[PadButton::Count] = {
    "A", "B", "X", "Y", "-", "Home", "+", "LS", "RS", "L", "R",
    "D-Up", "D-Down", "D-Left", "D-Right", "TV", "P1", "P2", "P3", "P4", "Touch", "ZL", "ZR"};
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
        case PadStyle::WiiRemote: return kWiiRemote[button];
        case PadStyle::WiiNunchuk: return kWiiNunchuk[button];
        case PadStyle::WiiClassic: return kWiiClassic[button];
        case PadStyle::GameCube: return kGameCube[button];
        case PadStyle::N3DS: return kN3ds[button];
        case PadStyle::WiiU: return kWiiU[button];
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

PadStyle padStyleFor(int type, const char* name) {
#ifdef __3DS__
    (void)type; (void)name;
    return PadStyle::N3DS;
#else
    const std::string n = name ? name : "";
    auto has = [&](const char* s) { return n.find(s) != std::string::npos; };
    if (has("Classic")) return PadStyle::WiiClassic;  // SDL's Wii U port names (labels inferred from its button order)
    if (has("Wii Remote") || has("Wiimote")) return has("Nunchuk") ? PadStyle::WiiNunchuk : PadStyle::WiiRemote;
    if (has("Wii U") || has("WiiU")) return PadStyle::WiiU;
#ifdef __WIIU__
    if (padStyleFromType(type) == PadStyle::Generic) return PadStyle::WiiU;
#endif
    return padStyleFromType(type);
#endif
}

namespace Prompt {
static std::string pad(int b) { return padButtonLabel(b, PadPrompts::style); }
std::string label(Act a, const char* keyboard) {
    const bool p = PadPrompts::active;
    switch (a) {
#ifdef __ANDROID__
        case Confirm: return p ? pad(PadButton::A) : "OK";  // touch / TV remote: its OK and Back buttons
        case Back: return p ? pad(PadButton::B) : "Back";
        case PrevTab: return p ? pad(PadButton::LeftShoulder) : "Prev";
        case NextTab: return p ? pad(PadButton::RightShoulder) : "Next";
#else
        case Confirm: return p ? pad(PadButton::A) : "Enter";
        case Back: return p ? pad(PadButton::B) : "Esc";
        case PrevTab: return p ? pad(PadButton::LeftShoulder) : "Q";
        case NextTab: return p ? pad(PadButton::RightShoulder) : "E";
#endif
        case Alt: return p ? pad(PadButton::X) : (keyboard ? keyboard : "");
        case Alt2: return p ? pad(PadButton::Y) : (keyboard ? keyboard : "");
        case Menu: return p ? pad(PadButton::Start) : (keyboard ? keyboard : "Enter");
    }
    return "";
}
std::string tabs() { return label(PrevTab) + " / " + label(NextTab); }

std::string fmt(std::string_view t) {
    std::string out;
    for (size_t i = 0; i < t.size();) {
        if (t[i] != '{') { out += t[i++]; continue; }
        const size_t end = t.find('}', i);
        if (end == std::string_view::npos) { out += t.substr(i); break; }
        std::string_view tok = t.substr(i + 1, end - i - 1), kbd;
        if (const size_t colon = tok.find(':'); colon != std::string_view::npos) { kbd = tok.substr(colon + 1); tok = tok.substr(0, colon); }
        const std::string k(kbd);
        auto button = [&](int b) { return PadPrompts::active ? pad(b) : k; };
        if (tok == "OK") out += label(Confirm);
        else if (tok == "BACK") out += label(Back);
        else if (tok == "PREV") out += label(PrevTab);
        else if (tok == "NEXT") out += label(NextTab);
        else if (tok == "TABS") out += tabs();
        else if (tok == "MOVE") out += move();
        else if (tok == "X") out += button(PadButton::X);
        else if (tok == "Y") out += button(PadButton::Y);
        else if (tok == "START") out += button(PadButton::Start);
        else if (tok == "SELECT") out += button(PadButton::Back);
        else if (tok == "LB") out += button(PadButton::LeftShoulder);
        else if (tok == "RB") out += button(PadButton::RightShoulder);
        else if (tok == "LT") out += button(PadButton::LeftTrigger);
        else if (tok == "RT") out += button(PadButton::RightTrigger);
        else if (tok == "LS") out += button(PadButton::LeftStick);
        else if (tok == "RS") out += button(PadButton::RightStick);
        else out += t.substr(i, end - i + 1);  // not a token: as written
        i = end + 1;
    }
    return out;
}

std::string pick(std::string_view keyboard, std::string_view padText) { return fmt(PadPrompts::active ? padText : keyboard); }

std::string tip(std::string_view s) {
    if (!PadPrompts::active) return std::string(s);
    const size_t open = s.rfind("  [");
    if (open == std::string_view::npos || s.empty() || s.back() != ']') return std::string(s);
    return std::string(s.substr(0, open));
}

std::string shortcut(std::string_view keys) { return PadPrompts::active ? std::string() : std::string(keys); }
std::string move() {
#ifdef __3DS__
    return "+Control Pad";
#else
    return PadPrompts::active ? "D-Pad" : "Arrows";
#endif
}
}  // namespace Prompt

void GamePad::init(const std::string& mappingFile) {
#ifdef __WII__
    (void)mappingFile;  // the Wii's controllers are read by platform/wii/WiiInput.cpp, not SDL's joystick driver
    return;
#endif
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
    // N-16: every joystick present at start-up goes into the log (their CONTROLLERDEVICEADDED comes after this and is
    // skipped as already open), so a bug-report log / logcat shows whether a pad was seen, mapped and opened.
    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        const char* name = SDL_JoystickNameForIndex(i);
        char guid[33] = {};
        SDL_JoystickGetGUIDString(SDL_JoystickGetDeviceGUID(i), guid, sizeof guid);
        if (!SDL_IsGameController(i)) {
            SDL_Log("GamePad: start-up joystick %d: %s, GUID %s, controller mapping: NO (its buttons are not read)", i, name ? name : "?", guid);
            continue;
        }
        const SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(i);
        if (std::any_of(pads_.begin(), pads_.end(), [&](const Pad& p) { return p.id == id; })) continue;
        SDL_GameController* c = SDL_GameControllerOpen(i);
        SDL_Log("GamePad: start-up joystick %d: %s, GUID %s, controller mapping: yes, open: %s", i, name ? name : "?", guid,
                c ? "ok" : SDL_GetError());
        if (c) pads_.push_back({c, id, openedIsRemote(c)});
    }
}

bool GamePad::isTvRemote(const std::string& name, int axes) {
    std::string n = name;
    std::transform(n.begin(), n.end(), n.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (n.find("wii remote") != std::string::npos || n.find("wiimote") != std::string::npos) return false;  // a real pad (review nit)
    for (const char* w : {"keypad", "remote", "cec_input", "cec input", "hdmi_cec", "infrared", "ir_receiver", "ir-receiver"})
        if (n.find(w) != std::string::npos) return true;
    return axes == 0;
}

int GamePad::realPadCount() const {
    return static_cast<int>(std::count_if(pads_.begin(), pads_.end(), [](const Pad& p) { return !p.remote; }));
}

static bool openedIsRemote(SDL_GameController* c) {
    const char* name = SDL_GameControllerName(c);
    const bool r = GamePad::isTvRemote(name ? name : "", SDL_JoystickNumAxes(SDL_GameControllerGetJoystick(c)));
    if (r) SDL_Log("GamePad: %s looks like the TV box remote (not counted as a pad for Always run)", name ? name : "?");
    return r;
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
                pads_.push_back({c, id, openedIsRemote(c)});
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
                style_ = padStyleFor(SDL_GameControllerGetType(p->handle), SDL_GameControllerName(p->handle));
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
            if (state_ & ~before) style_ = padStyleFor(SDL_GameControllerGetType(p->handle), SDL_GameControllerName(p->handle));
            return true;
        }
        case SDL_CONTROLLERDEVICEREMAPPED:
            return true;
        case SDL_JOYDEVICEADDED: {
            // N-16 (TV box): every joystick SDL sees, with whether it has a controller mapping. One without a mapping never
            // becomes a pad here (no SDL_CONTROLLERDEVICEADDED), so its buttons do nothing: this line shows that case in logcat
            // (Android, tag SDL/APP) and in the bug report's log ring.
            char guid[33] = {};
            SDL_JoystickGetGUIDString(SDL_JoystickGetDeviceGUID(e.jdevice.which), guid, sizeof guid);
            const char* name = SDL_JoystickNameForIndex(e.jdevice.which);
            SDL_Log("GamePad: joystick added: %s, GUID %s, controller mapping: %s", name ? name : "?", guid,
                    SDL_IsGameController(e.jdevice.which) ? "yes" : "NO (its buttons are not read)");
            return false;  // not consumed: the controller event for it (if mapped) follows
        }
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
