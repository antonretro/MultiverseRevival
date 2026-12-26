// Options, restyled with the UI kit (D1). Spec: docs/ui_design_system.md section 18.1; mockup: site/mockups/options.html
// (the sizes below are its 720p pixels divided by 3, i.e. design units). Everything here is ours except the settings
// themselves (see MenuScreens.h).
#include <SDL.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include "game/editor/EditorLook.h"
#include "engine/platform/Screen.h"
#include "engine/platform/GamePad.h"
#include "engine/ui/Anim.h"
#include "engine/ui/Kit.h"
#include "engine/ui/Lang.h"
#include "game/player/Character.h"
#include "game/states/MenuScreens.h"
#include "game/ui/TitleLogos.h"

namespace mvr {
static constexpr std::array<const char*, 4> kHintLabels{"Off", "Power-ups", "Cards + power-ups", "All controls"};

namespace {
using kit::FRect;
using kit::Icon;

// UI theme Classic is the editor's look only (review of the Classic editor): the menus stay Modern with it.
constexpr const char* kClassicEditorOnly = "Classic (editor only)";

// Mockup geometry (720p px / 3).
constexpr float kWinW = 1040.0f / 3, kWinH = 600.0f / 3, kTopH = 64.0f / 3, kFootH = 28, kPrevW = 320.0f / 3;
constexpr float kRowH = 44.0f / 3, kRowPad = 4, kSidePad = 16.0f / 3, kEdge = 6;  // 18 px window padding
constexpr float kSecTop = 4, kSecText = 11.0f / 3, kSecBottom = 4.0f / 3;
constexpr float kName = 5, kSmall = 13.0f / 3, kBody = 14.0f / 3;

// Rows per tab, in order, with their section header. Platform rows follow GameConfig.
struct RowDef {
    int item;
    int tab;
    const char* section;
};
const std::vector<RowDef>& rowDefs() {
    using O = OptionsScreen;
    static const std::vector<RowDef> rows = {
        {O::kLanguage, O::kTabGame, "GENERAL"},  // the very first row (Anthony: wherever the language is changed, it is in Options, easy to find)
        {O::kSkipIntro, O::kTabGame, "GENERAL"},
        {O::kCharacter, O::kTabGame, "PLAY"},
        {O::kShowHitboxes, O::kTabGame, "PLAY"},
        {O::kPanWarps, O::kTabGame, "PLAY"},
        {O::kRealtimeTimer, O::kTabGame, "PLAY"},
        {O::kDialogue, O::kTabGame, "PLAY"},
        {O::kWhatsNew, O::kTabGame, "HELP"},
        {O::kTutorial, O::kTabGame, "HELP"},
#ifdef _WIN32
        {O::kPackFiles, O::kTabGame, "THEME PACKS"},  // Windows only: the per-user file type (game/packs/PackFileType.h)
        {O::kPackFilesOff, O::kTabGame, "THEME PACKS"},  // its undo
#endif
#ifdef __3DS__
        {O::kZoom, O::kTabVideo, "3D"},
        {O::kFullscreen, O::kTabVideo, "3D"},
#else
        {O::kZoom, O::kTabVideo, "WINDOW"},
        {O::kFullscreen, O::kTabVideo, "WINDOW"},
        {O::kUiSize, O::kTabVideo, "WINDOW"},
        {O::kEditorSize, O::kTabVideo, "WINDOW"},
        {O::kView, O::kTabVideo, "WINDOW"},
        {O::kViewZoom, O::kTabVideo, "WINDOW"},
#endif
#if defined(_WIN32) || defined(__APPLE__) || (defined(__linux__) && !defined(__ANDROID__))
        {O::kSimpleTitle, O::kTabVideo, "WINDOW"},  // desktop only: the only platforms with a window title
#endif
        {O::kPixelPerfect, O::kTabVideo, "PICTURE"},
        {O::kRoughMovement, O::kTabVideo, "PICTURE"},
        {O::kLimitSprites, O::kTabVideo, "PICTURE"},
#if !defined(__3DS__) && !defined(__WII__)
        {O::kObjectShadow, O::kTabVideo, "PICTURE"},  // 3DS / Wii: no row, shadows stay off there (LevelViewer::objectShadow)
#endif
        {O::kHdTextures, O::kTabVideo, "PICTURE"},
        {O::kFrameRate, O::kTabVideo, "PERFORMANCE"},
        {O::kVSync, O::kTabVideo, "PERFORMANCE"},
        {O::kPerformance, O::kTabVideo, "PERFORMANCE"},
        {O::kShowFps, O::kTabVideo, "PERFORMANCE"},
#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
        {O::kWonder3D, O::kTabVideo, "PERFORMANCE"},  // desktop only: picks the OpenGL renderer at start (app/main.cpp)
#endif
        {O::kHudStyle, O::kTabVideo, "LOOK"},
        {O::kRunMeter, O::kTabVideo, "LOOK"},
        {O::kAccent, O::kTabVideo, "LOOK"},
        {O::kMenuLook, O::kTabVideo, "LOOK"},
        {O::kLogo, O::kTabVideo, "LOOK"},
        {O::kShortStyleNames, O::kTabVideo, "LOOK"},
        {O::kClassicPause, O::kTabVideo, "LOOK"},
        {O::kHeaderFont, O::kTabVideo, "LOOK"},
        {O::kMenuFont, O::kTabVideo, "LOOK"},
        {O::kUiTheme, O::kTabVideo, "LOOK"},
        {O::kBGM, O::kTabAudio, "VOLUME"},
        {O::kSE, O::kTabAudio, "VOLUME"},
        {O::kAltMusic, O::kTabAudio, "MUSIC"},
        {O::kKeepMusic, O::kTabAudio, "MUSIC"},
        {O::kPauseMusic, O::kTabAudio, "PAUSE"},
        {O::kControls, O::kTabControls, "INPUT"},
        {O::kAlwaysRun, O::kTabControls, "INPUT"},  // N-25: a TV remote has no Run button
        {O::kSpinJumpKey, O::kTabControls, "CONTROLLER HELPER"},  // Demo 2.1 MarioConfig "Controller Helper" group
        {O::kAirSpinKey, O::kTabControls, "CONTROLLER HELPER"},
        {O::kShowInputs, O::kTabControls, "CONTROLLER HELPER"},
        {O::kButtonHints, O::kTabControls, "CONTROLLER HELPER"},
        {O::kShowInputsType, O::kTabControls, "CONTROLLER HELPER"},
        {O::kShowInputsPos, O::kTabControls, "CONTROLLER HELPER"},
        {O::kProfile, O::kTabOnline, "ACCOUNT"},
        {O::kOnline, O::kTabOnline, "ACCOUNT"},
        {O::kUpdates, O::kTabOnline, "ACCOUNT"},
        {O::kNeoarcPictures, O::kTabOnline, "LEVELS"},
        {O::kReduceMotion, O::kTabAccess, "COMFORT"},
        {O::kMenuAnim, O::kTabAccess, "COMFORT"},
        {O::kHelper, O::kTabAccess, "COMFORT"},
        {O::kTextOutline, O::kTabAccess, "COMFORT"},
        {O::kShake, O::kTabAccess, "COMFORT"},
        {O::kDustFx, O::kTabAccess, "COMFORT"},
        {O::kLevelBot, O::kTabAccess, "EXPERIMENTAL"},
    };
    return rows;
}
const RowDef* defOf(int item) {
    for (const RowDef& d : rowDefs())
        if (d.item == item) return &d;
    return nullptr;
}
std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
constexpr Icon kTabIcons[] = {Icon::Play, Icon::View, Icon::Sound, Icon::Pad, Icon::Cloud, Icon::Eye};
constexpr uint32_t kAccentSwatch[] = {0, 0xE60012, 0x4F8CFF, 0xF59E0B, 0xFF7A1A, 0xA855F7};

// Word-wraps into at most `lines` lines of maxW (the last one ellipsised).
std::vector<std::string> wrap(const std::string& s, float size, float maxW, int lines) {
    std::vector<std::string> out;
    std::string cur;
    size_t i = 0;
    while (i < s.size()) {
        size_t j = s.find(' ', i);
        if (j == std::string::npos) j = s.size();
        const std::string word = s.substr(i, j - i);
        const std::string next = cur.empty() ? word : cur + " " + word;
        if (!cur.empty() && kit::textW(next, size) > maxW) {
            out.push_back(cur);
            cur = word;
            if (static_cast<int>(out.size()) == lines - 1) {
                cur = s.substr(i);
                break;
            }
        } else {
            cur = next;
        }
        i = j + 1;
    }
    if (!cur.empty()) out.push_back(kit::fit(cur, size, maxW));
    return out;
}
}  // namespace

// ================================================================ data

OptionsScreen::OptionsScreen() {
    labels_[kBGM] = "Music";
    labels_[kSE] = "Sound effects";
#ifdef __3DS__
    labels_[kZoom] = "3D depth";  // the 3DS has no window: these two rows are the 3D slider settings there (ours)
    labels_[kFullscreen] = "3D effect";
#else
    labels_[kZoom] = "Window size";
    labels_[kFullscreen] = "Full screen";
#endif
    labels_[kUiSize] = "UI size";
    labels_[kEditorSize] = "Editor size";
    labels_[kView] = "View";
    labels_[kViewZoom] = "Zoom";
    labels_[kSkipIntro] = "Skip stage intro";
    labels_[kAltMusic] = "Alternative music";
    labels_[kKeepMusic] = "Music plays on (hard levels)";
    labels_[kHdTextures] = "HD textures";
    labels_[kReduceMotion] = "Reduce motion";
    labels_[kHelper] = "Helper tips (Bloq)";
    labels_[kShowHitboxes] = "Show hitboxes";
    labels_[kPanWarps] = "Pan camera after warps";
    labels_[kRealtimeTimer] = "Show realtime timer";
    labels_[kDialogue] = "Dialogue";
    labels_[kPauseMusic] = "Music when paused";
    labels_[kShake] = "Screen shake";
    labels_[kPixelPerfect] = "Pixel grid";
    labels_[kFrameRate] = "Frame rate";
    labels_[kVSync] = "VSync";
    labels_[kPerformance] = "Performance mode";
    labels_[kShowFps] = "FPS overlay";
    labels_[kWonder3D] = "3D backgrounds";
    labels_[kHudStyle] = "HUD style";
    labels_[kRunMeter] = "Run speed meter";
    labels_[kCharacter] = "Character";
    labels_[kUpdates] = "Updates on startup";
    labels_[kNeoarcPictures] = "Discord server pictures";
    labels_[kTextOutline] = "Text outline";
    labels_[kLanguage] = "Language";
    labels_[kAccent] = "Accent colour";
    labels_[kMenuLook] = "Main menu";
    labels_[kLogo] = "Logo";
    labels_[kHeaderFont] = "Header font";
    labels_[kMenuFont] = "Menu text";
    labels_[kMenuAnim] = "Menu animations";
    labels_[kDustFx] = "Dust effects";
    labels_[kShortStyleNames] = "Short style names";
    labels_[kClassicPause] = "Classic pause menus";
    labels_[kLevelBot] = "Experimental: Level Bot";
    labels_[kUiTheme] = "UI theme";
    labels_[kProfile] = "Profile";
    labels_[kOnline] = "Server";
    labels_[kWhatsNew] = "What's new";
    labels_[kTutorial] = "Tutorial";
    labels_[kControls] = "Controls and bindings";
    labels_[kShowInputs] = "Show inputs";
    labels_[kButtonHints] = "Button hints";
    labels_[kShowInputsType] = "Inputs picture";
    labels_[kShowInputsPos] = "Inputs position";
    labels_[kSpinJumpKey] = "Spin-jump key";
    labels_[kAirSpinKey] = "Mid-air spin key";
    labels_[kSimpleTitle] = "Simple title text";
    labels_[kRoughMovement] = "Rough movement";
    labels_[kLimitSprites] = "Limit sprite count";
    labels_[kObjectShadow] = "Object shadow";
    labels_[kPackFiles] = "Open .mvrpack files with Multiverse Revival";
    labels_[kPackFilesOff] = "Stop opening .mvrpack files";
    labels_[kAlwaysRun] = "Always run";
}

OptionsScreen::Kind OptionsScreen::kind(int item) {
    switch (item) {
    case kBGM: case kSE: case kUiSize: case kViewZoom: case kEditorSize: return Kind::Slider;
    case kZoom: case kView: case kFrameRate: case kCharacter: case kTextOutline: case kMenuLook: case kLogo: case kHeaderFont: case kMenuFont: case kUiTheme: case kLanguage: case kShake: case kDialogue: case kPauseMusic:
    case kWonder3D: case kButtonHints: case kPixelPerfect: return Kind::Choice;
    case kShowInputsType: case kShowInputsPos: case kSpinJumpKey: case kAirSpinKey: case kRoughMovement: case kLimitSprites: case kObjectShadow: return Kind::Choice;
    case kAccent: return Kind::Accent;
    case kProfile: case kOnline: case kWhatsNew: case kTutorial: case kControls: case kPackFiles: case kPackFilesOff: return Kind::Go;
    default: return Kind::Switch;
    }
}

OptionsScreen::Action OptionsScreen::goAction(int item) {
    switch (item) {
    case kProfile: return Action::Profile;
    case kOnline: return Action::TestOnline;
    case kWhatsNew: return Action::WhatsNew;
    case kTutorial: return Action::Tutorial;
    case kPackFiles: return Action::PackFiles;
    case kPackFilesOff: return Action::PackFilesOff;
    default: return Action::Controls;
    }
}

int OptionsScreen::tabOf(int item) {
    const RowDef* d = defOf(item);
    return d ? d->tab : -1;
}

const char* OptionsScreen::sectionOf(int item) {
    const RowDef* d = defOf(item);
    return d ? d->section : "";
}

const char* OptionsScreen::tabName(int tab) {
    static constexpr const char* n[] = {"Game", "Video", "Audio", "Controls", "Online", "Accessibility"};
    return n[std::clamp(tab, 0, kTabCount - 1)];
}

std::string OptionsScreen::valueText(int item) const {
    if (item == kOnline) return onlineStatus_;
    if (item == kAlwaysRun && alwaysRunLocked) return valueTextOf(config, item) + " (locked)";
    if (item == kWonder3D && restartNeeded()) return valueTextOf(config, item) + " - Restart to apply";
    if (item == kCharacter) {  // a saved hero the row does not offer here (Peach without real art): show who plays, keep the save
        const std::vector<int> list = characterChoices();
        const int at = character::index(config.character);
        if (!character::isName(config.character) || std::find(list.begin(), list.end(), at) == list.end()) return "Mario";
    }
    return valueTextOf(config, item);
}

int& OptionsScreen::sliderValue(int item) {
    return item == kViewZoom ? config.zoomPercent : item == kUiSize ? config.uiScalePercent : item == kEditorSize ? config.editorScalePercent
         : item == kBGM ? config.volumeBGM : config.volumeSE;
}
void OptionsScreen::sliderRange(int item, int& lo, int& hi, int& step) {
    if (item == kUiSize) { lo = ScreenLayout::kUiPercentMin; hi = ScreenLayout::kUiPercentMax; step = ScreenLayout::kUiPercentStep; }
    else if (item == kEditorSize) { lo = ScreenLayout::kEditorPercentMin; hi = ScreenLayout::kEditorPercentMax; step = ScreenLayout::kEditorPercentStep; }
    else if (item == kViewZoom) { lo = ScreenLayout::kPlayZoomMin; hi = ScreenLayout::kPlayZoomMax; step = 5; }
    else { lo = 0; hi = 100; step = kStep; }
}

std::string OptionsScreen::valueTextOf(const GameConfig& c, int item) {
    switch (item) {
    case kBGM: return std::to_string(c.volumeBGM);
    case kSE: return std::to_string(c.volumeSE);
#ifdef __3DS__
    case kZoom: return std::to_string(c.stereoDepth) + "/5";
    case kFullscreen: return c.stereo3d ? "On" : "Off";
#else
    case kZoom: return std::to_string(c.zoom) + "x";
    case kUiSize: return std::to_string(c.uiScalePercent) + "%";
    case kEditorSize: return std::to_string(c.editorScalePercent) + "%";
    case kViewZoom: return c.zoomPercent == 100 ? "Original" : std::to_string(c.zoomPercent) + "%";
    case kView: return c.viewMode == 1 ? "Fill window" : c.viewMode == 2 ? "Large" : "Original";
    case kFullscreen: return c.fullscreen ? "On" : "Off";
#endif
    case kSkipIntro: return c.skipStageIntro ? "On" : "Off";
    case kAltMusic: return c.altMusic ? "On" : "Off";
    case kKeepMusic: return c.keepMusicHard ? "On" : "Off";
    case kAlwaysRun: return c.runsAlways() ? "On" : "Off";
    case kHdTextures: return c.hdTextures ? "On" : "Off";
    case kReduceMotion: return c.reduceMotion ? "On" : "Off";
    case kHelper: return c.helperTips ? "On" : "Off";
    case kShowHitboxes: return c.showHitboxes ? "On" : "Off";
    case kPanWarps: return c.panAfterWarps ? "On" : "Off";
    case kRealtimeTimer: return c.showRealtimeTimer ? "On" : "Off";
    case kShake: return c.screenShakeStrength <= 0 ? "Off" : c.screenShakeStrength <= 25 ? "Weak" : c.screenShakeStrength <= 50 ? "Normal"
                        : c.screenShakeStrength <= 75 ? "Strong" : "Double";
    case kPixelPerfect: return c.pixelPerfect ? "Retro" : "Smooth";
    case kFrameRate: return c.frameRate == GameConfig::Fps60 ? "60" : c.frameRate == GameConfig::FpsUnlimited ? "Unlimited" : "Monitor";
    case kCharacter: return c.character;
    case kUpdates: return c.checkUpdates ? "On" : "Off";
    case kNeoarcPictures: return c.neoarcPictures ? "On" : "Off";
    case kTextOutline: return c.textOutline == 1 ? "On" : "Off";
    case kMenuLook: return c.homeLayout == 2 ? "Original" : c.homeLayout == 1 ? "List" : "Cards";
    case kLogo: return titlelogo::normalise(c.logo);
    case kHeaderFont: {
        static constexpr const char* kNames[] = {"Default", "Mario", "Mario Maker", "Pixel"};
        return kNames[std::clamp(c.headerFont, 0, 3)];
    }
    case kMenuFont: return c.menuFont == 1 ? "HD" : c.menuFont == 2 ? "Pixel" : "Auto";
    case kMenuAnim: return c.menuAnimations ? "On" : "Off";
    case kDustFx: return c.dustEffects ? "On" : "Off";
    case kRunMeter: return c.runSpeedMeter ? "On" : "Off";
    case kShortStyleNames: return c.shortStyleNames ? "On" : "Off";
    case kClassicPause: return c.classicPauseMenus ? "On" : "Off";
    case kLevelBot: return c.experimentalLevelBot ? "On" : "Off";
    case kDialogue: return c.pressToTalk ? "Press to talk" : "Automatic (original)";
    case kPauseMusic: return c.pauseMusic == GameConfig::PauseMusicOff ? "Off" : c.pauseMusic == GameConfig::PauseMusicKeep ? "Keep playing" : "Lower";
    case kUiTheme: return c.uiTheme == edlook::Classic ? std::string(kClassicEditorOnly) : std::string(edlook::at(c.uiTheme).name);
    case kLanguage:
        for (const lang::Language& l : lang::available())
            if (l.code == c.language) return l.name;  // UTF-8: the kit draws it (folded in pixel mode)
        return "English";
    case kVSync: return c.vsync ? "On" : "Off";
    case kPerformance: return c.performanceMode ? "On" : "Off";
    case kShowFps: return c.showFps ? "On" : "Off";
    case kWonder3D: return c.backdrop3dMode() == 2 ? "All styles" : c.backdrop3dMode() == 1 ? "Stickman only" : "Off";
    case kHudStyle: return c.perGameHud ? "Per game" : "Multiverse";
    case kAccent: return kit::accentName(c.uiAccent);
    case kControls: return "Keyboard and pads";
    case kProfile: return "Name, flag, avatar";
    case kButtonHints: return kHintLabels[std::clamp(c.buttonHints, 0, 3)];
    case kShowInputs: return c.showInputs ? "On" : "Off";
    case kSimpleTitle: return c.simpleTitleText ? "On" : "Off";
    case kShowInputsType: {  // the same words as choices()
        static constexpr const char* kNames[] = {"NES pad", "SNES pad", "SNES pad (2x)"};
        return kNames[std::clamp(c.showInputsType, 0, 2)];
    }
    case kShowInputsPos: {
        static constexpr const char* kNames[] = {"Below player", "Above player", "Bottom left", "Bottom centre", "Bottom right"};
        return kNames[std::clamp(c.showInputsPosition, 0, 4)];
    }
    case kSpinJumpKey: {
        static constexpr const char* kNames[] = {"Spin button", "Up + Jump", "Both"};
        return kNames[std::clamp(c.spinJumpKeyType, 0, 2)];
    }
    case kAirSpinKey: {
        static constexpr const char* kNames[] = {"Spin button", "Jump in the air", "Both"};
        return kNames[std::clamp(c.airSpinKeyType, 0, 2)];
    }
    case kRoughMovement: {
        static constexpr const char* kNames[] = {"Off", "Style default", "On"};
        return kNames[std::clamp(c.roughMovement, 0, 2)];
    }
    case kLimitSprites: {
        static constexpr const char* kNames[] = {"Off", "Style default", "On"};
        return kNames[std::clamp(c.limitSpriteCount, 0, 2)];
    }
    case kObjectShadow: {
        static constexpr const char* kNames[] = {"Off", "Style default", "On"};
        return kNames[std::clamp(c.objectShadow, 0, 2)];
    }
    default: return {};
    }
}

// The Character row's heroes, as indices into character::kNames: Mario, Luigi, Blue Toad, Yellow Toad, and Peach only when
// the playing style has a real Peach sheet (Beta 6 #24a, roster rule: never a Peach made from Mario).
std::vector<int> OptionsScreen::characterChoices() const {
    std::vector<int> v;
    for (int i = 0; i < character::kCount; ++i)
        if ((i != character::kPeach || peachAvailable) && (i != character::kYellowToad || (yellowToadAvailable && toadAvailable)) &&
            (i != character::kToad || toadAvailable))
            v.push_back(i);
    return v;
}

std::vector<std::string> OptionsScreen::choices(int item) const {
    switch (item) {
#ifdef __3DS__
    case kZoom: return {"1", "2", "3", "4", "5"};
#else
    case kZoom: {
        std::vector<std::string> v;
        for (int z = 1; z <= GameConfig::kMaxZoom; ++z) v.push_back(std::to_string(z) + "x");
        return v;
    }
    case kView: return {"Original", "Fill", "Large"};
#endif
    case kFrameRate: return {"60", "Monitor", "Unlimited"};
    case kTextOutline: return {"Off", "On"};
    case kShake: return {"Off", "Weak", "Normal", "Strong", "Double"};  // ScreenShakeStrength 0, 25, 50, 75, 100
    case kMenuLook: return {"Cards", "List", "Original"};
    case kLogo: return titlelogo::choices();
    case kHeaderFont: return {"Default", "Mario", "Mario Maker", "Pixel"};
    case kMenuFont: return {"Auto", "HD", "Pixel"};
    case kDialogue: return {"Press to talk", "Automatic (original)"};
    case kPauseMusic: return {"Lower", "Off", "Keep playing"};  // GameConfig::PauseMusicMode order
    case kWonder3D: return {"Off", "Stickman only", "All styles"};  // GameConfig::backdrop3dMode
    case kButtonHints: return {kHintLabels.begin(), kHintLabels.end()};
    case kPixelPerfect: return {"Retro", "Smooth"};
    case kShowInputsType: return {"NES pad", "SNES pad", "SNES pad (2x)"};  // ShowInputsType 0, 1, 2 (Demo 2.1)
    case kShowInputsPos: return {"Below player", "Above player", "Bottom left", "Bottom centre", "Bottom right"};  // ShowInputsPosition 0-4
    case kSpinJumpKey: return {"Spin button", "Up + Jump", "Both"};       // SpinJumpKeyType 0, 1, 2 (Demo 2.1)
    case kAirSpinKey: return {"Spin button", "Jump in the air", "Both"};  // AirSpinKeyType 0, 1, 2 (Demo 2.1)
    case kRoughMovement: return {"Off", "Style default", "On"};           // RoughMovement 0, 1, 2 (Demo 2.1)
    case kLimitSprites: return {"Off", "Style default", "On"};            // LimitSpriteCount 0, 1, 2 (Demo 2.1)
    case kObjectShadow: return {"Off", "Style default", "On"};            // ObjectShadow 0, 1, 2 (Demo 2.1)
    case kUiTheme: {
        std::vector<std::string> v;
        for (int i = 0; i < edlook::Count; ++i) v.push_back(i == edlook::Classic ? kClassicEditorOnly : edlook::at(i).name);
        return v;
    }
    case kCharacter: {
        std::vector<std::string> v;
        for (int i : characterChoices()) v.push_back(character::displayName(character::kNames[static_cast<size_t>(i)]));
        return v;
    }
    case kLanguage: {
        std::vector<std::string> v;
        for (const lang::Language& l : lang::available()) v.push_back(l.name);
        return v;
    }
    default: return {};
    }
}

int OptionsScreen::choiceIndex(int item) const {
    switch (item) {
#ifdef __3DS__
    case kZoom: return config.stereoDepth - 1;
#else
    case kZoom: return config.zoom - 1;
    case kView: return config.viewMode;
#endif
    case kFrameRate: return config.frameRate;
    case kTextOutline: return config.textOutline == 1 ? 1 : 0;
    case kShake: return std::clamp((config.screenShakeStrength + 12) / 25, 0, 4);
    case kMenuLook: return config.homeLayout;
    case kLogo: {
        const std::vector<std::string>& v = titlelogo::choices();
        return static_cast<int>(std::find(v.begin(), v.end(), titlelogo::normalise(config.logo)) - v.begin());
    }
    case kHeaderFont: return std::clamp(config.headerFont, 0, 3);
    case kMenuFont: return std::clamp(config.menuFont, 0, 2);
    case kDialogue: return config.pressToTalk ? 0 : 1;
    case kPauseMusic: return std::clamp(config.pauseMusic, 0, 2);
    case kWonder3D: return config.backdrop3dMode();
    case kButtonHints: return std::clamp(config.buttonHints, 0, 3);
    case kPixelPerfect: return config.pixelPerfect ? 0 : 1;
    case kShowInputsType: return std::clamp(config.showInputsType, 0, 2);
    case kShowInputsPos: return std::clamp(config.showInputsPosition, 0, 4);
    case kSpinJumpKey: return std::clamp(config.spinJumpKeyType, 0, 2);
    case kAirSpinKey: return std::clamp(config.airSpinKeyType, 0, 2);
    case kRoughMovement: return std::clamp(config.roughMovement, 0, 2);
    case kLimitSprites: return std::clamp(config.limitSpriteCount, 0, 2);
    case kObjectShadow: return std::clamp(config.objectShadow, 0, 2);
    case kUiTheme: return config.uiTheme;
    case kCharacter: {
        const std::vector<int> list = characterChoices();
        for (size_t i = 0; i < list.size(); ++i)
            if (config.character == character::kNames[static_cast<size_t>(list[i])]) return static_cast<int>(i);
        return 0;  // Peach chosen where she is hidden: the style plays Mario (LevelViewer::stageCharacter), so Mario shows
    }
    case kLanguage: {
        const auto langs = lang::available();
        for (size_t i = 0; i < langs.size(); ++i)
            if (langs[i].code == config.language) return static_cast<int>(i);
        return 0;
    }
    default: return 0;
    }
}

bool OptionsScreen::changed(int item) const {
    if (kind(item) == Kind::Go) return false;
    return valueTextOf(config, item) != valueTextOf(GameConfig{}, item);
}

void OptionsScreen::resetItem(int item) {
    const GameConfig d;
    switch (item) {
    case kBGM: config.volumeBGM = d.volumeBGM; break;
    case kSE: config.volumeSE = d.volumeSE; break;
#ifdef __3DS__
    case kZoom: config.stereoDepth = d.stereoDepth; break;
    case kFullscreen: config.stereo3d = d.stereo3d; break;
#else
    case kZoom: config.zoom = d.zoom; break;
    case kUiSize: config.uiScalePercent = d.uiScalePercent; break;  // the row's reset: 100%
    case kEditorSize: config.editorScalePercent = d.editorScalePercent; break;  // the row's reset (Default): 100%
    case kView: config.viewMode = d.viewMode; break;
    case kViewZoom: config.zoomPercent = d.zoomPercent; break;  // the row's reset: Original
    case kFullscreen: config.fullscreen = d.fullscreen; break;
#endif
    case kSkipIntro: config.skipStageIntro = d.skipStageIntro; break;
    case kAltMusic: config.altMusic = d.altMusic; break;
    case kKeepMusic: config.keepMusicHard = d.keepMusicHard; break;
    case kAlwaysRun: if (!alwaysRunLocked) config.alwaysRun = d.alwaysRun; break;  // back to automatic (-1); N-28 lock
    case kHdTextures: config.hdTextures = d.hdTextures; break;
    case kReduceMotion: config.reduceMotion = d.reduceMotion; break;
    case kHelper: config.helperTips = d.helperTips; break;
    case kShowHitboxes: config.showHitboxes = d.showHitboxes; break;
    case kPanWarps: config.panAfterWarps = d.panAfterWarps; break;
    case kRealtimeTimer: config.showRealtimeTimer = d.showRealtimeTimer; break;
    case kShake: config.screenShakeStrength = d.screenShakeStrength; break;
    case kPixelPerfect: config.pixelPerfect = d.pixelPerfect; break;
    case kFrameRate: config.frameRate = d.frameRate; break;
    case kVSync: config.vsync = d.vsync; break;
    case kPerformance: config.performanceMode = d.performanceMode; break;
    case kShowFps: config.showFps = d.showFps; break;
    case kWonder3D: config.setBackdrop3dMode(d.backdrop3dMode()); break;
    case kHudStyle: config.perGameHud = d.perGameHud; break;
    case kCharacter: config.character = d.character; break;
    case kUpdates: config.checkUpdates = d.checkUpdates; break;
    case kNeoarcPictures: config.neoarcPictures = d.neoarcPictures; break;
    case kTextOutline: config.textOutline = d.textOutline; break;
    case kAccent: config.uiAccent = d.uiAccent; break;
    case kMenuLook: config.homeLayout = d.homeLayout; break;
    case kLogo: config.logo = d.logo; break;
    case kHeaderFont: config.headerFont = d.headerFont; break;
    case kMenuFont: config.menuFont = d.menuFont; break;
    case kMenuAnim: config.menuAnimations = d.menuAnimations; break;
    case kDustFx: config.dustEffects = d.dustEffects; break;
    case kRunMeter: config.runSpeedMeter = d.runSpeedMeter; break;
    case kShortStyleNames: config.shortStyleNames = d.shortStyleNames; break;
    case kClassicPause: config.classicPauseMenus = d.classicPauseMenus; break;
    case kLevelBot: config.experimentalLevelBot = d.experimentalLevelBot; break;
    case kDialogue: config.pressToTalk = d.pressToTalk; break;
    case kPauseMusic: config.pauseMusic = d.pauseMusic; break;
    case kUiTheme: config.uiTheme = d.uiTheme; break;
    case kLanguage: config.language = d.language; lang::set(config.language); break;
    case kButtonHints: config.buttonHints = d.buttonHints; break;
    case kShowInputs: config.showInputs = d.showInputs; break;
    case kShowInputsType: config.showInputsType = d.showInputsType; break;
    case kShowInputsPos: config.showInputsPosition = d.showInputsPosition; break;
    case kSpinJumpKey: config.spinJumpKeyType = d.spinJumpKeyType; break;
    case kAirSpinKey: config.airSpinKeyType = d.airSpinKeyType; break;
    case kSimpleTitle: config.simpleTitleText = d.simpleTitleText; break;
    case kRoughMovement: config.roughMovement = d.roughMovement; break;
    case kLimitSprites: config.limitSpriteCount = d.limitSpriteCount; break;
    case kObjectShadow: config.objectShadow = d.objectShadow; break;
    default: break;
    }
}

std::string OptionsScreen::description(int item) const {
    if (item == kAlwaysRun && alwaysRunLocked)
        return "Locked during the clear check: the check replays your run with the Always run it started with. Change it after "
               "the check, or before you start one.";
    switch (item) {
    case kBGM: return "How loud the stage music is (Demo 2.1: \"Change volume of BGM\"). The music playing now follows it.";
    case kSE: return "How loud jumps, coins and menu sounds are (Demo 2.1: \"Change volume of Sound-effect\").";
    case kShowInputs: return "Shows the buttons you are pressing on a little pad while you play, in a stage and in the editor's test play (Demo 2.1 \"Show inputs\").";
    case kButtonHints: return "Shows your buttons for power-ups, active ability cards or all controls during play.";
    case kShowInputsType: return "The pad picture Show inputs uses: NES, SNES, or a SNES pad twice as big (Demo 2.1 \"Show inputs type\").";
    case kShowInputsPos: return "Where the Show inputs pad goes: under or over your player, or at the bottom of the screen (Demo 2.1 \"Show inputs position\").";
    case kSpinJumpKey: return "How to spin-jump: the Spin button, holding Up as you jump, or both (Demo 2.1 \"Key for Spin-Jump\"). Needs a stage with the Spin Jump ability.";
    case kAirSpinKey: return "How to spin in mid-air: the Spin button, pressing Jump while in the air, or both (Demo 2.1 \"Key for Mid-air spin\"). Needs the Air Spin ability.";
    case kRoughMovement: return "On: while you play, sprites move in whole game pixels like the old consoles, even when Pixel perfect is off. Style default: only if the style asks for it (Demo 2.1 \"Rough movement\").";
    case kLimitSprites: return "On: like the old consoles, a crowded screen (over 196 sprites) makes enemies, items, gizmos, projectiles and pipes flicker. Mario, Yoshi and effects never flicker (Demo 2.1 \"Limit sprite count\").";
    case kObjectShadow: return "On: Mario, enemies, items and gizmos cast a soft shadow 3 pixels down and right, behind the ground, while you play. Style default: only if the style asks for it (Demo 2.1 \"Object shadow\").";
    case kSimpleTitle: return "On: the window title is just the game's name. Off: it also shows the version and the stage you are on (Demo 2.1 \"Simple title text\").";
    case kPauseMusic: return "What the stage music does in the pause menu. Lower: it goes quiet and comes back on Continue. Off: it stops "
                             "and carries on where it was (as in the original). Keep playing: no change.";
#ifdef __3DS__
    case kZoom: return "How deep the 3D slider goes.";
    case kFullscreen: return "Use the 3D slider. Off keeps the picture 2D whatever the slider says.";
#else
    case kZoom: return PadPrompts::active ? "The window is the game's 416x240 screen times this."
                                          : "The window is the game's 416x240 screen times this. Press F11 for full screen any time.";
    case kFullscreen: return "Fills the whole monitor. The game keeps its shape, with bars if the shapes differ.";
    case kUiSize: return "How big menus and the HUD are, 50% to 125%. 100% is a normal PC game's size; the reset arrow goes back to it.";
    case kEditorSize: return "How big the level editor's bars, panels and text are, 50% to 200%. 100% is the default; the reset arrow goes back to it (also View > Editor size in the editor).";
    case kViewZoom: return "How close the camera is while you play, 50% to 200%. Original is the original game's view; the reset arrow goes back to it.";
    case kView:
        return config.viewMode == 1   ? "Fill: the original's 240-pixel height, scaled to fill the window; wider windows show more width."
               : config.viewMode == 2 ? "Large: see more of the level at once."
                                      : "Original: exactly 416x240, like the original game.";
#endif
    case kSkipIntro: return "Starts stages straight away, without the title card (Demo 2.1 \"SkipStageIntro\").";
    case kAlwaysRun: return "Mario runs without holding Run, so full running jumps work on a TV remote. On by itself on a TV box with no controller; your choice here is kept. The Run button still throws fireballs and carries.";
    case kHdTextures: return "Uses sharper @2x pictures where a style has them.";
    case kPanWarps: return "Off: after a door, pipe or warp the view is at the new spot at once. On: the view slides over from where you were.";
    case kShowHitboxes: return "Draws the collision boxes of Mario, enemies, items and objects, the blocks a head bump would hit and a flash on the block that was hit." + std::string(PadPrompts::active ? "" : " F3 toggles it in a stage.");
    case kAltMusic: return "Plays a style's second version of a song when it has one, from the next level on.";
    case kKeepMusic: return "The music keeps going when you try a hard level again: after 3 lost lives, or a level tagged Extreme hell.";
    case kReduceMotion: return "No sliding, bouncing or sweeps: changes fade instead. Sounds stay.";
    case kRealtimeTimer: return "Shows how long you have been playing the stage, in the bottom-left corner (Demo 2.1 \"Show realtime timer\").";
    case kShake: return "How hard the screen shakes for a POW block, a ground pound or a heavy landing. Off: no shake at all.";
    case kHelper: return "Bloq, a friendly ?-block, pops up now and then with a tip about the setting you are on.";
    case kPixelPerfect:
        return config.pixelPerfect ? "Retro keeps whole pixels. Choose Smooth for smooth scrolling."
                                   : "Smooth scrolling lets the camera and sprites move between pixels.";
    case kFrameRate:
        return config.frameRate == GameConfig::Fps60          ? "60 frames a second, like the original."
               : config.frameRate == GameConfig::FpsUnlimited ? "As fast as your PC can draw. The game itself still runs at 60."
                                                               : "Your monitor's rate (144 Hz...). The game itself still runs at 60.";
    case kPerformance: return "For slow machines (on by default on 3DS and Wii): no sharper @2x pictures and no ground decorations, so the game keeps its 60 frames a second.";
    case kShowFps: return "Shows the frames a second and the time one frame takes, top-left, in every screen.";
    case kWonder3D:
        return std::string(restartNeeded() ? "Restart the game to apply. " : "") +
               "All styles: every style that has a 3D background uses it, like Wonder. Stickman only: just Stickman levels. Off: flat backgrounds. Performance mode always uses flat backgrounds.";
    case kVSync: return config.vsync ? "On: no tearing; frames wait for the screen." : "Off: Frame rate is the limit; the picture may tear.";
    case kHudStyle: return config.perGameHud ? "Per game: each style's HUD is laid out like its real game, in its own art." : "Multiverse: the original Multiverse layout, in the style's own art.";
    case kCharacter: return "Who you play as: sprites and the HUD head. A style can limit who plays.";
    case kUpdates: return "Restart while online to check for updates. Open the title screen notice to download the latest build.";
    case kNeoarcPictures: return "LEVELS > ONLINE > Discord server: show each level's picture from neoarc's level-sharing forum.";
    case kTextOutline: return "A black outline round text and icons over the game. Off by default, like the original.";
    case kLanguage: return "The language of the editor and menus. Text not translated yet stays in English.";
    case kAccent: return "The colour of everything selected. \"Follow style\" uses each game style's own colour.";
    case kUiTheme: return "The colours of every menu and the editor. Each part of the game keeps its own accent on top.";
    case kMenuLook: return "Cards, a vertical list, or Original: the four pictures of Demo 2.1's menu. All keep the same modes and toolbar.";
    case kLogo: return "The logo on the title, loading and credits screens. Auto: a holiday logo at Halloween, Christmas, New Year and Easter, "
                       "the Revival logo the rest of the year. Classic: the original Super Fanmade Mario Bros. logo.";
    case kMenuFont: return "Menu text: Auto (smooth on big screens and phones, pixel on small ones), HD (smooth), or Pixel (the game's bitmap font). Levels keep each style's pixel font.";
    case kMenuAnim: return "The short (0.15 s) open and close of menus. Off: they just appear. Never blocks a button.";
    case kDustFx: return "The little dust puffs when Mario skids, lands hard or shrinks. Off: no dust at all.";
    case kRunMeter: return "The run speed arrows (P-meter) in the HUD, as in Super Mario Bros. 3. Off: hidden.";
    case kShortStyleNames: return "Shows game styles by their short codes (SMB3, NSMBU ...) instead of full names (Super Mario Bros. 3 ...), everywhere a style is named.";
    case kClassicPause: return "Use the style's pause artwork when available. Other styles keep the modern pause menu.";
    case kLevelBot: return "Shows the Level Bot (can this be beaten? watch the bot play) in the editor. Off by default: it is unfinished.";
    case kHeaderFont: return "Menu header font: Default, Super Mario (v3 Solid), Super Mario Maker 2, or classic Pixel.";
    case kDialogue: return "Press to talk: walk up to someone and press Up (or tap) to talk. Automatic: they talk as soon as you touch them, as in the original.";
    case kProfile: return "Your name, country flag and avatar, kept on this PC.";
    case kOnline: return onlineDetail_.empty() ? "Checks the online level server. Select it to test the connection." : onlineDetail_;
    case kWhatsNew: return "Every version's changes, newest first.";
    case kTutorial: return "Play the tutorial level again.";
    case kControls: return "Keys and pad buttons for every action, with a live input test.";
    case kPackFiles: return "Double-click a downloaded .mvrpack file to install it. For your Windows user only; nothing else changes.";
    case kPackFilesOff: return "Undoes the row above: .mvrpack files no longer open with this game. Only removes what the game set.";
    default: return {};
    }
}

void OptionsScreen::setOnlineStatus(const std::string& rowText, const std::string& detail) {
    onlineStatus_ = rowText;
    onlineDetail_ = detail;
}

std::vector<int> OptionsScreen::visibleItems() const {
    std::vector<int> v;
    if (!query_.empty()) {
        const std::string q = lower(query_);
        for (const RowDef& d : rowDefs()) {
            std::string terms = lower(labels_[static_cast<size_t>(d.item)]);
            if (d.item == kPixelPerfect) terms += " retro smooth scrolling smooth camera";
            if (d.item == kMenuLook) terms += " cards list original classic demo 2.1 menu layout title screen";
            if (terms.find(q) != std::string::npos) v.push_back(d.item);
        }
        return v;
    }
    for (const RowDef& d : rowDefs())
        if (d.tab == tab_) v.push_back(d.item);
    return v;
}

int OptionsScreen::focusItem() const {
    if (zone_ != Zone::Rows) return -1;
    const std::vector<int> v = visibleItems();
    return row_ >= 0 && row_ < static_cast<int>(v.size()) ? v[static_cast<size_t>(row_)] : -1;
}

// ================================================================ input

void OptionsScreen::open() {
    tab_ = kTabGame;
    row_ = 0;
    footer_ = 1;
    zone_ = Zone::Rows;
    query_.clear();
    openAt_ = tabAt_ = anim::now();
    rim_.hide();
    scroll_ = 0;
    scrollToFocus_ = true;
    dragItem_ = hoverRow_ = hoverTab_ = hoverFooter_ = -1;
    pendingChanged_ = false;
    pendingAction_ = Action::None;
    pendingSfx_ = UiSfx::None;
    hits_ = {};
    sound_.clear();
}

void OptionsScreen::setSound(UiSfx s) { sound_ = kit::soundName(s); }

void OptionsScreen::setTab(int t) {
    t = std::clamp(t, 0, kTabCount - 1);
    if (t == tab_ && query_.empty()) return;
    tab_ = t;
    query_.clear();
    row_ = 0;
    if (zone_ == Zone::Search) zone_ = Zone::Tabs;
    tabAt_ = anim::now();
    scroll_ = 0;
    scrollToFocus_ = true;
    anim::snapId(anim::id("opt.scroll"), 0);
    pendingSfx_ = UiSfx::Tab;
}

void OptionsScreen::focusRow(int index, bool quiet) {
    const int n = static_cast<int>(visibleItems().size());
    if (n == 0) return;
    index = std::clamp(index, 0, n - 1);
    if (index != row_ || zone_ != Zone::Rows) {
        if (!quiet) pendingSfx_ = UiSfx::Move;
        scrollToFocus_ = true;
    }
    row_ = index;
    zone_ = Zone::Rows;
}

bool OptionsScreen::adjust(int item, int dir, bool confirm) {
    const GameConfig before = config;
    const Kind k = kind(item);
    if (k == Kind::Switch && (dir != 0 || confirm)) {
        switch (item) {
#ifdef __3DS__
        case kFullscreen: config.stereo3d = !config.stereo3d; break;
#else
        case kFullscreen: config.fullscreen = !config.fullscreen; break;
#endif
        case kSkipIntro: config.skipStageIntro = !config.skipStageIntro; break;
        case kAltMusic: config.altMusic = !config.altMusic; break;
        case kKeepMusic: config.keepMusicHard = !config.keepMusicHard; break;
        case kAlwaysRun:
            if (alwaysRunLocked) return false;  // N-28: not during a clear check (the description says why)
            config.alwaysRun = config.runsAlways() ? 0 : 1;  // a hand choice: saved, never overridden
            break;
        case kHdTextures: config.hdTextures = !config.hdTextures; break;
        case kReduceMotion: config.reduceMotion = !config.reduceMotion; break;
        case kMenuAnim: config.menuAnimations = !config.menuAnimations; break;
        case kDustFx: config.dustEffects = !config.dustEffects; break;
        case kRunMeter: config.runSpeedMeter = !config.runSpeedMeter; break;
        case kShortStyleNames: config.shortStyleNames = !config.shortStyleNames; break;
        case kClassicPause: config.classicPauseMenus = !config.classicPauseMenus; break;
        case kLevelBot: config.experimentalLevelBot = !config.experimentalLevelBot; break;
        case kHelper: config.helperTips = !config.helperTips; break;
        case kShowHitboxes: config.showHitboxes = !config.showHitboxes; break;
        case kPanWarps: config.panAfterWarps = !config.panAfterWarps; break;
        case kRealtimeTimer: config.showRealtimeTimer = !config.showRealtimeTimer; break;
        case kShowInputs: config.showInputs = !config.showInputs; break;
        case kSimpleTitle: config.simpleTitleText = !config.simpleTitleText; break;
        case kVSync: config.vsync = !config.vsync; break;
        case kPerformance: config.performanceMode = !config.performanceMode; break;
        case kShowFps: config.showFps = !config.showFps; break;
        case kHudStyle: config.perGameHud = !config.perGameHud; break;
        case kUpdates: config.checkUpdates = !config.checkUpdates; break;
        case kNeoarcPictures: config.neoarcPictures = !config.neoarcPictures; break;
        default: break;
        }
    } else if (k == Kind::Slider && dir != 0) {
        int lo = 0, hi = 100, step = kStep;
        sliderRange(item, lo, hi, step);
        int& v = sliderValue(item);
        v = std::clamp((v + dir * step) / step * step, lo, hi);
    } else if (k == Kind::Choice || k == Kind::Accent) {
        const int n = k == Kind::Accent ? kit::kAccentCount : static_cast<int>(choices(item).size());
        const int cur = k == Kind::Accent ? config.uiAccent : choiceIndex(item);
        int next = cur;
        if (dir != 0) next = std::clamp(cur + dir, 0, n - 1);
        else if (confirm) next = (cur + 1) % n;  // confirm steps round
        if (next == cur) return false;
        switch (item) {
#ifdef __3DS__
        case kZoom: config.stereoDepth = next + 1; break;
#else
        case kZoom: config.zoom = next + 1; break;
        case kView: config.viewMode = next; break;
#endif
        case kFrameRate: config.frameRate = next; break;
        case kTextOutline: config.textOutline = next; break;
        case kShake: config.screenShakeStrength = next * 25; break;
        case kMenuLook: config.homeLayout = std::clamp(next, 0, 2); break;
        case kLogo: config.logo = titlelogo::choices()[static_cast<size_t>(std::clamp(next, 0, static_cast<int>(titlelogo::choices().size()) - 1))]; break;
        case kHeaderFont: config.headerFont = std::clamp(next, 0, 3); break;
        case kMenuFont: config.menuFont = std::clamp(next, 0, 2); break;
        case kDialogue: config.pressToTalk = next == 0; break;
        case kPauseMusic: config.pauseMusic = std::clamp(next, 0, 2); break;
        case kWonder3D: config.setBackdrop3dMode(next); break;
        case kButtonHints: config.buttonHints = std::clamp(next, 0, 3); break;
        case kPixelPerfect: config.pixelPerfect = next == 0; break;
        case kShowInputsType: config.showInputsType = std::clamp(next, 0, 2); break;
        case kShowInputsPos: config.showInputsPosition = std::clamp(next, 0, 4); break;
        case kSpinJumpKey: config.spinJumpKeyType = std::clamp(next, 0, 2); break;
        case kAirSpinKey: config.airSpinKeyType = std::clamp(next, 0, 2); break;
        case kRoughMovement: config.roughMovement = std::clamp(next, 0, 2); break;
        case kLimitSprites: config.limitSpriteCount = std::clamp(next, 0, 2); break;
        case kObjectShadow: config.objectShadow = std::clamp(next, 0, 2); break;
        case kUiTheme: config.uiTheme = next; break;
        case kCharacter: {
            const std::vector<int> list = characterChoices();
            config.character = character::kNames[static_cast<size_t>(list[static_cast<size_t>(std::clamp(next, 0, static_cast<int>(list.size()) - 1))])];
            break;
        }
        case kLanguage: {
            const auto langs = lang::available();
            if (next >= 0 && next < static_cast<int>(langs.size())) {
                config.language = langs[static_cast<size_t>(next)].code;
                lang::set(config.language);  // takes effect at once
            }
            break;
        }
        case kAccent: config.uiAccent = next; break;
        default: break;
        }
    }
    if (config.toJson() == before.toJson()) return false;
    if (k == Kind::Switch) {
        const bool on = valueTextOf(config, item) == "On" || valueTextOf(config, item) == "Retro";
        pendingSfx_ = on ? UiSfx::On : UiSfx::Off;
    } else {
        pendingSfx_ = UiSfx::Move;
    }
    return true;
}

void OptionsScreen::resetTab() {
    for (const RowDef& d : rowDefs())
        if (d.tab == tab_) resetItem(d.item);
}

float OptionsScreen::kitScale() const { return kit::scaleFor(screenLayout().outH); }

void OptionsScreen::pointer(int x, int y, bool click) {
    if (!hits_.valid) return;
    const float k = static_cast<float>(screenLayout().uiScale) / kitScale();
    const float px = x * k, py = y * k;
    ptrX_ = px;
    ptrY_ = py;
    const bool held = (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_LMASK) != 0;
    auto sliderSet = [&](int item, const FRect& tr) {
        const float p = std::clamp((px - tr.x) / std::max(1.0f, tr.w), 0.0f, 1.0f);
        int lo = 0, hi = 100, step = 1;
        sliderRange(item, lo, hi, step);
        if (item != kUiSize && item != kViewZoom && item != kEditorSize) step = 1;  // the volumes drag by 1 (as before); UI size and Zoom snap to 5 % steps
        int& v = sliderValue(item);
        const int nv = lo + static_cast<int>(std::lround(p * (hi - lo) / step)) * step;
        if (nv != v) { v = nv; pendingChanged_ = true; pendingSfx_ = UiSfx::Move; }
    };
    if (dragItem_ >= 0) {
        if (!held && !click) { dragItem_ = -1; return; }
        for (const RowHit& h : hits_.rows)
            if (h.item == dragItem_) sliderSet(h.item, h.control);
        if (!click) return;
    }
    // Hover.
    hoverTab_ = hoverRow_ = hoverFooter_ = -1;
    for (size_t i = 0; i < hits_.tabs.size(); ++i)
        if (hits_.tabs[i].contains(px, py)) hoverTab_ = static_cast<int>(i);
    hoverSearch_ = hits_.search.contains(px, py);
    if (hits_.resetTab.contains(px, py)) hoverFooter_ = 0;
    if (hits_.done.contains(px, py)) hoverFooter_ = 1;
    int rowIndex = -1;
    const std::vector<int> items = visibleItems();
    if (hits_.rowsArea.contains(px, py))
        for (const RowHit& h : hits_.rows)
            if (h.rc.contains(px, py)) {
                for (size_t i = 0; i < items.size(); ++i)
                    if (items[i] == h.item) rowIndex = static_cast<int>(i);
            }
    hoverRow_ = rowIndex;
    if (rowIndex >= 0 && zone_ != Zone::Search) focusRow(rowIndex);  // the focus follows the mouse (mockup)
    if (!click) return;

    if (hoverTab_ >= 0) { setTab(hoverTab_); zone_ = Zone::Tabs; return; }
    if (hoverSearch_) { zone_ = Zone::Search; pendingSfx_ = UiSfx::Ok; return; }
    if (zone_ == Zone::Search) zone_ = Zone::Rows;
    if (hoverFooter_ == 0) { footer_ = 0; resetTab(); pendingChanged_ = true; pendingSfx_ = UiSfx::Back; return; }
    if (hoverFooter_ == 1) { footer_ = 1; pendingAction_ = Action::Back; return; }
    for (const auto& [rc, section] : hits_.sectionResets)
        if (rc.contains(px, py)) {
            for (const RowDef& d : rowDefs())
                if (d.tab == tab_ && section == d.section) resetItem(d.item);
            pendingChanged_ = true;
            pendingSfx_ = UiSfx::Back;
            return;
        }
    if (rowIndex < 0) return;
    const RowHit* h = nullptr;
    for (const RowHit& rh : hits_.rows)
        if (rh.item == items[static_cast<size_t>(rowIndex)]) h = &rh;
    if (!h) return;
    const int item = h->item;
    if (changed(item) && h->reset.contains(px, py)) {
        resetItem(item);
        pendingChanged_ = true;
        pendingSfx_ = UiSfx::Back;
        return;
    }
    switch (kind(item)) {
    case Kind::Switch: pendingChanged_ = adjust(item, 0, true) || pendingChanged_; break;
    case Kind::Slider:
        if (h->control.inset(0, -4).contains(px, py)) { dragItem_ = item; sliderSet(item, h->control); }
        break;
    case Kind::Choice:
    case Kind::Accent: {
        int hit = -1;
        for (size_t i = 0; i < h->options.size(); ++i)
            if (h->options[i].contains(px, py)) hit = static_cast<int>(i);
        if (hit >= 0) {
            const int cur = kind(item) == Kind::Accent ? config.uiAccent : choiceIndex(item);
            for (int guard = 0; guard < 8 && hit != cur; ++guard) {
                const int now = kind(item) == Kind::Accent ? config.uiAccent : choiceIndex(item);
                if (now == hit || !adjust(item, hit > now ? 1 : -1, false)) break;
                pendingChanged_ = true;
            }
            if (kind(item) == Kind::Accent) pendingSfx_ = UiSfx::Ok;
        } else if (h->control.contains(px, py)) {  // stepper: left half back, right half on
            pendingChanged_ = adjust(item, px < h->control.cx() ? -1 : 1, false) || pendingChanged_;
        }
        break;
    }
    case Kind::Go:
        pendingAction_ = goAction(item);
        break;
    }
}

void OptionsScreen::wheel(float dy) {
    if (dy == 0) return;
    scroll_ = std::clamp(scroll_ - dy * kRowH, 0.0f, std::max(0.0f, contentH_ - viewH_));
    scrollToFocus_ = false;
}

bool OptionsScreen::typeText(const char* utf8) {
    if (zone_ != Zone::Search || !utf8) return false;
    for (const char* p = utf8; *p; ++p)
        if (static_cast<unsigned char>(*p) >= 32 && static_cast<unsigned char>(*p) < 127 && query_.size() < 24) query_ += *p;
    row_ = 0;
    scroll_ = 0;
    return true;
}

void OptionsScreen::setQuery(const std::string& text) {
    zone_ = Zone::Search;
    query_.clear();
    typeText(text.c_str());
    row_ = 0;
    scroll_ = 0;
}

bool OptionsScreen::typeKey(SDL_Keycode key, bool ctrl) {
    if (zone_ != Zone::Search) {
        if ((ctrl && key == SDLK_f) || key == SDLK_SLASH) {
            zone_ = Zone::Search;
            pendingSfx_ = UiSfx::Ok;
            return true;
        }
        return false;
    }
    switch (key) {
    case SDLK_BACKSPACE:
        if (!query_.empty()) query_.pop_back();
        row_ = 0;
        return true;
    case SDLK_ESCAPE:
        if (!query_.empty()) query_.clear();
        else zone_ = Zone::Rows;
        pendingSfx_ = UiSfx::Back;
        return true;
    case SDLK_RETURN:
    case SDLK_DOWN:
    case SDLK_TAB:
        zone_ = visibleItems().empty() ? Zone::Search : Zone::Rows;
        row_ = 0;
        scrollToFocus_ = true;
        pendingSfx_ = UiSfx::Move;
        return true;
    case SDLK_UP:
        zone_ = Zone::Tabs;
        return true;
    default: return key >= 32 && key < 127;  // letters arrive as SDL_TEXTINPUT; swallow their key-downs
    }
}

OptionsScreen::Action OptionsScreen::update(const UiInput& in) {
    sound_.clear();
    bool configChanged = pendingChanged_;
    pendingChanged_ = false;
    UiSfx sfx = pendingSfx_;
    pendingSfx_ = UiSfx::None;
    auto finish = [&](Action a) {
        if (pendingSfx_ != UiSfx::None) sfx = pendingSfx_;
        pendingSfx_ = UiSfx::None;
        setSound(sfx);
        return a;
    };
    if (pendingAction_ != Action::None) {
        const Action a = pendingAction_;
        pendingAction_ = Action::None;
        sfx = a == Action::Back ? UiSfx::Back : UiSfx::Ok;
        return finish(a);
    }
    if (in.prevTab || in.nextTab) {
        setTab((tab_ + (in.nextTab ? 1 : kTabCount - 1)) % kTabCount);
        return finish(configChanged ? Action::Changed : Action::None);
    }
    const std::vector<int> items = visibleItems();
    const int n = static_cast<int>(items.size());
    switch (zone_) {
    case Zone::Search:
        if (in.down || in.confirm) {
            if (n > 0) { zone_ = Zone::Rows; row_ = 0; scrollToFocus_ = true; pendingSfx_ = UiSfx::Move; }
        } else if (in.up) {
            zone_ = Zone::Tabs;
        } else if (in.cancel) {
            if (!query_.empty()) query_.clear();
            else zone_ = Zone::Rows;
            pendingSfx_ = UiSfx::Back;
        }
        break;
    case Zone::Tabs:
        if (in.left || in.right) setTab(tab_ + (in.right ? 1 : -1));
        else if (in.up && PadPrompts::active) { zone_ = Zone::Search; pendingSfx_ = UiSfx::Move; }  // a pad reaches the search box (keys: Ctrl+F, /)
        else if ((in.down || in.confirm) && n > 0) { zone_ = Zone::Rows; row_ = 0; scrollToFocus_ = true; pendingSfx_ = UiSfx::Move; }
        else if (in.cancel) return finish(Action::Back);
        break;
    case Zone::Rows: {
        if (n == 0) { zone_ = query_.empty() ? Zone::Tabs : Zone::Search; break; }
        row_ = std::clamp(row_, 0, n - 1);
        const int item = items[static_cast<size_t>(row_)];
        if (in.up) {
            if (row_ == 0) { zone_ = query_.empty() ? Zone::Tabs : Zone::Search; pendingSfx_ = UiSfx::Move; }
            else focusRow(row_ - 1);
        } else if (in.down) {
            if (row_ == n - 1) { zone_ = Zone::Footer; footer_ = 1; pendingSfx_ = UiSfx::Move; }
            else focusRow(row_ + 1);
        } else if (in.cancel) {
            if (!query_.empty()) { query_.clear(); row_ = 0; pendingSfx_ = UiSfx::Back; }
            else return finish(Action::Back);
        } else if (in.left || in.right || in.confirm) {
            if (kind(item) == Kind::Go) {
                if (in.confirm) {
                    sfx = UiSfx::Ok;
                    return finish(goAction(item));
                }
            } else if (adjust(item, in.left ? -1 : in.right ? 1 : 0, in.confirm && !in.left && !in.right)) {
                configChanged = true;
            }
        }
        break;
    }
    case Zone::Footer:
        if (in.left || in.right) {
            const int f = in.left ? 0 : 1;
            if (f != footer_) { footer_ = f; pendingSfx_ = UiSfx::Move; }
        } else if (in.up) {
            if (n > 0) { zone_ = Zone::Rows; row_ = n - 1; scrollToFocus_ = true; pendingSfx_ = UiSfx::Move; }
        } else if (in.cancel) {
            return finish(Action::Back);
        } else if (in.confirm) {
            if (footer_ == 1) return finish(Action::Back);
            const std::string before = config.toJson();
            resetTab();
            configChanged = configChanged || config.toJson() != before;
            pendingSfx_ = UiSfx::Back;
        }
        break;
    }
    return finish(configChanged ? Action::Changed : Action::None);
}

// ================================================================ draw

void OptionsScreen::drawTopInfo(SDL_Renderer* r, const UiSkin& skin) const {
    kit::loadFonts(r);
    kit::setPixelFont(&skin);
    const kit::Canvas cv = kit::begin(r);
    const kit::Look& L = kit::look();
    const int item = focusItem();
    const std::string head = item >= 0 ? labels_[static_cast<size_t>(item)] : tabName(tab_);
    const std::string value = item >= 0 && kind(item) != Kind::Go ? valueText(item) : std::string();
    const std::string body = item >= 0 ? description(item) : "Touch a setting on the bottom screen, or use the +Control Pad.";
    const float w = cv.w - 24, h = 50;
    const FRect card{12, cv.h - 12 - h, w, h};
    kit::shadow(r, card, kit::rCard, 2);
    kit::roundFill(r, card, kit::rCard, kit::withAlpha(L.window, 0.92f));
    kit::roundFrame(r, card, kit::rCard, 1.0f / cv.scale, L.rim);
    kit::fill(r, {card.x, card.y + 4, 3, card.h - 8}, L.accent);
    kit::text(r, head, card.x + 9, card.y + 5, kSmall, L.accent, kit::Align::Left, kit::Weight::Bold);
    if (!value.empty()) kit::text(r, value, card.r() - 8, card.y + 5, kSmall, L.text, kit::Align::Right, kit::Weight::Bold);
    float y = card.y + 5 + kit::lineH(kSmall) + 3;
    for (const std::string& ln : wrap(body, kBody, card.w - 18, 2)) {
        kit::text(r, ln, card.x + 9, y, kBody, L.text);
        y += kit::lineH(kBody) + 1;
    }
    kit::end(r);
}

void OptionsScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    kit::loadFonts(r);
    kit::setPixelFont(&skin);
    const kit::Canvas cv = kit::begin(r, canvasW_, canvasH_);
    const kit::Look& L = kit::look();
    const bool touch = bottomScreen();  // 3DS bottom screen: full-screen panel, big touch rows
    const float rowH = touch ? 24.0f : kRowH, topH = touch ? 30.0f : kTopH, footH = touch ? 28.0f : cv.pixel ? kFootH + 8.0f : kFootH;  // the pixel font (400x240) needs room for a title and two description lines
    const float now = anim::now();
    const bool rm = anim::reduceMotion();
    const float pOpen = anim::openProgress(now - openAt_);
    const float px1 = 1.0f / cv.scale;
    Hits hits;

