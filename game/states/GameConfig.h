#pragma once
#include <array>
#include <string>
#include <string_view>

namespace mvr {

// Player settings kept between runs: volumes, window, stage intro and key bindings.
// Saved as JSON. The key names follow Demo 2.1's Config.json fields (strings in its Mario.exe:
// "VolumeBGM", "VolumeSE", "ZoomFactor", "BorderlessWindow", "SkipStageIntro", "InputKeyCode";
// confirmed as names). Their value formats are not traced: volumes 0..100 match the 2019 pause
// controls (confirmed range), the rest is ours. Keys are stored by SDL key name ("Left", "Z").
// Game pad: "InputJoyCode" holds the pad buttons per action and "Joypad" {"UseJoypad", "UseAxis"} the switches
// (Demo 2.1 names, confirmed as strings; its own value layout is not traced). Buttons are stored by SDL's mapping
// names ("a", "dpleft", "leftshoulder"), up to two per action, e.g. "Run": ["x", "b"].
struct GameConfig {
    // kItem (1.0): the Item Box's stored item (stage card ItemBox, 0x20); LevelViewer's own key is A. Last, so a saved
    // config.json from before it keeps every other action as it was.
    enum Action { kLeft, kRight, kUp, kDown, kJump, kRun, kPause, kItem, kSpin, kActionCount };

