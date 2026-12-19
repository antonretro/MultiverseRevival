#include "game/states/HelpContent.h"
#include <SDL_keyboard.h>
#include "engine/platform/GamePad.h"

namespace mvr::help {

std::string keyName(int sym) {
    if (sym == SDLK_UNKNOWN || sym == 0) return "(none)";
    std::string n = SDL_GetKeyName(static_cast<SDL_Keycode>(sym));
    if (n.empty()) return "(none)";
    if (n == "Return") return "Enter";
    if (n == "Escape") return "Esc";
    if (n == "Left Shift" || n == "Right Shift") return "Shift";
    if (n == "Left Ctrl" || n == "Right Ctrl") return "Ctrl";
    return n;
}

std::string padName(int b) {
    using namespace PadButton;
    switch (b) {
        case DpadUp: case DpadDown: case DpadLeft: case DpadRight: break;
        default: if (b >= 0 && b < Count) return padButtonLabel(b, PadPrompts::style);  // the connected pad's own labels
    }
    switch (b) {
        case A: return "A";
        case B: return "B";
        case X: return "X";
        case Y: return "Y";
        case Back: return "Back";
        case Start: return "Start";
        case LeftShoulder: return "LB";
        case RightShoulder: return "RB";
        case LeftStick: return "L3";
        case RightStick: return "R3";
        case DpadUp: return "D-pad Up";
        case DpadDown: return "D-pad Down";
        case DpadLeft: return "D-pad Left";
        case DpadRight: return "D-pad Right";
        case LeftTrigger: return "LT";
        case RightTrigger: return "RT";
        default: return b < 0 ? std::string() : "Button " + std::to_string(b);
    }
}

std::string padNames(const GameConfig& cfg, int action) {
    std::string out;
    for (int b : cfg.pad[static_cast<size_t>(action)]) {
        const std::string n = padName(b);
        if (n.empty()) continue;
        out += (out.empty() ? "" : " / ") + n;
    }
    return out.empty() ? "(none)" : out;
}

std::vector<Page> pages(const GameConfig& cfg) {
    using K = GameConfig;
    auto key = [&](int a) { return keyName(cfg.keys[static_cast<size_t>(a)]); };
    std::vector<Page> out(kPageCount);

    // ---- Controls: your bindings, per platform
    Page& c = out[kControls];
    c.title = "Controls";
    c.icon = kit::Icon::Pad;
    if (!kPadOnlyPlatform) c.sections.push_back({"Keyboard (PC)",
                          {{key(K::kLeft) + " / " + key(K::kRight), "Walk left and right"},
                           {key(K::kUp), "Go through a door"},
                           {key(K::kDown), "Crouch"},
                           {key(K::kJump), "Jump (hold it to jump higher)"},
                           {key(K::kRun), "Run, and throw fireballs as Fire Mario"},
                           {key(K::kPause), "Pause"},
                           {key(K::kItem), "Use the stored item (stages with the Item Box)"},
                           {"Enter / Z / Space", "Confirm in menus"},
                           {"Esc / X / Backspace", "Back"},
                           {"Q / E", "Previous / next tab"},
                           {"F11 / Alt+Enter", "Fullscreen"}}});
    c.sections.push_back({"Controller",
                          {{"D-pad / left stick", "Move"},
                           {padNames(cfg, K::kJump), "Jump"},
                           {padNames(cfg, K::kRun), "Run, and throw fireballs"},
                           {padNames(cfg, K::kPause), "Pause"},
                           {padNames(cfg, K::kItem), "Use the stored item (stages with the Item Box)"},
                           {"A", "Confirm in menus"},
                           {"B / Back", "Back"},
                           {"LB / RB", "Previous / next tab"}}});
    c.sections.push_back({"Touch screens (Android)",
                          {{"", "A d-pad on the left: slide a finger across it, even two directions at once."},
                           {"", "On the right, the big button jumps and the other one runs and throws fireballs."},
                           {"", "Start (top right) pauses, Back (top left) goes back. Use as many fingers as you like."},
                           {"", "In stages with the Item Box, an ITEM button above Run uses the stored item."}}});
    c.sections.push_back({"New Nintendo 3DS",
                          {{"", "The Circle Pad or the D-pad moves; the buttons follow the controller layout above."},
                           {"", "The bottom screen shows the HUD in a stage, and in the editor it is a touch copy of the top screen: the stylus is the mouse."}}});

    // ---- How to play
    Page& h = out[kHowToPlay];
    h.title = "How to play";
    h.icon = kit::Icon::Play;
    h.sections.push_back({"Moving",
                          {{"", "Walk, run and jump to the goal at the end of the stage. Hold jump for a higher jump and hold run to go faster."},
                           {"", "Land on an enemy from above to stomp it; touching it from the side hurts."},
                           {"", "Hit blocks from below to find coins and power-ups. Every 100 coins gives an extra life."}}});
    h.sections.push_back({"Power-ups",
                          {{"", "Mushroom: Mario grows big and survives one more hit."},
                           {"", "Fire Flower: throw fireballs with the run button."},
                           {"", "Star: a short time of being untouchable."},
                           {"", "1-UP: an extra life. Each style has its own extra power-ups, such as the Boomerang Flower."}}});
    h.sections.push_back({"Lives and checkpoints",
                          {{"", "You start with 3 lives. Falling into a pit or lava, running out of time or taking a hit while small costs one."},
                           {"", "Touch a checkpoint flag and you come back there instead of at the start."},
                           {"", "Classic Adventure saves after every level you clear: pick the slot again to carry on."}}});
    h.sections.push_back({"The goal",
                          {{"", "Touch the flagpole or reach the end of the stage. Your time left turns into points, and a higher grab scores more."}}});

    // ---- Editor basics
    Page& e = out[kEditor];
    e.title = "Editor";
    e.icon = kit::Icon::Build;
    e.sections.push_back({"Placing things",
                          {{"Left click", "Place the armed tile, item or enemy (arm one by clicking it in the palette)."},
                           {"E", "Eraser: click or drag to remove"},
                           {"D / F", "Draw / fill"},
                           {"I", "Pick what is under the mouse"},
                           {"Del", "Delete the selection"}}});
    e.sections.push_back({"Selecting and moving",
                          {{"S", "Select tool: drag a box, then drag the selection to move it"},
                           {"Ctrl+C / X / V", "Copy, cut and paste"},
                           {"Ctrl+Z / Y", "Undo and redo"},
                           {"H or Space+drag", "Pan the view; the wheel scrolls, Ctrl+wheel zooms"}}});
    e.sections.push_back({"Properties",
                          {{"", "Select an object and change its settings (speed, power-up and more) in the Properties panel."},
                           {"Right click", "More commands for the thing under the mouse"},
                           {"W / P", "Toggle Winged / PowerUp on the selected object"},
                           {"F2", "Edit text on the object in place"},
                           {"Tab", "Switch between the main stage and its sub stages"}}});
    e.sections.push_back({"Test and save",
                          {{"F5", "Test the stage right here (Esc ends the test)"},
                           {"B", "Play-bot tool: a test starts where you place it"},
                           {"Ctrl+S", "Save the stage"},
                           {"F1 or ?", "The full list of editor keys"}}});

    // ---- Tips
    Page& t = out[kTips];
    t.title = "Tips";
    t.icon = kit::Icon::Star;
    t.sections.push_back({"Your first level",
                          {{"", "Open Levels and pick a built-in stage. Candy Arcade and Stickman work offline without an account."},
                           {"", "For more styles, choose Get themes on the welcome screen or the download icon on the main menu. Pick a style and select Install."},
                           {"", "For a shared level, paste the full code in Levels > Online. Review required styles before downloading. Costumes are optional."}}});
    t.sections.push_back({"Bring your own levels",
                          {{"", "On desktop, drop a level on the title screen to play or edit it. Drop several to add them to My Levels."},
                           {"", "If a style is missing, a compatible copy may be offered. The original stays intact. Test the copy before sharing."}}});
    t.sections.push_back({"Workshop preview (keyboard)",
                          {{"F6", "Open the Workshop from the title screen. Press Esc to close it."},
                           {"1 / 2", "Worlds / Tracks. Save your level in the editor after changing tracks."},
                           {"3 / 4", "Gallery / Characters. In Gallery, Tab switches between enemies and styles."},
                           {"G", "Toggle your ghost in the Workshop. Restart the stage to record a full run."}}});
    t.sections.push_back({"Updates and recovery",
                          {{"", "With update checks on, restart online. Open the title screen notice for the latest download."},
                           {"", "Back up your levels and packs before updating. If a desktop install is damaged, try a fresh copy in another folder."}}});
    t.sections.push_back({"Good to know",
                          {{"", "The first time you start Classic Adventure a short tutorial level is offered. You can replay it from Options."},
                           {"", "Options > What's new lists what changed in every version; the Mail icon keeps the same news as mail."},
                           {"", "A style only shows the objects it has art for; switching style keeps your theme when the new style has it."},
                           {"", "The Music icon plays every track of every installed style."}}});
    t.sections.push_back({"Making stages",
                          {{"", "Test early and often with F5, and save with Ctrl+S."},
                           {"", "Stages you save appear in Levels under My Levels, ready to play or share."}}});
    t.sections.push_back({"Settings",
                          {{"", "Options has the window size, fullscreen, pixel look, volume, accessibility and rebinding of keys and pad buttons."},
                           {"", "Options is also the gear icon on the title screen."}}});
    return out;
}

}  // namespace mvr::help
