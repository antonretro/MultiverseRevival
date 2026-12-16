#pragma once
// Command line of MultiverseRevival (D1b: was the top of main()). See the top of app/main.cpp for the usage.
#include <filesystem>
#include <string>
#include <vector>

namespace mvr {

struct LaunchArgs {
    std::vector<std::string> dataDirs;
    // data_folders.txt lines skipped at start because nothing had them yet (Beta 7: a pack installed while the game runs
    // that brings one of these is used from the next start; tick says "restart").
    std::vector<std::string> missingDataDirs;
    // One line per .mvrpack given on the command line (double-click / "Open with"): "Installed SMB3!" or why not. Toasts.
    std::vector<std::string> packFileNotes;
    // .mvrpack files whose pack id is already installed from the server / officially: never replaced without asking.
    struct PackFileAsk { std::filesystem::path file; std::string id, name; };
    std::vector<PackFileAsk> packFilesToConfirm;
    // Packs installed from a file that need other packs (a style needs MarioCore): at the title the game offers what is
    // still missing then (AppContext::askPackNeeds).
    struct PackNeeds {
        std::string name;
        std::vector<std::string> needs;
        std::filesystem::path dest;  // the installed pack file: mounted once the download of its needs finishes
        std::string id, version;
    };
    std::vector<PackNeeds> packFileNeeds;
    // The game was already open: the .mvrpack files went to it (game/packs/PackHandoff.h); main() exits at once.
    bool handedOff = false;
    bool oursOnly = false;       // the only data folder is our own (Ours): no Nintendo graphics, the built-in Stickman style plays
    std::string snapshotDir;
    bool startInEditor = false;  // --editor: skip the title (testing)
    std::string editorStyle;     // --editor-style <SMW>: the opened level in that style (screenshot checks)
    int startInLevels = -1;      // --levels <0..2>: open LEVELS on that tab (testing / screenshots)
    bool startOnDiscord = false; // --levels-discord: ONLINE starts on the Discord server source (testing / screenshots)
    bool startInProfile = false;  // --profile [--profile-style SMW]: the stats screen (D3, screenshots)
    std::string profileStyle;
    std::string profileLayout;  // single | portrait | top | bottom (screenshots of the other devices' layouts)
    bool startInMyLevels = false;  // --my-levels: straight to MY LEVELS (screenshots)
    std::string startStageClear;   // --stage-clear <level file>: that level's STAGE CLEAR card (screenshots)
    std::string startDialogueShot;  // --dialogue-shot <level file>: play beside its first text and open it (screenshots)
    std::string startGameOver;      // --game-over <level file>: its free-play GAME OVER choice (screenshots)
    bool classicMenus = false;      // --classic-menus: Menu look Classic for this run (before / after shots)
    std::string editorLevel;       // --editor-level <level file>: that level open in the editor (testing / screenshots)
    std::string playLevel;         // --play-level <level file>: that level, playing at once (testing / screenshots)
    std::string startIntro;        // --intro <level file>: that level's stage intro card (screenshots; with --pad-script "wait N / shot")
    bool hidden = false;           // --hidden: the window is hidden (a screenshot run that must not pop up on the desktop)
    bool startInOptions = false, startInKitDemo = false;  // --options / --kit-demo (testing / screenshots, D1)
    std::string startPlayStyle, forceHudStyle;  // --play <style>: start the first level of that style; --hud-style pergame|multiverse (screenshots)
    std::string padScript;     // --pad-script <file>: a pad-only walk on a virtual controller (game/screens/PadScript.h)
    std::string recordFile;    // --record <file.mp4>: every frame, one per game tick, into a video through ffmpeg (AppFrame.cpp recordFrame)
    bool botWatch = false;     // --bot-watch: with --editor-level, start "Watch bot play" at once and quit when the bot is done
    std::string botResultFile; // --bot-result <file>: with --bot-watch, the bot's verdict written there at the end (tools/levelbot_video.py)
    std::string attractStyle;  // --attract-style SMW: the title's attract stage is the first level of that style (screenshots)
    int forceW = 0, forceH = 0;  // --size WxH: window size (screenshots at 720p / 1080p / 400x240)
    double snapshotPan = 0;  // --pan: where the second snapshot view is (pixels right of the start)
};

// Reads the command line (and args.txt on the 3DS SD card), then MVR_DATA, then data_folders.txt next to the exe; style
// pack folders go to the style catalog; MVR_SNAPSHOT.
LaunchArgs parseLaunchArgs(int argc, char** argv);

// The flags parseLaunchArgs reads a value after ("--play-level x.mvrpack": that value is never a pack file to install,
// and "Restart now" keeps it; packs::withoutPackFiles).
const std::vector<std::string>& launchValueFlags();
// The folders data_folders.txt lists, in order, made absolute (none dropped). Beta 7: a pack installed while the game
// runs can bring in a listed folder that was missing at start; it is used from the next start (tick says so).
std::vector<std::string> listedDataFolders();

}  // namespace mvr