    // Scrim: 35% over the live game (fades in with the window).
    kit::scrim(r, 0.35f * anim::kOut.at(std::clamp((now - openAt_) / anim::tMove, 0.0f, 1.0f)));

    // The shared Back sits in the top-left corner (design pass): the window starts under it.
    const float topMin = touch ? 0.0f : kit::kBackY + kit::kBackH + 3;
    const float W = touch ? cv.w : std::min(kWinW, cv.w - 24), H = touch ? cv.h : std::min(kWinH, cv.h - topMin - 6);
    const FRect win{std::round((cv.w - W) / 2), touch ? 0.0f : std::max(topMin, std::round((cv.h - H) / 2)), W, H};
    hits.window = win;
    const bool layered = pOpen < 1 && layer_.begin(r);

    // --- window shell: body, header strip, footer strip (rounded outer corners), rim on top at the end.
    kit::window(r, win);
    kit::roundFill(r, {win.x, win.b() - footH - kit::windowR(), W, footH + kit::windowR()}, kit::windowR(), L.panelAlt);
    kit::roundFill(r, {win.x, win.y, W, topH + kit::windowR()}, kit::windowR(), L.panelAlt);
    kit::stripedHeader(r, {win.x, win.y, W, topH}, L.accent, kit::windowR());  // solid accent + slow darker diagonal stripes (b55), like every menu
    kit::fill(r, {win.x, win.y + topH - 2.0f, W, 2.0f}, kit::mix(L.accent, kit::argb(0x000000), 0.55f));
    const bool showPreview = !cv.pixel && W >= 300;
    const FRect mid{win.x, win.y + topH, W, H - topH - footH};
    const FRect rowsArea{mid.x, mid.y, mid.w - (showPreview ? kPrevW : 0), mid.h};
    const FRect prev{rowsArea.r(), mid.y, showPreview ? kPrevW : 0, mid.h};
    kit::fill(r, rowsArea, L.window);
    if (showPreview) kit::fill(r, prev, L.panel);
    kit::fill(r, {win.x, mid.y - px1, W, px1}, L.border);
    kit::fill(r, {win.x, mid.b(), W, px1}, L.border);
    if (showPreview) kit::fill(r, {prev.x, prev.y, px1, prev.h}, L.border);

