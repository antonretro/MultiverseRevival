#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

union SDL_Event;
struct _SDL_GameController;

namespace mvr {

// Game controllers through SDL2's GameController API. Any pad SDL knows (Xbox, PlayStation, Switch Pro, most
// generic pads through SDL's built-in mapping database, plus an optional gamecontrollerdb.txt next to the exe)
// reports the same buttons, so the game binds buttons, not devices. Pads can be plugged in and out at any time;
// all connected pads act as one.
//
// The original (4.7 onwards) reads pads through DirectInput and turns them into its keyboard keys; Demo 2.1's config
// has "Joypad.UseJoypad", "Joypad.Type", "Joypad.ButtonMap", "Joypad.UseAxis", "Joypad.UsePov",
// "Joypad.AxisRanges" and "InputJoyCode" (confirmed as strings in its Mario.exe; JoypadConfig holds a 12-slot
// button map, 0x30 bytes, confirmed size). Its default map is filled at run time and is not traced. The rebuild
// does the same: GamePad turns pad input into button presses, and the app maps them to the game's keys.

// Button ids: SDL_GameControllerButton values (SDL_CONTROLLER_BUTTON_A = 0 ... ), then the two triggers as buttons.
// SDL names face buttons by position on an Xbox pad: A bottom, B right, X left, Y top. Nintendo pads are mapped by
// their labels (SDL_HINT_GAMECONTROLLER_USE_BUTTON_LABELS, set in init()), so A is the button marked A.
namespace PadButton {
enum : int {
    A = 0, B, X, Y, Back, Guide, Start, LeftStick, RightStick, LeftShoulder, RightShoulder,
    DpadUp, DpadDown, DpadLeft, DpadRight,
    Misc1, Paddle1, Paddle2, Paddle3, Paddle4, Touchpad,  // = SDL_CONTROLLER_BUTTON_MAX (21)
    LeftTrigger, RightTrigger,
    Count
};
}

// The Wii styles are set by platform/wii/WiiInput.cpp, which turns each Wii controller into these button ids:
//   Wii Remote sideways: 2 = A (jump), 1 = B (run), + = Start, - = Back; the A / B (trigger) buttons are the pointer's clicks.
//   Wii Remote + Nunchuk: A = A, B = B, Z = X, C = Y.   Classic Controller: by label, like a Switch pad.
//   GameCube pad: A, B, X, Y by label, Z = RB, L / R = the triggers.
// N3DS: the 3DS's own buttons (3DS builds). WiiU: Wii U GamePad / Pro Controller (and a Classic Controller on a Wii U).
enum class PadStyle { Xbox, PlayStation, Nintendo, Generic, WiiRemote, WiiNunchuk, WiiClassic, GameCube, N3DS, WiiU };

struct PadEvent {
    int button = -1;
    bool down = false;
    bool repeat = false;  // a hold-repeat press from PadRepeat (no release follows it)
};

// Hold-repeat for menus (ours): the d-pad / stick direction pressed last presses again after kDelayMs, then every
// kIntervalMs, until it is released or another direction is pressed. Feed it every edge, poll it once per frame.
// Held longer it speeds up (Anthony: long lists such as the Discord levels): every kFastMs after kFastAfterMs held, every
// frame (kFastestMs) after kFastestAfterMs.
class PadRepeat {
public:
    static constexpr uint32_t kDelayMs = 320, kIntervalMs = 80;
    static constexpr uint32_t kFastAfterMs = 1000, kFastMs = 40, kFastestAfterMs = 2000, kFastestMs = 16;
    void onEvent(const PadEvent& e, uint32_t nowMs);
    // Appends the repeat presses due by nowMs (down = true, repeat = true).
    void poll(uint32_t nowMs, std::vector<PadEvent>& out);
    void clear() { button_ = -1; }
    static bool isDirection(int button);

private:
    int button_ = -1;
    uint32_t next_ = 0;
    uint32_t start_ = 0;  // when the direction went down
};

// The left stick as a d-pad: bit per direction past the dead zone. Dead zone 0.24 of full scale (the 0.24f
// default stored next to the joypad entries in Demo 2.1's config table, 0x3e75c28f at FUN_00423d60; which field
// it is, is inferred). A stick pushed diagonally sets two bits.
namespace StickDir {
enum : unsigned { Left = 1, Right = 2, Up = 4, Down = 8 };
constexpr int kDeadZone = 7864;  // 0.24 * 32767
unsigned fromAxes(int x, int y, int deadZone = kDeadZone);
}
constexpr int kTriggerThreshold = 16384;  // a trigger counts as pressed past half way (ours)
// Editor zoom from the pad (ours): left trigger = zoom out (-1), right trigger = zoom in (+1), anything else 0.
constexpr int editorPadZoom(int button) {
    return button == PadButton::LeftTrigger ? -1 : button == PadButton::RightTrigger ? 1 : 0;
}

// Prompt labels for a button on a pad style: "A" / "Cross" / "LB" / "L1" / "ZL" ...
const char* padButtonLabel(int button, PadStyle style);
// Config names (SDL's own mapping names: "a", "dpleft", "leftshoulder", "lefttrigger" ...). -1 if unknown.
const char* padButtonToken(int button);
int padButtonFromToken(const std::string& token);
// Style from SDL_GameControllerType (int so callers need no SDL header).
PadStyle padStyleFromType(int sdlControllerType);
// Style for a connected pad: the console build first (3DS), then SDL's name for Wii pads, then its type.
PadStyle padStyleFor(int sdlControllerType, const char* name);

// Device-aware words for on-screen hints (ours): the keyboard's key while no pad is in use (PadPrompts::active false),
// else the pad's button label in PadPrompts::style. Use them instead of literal "Enter" / "Esc" / "Q / E" in hints.
namespace Prompt {
enum Act { Confirm, Back, PrevTab, NextTab, Alt, Alt2, Menu };
// Confirm: "Enter" / A, Back: "Esc" / B, PrevTab: "Q" / LB, NextTab: "E" / RB, Alt: X, Alt2: Y, Menu: Start.
// Android without a pad (touch, a TV remote): "OK" / "Back" / "Prev" / "Next" instead of keyboard keys.
// PlayStation's face buttons come back as shape glyphs (engine/ui/ButtonGlyph.h), drawn by every UI text call.
// Alt / Alt2 / Menu take the keyboard word to show when no pad is in use.
std::string label(Act a, const char* keyboard = nullptr);
std::string tabs();   // "Q / E" or "LB / RB"
std::string move();   // "Arrows" or "D-Pad"
// A hint with button tokens, for every device at once: {OK} {BACK} {PREV} {NEXT} {TABS} {MOVE} are the words above;
// {X} {Y} {START} {SELECT} {LB} {RB} {LT} {RT} {LS} {RS} are pad buttons, and {X:F} {START:Ctrl+S} ... give the
// keyboard key to show when no pad is in use. Example: fmt("{OK} use it   {BACK} cancel") -> "Enter use it   Esc
// cancel" / "A use it   B cancel" / cross / circle glyphs.
std::string fmt(std::string_view tmpl);
// Keyboard-only and pad-only wording of the same hint (the pad one may hold tokens): whichever device is in use.
std::string pick(std::string_view keyboard, std::string_view pad);
// A tooltip or menu label with its keyboard shortcut ("Copy  [Ctrl+C]"): the shortcut is dropped while a pad is in use.
std::string tip(std::string_view label);
// The keyboard shortcut column of a menu ("Ctrl+S"): empty while a pad is in use.
std::string shortcut(std::string_view keys);
}

// Which device the player used last, for menu prompts: set on a pad press, cleared by the app on a key or click.
// Consoles have no keyboard: their own buttons are always shown (3DS, Wii U, Wii); a stylus tap or a Wii Remote pointer
// click never switches the hints to keyboard keys.
#if defined(__3DS__)
constexpr bool kPadOnlyPlatform = true;
constexpr PadStyle kDefaultPadStyle = PadStyle::N3DS;
#elif defined(__WIIU__)
constexpr bool kPadOnlyPlatform = true;
constexpr PadStyle kDefaultPadStyle = PadStyle::WiiU;
#elif defined(__WII__)
constexpr bool kPadOnlyPlatform = true;
constexpr PadStyle kDefaultPadStyle = PadStyle::WiiRemote;
#else
constexpr bool kPadOnlyPlatform = false;
constexpr PadStyle kDefaultPadStyle = PadStyle::Xbox;
#endif
struct PadPrompts {
    static inline bool active = kPadOnlyPlatform;
    static inline PadStyle style = kDefaultPadStyle;
    // An Android TV box (leanback; Window::open): its remote's D-pad arrives as arrow keys, so hints stay in pad words
    // ("Scroll with the D-Pad", no mouse wheel / F12) whatever is pressed (TV box test, N-8).
    static inline bool tvBox = false;
    static void setTvBox() { tvBox = true; active = true; }
    // A key press or a click switches the hints back to keys (not on the consoles or a TV box).
    static void keyboardUsed() { if (!kPadOnlyPlatform && !tvBox) active = false; }
};

class GamePad {
public:
    // Loads `mappingFile` (gamecontrollerdb.txt format) if it exists, then opens the pads already connected.
    void init(const std::string& mappingFile);
    void shutdown();
    // Feeds one SDL event. Controller events update the pads and append the press / release edges of the combined
    // pad to `out` (the left stick also drives the d-pad buttons when `useAxis`); returns true for controller events.
    bool handleEvent(const SDL_Event& e, std::vector<PadEvent>& out);
    // Releases everything (e.g. on focus loss) and appends the release edges.
    void releaseAll(std::vector<PadEvent>& out);

