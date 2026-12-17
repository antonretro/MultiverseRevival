// Game pad checks: stick dead zone, button names, pad bindings in GameConfig (bind, swap, config.json round trip),
// the Controls screen's GAMEPAD tab, and GamePad itself with an SDL virtual controller (hot-plug, press / release
// edges, stick as d-pad, triggers). No window needed.
// Run: build/mvr_gamepad_tests   (exit code 0 = all passed)
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <cstdio>
#include <vector>
#include "engine/platform/GamePad.h"
#include "engine/ui/ButtonGlyph.h"
#include "game/states/GameConfig.h"
#include "game/states/MenuScreens.h"
#include "game/ui/OnScreenKeyboard.h"
#include "platform/wii/WiiInputMap.h"

using namespace mvr;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

static UiInput press(bool UiInput::*key) {
    UiInput in;
    in.*key = true;
    return in;
}

// Pumps SDL and feeds every event to the pad; returns the edges.
static std::vector<PadEvent> pump(GamePad& pad) {
    std::vector<PadEvent> out;
    SDL_JoystickUpdate();
    SDL_PumpEvents();
    SDL_Event e;
    while (SDL_PollEvent(&e)) pad.handleEvent(e, out);
    return out;
}
static bool has(const std::vector<PadEvent>& v, int button, bool down) {
    for (const PadEvent& p : v)
        if (p.button == button && p.down == down) return true;
    return false;
}