    // --- top: title, tabs, search
    const float cy = win.y + topH / 2;
    float x = win.x + (touch ? 4 : kEdge);
    if (touch) x = std::max(x, kit::backRect(true).r() + 4);  // right of the compact shared Back
    if (!touch) {
    {   // The header icon sits on a little metal block (design pass, sheet b): grey face, dark rim, shaded corner.
        const float bs = 13.0f;  // block scaled with the title (was 26/3)
        const FRect blk{x, cy - bs / 2, bs, bs};
        kit::roundFill(r, blk, 1.2f, kit::argb(0x3B4650));
        kit::roundFill(r, blk.inset(0.8f), 0.8f, kit::argb(0x5E6B76));
        kit::roundFill(r, {blk.x + 0.8f, blk.y + 0.8f, blk.w - 2.4f, blk.h - 2.4f}, 0.8f, kit::argb(0x8C9BA8));
        kit::icon(r, Icon::Gear, blk.cx() - 0.4f, blk.cy() - 0.4f, 9.0f, kit::argb(0xFFFFFF), true);
        x += bs + 10.0f / 3;
    }
    kit::displayText(r, "Options", x, win.y, topH, kit::kHeaderTitle, kit::Align::Left, L.textBright);  // the menu header look
    x += kit::textW("Options", kit::kHeaderTitle, kit::Weight::Display) + 16.0f / 3;
    }
    std::vector<kit::TabItem> tabItems;
    for (int t = 0; t < kTabCount; ++t) tabItems.push_back({tabName(t), kTabIcons[t]});
    float searchW = touch ? 0.0f : 220.0f / 3;  // no keyboard on the 3DS: no search box there
    const float tabsH = touch ? 26.0f : 44.0f / 3;
    float avail = win.r() - (touch ? 4 : kEdge) - searchW - (touch ? 0 : 16.0f / 3) - x;
    bool iconsOnly = touch || kit::tabsWidth(tabItems, kBody, false) > avail;
    if (iconsOnly && kit::tabsWidth(tabItems, kBody, true) > avail) {
        searchW = std::max(36.0f, searchW - (kit::tabsWidth(tabItems, kBody, true) - avail));
        avail = win.r() - kEdge - searchW - 4 - x;
    }
    const FRect track{x, cy - tabsH / 2, avail, tabsH};
    const int shownTab = query_.empty() ? tab_ : -1;
    kit::tabs(r, anim::id("opt.tabs"), track, tabItems, shownTab, hoverTab_, &hits.tabs, kBody, iconsOnly);
    if (!touch) {
        hits.search = {win.r() - kEdge - searchW, cy - 38.0f / 6, searchW, 38.0f / 3};
        kit::searchField(r, anim::id("opt.search"), hits.search, query_, cv.pixel ? "Search" : "Search options",
                         zone_ == Zone::Search, hoverSearch_);
    }