    int volumeBGM = 100;   // 0..100
    int volumeSE = 100;    // 0..100
    int zoom = 3;          // window = 416x240 times this (1..kMaxZoom)
    bool fullscreen = false;
    // "WindowRect" [x, y, w, h] + "WindowMaximized" (Demo 2.1, 2019 and 7.8 save MarioConfig "WindowRect" / "WindowPlacement"):
    // the windowed game opens where and as big as it was. windowW 0 = none saved (centred at ZoomFactor). Desktop only.
    int windowX = 0, windowY = 0, windowW = 0, windowH = 0;
    bool windowMaximized = false;
    // UI size, a plain percentage (Options slider 50..125, steps of 5; Anthony: "why can't we just have a slider for
    // percentages" and "why does it keep changing the values"): saved as "UiScalePercent" and read back as is, never
    // remapped. 100 = the menus at a normal PC game's size (1080p: ~17 px body text), 125 = the largest (the menus' own
    // 240-unit design). The old "UiScale" preset (0 Normal, 1 Large, 2 Small) is read only when there is no
    // UiScalePercent yet (migrateUiScale), and never written again. Ours, not the original's.
    int uiScalePercent = 100;
    // Old "UiScale" -> the percentage that looks like it did before ship 66 (the HUD's whole-number scale: Small 100,
    // Normal 125, Large 125 - the largest that fits).
    static int migrateUiScale(int oldUiScale) { return oldUiScale == 2 ? 100 : 125; }
    // World view: 0 Original 416x240, 1 Fill (240 tall, window's aspect), 2 Large (engine/platform/Screen.h ViewMode).
    // Key "AspectRatio" is v7.8's option name (confirmed as a string); its value format is not traced, these are ours.
    // Default Fill (ours, 1.0 Beta 3): Original leaves black bars at the sides on 16:9 screens.
    int viewMode = 1;
    // "ZoomPercent" (ours; Options > Display > Zoom): the in-level zoom, 50..200, 100 = "Original" (the original's 416x240
    // view height, Screen.h). A plain number, saved and read back as is, never remapped.
    int zoomPercent = 100;
    // "EditorScalePercent" (ours, Beta 6.5 #1; Anthony Dec 10: "why not just make it percentages for the whole thing?"): the
    // level editor's size, 50..200 in steps of 5, 100 = the default (Screen.h editorPercent). A plain number, saved and read
    // back as is, never remapped. Options > Editor size and the editor's View > Editor size buttons both set it.
    int editorScalePercent = 100;
    // Not saved: true when the loaded config already had "EditorScalePercent". Without it the app carries the editor's
    // old Small / Medium / Large (editor_ui.json "Scale" 1 / 2 / 3) over once, as 85 / 100 / 120% (AppContext).
    bool editorScaleSaved = false;
    // "ConfigVersion" (ours): the settings format. Files without it (1.0 Beta 1 / 2) saved Original as the default
    // view; fromJson moves those to Fill once, and the next save writes the version so the choice sticks.
    static constexpr int kConfigVersion = 3;
    bool skipStageIntro = false;
    bool altMusic = false;       // "EnableAltBgms" (8.3.2): songs named "<Name>_Alt" play instead
    bool keepMusicHard = false;  // "ContinueBGMIfDifficultLevel" (Demo 2.1): LevelViewer::bgmMethod
    std::string titleMusic;  // empty = original, "shuffle" = random, otherwise a jukebox track path
    // HD textures: load "<name>@2x.png" next to a picture and draw it at half size (Demo path "%s\%s@2x.png" and
    // config key "loadHDTexture", both confirmed as strings; default on is ours).
    bool hdTextures = true;
    // Demo 2.1 MarioConfig options [C strings]: "ShowRealtimeTimer" (Never / Show: the stage's play time in the HUD) and
    // "ScreenShakeStrength" (0 no shake, 50 default, 100 twice as strong).
    bool showRealtimeTimer = false;
    int screenShakeStrength = 50;
    // Demo 2.1 MarioConfig "Controller Helper" options [C help texts, Config.sfmb_config defaults]:
    // "ShowInputs" (false), "ShowInputsType" 0 NES / 1 SNES / 2 SNES 2x (0), "ShowInputsPosition" 0 below the player /
    // 1 above / 2 screen bottom-left / 3 bottom-centre / 4 bottom-right (0);
    // "SpinJumpKeyType" / "AirSpinKeyType" 0 the Spin button / 1 Up + Jump (in the air: Jump) / 2 both (InputConfig
    // spinJumpType / airSpinType; 0 here, the Revival Spin button as before).
    bool showInputs = false;
    int buttonHints = 0;  // 0 off, 1 power-ups, 2 also ability cards, 3 all controls
    int showInputsType = 0;
    int showInputsPosition = 0;
    int spinJumpKeyType = 0;
    int airSpinKeyType = 0;
    // "SimpleTitleText" (2.1: "SFMB Beta" instead of the full name + " - <stage>"). Ours defaults to the simple title, which
    // the window has shown since Beta 5; off adds the version and the stage name.
    bool simpleTitleText = true;
    // "RoughMovement" (Demo 2.1 config +0xc8, FUN_0058ee50 [C]): 0 off, 1 the style's own setting (default), 2 always. On, the
    // sprite lambda (FUN_0059caf0) cuts each sprite's draw spot to a whole pixel while playing. No shipped 2.1 style turns it on.
    int roughMovement = 1;
    // "AlwaysRun" (ours, N-25): Mario moves as if Run were held. -1 = automatic (never touched: on for a TV box with no pad
    // attached, whose remote has no Run button), 0 off, 1 on (set by hand in Options; saved and never overridden). A Run
    // button still works either way (fireballs, carrying). autoAlwaysRun is not saved: AppContext sets it from the device.
    int alwaysRun = -1;
    bool autoAlwaysRun = false;
    bool runsAlways() const { return alwaysRun < 0 ? autoAlwaysRun : alwaysRun != 0; }
    // "LimitSpriteCount" (Demo 2.1 +0xcc, same three values): 2 caps the frame at 196 sprites; over it hazards, gizmos, items,
    // enemies, projectiles and pipes flicker (FUN_0059caf0 [C]). No shipped 2.1 style asks for it.
    int limitSpriteCount = 1;
    // "ObjectShadow" (Demo 2.1 +0xc0, the same three values; FUN_005959f0 [C]): a faint copy of every object 3 px down-right,
    // under the tiles. 1 = the style's ThemeSettings "ObjectShadow" (the 2.1 SMB file says false).
    int objectShadow = 1;
    bool wallJump = true;  // "WallJump" (ours: a player option): allows the wall slide + wall jump that a stage turns on with AbilityFlag bit 0x40 (original, v7.8 FUN_0068e9e0); off = never
    bool spentBlocksVanish = true;  // "SpentBlocksVanish" (ours): SM64 style - a hit ! box / brick breaks away (true) or leaves a grey used block (false)
    bool showHitboxes = false;  // "ShowHitboxes" (ours): draw collision boxes (Options > Show hitboxes, F3, MVR_SHOW_HITBOX)
    // "PanAfterWarps" (ours, Anthony b6): off (default) = after a door / pipe / warp the view is at the destination on the first
    // frame; on = the old one-tick slide of the view from the old spot (LevelViewer::setPanAfterWarps).
    bool panAfterWarps = false;
    // "PerformanceMode" (ours, Beta 5.5; Options > Performance mode): sharper @2x pictures and the theme's ground decorations are
    // skipped so weak machines keep 60 fps. On by default on the 3DS and Wii builds, off on PC.
#if defined(__3DS__) || defined(__WII__)
    bool performanceMode = true;
#else
    bool performanceMode = false;
#endif
    // "Stickman3D" (ours; Options > 3D backgrounds, PC only): Stickman's own built-in 3D world, Sketchbook Valley. On by default
    // (Anthony 2026-12-23), like the other styles' packs below; the option steps Stickman only > All styles > Off.
    bool stickman3d = true;
    int backdrop3dMode() const { return wonder3d ? 2 : stickman3d ? 1 : 0; }  // 0 off, 1 Stickman only, 2 all styles
    void setBackdrop3dMode(int m) { stickman3d = m > 0; wonder3d = m == 2; }
    // "Backdrop3DAll" (ours; Options > 3D backgrounds > All styles, PC only): draw the packs' live 3D backgrounds (Wonder, Mario 64)
    // with the OpenGL renderer when a Backdrop3D pack is installed. On by default (Anthony 2026-12-23: "make the 3d backgrounds
    // the like default"). The older keys "Wonder3D", "Wonder3DOn" and "Wonder3DGL" are ignored: they wrote the default of their
    // day into every config, so the new one would never reach those players. Without a pack, or when OpenGL does not come up,
    // Direct3D 11 and the 2D layers stay. Read before the window opens (restart to apply).
    bool wonder3d = true;
    bool showFps = false;       // "ShowFps" (ours, Beta 5.5; Options > FPS overlay): frames a second and frame time, top-left
    bool reduceMotion = false;  // "ReduceMotion" (ours): no editor style-switch sweep
    bool helperTips = false;  // "HelperTips" (ours, design pass): Bloq, the ?-block helper, tips in Options; off by default
    bool stereo3d = true;   // "Stereo3D" (ours): the 3DS 3D slider effect (Options > 3D effect, 3DS only)
    int stereoDepth = 3;    // "Stereo3DDepth" (ours): 1..5, how deep the 3D goes
    bool touchControls = false;  // "TouchControls" (ours): the touch overlay is always drawn (engine/platform/TouchControls.h)
    // "Character" (ours): Mario, Luigi, Toad or Peach (game/player/Character.h). A style can still limit it
    // (ThemeSettings "SupportedCharacters"); the level then plays as Mario.
    std::string character = "Mario";
    // "Language" (ours): the UI language code, "en" or a file in <ours>/lang (engine/ui/Lang.h).
    std::string language = "en";
    // "Profile" (ours, R6): the local player profile is not a field here; it is profile::current() (game/profile/Profile.h),
    // saved and loaded with the rest of this file.
    // "PixelGrid" (ours; Options > Pixel grid): on (default, "Retro") = the world at a whole-number scale of its
    // 416x240-style view, every picture on whole game pixels. Off ("Smooth") = free rendering at the window's real
    // resolution: the camera and every moving thing at sub-pixel positions (engine/platform/Screen.h, Interp.h).
    // The older key "PixelPerfect" (default off) is not read: configs move to Retro once.
    bool pixelPerfect = true;
    // "FrameRate" (ours; Options > Frame rate): 0 = 60 (one frame per tick), 1 = match the monitor (vsync: 60 / 144 /
    // 165 / 240 Hz, frames between ticks interpolated), 2 = Unlimited (no vsync). The game logic is 60 Hz in all three.
    enum FrameRate { Fps60 = 0, FpsMonitor = 1, FpsUnlimited = 2 };
    int frameRate = FpsMonitor;
    // "VSync" (ours; Options > Display > VSync): on (default) = frames wait for the screen, no tearing. Off = a frame
    // limiter at the Frame rate (60, the monitor's rate, or none for Unlimited); may tear. Logic stays 60 Hz.
    bool vsync = true;
    // "HudStyle" (ours; Options > Display > HUD style, Beta 5): "PerGame" (default) = each style's HUD laid out like its
    // real game; "Multiverse" = the original Multiverse arrangement. Both draw the style's own Hud art (game/ui/StyleHud).
    bool perGameHud = true;
    // "CameraMode" (ours): 0 Original (Demo 2.1's follow, confirmed), 1 Revival (look-ahead, calm vertical; ours).
    // Always 1 since Beta 6 #24b (Anthony: no Camera option, always Revival); load() ignores a saved value.
    int cameraMode = 1;
    // "OnlineServer" (ours): the level server's base URL (docs/server_api.md). "DeviceKey" (ours): a random id for this
    // install, made on first run; the server uses it to count one like or report per install. Not a secret, not personal.
    std::string onlineServer = "https://levels.antonretro.com";
    std::string deviceKey;
    // "BugReportDiscordUrl" (ours): the "Open Anthony's Discord" button of the "Bug report saved" window (the AntonRetro
    // Discord invite from antonretro.com); "" hides the button and says the link is coming soon. "CommunityDiscordUrl"
    // (ours): its "Open neoarc's Discord" button (the public Mario Multiverse server invite).
    // Only https:// links are kept (game/screens/BugReportDialog.h).
    // A link equal to its built-in default is not saved, so a later update can change the default.
    static constexpr const char* kDefaultBugReportDiscordUrl = "https://discord.gg/APt8GzusZj";
    static constexpr const char* kDefaultCommunityDiscordUrl =
        "https://discord.com/invite/mario-multiverse-public-927874561171677194";
    std::string bugReportDiscordUrl = kDefaultBugReportDiscordUrl;
    std::string communityDiscordUrl = kDefaultCommunityDiscordUrl;
    // "CheckForUpdates" (ours): ask <OnlineServer>/version.json once at startup (game/update/UpdateCheck.h). Options > Update check.
    bool checkUpdates = true;
    // "NeoarcPictures" (ours): LEVELS > ONLINE > neoarc's server shows each level's forum picture (from Discord's CDN). Options.
    bool neoarcPictures = true;
    // Beta 4 player-experience flags (ours). "LastVersionSeen": the MVR_VERSION whose What's new / welcome screen was shown
    // ("" = never: first launch, or a Beta 1-3 config). "TutorialOffered": the tutorial was offered once (Play / Adventure).
    // "EditorTipsShown": the first-time editor tips were shown.
    std::string lastVersionSeen;
    bool tutorialOffered = false;
    bool editorTipsShown = false;
    bool menuTourDone = false;  // "MenuTourDone" (Beta 7): the title's menu tour was shown (or skipped)
    bool welcomeBackPending = false;  // "WelcomeBackPending" (Beta 7): the Welcome back offer is still to be asked (no list yet: offline)
    // "TextOutline" (ours): the 1 px black outline round text and HUD pictures over the game world (Options > Text outline).
    // 0 Off (default, like 2.1), 1 On (outline). Saved as "On" / "Off"; the old "Auto" loads as Off.
    // an old true / false setting loads as Off.
    int textOutline = 0;
    // "UiAccent" (ours, D1): Options > Accent colour. 0 = follow the game style (docs/ui_design_system.md 1.3), 1..5 the fixed
    // colours of kit::Accent (AntonCut Red, Anton Blue, SMW Gold, Arcade Orange, Studio Purple).
    int uiAccent = 0;
    bool challengeNoHd = false;  // "ChallengeExcludeHDGameTheme" (v7.8 [C]): Challenge leaves out levels in an HD style
    int uiTheme = 0;  // UI theme for the menus and the editor (edlook::Id; 0 = Dark, the Modern default)
    // GH-55: the old "MenuLook" (the Beta 4 orange-box menus) has no Options row and is never read back; only --classic-menus
    // (screenshots) shows them for one run.
    // Options > Main menu (GH-77), the title's layout: 0 Cards, 1 List, 2 Original (Demo 2.1's picture grid); the order of
    // TitleScreen::Home. Saved as "HomeLayout"; "ClassicHome" (Beta 9: true = List) is still read, and written for it.
    int homeLayout = 0;
    // "Logo" (ours, Anthony 2026-12-08): Options > Video > Logo, the title / boot / credits logo. A plain string: "Auto"
    // (default, seasonal), "Revival", "Classic", "Christmas", "Halloween", "New Year", "Easter" (game/ui/TitleLogos.h).
    std::string logo = "Auto";
    // "HeaderFont" (ours, Beta 5.1 row 46): Options > Video > Font. 0 = Default, 1 = Mario (MARIO_Font_v3_Solid.otf),
    // 2 = Mario Maker (MARIOMAKER.otf), 3 = Pixel.
    // Anthony 2026-12-04: the Mario font is the default on HD systems (PC, Android, macOS, Linux, Wii U); the
    // low-res 3DS and Wii keep Default.
#if defined(__3DS__) || defined(__wii__)
    int headerFont = 0;
#else
    int headerFont = 1;
#endif
    // "MenuFont" (ours, b55): Options > Video > Menu text. 0 = Auto (HD on big screens / Android, Pixel on the small
    // 3DS / Wii screens), 1 = HD (smooth font at any size), 2 = Pixel (the game's bitmap font). Headers keep "HeaderFont".
    int menuFont = 0;
    // "MenuAnimations" (ours, b55): Options > Comfort > Menu animations. The ~0.15 s open of menus; off = they just appear.
    bool menuAnimations = true;
    // "DustEffects" (ours, Beta 6): Options > Comfort > Dust effects. On (default, and for configs saved before it existed) =
    // the Dust puffs (skids, landings, power-downs ...); Off = none are made.
    bool dustEffects = true;
    // "RunSpeedMeter" (ours, Beta 6 #118): Options > Video > Run speed meter. On (default, like SMB3) = the HUD's P-meter
    // arrows; Off = hidden, and the SMB3 bar's WORLD text gets their room.
    bool runSpeedMeter = true;
    // "ShortStyleNames" (ours, row 109): style names as codes (SMB3, NSMBU ...) instead of the full names. Off by default.
    bool shortStyleNames = false;
    // "ClassicPauseMenus" (ours, Anthony, Beta 6): Off (default) = the modern kit pause menu in every style, even one that ships its
    // own UIElement art (SMB1 Reimagined, Action Pack TV); On = that style art draws the pause / confirm box (the old path).
    bool classicPauseMenus = false;
    bool experimentalLevelBot = false;  // "ExperimentalLevelBot" (ours, #85): shows the Level Bot buttons in the editor; off by default
    // "OnlyReadyLevels" (ours, Beta 6): the LEVELS hub's "Only show ready levels" switch (game/levels/VerifiedLevels.h). On
    // (default) = only the Approved levels (parity/approved_levels.json) show in the GAME / ONLINE lists; Off = every level but
    // the broken ones, each marked Looks right / Differs from 2.1 / Not checked yet. Old: only the levels that look right next to Demo 2.1 (load + draw checks pass).
    bool onlyReadyLevels = true;
    bool showMissingThemes = false;  // "ShowMissingThemes" (ours, #110): list stages whose theme is not installed (greyed) instead of hiding them
    // "Dialogue" (ours, Anthony: "a button to press for dialogue ... or a setting"): Options > Game > Dialogue. true = Press
    // to talk (default): NPCs set to talk on touch and Speech Points wait for Up / a tap; false = Automatic (original).
    // Saved as "PressToTalk" / "Automatic".
    bool pressToTalk = true;
    // "PauseMusic" (ours, Beta 6; Options > Sound > Music when paused): what the stage music does while the pause menu is up.
    // Lower (default): fades to ~30% and back on Continue; Off: held silent, resumes where it was (Demo 2.1's own pause:
    // FMOD Channel::setPaused on the music channels, GameStatePause enter @00622940 [C]); Keep playing: unchanged.
    // Saved as "Lower" / "Off" / "Keep"; a config without the key (older builds) reads Lower.
    enum PauseMusicMode { PauseMusicLower, PauseMusicOff, PauseMusicKeep };
    int pauseMusic = PauseMusicLower;
    std::array<int, kActionCount> keys = defaultKeys();  // SDL_Keycode per action
    // Pad buttons per action (engine/platform/GamePad.h PadButton ids, -1 = none). Slot 0 is the one rebinding sets.
    static constexpr int kPadSlots = 2;
    using PadBinding = std::array<int, kPadSlots>;
    std::array<PadBinding, kActionCount> pad = defaultPad();
    bool usePad = true;   // "Joypad.UseJoypad"
    bool padAxis = true;  // "Joypad.UseAxis": the left stick moves like the d-pad