    int count() const { return static_cast<int>(pads_.size()); }
    // Pads that are not a TV box's own remote (N-25 follow-up): the remote of an Amlogic box ("aml_keypad", HDMI-CEC
    // "cec_input"...) opens as an SDL controller, yet has no Run button, so it must not turn Always run's auto default off.
    int realPadCount() const;
    // A remote by its name (keypad / remote / cec / IR) or by having no analog axis at all (D-pad + OK only).
    static bool isTvRemote(const std::string& name, int axes);
    bool held(int button) const { return (state_ >> button) & 1u; }
    PadStyle style() const { return style_; }
    // Platforms that read their controllers themselves (the Wii: platform/wii/WiiInput.cpp) say which one was used last.
    void setStyle(PadStyle s) { style_ = s; }
    // Strongest stick of all pads, -1..1 past the dead zone (0 inside it). stick 0 = left, 1 = right.
    float stickX(int stick) const;
    float stickY(int stick) const;

    bool useAxis = true;  // "Joypad.UseAxis"

private:
    struct Pad {
        _SDL_GameController* handle = nullptr;
        int id = -1;  // SDL_JoystickID
        bool remote = false;  // isTvRemote, decided when it opens
        uint32_t buttons = 0;
        int axes[6] = {};
    };
    void emitChanges(std::vector<PadEvent>& out);
    uint32_t combined() const;

    std::vector<Pad> pads_;
    uint32_t state_ = 0;
    PadStyle style_ = PadStyle::Xbox;
};

}  // namespace mvr