    // --- rows (clipped, scrolling)
    struct Entry {
        bool section = false;
        std::string text;
        int item = -1;
        float y = 0, h = 0;
    };
    std::vector<Entry> entries;
    const std::vector<int> items = visibleItems();
    if (!query_.empty()) {
        if (!items.empty())
            entries.push_back({true, std::to_string(items.size()) + (items.size() == 1 ? " RESULT FOR \"" : " RESULTS FOR \"") +
                                         lower(query_) + "\"", -1});
        if (!entries.empty())
            for (char& c : entries.back().text) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        for (int it : items) entries.push_back({false, {}, it});
    } else {
        const char* lastSec = nullptr;
        for (int it : items) {
            const char* sec = sectionOf(it);
            if (!lastSec || std::string(lastSec) != sec) entries.push_back({true, sec, -1});
            lastSec = sec;
            entries.push_back({false, {}, it});
        }
    }
    const float secH = kSecTop + kit::lineH(kSecText) + kSecBottom;
    float cyRows = 2;  // 6 px top padding
    for (Entry& e : entries) {
        e.h = e.section ? secH : rowH;
        e.y = cyRows;
        cyRows += e.h;
    }
    contentH_ = cyRows + 10.0f / 3;
    viewH_ = rowsArea.h;
    const int focus = focusItem();
    if (scrollToFocus_ && focus >= 0) {
        for (const Entry& e : entries)
            if (e.item == focus) {
                float top = e.y, bottom = e.y + e.h;
                if (&e != &entries.front() && (&e - 1)->section) top = (&e - 1)->y;  // keep the header in view
                if (top - 2 < scroll_) scroll_ = std::max(0.0f, top - 2);
                if (bottom + 4 > scroll_ + viewH_) scroll_ = bottom + 4 - viewH_;
            }
    }
    scroll_ = std::clamp(scroll_, 0.0f, std::max(0.0f, contentH_ - viewH_));
    const float sc = anim::ease(anim::id("opt.scroll"), scroll_, anim::kGentle);
    hits.rowsArea = rowsArea;