    static constexpr int kMaxZoom = 5;
    static std::array<int, kActionCount> defaultKeys();
    static std::array<int, kActionCount> viewerKeys();  // the keys the level code itself reads (not the player's bindings)
    static std::array<PadBinding, kActionCount> defaultPad();
    static const char* actionName(int action);  // "Left", "Jump", …

    // The action bound to a key, or -1.
    int actionForKey(int keycode) const;
    // The key to hand the level code for a key the player pressed (Play and the editor's play-test): a bound key becomes the level
    // code's own key of its action (Pause becomes Esc); a level-code key no action uses any more gives -1 (drop it); others stay.
    int levelKey(int keycode) const;
    // Binds `action` to `keycode`; another action that had the key gets this action's old key
    // (a swap), so no action is left without a key.
    void bind(int action, int keycode);
    // The action a pad button is bound to, or -1.
    int actionForPad(int button) const;
    // Binds `button` to `action` in slot 0 (replacing it; slot 1 stays). An
    // action that had the button loses it; if that leaves it with none it gets this action's old button (a swap).
    void bindPad(int action, int button);

    std::string toJson() const;
    // Fills fields found in `text`; unknown or bad values keep their defaults. False on bad JSON.
    bool fromJson(std::string_view text);
    bool load(const std::string& path);
    bool save(const std::string& path) const;
};

}  // namespace mvr