int main(int, char**) {
    using namespace PadButton;
    // --- Hold-repeat ---
    {
        PadRepeat r;
        std::vector<PadEvent> out;
        r.onEvent({DpadDown, true}, 1000);
        r.poll(1000 + PadRepeat::kDelayMs - 1, out);
        CHECK(out.empty(), "No repeat before the delay");
        r.poll(1000 + PadRepeat::kDelayMs, out);
        CHECK(out.size() == 1 && out[0].button == DpadDown && out[0].down && out[0].repeat, "Held direction repeats");
        r.poll(1000 + PadRepeat::kDelayMs + PadRepeat::kIntervalMs, out);
        CHECK(out.size() == 2, "Then every interval");
        r.onEvent({DpadDown, false}, 1500);
        out.clear();
        r.poll(5000, out);
        CHECK(out.empty(), "Release stops it");
        r.onEvent({A, true}, 6000);
        r.poll(9000, out);
        CHECK(out.empty(), "Face buttons never repeat");
        // Held long, it speeds up (long lists): count the repeats in each second of a 3 s hold, one poll per 60 Hz frame.
        PadRepeat fast;
        std::vector<PadEvent> evs;
        fast.onEvent({DpadDown, true}, 0);
        int perSecond[3] = {};
        for (uint32_t t = 0; t < 3000; t += 16) {
            evs.clear();
            fast.poll(t, evs);
            perSecond[t / 1000] += static_cast<int>(evs.size());
        }
        CHECK(perSecond[0] < perSecond[1] && perSecond[1] < perSecond[2] && perSecond[2] >= 50,
              "Holding a direction accelerates: about 9, then 25, then 60 steps a second");
    }
    // --- Shared on-screen keyboard ---
    {
        OnScreenKeyboard k;
        std::string got = "-";
        bool cancelled = false;
        k.open("Name", "ab", 5, OnScreenKeyboard::Kind::Name, [&](const std::string& t) { got = t; }, [&] { cancelled = true; });
        CHECK(k.active() && k.text() == "ab" && k.focusRow() == 1 && k.focusCol() == 0, "Opens on the first letter row with the text");
        k.pad(A);
        CHECK(k.text() == "abq", "A types the focused key (q)");
        k.pad(LeftShoulder);
        k.pad(A);
        CHECK(k.text() == "abqQ" && k.shift(), "LB shift: capitals");
        k.pad(Y);
        k.pad(A);
        CHECK(k.text() == "abqQ ", "Y types a space; the length limit holds");
        k.pad(X);
        CHECK(k.text() == "abqQ", "X deletes");
        k.pad(DpadUp);
        CHECK(k.focusRow() == 0, "Up reaches the digits");
        k.pad(DpadUp);
        CHECK(k.focusRow() == 4, "Up wraps to the bottom row");
        k.pad(DpadLeft);
        CHECK(k.focusCol() == static_cast<int>(k.rows()[4].size()) - 1, "Left wraps in a row");
        k.typeText("zz!");
        CHECK(k.text() == "abqQz", "Typing stops at the limit");
        CHECK(k.pad(Start) == OnScreenKeyboard::Result::Done && !k.active() && got == "abqQz", "Start = OK, the callback gets the text");
        k.open("Code", "", 50, OnScreenKeyboard::Kind::Code, [&](const std::string& t) { got = t; }, [&] { cancelled = true; });
        k.typeText("MVR2-a_b c!");
        CHECK(k.text() == "MVR2-a_bc", "Code: base64url only, case kept");
        k.pad(B); k.pad(B); k.pad(B); k.pad(B); k.pad(B); k.pad(B); k.pad(B); k.pad(B); k.pad(B);
        CHECK(k.active() && k.text().empty(), "B deletes");
        CHECK(k.pad(B) == OnScreenKeyboard::Result::Cancel && cancelled && !k.active(), "B on an empty text cancels");
        k.open("Url", "", 50, OnScreenKeyboard::Kind::Url, [&](const std::string& t) { got = t; });
        k.typeText("http://a b");
        CHECK(k.text() == "http://ab", "Url: no spaces");
        CHECK(k.key(SDLK_RETURN, false) == OnScreenKeyboard::Result::Done && got == "http://ab", "Enter = OK");
        const std::string accented = "CafÃ© Â© 2026";  // a level name with an accent and (c)
        k.open("Name", accented, 5, OnScreenKeyboard::Kind::Text, [&](const std::string& t) { got = t; });
        CHECK(k.text() == accented, "Opening keeps UTF-8 and longer text (no data loss)");
        CHECK(k.pad(Start) == OnScreenKeyboard::Result::Done && got == accented, "OK gives the same text back");
        k.open("T", "abc", 4, OnScreenKeyboard::Kind::Text, [&](const std::string& t) { got = t; });
        k.typeText("Ã©");
        CHECK(k.text() == "abc", "A character that doesn't fit whole is not cut in half");
        k.key(SDLK_BACKSPACE, false);
        k.typeText("Ã©");
        k.key(SDLK_BACKSPACE, false);
        CHECK(k.text() == "ab", "Backspace removes a whole UTF-8 character");
        k.close();
        k.open("T", "x", 9, OnScreenKeyboard::Kind::Text, [&](const std::string&) {});
        k.pad(RightShoulder);
        CHECK(k.symbols() && k.rows()[1][0].text == "!", "RB: the symbols page");
        for (const auto& row : k.rows()) {
            float w = 0;
            for (const auto& c : row) w += c.w;
            CHECK(w > 9.99f && w < 10.01f, "Every row is 10 keys wide");
        }
        CHECK(k.pad(Back) == OnScreenKeyboard::Result::Cancel, "Back cancels");
    }
    // --- Stick dead zone ---
    CHECK(StickDir::fromAxes(0, 0) == 0, "Centred stick: no direction");
    CHECK(StickDir::fromAxes(StickDir::kDeadZone - 1, -StickDir::kDeadZone + 1) == 0, "Inside the dead zone: nothing");
    CHECK(StickDir::fromAxes(-32768, 0) == StickDir::Left, "Full left");
    CHECK(StickDir::fromAxes(32767, 32767) == (StickDir::Right | StickDir::Down), "Diagonal sets two directions");
    CHECK(StickDir::fromAxes(0, -20000) == StickDir::Up, "Negative Y is up");

    // --- Names ---
    CHECK(padButtonFromToken(padButtonToken(LeftTrigger)) == LeftTrigger && padButtonFromToken("dpleft") == DpadLeft,
          "Config tokens round-trip (SDL mapping names)");
    CHECK(padButtonFromToken("nope") == -1, "Unknown token: -1");
    CHECK(std::string(padButtonLabel(A, PadStyle::PlayStation)) == glyph::utf8(glyph::kCross) &&
              std::string(padButtonLabel(B, PadStyle::PlayStation)) == glyph::utf8(glyph::kCircle) &&
              std::string(padButtonLabel(A, PadStyle::Xbox)) == "A" &&
              std::string(padButtonLabel(RightTrigger, PadStyle::Nintendo)) == "ZR" &&
              std::string(padButtonLabel(A, PadStyle::WiiRemote)) == "2" &&  // sideways: 2 jumps, 1 runs
              std::string(padButtonLabel(B, PadStyle::WiiRemote)) == "1" &&
              std::string(padButtonLabel(X, PadStyle::WiiNunchuk)) == "Z" &&
              std::string(padButtonLabel(RightShoulder, PadStyle::GameCube)) == "Z",
          "Prompt labels per pad style");
    CHECK(padStyleFromType(SDL_CONTROLLER_TYPE_PS5) == PadStyle::PlayStation &&
              padStyleFromType(SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO) == PadStyle::Nintendo &&
              padStyleFromType(SDL_CONTROLLER_TYPE_XBOXONE) == PadStyle::Xbox &&
              padStyleFromType(SDL_CONTROLLER_TYPE_UNKNOWN) == PadStyle::Generic,
          "SDL_GameControllerType -> style");

    // --- Device-aware prompts (mvr::Prompt) ---
    {
        const bool savedActive = PadPrompts::active;
        const PadStyle savedStyle = PadPrompts::style;
        PadPrompts::active = false;
        CHECK(Prompt::fmt("{OK} use it   {BACK} cancel") == "Enter use it   Esc cancel", "Keyboard last used: key names");
        CHECK(Prompt::fmt("{TABS} tabs, {X:F6} workshop") == "Q / E tabs, F6 workshop", "Keyboard: tab keys and a pad-only button's key");
        CHECK(Prompt::tip("Copy  [Ctrl+C]") == "Copy  [Ctrl+C]" && Prompt::shortcut("Ctrl+S") == "Ctrl+S", "Keyboard: shortcuts shown");
        PadPrompts::active = true;
        PadPrompts::style = PadStyle::Xbox;
        CHECK(Prompt::fmt("{OK} use it   {BACK} cancel   {TABS}") == "A use it   B cancel   LB / RB", "Xbox: A / B / LB / RB");
        CHECK(Prompt::fmt("{X:F6} {START} {SELECT}") == "X Start Back", "Xbox: X / Start / Back");
        PadPrompts::style = PadStyle::PlayStation;
        CHECK(Prompt::fmt("{OK} use it   {BACK} cancel") == glyph::utf8(glyph::kCross) + " use it   " + glyph::utf8(glyph::kCircle) + " cancel",
              "PlayStation: cross / circle shapes, not letters");
        CHECK(Prompt::fmt("{X} {Y} {TABS}") == glyph::utf8(glyph::kSquare) + " " + glyph::utf8(glyph::kTriangle) + " L1 / R1",
              "PlayStation: square / triangle, L1 / R1");
        CHECK(glyph::at(Prompt::label(Prompt::Confirm), 0) == glyph::kCross && glyph::at("abc", 0) == 0, "Glyphs decode back");
        PadPrompts::style = PadStyle::Nintendo;
        CHECK(Prompt::fmt("{OK} {BACK} {START} {SELECT} {TABS}") == "A B + - L / R", "Switch: A / B by label (A is the right button), + / -, L / R");
        PadPrompts::style = PadStyle::N3DS;
        CHECK(Prompt::fmt("{OK} {BACK} {START} {SELECT} {TABS} {LT}") == "A B START SELECT L / R ZL", "3DS: its own buttons");
        PadPrompts::style = PadStyle::WiiU;
        CHECK(Prompt::fmt("{OK} {START} {SELECT} {RT}") == "A + - ZR", "Wii U GamePad");
        PadPrompts::style = PadStyle::WiiRemote;
        CHECK(Prompt::fmt("{OK} {BACK} {START} {SELECT}") == "2 1 + -", "Wii Remote sideways: 2 / 1 / + / -");
        PadPrompts::style = PadStyle::WiiNunchuk;
        CHECK(Prompt::fmt("{X} {Y}") == "Z C", "Wii Remote + Nunchuk: Z / C");
        PadPrompts::style = PadStyle::WiiClassic;
        CHECK(Prompt::fmt("{OK} {TABS}") == "a L / R", "Classic Controller");
        PadPrompts::style = PadStyle::GameCube;
        CHECK(Prompt::fmt("{OK} {START} {RB}") == "A Start Z", "GameCube pad");
        CHECK(Prompt::tip("Copy  [Ctrl+C]") == "Copy" && Prompt::shortcut("Ctrl+S").empty(), "Pad: keyboard shortcuts hidden");
        CHECK(Prompt::pick("Ctrl+F  search", "{Y}  search") == "Y  search", "pick: the pad wording");
        CHECK(Prompt::fmt("{NOPE} x") == "{NOPE} x", "Unknown tokens stay as written");
        PadPrompts::keyboardUsed();
        CHECK(PadPrompts::active == kPadOnlyPlatform, "A key press switches back to keys (never on the consoles)");
        PadPrompts::active = savedActive;
        PadPrompts::style = savedStyle;
    }
    // --- Default mapping ---
    {
        GameConfig c;
        CHECK(c.actionForPad(DpadLeft) == GameConfig::kLeft && c.actionForPad(DpadDown) == GameConfig::kDown,
              "D-pad moves");
        CHECK(c.actionForPad(A) == GameConfig::kJump, "A / Cross jumps");
        CHECK(c.actionForPad(X) == GameConfig::kRun && c.actionForPad(B) == GameConfig::kRun, "X / Square and B run");
        CHECK(c.actionForPad(Start) == GameConfig::kPause, "Start pauses");
        CHECK(c.actionForPad(Back) == GameConfig::kItem && c.actionForPad(Y) == GameConfig::kItem, "Select / Back or Y: the Item Box");
        CHECK(c.keys[GameConfig::kItem] == SDLK_a && GameConfig::viewerKeys()[GameConfig::kItem] == SDLK_a, "Item: key A (the readme's)");
        CHECK(c.actionForPad(LeftStick) == -1 && c.actionForPad(-1) == -1, "Unbound button: -1");
        GameConfig old;  // a config.json from before the Item Box: Back still pauses there, and Item keeps Y
        CHECK(old.fromJson(R"({"InputJoyCode": {"Pause": ["start", "back"]}})") && old.actionForPad(Back) == GameConfig::kPause &&
                  old.pad[GameConfig::kItem][0] == Y && old.actionForPad(Y) == GameConfig::kItem,
              "Old config: Back keeps pausing, Item moves to Y (one button never drives two actions)");
    }
    // --- Rebinding ---
    {
        GameConfig c;
        c.bindPad(GameConfig::kJump, Y);
        CHECK(c.pad[GameConfig::kJump][0] == Y && c.actionForPad(A) == -1, "Rebinding replaces slot 0");
        c.bindPad(GameConfig::kJump, X);  // X belonged to Run, which still has B
        CHECK(c.actionForPad(X) == GameConfig::kJump && c.pad[GameConfig::kRun][0] == B &&
                  c.pad[GameConfig::kRun][1] == -1,
              "Taking a button from an action with two keeps its other one");
        GameConfig d;
        d.bindPad(GameConfig::kJump, Start);  // Pause had only Start: it gets Jump's old button (A)
        CHECK(d.pad[GameConfig::kJump][0] == Start && d.actionForPad(A) == GameConfig::kPause,
              "Taking an action's last button swaps");
        {   // N-25 Always run: automatic until set by hand; a hand choice is saved and the device never overrides it
            GameConfig r;
            CHECK(r.alwaysRun == -1 && !r.runsAlways(), "Always run: automatic and off on a PC by default");
            r.autoAlwaysRun = true;  // a TV box with no pad
            CHECK(r.runsAlways(), "Always run: automatic is on for a TV box with no pad");
            r.alwaysRun = 0;  // turned off by hand
            CHECK(!r.runsAlways(), "Always run: a hand Off wins over the TV box default");
            GameConfig back;
            CHECK(back.fromJson(r.toJson()) && back.alwaysRun == 0, "Always run: the hand choice is saved");
            back.autoAlwaysRun = true;
            CHECK(!back.runsAlways(), "Always run: the saved hand choice is never overridden");
            GameConfig legacy;
            CHECK(legacy.fromJson("{}") && legacy.alwaysRun == -1, "Always run: an old config stays automatic");
        }
        GameConfig e;
        e.bindPad(GameConfig::kRun, B);
        CHECK(e.pad[GameConfig::kRun][0] == B && e.pad[GameConfig::kRun][1] == X, "Binding the slot-1 button moves it first");
        e.bindPad(99, A);
        e.bindPad(GameConfig::kJump, 999);
        CHECK(e.actionForPad(A) == GameConfig::kJump, "Bad action / button ids are ignored");
    }
    // --- config.json ---
    {
        GameConfig c;
        c.bindPad(GameConfig::kJump, RightShoulder);
        c.padAxis = false;
        const std::string text = c.toJson();
        CHECK(text.find("\"InputJoyCode\"") != std::string::npos && text.find("\"rightshoulder\"") != std::string::npos &&
                  text.find("\"UseAxis\": false") != std::string::npos && text.find("\"InputKeyCode\"") != std::string::npos,
              "Saved next to the keyboard keys, by SDL mapping name");
        GameConfig d;
        CHECK(d.fromJson(text) && d.pad == c.pad && !d.padAxis && d.usePad && d.keys == c.keys, "Pad bindings round-trip");
        GameConfig e;
        CHECK(e.fromJson(R"({"InputJoyCode": {"Jump": "b", "Run": ["y", "bogus", "y"], "Left": []},
                             "Joypad": {"UseJoypad": false}})"),
              "Hand-edited config parses");
        CHECK(e.pad[GameConfig::kJump][0] == B && e.pad[GameConfig::kJump][1] == -1, "A single string is one button");
        CHECK(e.pad[GameConfig::kRun][0] == Y && e.pad[GameConfig::kRun][1] == -1, "Bad / repeated names are skipped");
        CHECK(e.actionForPad(B) == GameConfig::kJump, "A button moved by the file leaves its old action");
        CHECK(e.pad[GameConfig::kLeft][0] == DpadLeft, "An empty list keeps the default");
        CHECK(!e.usePad && e.padAxis, "Joypad.UseJoypad read, UseAxis default kept");
    }
    // --- Controls screen, GAMEPAD tab ---
    {
        ControlsScreen s;
        s.open();
        CHECK(!s.padTab(), "Controls opens on KEYBOARD");
        s.update(press(&UiInput::right));
        CHECK(s.padTab(), "Left/right switches to GAMEPAD");
        CHECK(s.valueText(GameConfig::kRun) == "X / B" && s.valueText(GameConfig::kLeft) == "D-Left + Stick",
              "Rows show the pad buttons");
        s.update(press(&UiInput::down));
        s.update(press(&UiInput::down));
        s.update(press(&UiInput::down));
        s.update(press(&UiInput::down));  // Jump row
        s.update(press(&UiInput::confirm));
        CHECK(s.waiting(), "Confirm waits for a button");
        CHECK(s.capture(SDLK_z) == ControlsScreen::Action::None && s.waiting(), "Keys don't bind on the GAMEPAD tab");
        CHECK(s.capturePad(Back) == ControlsScreen::Action::None && !s.waiting(), "Back cancels");
        s.update(press(&UiInput::confirm));
        CHECK(s.capturePad(Y) == ControlsScreen::Action::Changed && s.config.pad[GameConfig::kJump][0] == Y,
              "A pad button binds the row");
        for (int i = 0; i < GameConfig::kActionCount - GameConfig::kJump; ++i) s.update(press(&UiInput::down));
        CHECK(s.update(press(&UiInput::confirm)) == ControlsScreen::Action::Changed && s.config.pad == GameConfig::defaultPad(),
              "Reset to defaults resets the pad tab");
        s.update(press(&UiInput::left));
        for (int i = 0; i < GameConfig::kActionCount - GameConfig::kJump; ++i) s.update(press(&UiInput::up));  // Jump row (up past Item, Pause, Run)
        s.update(press(&UiInput::confirm));
        CHECK(s.capturePad(Y) == ControlsScreen::Action::None && s.waiting(), "Pad buttons don't bind on the KEYBOARD tab");
        CHECK(s.capture(SDLK_c) == ControlsScreen::Action::Changed && s.config.keys[GameConfig::kJump] == SDLK_c,
              "Keys still bind there");
    }

    // --- GamePad with an SDL virtual controller ---
    SDL_SetHint(SDL_HINT_JOYSTICK_RAWINPUT, "0");
    if (SDL_Init(SDL_INIT_GAMECONTROLLER | SDL_INIT_EVENTS) != 0) {
        std::printf("FAIL: SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    {
        GamePad pad;
        pad.init("does-not-exist.txt");
        pump(pad);
        const int before = pad.count();
        SDL_VirtualJoystickDesc desc{};
        desc.version = SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
        desc.type = SDL_JOYSTICK_TYPE_GAMECONTROLLER;
        desc.naxes = SDL_CONTROLLER_AXIS_MAX;
        desc.nbuttons = SDL_CONTROLLER_BUTTON_MAX;
        desc.name = "MVR test pad";
        const int index = SDL_JoystickAttachVirtualEx(&desc);
        CHECK(index >= 0, "Virtual pad attached");
        pump(pad);
        CHECK(pad.count() == before + 1, "Hot-plug: the new pad opens");
        // N-25 follow-up: a TV box remote opened as a controller is no pad for Always run's auto default.
        CHECK(GamePad::isTvRemote("aml_keypad", 0) && GamePad::isTvRemote("cec_input", 6) && GamePad::isTvRemote("Bluetooth Remote", 2) &&
                  GamePad::isTvRemote("Some Keypad", 4), "remotes by name: aml_keypad, cec_input, ...Remote, ...Keypad");
        CHECK(GamePad::isTvRemote("Generic D-pad", 0), "no analog axis at all -> remote");
        CHECK(!GamePad::isTvRemote("Nintendo Wii Remote", 0) && !GamePad::isTvRemote("Nintendo Wii Remote Pro Controller", 4),
              "a Wii Remote is a pad, not the box remote");
        CHECK(!GamePad::isTvRemote("Xbox Wireless Controller", 6) && !GamePad::isTvRemote("MVR test pad", 6), "real pads are not remotes");
        CHECK(pad.realPadCount() == pad.count(), "the virtual pad (6 axes) counts as a real pad");
        {
            SDL_VirtualJoystickDesc rd{};
            rd.version = SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
            rd.type = SDL_JOYSTICK_TYPE_GAMECONTROLLER;
            rd.naxes = 0;
            rd.nbuttons = SDL_CONTROLLER_BUTTON_MAX;
            rd.name = "aml_keypad";
            const int realBefore = pad.realPadCount();
            const int ri = SDL_JoystickAttachVirtualEx(&rd);
            pump(pad);
            CHECK(ri >= 0 && pad.count() == before + 2, "the box remote opens as a controller");
            CHECK(pad.realPadCount() == realBefore, "...but is not a real pad (Always run stays automatic-on)");
            if (ri >= 0) SDL_JoystickDetachVirtual(ri);
            pump(pad);
        }
        SDL_Joystick* js = SDL_JoystickFromInstanceID(SDL_JoystickGetDeviceInstanceID(index));
        CHECK(js != nullptr, "Virtual joystick handle");
        if (js) {
            SDL_JoystickSetVirtualButton(js, SDL_CONTROLLER_BUTTON_A, 1);
            auto ev = pump(pad);
            CHECK(has(ev, A, true) && pad.held(A), "A press edge");
            SDL_JoystickSetVirtualButton(js, SDL_CONTROLLER_BUTTON_A, 0);
            ev = pump(pad);
            CHECK(has(ev, A, false) && !pad.held(A), "A release edge");
            SDL_JoystickSetVirtualAxis(js, SDL_CONTROLLER_AXIS_LEFTX, -30000);
            ev = pump(pad);
            CHECK(has(ev, DpadLeft, true) && pad.stickX(0) < -0.85f, "Stick left presses d-pad left");
            SDL_JoystickSetVirtualAxis(js, SDL_CONTROLLER_AXIS_LEFTX, 2000);
            ev = pump(pad);
            CHECK(has(ev, DpadLeft, false) && pad.stickX(0) == 0.0f, "Back in the dead zone releases it");
            SDL_JoystickSetVirtualButton(js, SDL_CONTROLLER_BUTTON_DPAD_RIGHT, 1);
            SDL_JoystickSetVirtualAxis(js, SDL_CONTROLLER_AXIS_LEFTX, 30000);
            ev = pump(pad);
            SDL_JoystickSetVirtualButton(js, SDL_CONTROLLER_BUTTON_DPAD_RIGHT, 0);
            ev = pump(pad);
            CHECK(pad.held(DpadRight) && ev.empty(), "D-pad and stick together: right held while either is");
            SDL_JoystickSetVirtualAxis(js, SDL_CONTROLLER_AXIS_LEFTX, 0);
            pump(pad);
            pad.useAxis = false;
            SDL_JoystickSetVirtualAxis(js, SDL_CONTROLLER_AXIS_LEFTX, -30000);
            ev = pump(pad);
            CHECK(!pad.held(DpadLeft), "UseAxis off: the stick doesn't move");
            SDL_JoystickSetVirtualAxis(js, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, 30000);
            ev = pump(pad);
            CHECK(has(ev, RightTrigger, true), "Triggers act as buttons");
            CHECK(editorPadZoom(RightTrigger) == 1 && editorPadZoom(LeftTrigger) == -1,
                  "Editor: RT zooms in, LT zooms out");
            SDL_JoystickSetVirtualButton(js, SDL_CONTROLLER_BUTTON_B, 1);
            pump(pad);
        }
        SDL_JoystickDetachVirtual(index);
        auto ev = pump(pad);
        CHECK(pad.count() == before, "Hot-plug: the pad closes when removed");
        CHECK(has(ev, B, false) && has(ev, RightTrigger, false) && !pad.held(B), "Removing a pad releases its buttons");
        pad.shutdown();
    }
    SDL_Quit();

    // --- Wii controllers (platform/wii/WiiInputMap.h; the libogc side runs only on a Wii) ---
    {
        using namespace mvr::wii;
        auto on = [](uint32_t pad, int b) { return (pad >> b & 1u) != 0; };
        Raw side;  // sideways Remote: the Remote's Up points left; 2 jumps (A), 1 runs (B), + pauses
        side.remote = Remote::Up | Remote::Two | Remote::One | Remote::Plus;
        Mapped m = mapInput(side);
        CHECK(on(m.pad, DpadLeft) && !on(m.pad, DpadUp) && on(m.pad, A) && on(m.pad, B) && on(m.pad, Start) && !m.clickLeft,
              "Wii Remote sideways: Up = left, 2 = A, 1 = B, + = Start");
        Raw point;  // pointing at the screen: upright D-pad, A / B are the pointer's clicks, not pad buttons
        point.pointer = true;
        point.remote = Remote::Up | Remote::A | Remote::B;
        m = mapInput(point);
        CHECK(on(m.pad, DpadUp) && m.clickLeft && m.clickRight && !on(m.pad, A) && !on(m.pad, B),
              "Wii Remote pointer: D-pad upright, A = left click, B = right click");
        Raw nun;  // Nunchuk: stick moves, Z = X (run), C = Y, A jumps
        nun.nunchuk = true;
        nun.nx = 0.9f;
        nun.remote = Remote::Z | Remote::C | Remote::A;
        m = mapInput(nun);
        CHECK(on(m.pad, DpadRight) && on(m.pad, X) && on(m.pad, Y) && on(m.pad, A), "Nunchuk: stick right, Z = X, C = Y, A = A");
        Raw cc;  // Classic: by label; stick down; Home quits
        cc.classic = true;
        cc.classicButtons = Classic::B | Classic::ZR | Classic::Home;
        cc.cy = -0.8f;
        m = mapInput(cc);
        CHECK(on(m.pad, B) && on(m.pad, RightTrigger) && on(m.pad, DpadDown) && m.home, "Classic: B, ZR, stick down, Home quits");
        Raw gc;
        gc.cube = Cube::Z | Cube::Start;
        m = mapInput(gc);
        CHECK(on(m.pad, RightShoulder) && on(m.pad, Start), "GameCube: Z = RB, Start");
        CHECK(styleFor(cc, Raw{}, PadStyle::WiiRemote) == PadStyle::WiiClassic &&
                  styleFor(nun, Raw{}, PadStyle::WiiRemote) == PadStyle::WiiNunchuk &&
                  styleFor(Raw{}, Raw{}, PadStyle::GameCube) == PadStyle::GameCube,
              "Wii prompt style follows the controller that pressed last");
    }

    std::printf(failures ? "\n%d FAILED\n" : "\nall passed\n", failures);
    return failures ? 1 : 0;
}