    const SDL_Rect clip{static_cast<int>(std::ceil(rowsArea.x)), static_cast<int>(std::ceil(rowsArea.y)),
                        static_cast<int>(std::floor(rowsArea.w)), static_cast<int>(std::floor(rowsArea.h))};
    SDL_RenderSetClipRect(r, &clip);
    const float rowX = rowsArea.x + kSidePad, rowW = rowsArea.w - 2 * kSidePad;
    int rowNo = 0;
    FRect focusRect{};
    for (const Entry& e : entries) {
        const float ey = rowsArea.y + e.y - sc;
        if (ey > rowsArea.b() || ey + e.h < rowsArea.y) { if (!e.section) ++rowNo; continue; }
        // Pop-in after a tab change (mockup popIn: 25 ms stagger, bouncy).
        const float t = now - tabAt_ - anim::stagger(rowNo, 0.025f);
        const float p = rm ? 1.0f : std::clamp(t / 0.38f, 0.0f, 1.0f);
        const float alpha = rm ? 1.0f : std::clamp(t / 0.12f, 0.0f, 1.0f);
        const float dy = (1 - anim::kBack.at(p)) * 4;
        kit::Opacity op(alpha);
        if (e.section) {
            const float sy = ey + kSecTop + dy;
            {   // A tiny ?-block bullet before each section name (design pass): gold face, brown rim.
                const float q = 4.4f, qy = sy + (kit::lineH(kSecText) - q) / 2;
                kit::roundFill(r, {rowX + 4, qy, q, q}, 0.6f, kit::argb(0x8A4B00));
                kit::roundFill(r, {rowX + 4.6f, qy + 0.6f, q - 1.2f, q - 1.2f}, 0.4f, kit::argb(0xF8B818));
            }
            kit::textSpaced(r, e.text, rowX + 4 + 7, sy, kSecText, L.textDim, 0.1f);
            if (query_.empty()) {
                const float rs = 12.0f / 3, rw = kit::textW("Reset section", rs, kit::Weight::Bold) + 13.0f / 3 + 4.0f / 3;
                const FRect link{rowX + rowW - 4 - rw, sy - 1, rw, kit::lineH(kSecText) + 2};
                const bool hov = link.contains(ptrX_, ptrY_);
                const kit::Argb lc = hov ? L.accent : L.textDim;
                kit::icon(r, Icon::Reset, link.x + 13.0f / 6, link.cy(), 13.0f / 3, lc);
                kit::textMid(r, "Reset section", link.x + 13.0f / 3 + 4.0f / 3, link.y, link.h, rs, lc, kit::Align::Left, kit::Weight::Bold);
                hits.sectionResets.push_back({link, e.text});
            }
            continue;
        }
        const int item = e.item;
        const bool focused = item == focus;
        const bool hov = rowNo == hoverRow_;
        const FRect rc{rowX, ey + dy, rowW, rowH};
        if (focused) focusRect = {rowX, ey, rowW, rowH};
        kit::propRow(r, anim::id("opt.row", static_cast<uint32_t>(item) + 1), rc, {hov, false, focused, false});
        RowHit hit;
        hit.item = item;
        hit.rc = rc;
        // name (+ changed dot, + tab chip in search results)
        float nx = rc.x + kRowPad;
        const bool ch = changed(item);
        if (ch) { kit::dot(r, nx + 4.0f / 3, rc.cy()); nx += 8.0f / 3 + 8.0f / 3; }
        const kit::Argb nameC = ch ? L.text : L.textSoft;
        // matched letters highlighted in search results
        const std::string& name = labels_[static_cast<size_t>(item)];
        if (!query_.empty()) {
            const size_t at = lower(name).find(lower(query_));
            if (at != std::string::npos) {
                const float x0 = nx + kit::textW(name.substr(0, at), kName), mw = kit::textW(name.substr(at, query_.size()), kName);
                kit::roundFill(r, {x0, rc.cy() - kName * 0.62f, mw, kName * 1.24f}, 2.0f / 3, kit::withAlpha(L.accent, 0.4f));
            }
        }
        kit::textMid(r, name, nx, rc.y, rc.h, kName, nameC);
        if (!query_.empty()) {
            const float tx = nx + kit::textW(name, kName) + 8.0f / 3, ts = 10.0f / 3;
            const float tw = kit::textW(tabName(tabOf(item)), ts, kit::Weight::Bold) + 4;
            const FRect chip{tx, rc.cy() - 3, tw, 6};
            kit::roundFill(r, chip, 3, L.panelAlt);
            kit::textMid(r, tabName(tabOf(item)), chip.cx(), chip.y, chip.h, ts, L.textDim, kit::Align::Center, kit::Weight::Bold);
        }
        // reset arrow (on focus / hover, when changed), then the control right-aligned before it
        const float rsz = 18.0f / 3;
        hit.reset = {rc.r() - kRowPad - rsz, rc.cy() - rsz / 2, rsz, rsz};
        const float ra = anim::fade(anim::id("opt.reset", static_cast<uint32_t>(item) + 1), (focused || hov) && ch ? 1.0f : 0.0f);
        if (ra > 0.01f) kit::icon(r, Icon::Reset, hit.reset.cx(), hit.reset.cy(), rsz * 0.8f, kit::withAlpha(L.textDim, ra));
        float right = hit.reset.x - 10.0f / 3;
        const uint32_t cid = anim::id("opt.ctl", static_cast<uint32_t>(item) + 1);
        switch (kind(item)) {
        case Kind::Switch: {
            const bool on = valueTextOf(config, item) == "On" || valueTextOf(config, item) == "Retro";  // not valueText: "On - Restart to apply"
            hit.control = {right - kit::kSwitchW, rc.cy() - kit::kSwitchH / 2, kit::kSwitchW, kit::kSwitchH};
            kit::toggle(r, cid, hit.control.x, hit.control.y, on);
            break;
        }
        case Kind::Slider: {
            const int v = item == kViewZoom ? config.zoomPercent : item == kUiSize ? config.uiScalePercent
                        : item == kEditorSize ? config.editorScalePercent : item == kBGM ? config.volumeBGM : config.volumeSE;
            const std::string vt = item == kViewZoom ? valueTextOf(config, item) : std::to_string(v) + "%";
            int lo = 0, hi = 100, step = kStep;
            sliderRange(item, lo, hi, step);
            const float frac = hi > lo ? static_cast<float>(v - lo) / static_cast<float>(hi - lo) : 0.0f;
            const float valW = std::max(46.0f / 3, kit::textW(vt, kBody, kit::Weight::Bold) + 2);  // the pixel font (400x240) is wider than 46/3 u
            kit::textMid(r, vt, right, rc.y, rc.h, kBody, L.text, kit::Align::Right, kit::Weight::Bold);
            const float tw = std::min(210.0f / 3, rowW * 0.32f);
            hit.control = {right - valW - 10.0f / 3 - tw, rc.cy() - 1, tw, 2};
            // the value bubble floats ~11 u above the knob: only where it isn't cut by the top of the list
            kit::slider(r, cid, hit.control, frac, focused && rc.y - 12 >= rowsArea.y, vt);
            break;
        }
        case Kind::Choice: {
            const std::vector<std::string> opts = choices(item);
            const float segH = 12, sw = kit::segmentedWidth(opts, kSmall);
            const float nameEnd = nx + kit::textW(name, kName) + 8;
            if (sw <= right - nameEnd) {
                hit.control = {right - sw, rc.cy() - segH / 2, sw, segH};
                kit::segmented(r, cid, hit.control, opts, choiceIndex(item), &hit.options, kSmall);
            } else {
                const float w = std::min(64.0f, right - nameEnd);
                hit.control = {right - w, rc.cy() - 5, w, 10};
                kit::stepper(r, cid, hit.control, opts[static_cast<size_t>(choiceIndex(item))], focused);
            }
            break;
        }
        case Kind::Go: {
            kit::icon(r, Icon::Right, right - 14.0f / 6, rc.cy(), 14.0f / 3, L.textDim);
            const std::string v = valueText(item);
            kit::textMid(r, v, right - 14.0f / 3 - 10.0f / 3, rc.y, rc.h, kSmall, L.textDim, kit::Align::Right);
            hit.control = {rc.x, rc.y, rc.w, rc.h};
            break;
        }
        case Kind::Accent: {
            const float d = 22.0f / 3, gap = 8.0f / 3;
            const float n = static_cast<float>(kit::kAccentCount);
            float ax = right - (d * n + gap * (n - 1));
            hit.control = {ax, rc.cy() - d / 2, right - ax, d};
            for (int i = 0; i < kit::kAccentCount; ++i) {
                const FRect o{ax, rc.cy() - d / 2, d, d};
                hit.options.push_back(o);
                const bool on = config.uiAccent == i;
                const float s = anim::ease(anim::id("opt.acc", static_cast<uint32_t>(i) + 1), on ? 1.0f : 0.92f, anim::kBouncy);
                if (i == 0) {  // Follow style: a colour wheel of the style seeds
                    static constexpr uint32_t wheel[] = {0xE4472C, 0xE8B020, 0x58B848, 0x2D9CDB, 0xD23CA8};
                    for (int k = 0; k < 5; ++k)
                        kit::arc(r, o.cx(), o.cy(), d * s * 0.27f, k * 1.2566f - 1.5708f, (k + 1) * 1.2566f - 1.5708f + 0.05f,
                                 d * s * 0.46f, kit::argb(wheel[k]));
                } else {
                    kit::circle(r, o.cx(), o.cy(), d * s / 2, kit::argb(kAccentSwatch[i]));
                }
                kit::ring(r, o.cx(), o.cy(), d * s / 2, 2.0f / 3, kit::withAlpha(L.textBright, 0.2f));
                if (on) kit::ring(r, o.cx(), o.cy(), d / 2 + 4.0f / 3, 2.0f / 3, L.textBright);
                ax += d + gap;
            }
            break;
        }
        }
        hits.rows.push_back(std::move(hit));
        ++rowNo;
    }
    if (entries.empty()) {
        const std::string msg = query_.empty() ? "Nothing here yet." : "Nothing called \"" + query_ + "\". Try \"volume\" or \"size\".";
        kit::text(r, msg, rowsArea.cx(), rowsArea.y + 20, kBody, L.textDim, kit::Align::Center);
    }
    SDL_RenderSetClipRect(r, nullptr);
    // scroll bar (thin, like the mockup's scrollbar-width: thin)
    if (contentH_ > viewH_ + 1) {
        const float th = std::max(12.0f, viewH_ * viewH_ / contentH_);
        const float ty = rowsArea.y + (viewH_ - th) * (sc / std::max(1.0f, contentH_ - viewH_));
        kit::roundFill(r, {rowsArea.r() - 3, ty + 2, 1.67f, th - 4}, 0.8f, L.press);
    }

