#include "game/states/GameConfig.h"
#include <algorithm>
#include <fstream>
#include <sstream>
#include <SDL.h>
#include <nlohmann/json.hpp>
#include "engine/platform/GamePad.h"
#include "engine/platform/Vfs.h"
#include "game/player/Character.h"
#include "game/profile/Profile.h"
#include "game/profile/Mailbox.h"
#include "game/profile/Shop.h"
#include "game/profile/Stats.h"
#include "game/ui/TitleLogos.h"

namespace mvr {

std::array<int, GameConfig::kActionCount> GameConfig::defaultKeys() {
    // neoarc's original readme (Anthony, 2026-12-01): arrows move, X jumps, Z runs / attacks, Esc pauses. Later: A releases the held item
    // and S spins (they come with the item stack / spin jump). Only NEW configs get these: a saved config.json keeps its keys.
    return {SDLK_LEFT, SDLK_RIGHT, SDLK_UP, SDLK_DOWN, SDLK_x, SDLK_z, SDLK_ESCAPE, SDLK_a, SDLK_s};
}

std::array<int, GameConfig::kActionCount> GameConfig::viewerKeys() {
    // The level code's own keys (LevelViewer::handleEvent): arrows, Z jump, X run; Enter pauses. Play passes a bound key on as the viewer
    // key of its action, so these stay as they are whatever the defaults above are.
    return {SDLK_LEFT, SDLK_RIGHT, SDLK_UP, SDLK_DOWN, SDLK_z, SDLK_x, SDLK_RETURN, SDLK_a, SDLK_s};  // A: Item Box, S: Spin
}

int GameConfig::levelKey(int keycode) const {
    const int action = actionForKey(keycode);
    if (action == kPause) return SDLK_ESCAPE;
    const std::array<int, kActionCount> own = viewerKeys();
    if (action >= 0) return own[static_cast<size_t>(action)];
    if (keycode != SDLK_ESCAPE && std::find(own.begin(), own.end(), keycode) != own.end()) return -1;
    return keycode;
}

std::array<GameConfig::PadBinding, GameConfig::kActionCount> GameConfig::defaultPad() {
    // Ours (the original's default ButtonMap is filled at run time, not traced): d-pad moves (the left stick too),
    // A jumps, X or B runs (B on the right like SMB's run, X on the left like SMW's Y), Start pauses. Item (the Item Box):
    // Select / Back, like SMW's reserve item, or Y. (Back paused too before the Item Box; a saved config that still has
    // Back on Pause keeps it, and Item then has Y: the loader never lets one button drive two actions.)
    using namespace PadButton;
    return {{{DpadLeft, -1}, {DpadRight, -1}, {DpadUp, -1}, {DpadDown, -1}, {A, -1}, {X, B}, {Start, -1}, {Back, Y}, {RightShoulder, LeftShoulder}}};
}

int GameConfig::actionForPad(int button) const {
    if (button < 0) return -1;
    for (int a = 0; a < kActionCount; ++a)
        for (int b : pad[a])
            if (b == button) return a;
    return -1;
}

void GameConfig::bindPad(int action, int button) {
    if (action < 0 || action >= kActionCount || button < 0 || button >= PadButton::Count) return;
    PadBinding& mine = pad[action];
    if (mine[0] == button) return;
    if (mine[1] == button) { std::swap(mine[0], mine[1]); return; }
    const int oldFirst = mine[0];
    const int other = actionForPad(button);
    if (other >= 0) {
        PadBinding& theirs = pad[other];
        for (int& b : theirs)
            if (b == button) b = -1;
        if (theirs[0] < 0) std::swap(theirs[0], theirs[1]);
        if (theirs[0] < 0 && oldFirst >= 0) {  // swap: they take our old button
            theirs[0] = oldFirst;
            mine[0] = button;
            if (mine[1] == oldFirst) mine[1] = -1;
            return;
        }
    }
    mine[0] = button;
}

const char* GameConfig::actionName(int action) {
    static const char* names[kActionCount] = {"Left", "Right", "Up", "Down", "Jump", "Run", "Pause", "Item", "Spin"};
    return action >= 0 && action < kActionCount ? names[action] : "?";
}

int GameConfig::actionForKey(int keycode) const {
    for (int a = 0; a < kActionCount; ++a)
        if (keys[a] == keycode) return a;
    return -1;
}

void GameConfig::bind(int action, int keycode) {
    if (action < 0 || action >= kActionCount) return;
    const int other = actionForKey(keycode);
    if (other >= 0 && other != action) keys[other] = keys[action];
    keys[action] = keycode;
}

std::string GameConfig::toJson() const {
    nlohmann::ordered_json j;
    j["ConfigVersion"] = kConfigVersion;
    j["VolumeBGM"] = volumeBGM;
    j["VolumeSE"] = volumeSE;
    j["ZoomFactor"] = zoom;
    j["BorderlessWindow"] = fullscreen;
    if (windowW > 0 && windowH > 0) {
        j["WindowRect"] = {windowX, windowY, windowW, windowH};
        j["WindowMaximized"] = windowMaximized;
    }
    j["WallJump"] = wallJump;
    j["SpentBlocksVanish"] = spentBlocksVanish;
    j["UiScalePercent"] = uiScalePercent;  // a plain number, read back as is (the old "UiScale" is no longer written)
    j["AspectRatio"] = viewMode;
    j["ZoomPercent"] = zoomPercent;
    j["EditorScalePercent"] = editorScalePercent;  // a plain number, read back as is
    j["SkipStageIntro"] = skipStageIntro;
    j["EnableAltBgms"] = altMusic;
    j["ContinueBGMIfDifficultLevel"] = keepMusicHard;
    j["AlwaysRun"] = alwaysRun;  // N-25: -1 automatic until changed by hand
    j["TitleMusic"] = titleMusic;
    j["loadHDTexture"] = hdTextures;
    j["ShowHitboxes"] = showHitboxes;
    j["PanAfterWarps"] = panAfterWarps;
    j["PerformanceMode"] = performanceMode;
    j["Stickman3D"] = stickman3d;
    j["Backdrop3DAll"] = wonder3d;
    j["ShowFps"] = showFps;
    j["ShowRealtimeTimer"] = showRealtimeTimer;
    j["ScreenShakeStrength"] = screenShakeStrength;
    j["ShowInputs"] = showInputs;
    j["ShowInputsType"] = showInputsType;
    j["ButtonHints"] = buttonHints;
    j["ShowInputsPosition"] = showInputsPosition;
    j["SpinJumpKeyType"] = spinJumpKeyType;
    j["AirSpinKeyType"] = airSpinKeyType;
    j["SimpleTitleText"] = simpleTitleText;
    j["RoughMovement"] = roughMovement;
    j["LimitSpriteCount"] = limitSpriteCount;
    j["ObjectShadow"] = objectShadow;
    j["ReduceMotion"] = reduceMotion;
    j["HelperTips"] = helperTips;
    j["TouchControls"] = touchControls;
    j["Stereo3D"] = stereo3d;
    j["Stereo3DDepth"] = stereoDepth;
    j["PixelGrid"] = pixelPerfect;
    j["FrameRate"] = frameRate;
    j["VSync"] = vsync;
    j["HudStyle"] = perGameHud ? "PerGame" : "Multiverse";
    j["CameraMode"] = cameraMode;
    j["Character"] = character;
    j["Language"] = language;
    j["OnlineServer"] = onlineServer;
    j["DeviceKey"] = deviceKey;
    // The Discord links are saved only when changed from the built-in default, so an update can still change the default.
    if (bugReportDiscordUrl != kDefaultBugReportDiscordUrl) j["BugReportDiscordUrl"] = bugReportDiscordUrl;
    if (communityDiscordUrl != kDefaultCommunityDiscordUrl) j["CommunityDiscordUrl"] = communityDiscordUrl;
    j["CheckForUpdates"] = checkUpdates;
    j["NeoarcPictures"] = neoarcPictures;
    j["LastVersionSeen"] = lastVersionSeen;
    j["TutorialOffered"] = tutorialOffered;
    j["EditorTipsShown"] = editorTipsShown;
    j["MenuTourDone"] = menuTourDone;
    j["WelcomeBackPending"] = welcomeBackPending;
    j["TextOutline"] = textOutline == 1 ? "On" : "Off";
    j["UiAccent"] = uiAccent;
    j["ChallengeExcludeHDGameTheme"] = challengeNoHd;
    j["UiTheme"] = uiTheme;
    j["MenuLook"] = "Modern";  // Older clients must not enable legacy submenus.
    j["ClassicHome"] = homeLayout == 1;
    j["HomeLayout"] = homeLayout;
    j["Logo"] = logo;
    j["MenuFont"] = menuFont == 1 ? "HD" : menuFont == 2 ? "Pixel" : "Auto";
    j["MenuAnimations"] = menuAnimations;
    j["DustEffects"] = dustEffects;
    j["RunSpeedMeter"] = runSpeedMeter;
    j["ShortStyleNames"] = shortStyleNames;
    j["ClassicPauseMenus"] = classicPauseMenus;
    j["ExperimentalLevelBot"] = experimentalLevelBot;
    j["OnlyReadyLevels"] = onlyReadyLevels;
    j["ShowMissingThemes"] = showMissingThemes;
    static constexpr const char* kFontNames[] = {"Default", "Mario", "MarioMaker", "Pixel"};
    j["HeaderFont"] = kFontNames[std::clamp(headerFont, 0, 3)];
    j["Dialogue"] = pressToTalk ? "PressToTalk" : "Automatic";
    j["PauseMusic"] = pauseMusic == PauseMusicOff ? "Off" : pauseMusic == PauseMusicKeep ? "Keep" : "Lower";
    j["Profile"] = profile::toJson(profile::current());  // R6 (ours): name, flag, avatar
    j["Stats"] = stats::toJson(stats::current());  // D3 (ours): the profile screen's counters
    j["Shop"] = shop::toJson(shop::state());  // coins spent, coupons, bought costumes (the title Shop icon)
    j["Mail"] = mail::toJson(mail::state());  // which mails are read / deleted (the title Mail icon)
    nlohmann::ordered_json k;
    for (int a = 0; a < kActionCount; ++a) k[actionName(a)] = SDL_GetKeyName(keys[a]);
    j["InputKeyCode"] = k;
    nlohmann::ordered_json pj;
    for (int a = 0; a < kActionCount; ++a) {
        nlohmann::ordered_json list = nlohmann::ordered_json::array();
        for (int b : pad[a])
            if (b >= 0) list.push_back(padButtonToken(b));
        pj[actionName(a)] = list;
    }
    j["InputJoyCode"] = pj;
    j["Joypad"] = {{"UseJoypad", usePad}, {"UseAxis", padAxis}};
    return j.dump(2) + "\n";
}

bool GameConfig::fromJson(std::string_view text) {
    const nlohmann::json j = nlohmann::json::parse(text, nullptr, /*allow_exceptions=*/false);
    if (!j.is_object()) return false;
    auto num = [&](const char* key, int& out, int lo, int hi) {
        if (auto it = j.find(key); it != j.end() && it->is_number_integer()) out = std::clamp(it->get<int>(), lo, hi);
    };
    auto flag = [&](const char* key, bool& out) {
        if (auto it = j.find(key); it != j.end() && it->is_boolean()) out = it->get<bool>();
    };
    num("VolumeBGM", volumeBGM, 0, 100);
    num("VolumeSE", volumeSE, 0, 100);
    num("ZoomFactor", zoom, 1, kMaxZoom);
    flag("BorderlessWindow", fullscreen);
    if (auto it = j.find("WindowRect"); it != j.end() && it->is_array() && it->size() == 4) {
        int v[4] = {};
        bool good = true;
        for (int i = 0; i < 4; ++i) {
            if (!(*it)[i].is_number_integer()) { good = false; break; }
            v[i] = std::clamp((*it)[i].get<int>(), -100000, 100000);
        }
        if (good && v[2] >= 200 && v[3] >= 150) {  // a usable size; anything else is ignored (centred at ZoomFactor)
            windowX = v[0];
            windowY = v[1];
            windowW = v[2];
            windowH = v[3];
            flag("WindowMaximized", windowMaximized);
        }
    }
    flag("WallJump", wallJump);
    flag("SpentBlocksVanish", spentBlocksVanish);
    if (j.contains("UiScalePercent")) {
        num("UiScalePercent", uiScalePercent, 50, 125);
    } else if (int old = -1; j.contains("UiScale")) {  // once: a config from before the slider
        num("UiScale", old, 0, 2);
        if (old >= 0) uiScalePercent = migrateUiScale(old);
    }
    uiScalePercent = std::clamp((uiScalePercent + 2) / 5 * 5, 50, 125);  // the slider's steps
    num("AspectRatio", viewMode, 0, 2);
    int version = 1;
    num("ConfigVersion", version, 1, 1000);
    if (version < 2 && viewMode == 0) viewMode = 1;  // Beta 1 / 2 default Original -> Fill, once
    num("ZoomPercent", zoomPercent, 50, 200);
    editorScaleSaved = j.contains("EditorScalePercent");
    num("EditorScalePercent", editorScalePercent, 50, 200);
    editorScalePercent = std::clamp((editorScalePercent + 2) / 5 * 5, 50, 200);  // the slider's steps
    flag("SkipStageIntro", skipStageIntro);
    flag("EnableAltBgms", altMusic);
    flag("ContinueBGMIfDifficultLevel", keepMusicHard);
    num("AlwaysRun", alwaysRun, -1, 1);  // N-25: -1 automatic, 0 / 1 set by hand
    if (auto it = j.find("TitleMusic"); it != j.end() && it->is_string()) titleMusic = it->get<std::string>();
    flag("loadHDTexture", hdTextures);
    flag("ShowHitboxes", showHitboxes);
    flag("PanAfterWarps", panAfterWarps);
    flag("PerformanceMode", performanceMode);
    flag("Stickman3D", stickman3d);
    if (!stickman3d) wonder3d = false;  // Off was chosen for everything ("Stickman3D" false) before "Backdrop3DAll" existed
    flag("Backdrop3DAll", wonder3d);  // "Wonder3D", "Wonder3DOn" and "Wonder3DGL" are ignored: each wrote its day's default for everyone
    flag("ShowFps", showFps);
    flag("ShowRealtimeTimer", showRealtimeTimer);
    num("ScreenShakeStrength", screenShakeStrength, 0, 100);
    flag("ShowInputs", showInputs);
    num("ShowInputsType", showInputsType, 0, 2);
    num("ButtonHints", buttonHints, 0, 3);
    num("ShowInputsPosition", showInputsPosition, 0, 4);
    num("SpinJumpKeyType", spinJumpKeyType, 0, 2);
    num("AirSpinKeyType", airSpinKeyType, 0, 2);
    flag("SimpleTitleText", simpleTitleText);
    num("RoughMovement", roughMovement, 0, 2);
    num("LimitSpriteCount", limitSpriteCount, 0, 2);
    num("ObjectShadow", objectShadow, 0, 2);
    flag("ReduceMotion", reduceMotion);
    flag("HelperTips", helperTips);
    flag("TouchControls", touchControls);
    flag("Stereo3D", stereo3d);
    num("Stereo3DDepth", stereoDepth, 1, 5);
    flag("CheckForUpdates", checkUpdates);
    flag("NeoarcPictures", neoarcPictures);
    flag("PixelGrid", pixelPerfect);
    num("FrameRate", frameRate, 0, 2);
    flag("VSync", vsync);
    if (auto it = j.find("HudStyle"); it != j.end() && it->is_string()) perGameHud = it->get<std::string>() != "Multiverse";
    // Beta 6 #24b (Anthony): the Camera option is gone, always the Revival camera. A saved "CameraMode" (0 Original from
    // the old row or the version-3 move) is ignored and silently becomes Revival; save() writes 1 back.
    cameraMode = 1;
    if (auto it = j.find("OnlineServer"); it != j.end() && it->is_string() && it->get<std::string>().rfind("http", 0) == 0)
        onlineServer = it->get<std::string>();
    if (auto it = j.find("DeviceKey"); it != j.end() && it->is_string() && it->get<std::string>().size() <= 64)
        deviceKey = it->get<std::string>();
    for (auto [key, out] : {std::pair<const char*, std::string*>{"BugReportDiscordUrl", &bugReportDiscordUrl},
                            std::pair<const char*, std::string*>{"CommunityDiscordUrl", &communityDiscordUrl}})
        if (auto it = j.find(key); it != j.end() && it->is_string()) {
            const std::string s = it->get<std::string>();
            if (s.empty() || (s.rfind("https://", 0) == 0 && s.size() <= 300)) *out = s;  // "" = no link (hides the button)
        }
    if (auto it = j.find("LastVersionSeen"); it != j.end() && it->is_string() && it->get<std::string>().size() <= 32)
        lastVersionSeen = it->get<std::string>();
    flag("TutorialOffered", tutorialOffered);
    flag("EditorTipsShown", editorTipsShown);
    flag("MenuTourDone", menuTourDone);
    flag("WelcomeBackPending", welcomeBackPending);
    if (auto it = j.find("TextOutline"); it != j.end()) {
        if (it->is_boolean()) textOutline = 0;  // Beta 4 saved a bool (on = Auto): outlines are off by default now
        else if (it->is_string()) textOutline = it->get<std::string>() == "On" ? 1 : 0;  // "Auto" (old default) and "Off" both mean off
    }
    num("UiAccent", uiAccent, 0, 5);
    flag("ChallengeExcludeHDGameTheme", challengeNoHd);
    num("UiTheme", uiTheme, 0, 9);
    // Ignore legacy MenuLook values from before the row was removed (#55).
    bool list = false;
    flag("ClassicHome", list);
    if (list) homeLayout = 1;
    num("HomeLayout", homeLayout, 0, 2);
    if (auto it = j.find("Logo"); it != j.end() && it->is_string()) logo = titlelogo::normalise(it->get<std::string>());
    if (auto it = j.find("MenuFont"); it != j.end() && it->is_string()) {
        const std::string s = it->get<std::string>();
        menuFont = s == "HD" ? 1 : s == "Pixel" ? 2 : 0;
    }
    flag("MenuAnimations", menuAnimations);
    flag("ShortStyleNames", shortStyleNames);  // missing: Off (full names)
    flag("ClassicPauseMenus", classicPauseMenus);  // missing: Off (the modern kit pause menu in every style)
    flag("DustEffects", dustEffects);  // missing in an old config: stays true (On)
    flag("RunSpeedMeter", runSpeedMeter);  // missing: stays true (On, like SMB3)
    flag("ExperimentalLevelBot", experimentalLevelBot);
    flag("OnlyReadyLevels", onlyReadyLevels);  // missing: stays true (On)
    flag("ShowMissingThemes", showMissingThemes);  // missing: stays false (hidden)
    if (auto it = j.find("HeaderFont"); it != j.end() && it->is_string()) {
        const std::string s = it->get<std::string>();
        headerFont = s == "Mario" ? 1 : s == "MarioMaker" ? 2 : s == "Pixel" ? 3 : 0;
    }
    if (auto it = j.find("Dialogue"); it != j.end() && it->is_string()) pressToTalk = it->get<std::string>() != "Automatic";
    if (auto it = j.find("PauseMusic"); it != j.end() && it->is_string()) {
        const std::string s = it->get<std::string>();
        pauseMusic = s == "Off" ? PauseMusicOff : s == "Keep" ? PauseMusicKeep : PauseMusicLower;
    }
    if (auto it = j.find("Character"); it != j.end() && it->is_string() && character::isName(it->get<std::string>()))
        character = it->get<std::string>();
    if (auto it = j.find("Language"); it != j.end() && it->is_string() && !it->get<std::string>().empty())
        language = it->get<std::string>();
    if (auto it = j.find("Profile"); it != j.end() && it->is_object()) profile::setCurrent(profile::fromJson(*it));
    if (auto it = j.find("Stats"); it != j.end()) stats::setCurrent(stats::fromJson(*it));
    if (auto it = j.find("Mail"); it != j.end()) mail::setState(mail::fromJson(*it));
    if (auto it = j.find("Shop"); it != j.end()) shop::setState(shop::fromJson(*it));
    if (auto it = j.find("InputKeyCode"); it != j.end() && it->is_object())
        for (int a = 0; a < kActionCount; ++a)
            if (auto k = it->find(actionName(a)); k != it->end() && k->is_string()) {
                const SDL_Keycode code = SDL_GetKeyFromName(k->get<std::string>().c_str());
                if (code != SDLK_UNKNOWN) bind(a, code);
            }
    if (auto it = j.find("InputJoyCode"); it != j.end() && it->is_object()) {
        for (int a = 0; a < kActionCount; ++a) {
            const auto k = it->find(actionName(a));
            if (k == it->end()) continue;
            PadBinding list{-1, -1};
            int n = 0;
            auto add = [&](const nlohmann::json& v) {
                if (!v.is_string() || n >= kPadSlots) return;
                const int b = padButtonFromToken(v.get<std::string>());
                if (b >= 0 && b != list[0]) list[n++] = b;
            };
            if (k->is_array()) for (const auto& v : *k) add(v);
            else add(*k);
            if (n == 0) continue;
            // Take the buttons from whichever actions had them, so a button never drives two actions.
            for (int b : list)
                if (b >= 0)
                    if (int o = actionForPad(b); o >= 0 && o != a)
                        for (int& x : pad[o]) if (x == b) x = -1;
            pad[a] = list;
        }
        for (PadBinding& p : pad)
            if (p[0] < 0) std::swap(p[0], p[1]);
    }
    if (auto it = j.find("Joypad"); it != j.end() && it->is_object()) {
        if (auto f = it->find("UseJoypad"); f != it->end() && f->is_boolean()) usePad = f->get<bool>();
        if (auto f = it->find("UseAxis"); f != it->end() && f->is_boolean()) padAxis = f->get<bool>();
    }
    return true;
}

namespace {
// config.json (settings + the profile) is good when it parses as a JSON object.
bool jsonObjectText(std::string_view s) { return nlohmann::json::parse(s.begin(), s.end(), nullptr, false).is_object(); }
}  // namespace

bool GameConfig::load(const std::string& path) {
    // A damaged config.json (crash, power loss) falls back to config.json.bak, the last good copy (Vfs.h).
    std::string text;
    if (!vfs::readFileSafe(path, text, jsonObjectText)) return false;
    return fromJson(text);
}

bool GameConfig::save(const std::string& path) const {
    // tmp + flush + rename (Vfs.h): a kill mid-save (Android in the background, a crash, power loss) never empties it;
    // the previous good copy stays as config.json.bak.
    return vfs::writeFileSafe(path, toJson(), jsonObjectText);
}

}  // namespace mvr