    // --- live preview: the real game (the caller's drawer copies the live world at whole-pixel scale + the real HUD)
    if (showPreview) {
        const float pad = 16.0f / 3;
        float py = prev.y + pad;
        kit::textSpaced(r, "LIVE PREVIEW", prev.x + pad, py, kSecText, L.textDim, 0.1f);
        py += kit::lineH(kSecText) + 4;
        const int pitem = focus >= 0 ? focus : visibleItems().empty() ? kUiSize : visibleItems().front();
        // The box on whole device pixels, so the game's pixels map 1:1 (or 2:1, ...) onto the screen.
        const SDL_Rect dev{static_cast<int>(std::lround((prev.x + pad) * cv.scale)), static_cast<int>(std::lround(py * cv.scale)),
                           static_cast<int>(std::lround((prev.w - 2 * pad) * cv.scale)), static_cast<int>(std::lround(200.0f / 3 * cv.scale))};
        const FRect pv{dev.x / cv.scale, dev.y / cv.scale, dev.w / cv.scale, dev.h / cv.scale};
        kit::fill(r, pv, L.bg);
        if (previewDrawer_) {
            previewDrawer_(r, dev, pitem);
            SDL_RenderSetViewport(r, nullptr);  // the drawer restores what it changes; make sure of the kit's state
            SDL_RenderSetScale(r, cv.scale, cv.scale);
            SDL_RenderSetClipRect(r, nullptr);
        }
        // volume: a live level meter over the scene, its height following the slider
        if (pitem == kBGM || pitem == kSE) {  // the UI size slider previews the live menus themselves
            const float v = (pitem == kBGM ? config.volumeBGM : config.volumeSE) / 100.0f;
            const float vv = anim::ease(anim::id("opt.pvvol"), v, anim::kSnappy);
            const int bars = 24;
            const float bw = (pv.w - 16) / bars;
            kit::roundFill(r, pv.inset(4, 10), kit::rCard, kit::withAlpha(L.bg, 0.6f));
            for (int i = 0; i < bars; ++i) {
                const float hh = (0.25f + 0.75f * std::fabs(std::sin(i * 0.7f + now * 6))) * vv * (pv.h - 26);
                kit::roundFill(r, {pv.x + 8 + i * bw + bw * 0.2f, pv.cy() - hh / 2, bw * 0.6f, std::max(0.67f, hh)}, bw * 0.3f, L.accent);
            }
        }
        // Controls: the game's actions as chips; the one being pressed right now lights up (a live input test).
        if (tabOf(pitem) == kTabControls) {
            const Uint8* keys = SDL_GetKeyboardState(nullptr);
            // Lay the chips out first, so every row fits inside the box: the rows sit on its bottom edge (it used to start
            // two rows up, and a 3rd row, "Spin", hung out over the caption). If they would fill more than about half the
            // box, the chips get tighter padding and gaps.
            const auto rowsFor = [&](float pad, float gap) {
                int rows = 1;
                float x = pv.x + 4;
                for (int a = 0; a < GameConfig::kActionCount; ++a) {
                    const float w = kit::textW(GameConfig::actionName(a), kSmall, kit::Weight::Bold) + pad;
                    if (x + w > pv.r() - 4 && x > pv.x + 4) { x = pv.x + 4; ++rows; }
                    x += w + gap;
                }
                return rows;
            };
            const bool tight = rowsFor(8, 3) * 12.0f > pv.h * 0.5f;
            const float pad = tight ? 4.0f : 8.0f, gap = tight ? 2.0f : 3.0f, rowH = tight ? 11.0f : 12.0f;
            const int rows = rowsFor(pad, gap);
            float cx = pv.x + 4, cy = pv.b() - 4 - rows * rowH + (rowH - 10);
            for (int a = 0; a < GameConfig::kActionCount; ++a) {
                const SDL_Scancode sc = SDL_GetScancodeFromKey(config.keys[static_cast<size_t>(a)]);
                const bool down = keys && sc != SDL_SCANCODE_UNKNOWN && keys[sc];
                const std::string name = GameConfig::actionName(a);
                const float w = kit::textW(name, kSmall, kit::Weight::Bold) + pad;
                if (cx + w > pv.r() - 4 && cx > pv.x + 4) { cx = pv.x + 4; cy += rowH; }
                const FRect chip{cx, cy, w, 10};
                const float lit = anim::fade(anim::id("opt.key", static_cast<uint32_t>(a) + 1), down ? 1.0f : 0.0f, anim::tFast);
                kit::roundFill(r, chip, 5, kit::mix(kit::withAlpha(L.bg, 0.85f), L.accent, lit));
                kit::textMid(r, name, chip.cx(), chip.y, chip.h, kSmall, kit::mix(L.text, L.accentText, lit), kit::Align::Center, kit::Weight::Bold);
                cx += w + gap;
            }
        }
        // Frame: panel-coloured corners outside the rounded edge (the scene stays square inside), then the border.
        kit::roundFrame(r, pv, kit::rCard, kit::rCard, L.panel, kit::rCard);
        kit::roundFrame(r, pv, kit::rCard, px1, L.border);
        // caption chip bottom-right: the setting, or the size it gives (not on Controls: the action chips are there)
        if (tabOf(pitem) != kTabControls) {
            std::string cap = labels_[static_cast<size_t>(pitem)];
#ifndef __3DS__
            if (pitem == kZoom) cap = std::to_string(416 * config.zoom) + " x " + std::to_string(240 * config.zoom);
#endif
            const float cw = 8.0f / 3 + kit::textW(cap, kSmall, kit::Weight::Bold) + 4;
            kit::chip(r, pv.r() - 8.0f / 3 - cw, pv.b() - 8.0f / 3 - 10, cap, 0, kSmall);
        }
        py = pv.b() + 4;
        const std::string line = tabOf(pitem) == kTabVideo ? "The whole game behind this window changes too, so you can see exactly what you get."
                                 : tabOf(pitem) == kTabAudio ? "You hear the change at once: the music playing now follows the slider."
                                 : tabOf(pitem) == kTabControls ? "Press any key: its action lights up in the preview."
                                                                : description(pitem);
        for (const std::string& ln : wrap(line, kSmall, pv.w, 3)) {
            kit::text(r, ln, pv.x, py, kSmall, L.textSoft);
            py += kSmall * 1.5f;
        }
        // Before / Now
        if (kind(pitem) != Kind::Go) {
            py += 4;
            const float bw = (pv.w - 8.0f / 3) / 2, bh = 44.0f / 3;
            const std::string before = valueTextOf(GameConfig{}, pitem), nowV = valueText(pitem);
            for (int k = 0; k < 2; ++k) {
                const FRect b{pv.x + k * (bw + 8.0f / 3), py, bw, bh};
                kit::roundFill(r, b, kit::rSmall, L.panelAlt);
                kit::roundFrame(r, b, kit::rSmall, k == 1 ? 2.0f / 3 : px1, k == 1 ? L.accent : L.border);
                const bool pct = pitem == kBGM || pitem == kSE;  // volumes are bare numbers; UI size has its own "%"
                kit::textMid(r, k == 0 ? (pct ? before + "%" : before) : (pct ? nowV + "%" : nowV),
                             b.cx(), b.y, b.h, kSmall, L.text, kit::Align::Center, kit::Weight::Bold);
                kit::text(r, k == 0 ? "Before" : "Now", b.cx(), b.b() + 4.0f / 3, 11.0f / 3, L.textDim, kit::Align::Center, kit::Weight::Bold);
            }
        }
    }

    // --- footer: description, key hint, Reset tab. "Done" is gone: the shared Back (top-left) closes Options and
    // everything is already saved (design pass sheet c). hits.done is that Back's rect, so focus / clicks still reach it.
    {
        const FRect ft{win.x, mid.b(), W, footH};
        const float bh = touch ? 22.0f : 40.0f / 3;
        const float resetW = kit::textW("Reset tab", kBody, kit::Weight::Bold) + 40.0f / 3 + 16.0f / 3 + 8.0f / 3;
        hits.done = kit::backRect(touch);
        hits.resetTab = {ft.r() - kEdge - resetW, ft.cy() - bh / 2, resetW, bh};
        kit::button(r, anim::id("opt.reset"), hits.resetTab, "Reset tab", false, {hoverFooter_ == 0, false, false, false}, Icon::Reset);
        float descR = hits.resetTab.x - 4;
        if (!cv.pixel) {
            // N-8 (review): a TV remote has no shoulder / extra buttons: Up, then Left / Right reaches the tabs.
            const std::string kbd = PadPrompts::tvBox ? std::string("Up, then Left / Right: tabs")
                                                      : Prompt::tabs() + " tabs    " +
                                                            (PadPrompts::active ? Prompt::label(Prompt::Alt2) + " search" : std::string("Ctrl+F search"));
            const float kw = kit::textW(kbd, 11.0f / 3, kit::Weight::Bold);
            if (descR - kw - 4 > ft.x + kEdge + 120) {
                kit::textMid(r, kbd, descR, ft.y, ft.h, 11.0f / 3, L.textDim, kit::Align::Right, kit::Weight::Bold);
                descR -= kw + 4;
            }
        }
        const int ditem = focus >= 0 ? focus : -1;
        if (!touch) {  // on the 3DS the description is on the top screen (drawTopInfo)
            const std::string head = ditem >= 0 ? labels_[static_cast<size_t>(ditem)]
                                     : zone_ == Zone::Tabs ? tabName(tab_) : zone_ == Zone::Search ? "Search" : footer_ == 0 ? "Reset tab" : "Back";
            const std::string body = ditem >= 0 ? description(ditem)
                                     : zone_ == Zone::Tabs ? "Left and right pick a tab; down goes to its settings."
                                     : zone_ == Zone::Search ? "Type to find any setting in every tab."
                                     : footer_ == 0 ? std::string("Puts every setting in ") + tabName(tab_) + " back to its default."
                                                    : "Back closes Options. Everything is already saved.";
            const float dx = ft.x + kEdge, dw = descR - dx;
            const std::vector<std::string> lines = wrap(body, kBody, dw, 2);
            const float lh = std::max(kBody * 1.4f, kit::lineH(kBody) + 1), hh = kit::lineH(kSmall);  // the pixel font lines are taller than 1.4 x the size
            float dy = ft.cy() - (hh + lh * lines.size()) / 2;
            kit::text(r, head, dx, dy, kSmall, L.accent, kit::Align::Left, kit::Weight::Bold);
            dy += hh;
            for (const std::string& ln : lines) {
                kit::text(r, ln, dx, dy + (lh - kit::lineH(kBody)) / 2, kBody, L.text);
                dy += lh;
            }
        }
    }

    // --- the one focus rim: glides between tabs, rows, search and footer buttons
    {
        FRect target{};
        float rad = kit::rCard;
        if (zone_ == Zone::Rows && focus >= 0 && focusRect.w > 0) target = focusRect;
        else if (zone_ == Zone::Tabs && tab_ < static_cast<int>(hits.tabs.size())) target = hits.tabs[static_cast<size_t>(tab_)];
        else if (zone_ == Zone::Search) { target = hits.search; rad = target.h / 2; }
        else if (zone_ == Zone::Footer) { target = footer_ == 0 ? hits.resetTab : hits.done; rad = kit::pressR(target); }  // pills (Modern) / boxes (Classic)
        if (target.w > 0) {
            // keep the rim inside the rows area while it follows a scrolled row
            rim_.to(target, !rim_.shown());
            const bool inRows = zone_ == Zone::Rows;
            if (inRows) SDL_RenderSetClipRect(r, &clip);
            rim_.draw(r, rad, cv.pixel);
            if (inRows) SDL_RenderSetClipRect(r, nullptr);
        } else {
            rim_.hide();
        }
    }

    kit::roundFrame(r, win, kit::windowR(), px1, L.rim);  // the glass rim over the strips
    if (layered) layer_.end(r, anim::kOut.at(pOpen), 0.94f + 0.06f * anim::kSnap.at(pOpen), 0);
    kit::backButton(r, {hoverFooter_ == 1, false, false, false}, touch);
    // Bloq (design pass, Options > Helper tips; off by default): our own ?-block helper hops in at the window's lower
    // right every 4th focus move with the focused row's tip in a bubble, for 4 s.
    if (config.helperTips && !touch && focus >= 0) {
        if (focus != bloqItem_) {
            bloqItem_ = focus;
            if (++bloqMoves_ % 4 == 1) bloqAt_ = now;
        }
        const float t = now - bloqAt_;
        if (t >= 0 && t < 4.0f) {
            const float in = anim::reduceMotion() ? 1.0f : std::min(1.0f, anim::kBack.at(std::clamp(t / 0.35f, 0.0f, 1.0f)));
            const float out = std::clamp((4.0f - t) / 0.3f, 0.0f, 1.0f);
            kit::Opacity op(std::clamp(t / 0.15f, 0.0f, 1.0f) * out);
            // Just outside the window's lower right corner (never over a button), hopping up into place.
            const float bs = 22, bx = std::min(win.r() + 3, cv.w - bs - 2), by = win.b() - bs + (1 - in) * 10;
            // The body: a gold ?-block with a brown rim and shade, two eyes and a smile; little brown feet.
            kit::fill(r, {bx + 4, by + bs, 5, 4}, kit::argb(0x7A3A10));
            kit::fill(r, {bx + bs - 9, by + bs, 5, 4}, kit::argb(0x7A3A10));
            kit::roundFill(r, {bx, by, bs, bs}, 1.5f, kit::argb(0x8A4B00));
            kit::roundFill(r, {bx + 1, by + 1, bs - 2, bs - 2}, 1.0f, kit::argb(0xC67B00));
            kit::roundFill(r, {bx + 1, by + 1, bs - 3.5f, bs - 3.5f}, 1.0f, kit::argb(0xF8B818));
            kit::fill(r, {bx + 6, by + 6, 2.5f, 4.5f}, kit::argb(0x111111));
            kit::fill(r, {bx + bs - 9.5f, by + 6, 2.5f, 4.5f}, kit::argb(0x111111));
            kit::fill(r, {bx + 7.5f, by + 14, bs - 15, 1.8f}, kit::argb(0x8A4B00));
            // The bubble, above Bloq, its tail pointing down at it.
            const std::vector<std::string> lines = wrap(description(focus), 13.0f / 3, 120, 3);
            const float lh = kit::lineH(13.0f / 3), bw = 128, bh = static_cast<float>(lines.size()) * lh + 8;
            const FRect bub{bx + bs - bw, by - bh - 5, bw, bh};
            kit::shadow(r, bub, 4, 2);
            kit::roundFill(r, bub, 4, kit::argb(0xFFFFFF));
            kit::triangle(r, bx + bs / 2 - 3, bub.b(), bx + bs / 2 + 3, bub.b(), bx + bs / 2, bub.b() + 4, kit::argb(0xFFFFFF));
            float ty = bub.y + 4;
            for (const std::string& ln : lines) {
                kit::text(r, ln, bub.x + 5, ty, 13.0f / 3, kit::argb(0x222222));
                ty += lh;
            }
        }
    }
    hits.valid = true;
    hits_ = std::move(hits);
    kit::end(r);
}

}  // namespace mvr
