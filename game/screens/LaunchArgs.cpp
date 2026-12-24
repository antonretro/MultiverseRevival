// Command line of MultiverseRevival (D1b: was the top of main() in app/main.cpp).
#include "game/screens/LaunchArgs.h"
#include <SDL.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>
#include "engine/assets/StyleCatalog.h"
#include "engine/platform/Vfs.h"
#include "game/packs/Beta6Data.h"
#include "engine/platform/Window.h"
#include "engine/ui/Anim.h"
#include "app/Version.h"
#include "game/packs/PackMount.h"
#include "game/packs/PackHandoff.h"
#ifdef __3DS__
#include "platform/3ds/N3dsSystem.h"
#endif

namespace mvr {

std::vector<std::string> listedDataFolders() {
    std::vector<std::string> out;
    const std::string base = vfs::baseDir();
    std::string text;
    if (base.empty() || !vfs::readText(base + "data_folders.txt", text)) return out;
    for (size_t start = 0, end; start < text.size(); start = end + 1) {
        end = text.find('\n', start);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(start, end - start);
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (line.empty() || line.front() == '#') continue;
        std::filesystem::path dir(line);
        if (dir.is_relative()) dir = std::filesystem::path(base) / dir;
        out.push_back(dir.string());
    }
    return out;
}

const std::vector<std::string>& launchValueFlags() {
    static const std::vector<std::string> kFlags = {
        "--snapshot", "--pan", "--editor-style", "--levels", "--stage-clear", "--editor-level", "--record", "--bot-result",
        "--play-level", "--dialogue-shot", "--game-over", "--intro", "--play", "--hud-style", "--attract-style", "--pad-script",
        "--profile-layout", "--profile-style", "--size"};
    return kFlags;
}

// Flags followed by a value (the loop below): their value is never read as a pack file.
static bool takesValue(const std::string& a) {
    const std::vector<std::string>& f = launchValueFlags();
    return std::find(f.begin(), f.end(), a) != f.end();
}

LaunchArgs parseLaunchArgs(int argc, char** argv) {
    LaunchArgs la;
    {
        // Beta 7 theme packs (game/packs/PackMount.h): ThemePacks/*.mvrpack join over the base data first, so a data folder
        // that only a pack has (Data/v7.8 from SMB3.mvrpack) is found below. main() calls this right after vfs::mountSelf(),
        // on the same thread (vfs::mount's rule).
        packs::ScanOptions packOpt;
        packOpt.gameVersion = MVR_VERSION;
#if defined(__3DS__) || defined(__WII__) || defined(__WIIU__)
        packOpt.measureFolders = false;  // one stat per file on SD cards
#endif
        // Upgrading from Beta 6 (game/packs/Beta6Data.h): an old exe / pak beside the game keeps its styles (Data/ only),
        // mounted first so a downloaded theme pack lays itself over it.
        packs::mountBeta6Data(vfs::baseDir());
        // A .mvrpack given on the command line (double-click / "Open with", plan step 3b): installed before the mount
        // below, so it is in use from this start. Nothing is mounted yet, so nothing is "in use". This runs before the
        // window exists (no frozen window); a game that is already open gets the file instead (PackHandoff.h).
        {
            std::vector<std::filesystem::path> files;
            bool flags = false;
            for (int i = 1; i < argc; ++i) {
                if (!argv[i]) continue;
                if (argv[i][0] == '-' && argv[i][1] == '-') flags = true;
                if (takesValue(argv[i])) { ++i; continue; }  // "--play-level x.mvrpack": a flag's value, not a pack
                if (packs::isPackFileArg(std::filesystem::u8path(argv[i]))) files.push_back(std::filesystem::u8path(argv[i]));
            }
            // Test / snapshot / tool runs (any "--" flag) never take part: no mutex, no hand-off either way. A player's
            // start has no flags (double-click, Start menu, a file opened with the game).
            if (flags) packs::skipHandoff();
            if (packs::anotherGameRunning() && !files.empty() && packs::handOffFiles(files)) {
                SDL_Log("packs: %u file(s) handed to the game that is already open", static_cast<unsigned>(files.size()));
                la.handedOff = true;
                return la;
            }
            std::vector<std::filesystem::path> dirs = packs::themePacksDirs();
            if (dirs.empty()) dirs.push_back(std::filesystem::path(vfs::userDir()) / "ThemePacks");
            if (packs::ownsHandoff()) packs::removeStaleFileParts(dirs);  // an install cut off by a hard kill (first game only)
            for (const std::filesystem::path& file : files) {
                const packs::FileInstall r = packs::installPackFile(file, dirs, {}, packOpt);
                SDL_Log("packs: install %s: %s", packs::pathText(file).c_str(),
                        r.ok ? packs::pathText(r.dest).c_str() : r.needsConfirm ? "needs the player's OK" : r.error.c_str());
                if (r.needsConfirm) { la.packFilesToConfirm.push_back({file, r.id, r.name}); continue; }
                la.packFileNotes.push_back(r.ok ? (r.alreadyThere ? r.name + " is already installed."
                                                                   : "Installed " + r.name + " from file!")
                                                : "Could not install " + packs::pathText(file.filename()) + ": " + r.error);
                if (r.ok && !r.needs.empty())  // checked at the title; a waiting update (.new) is not mounted live
                    la.packFileNeeds.push_back({r.name, r.needs, r.waiting ? std::filesystem::path() : r.dest, r.id, r.version});
            }
        }
        packs::mountInstalled(packs::themePacksDirs(), vfs::baseDir(), packOpt);
    }
    std::vector<std::string>& dataDirs = la.dataDirs;
    std::string& snapshotDir = la.snapshotDir;
    bool& startInEditor = la.startInEditor;
    std::string& editorStyle = la.editorStyle;
    int& startInLevels = la.startInLevels;
    bool& startInProfile = la.startInProfile;
    std::string& profileStyle = la.profileStyle;
    std::string& profileLayout = la.profileLayout;
    bool &startInOptions = la.startInOptions, &startInKitDemo = la.startInKitDemo;
    std::string &startPlayStyle = la.startPlayStyle, &forceHudStyle = la.forceHudStyle;
    std::string& attractStyle = la.attractStyle;
    int &forceW = la.forceW, &forceH = la.forceH;
    double& snapshotPan = la.snapshotPan;
    snapshotPan = mvr::Window::kVirtualWidth;
    std::vector<std::string> args(argc > 1 ? argv + 1 : argv, argc > 1 ? argv + argc : argv);  // a 3dsx can start with argc 0
#ifdef __3DS__
    for (const std::string& a : mvr::n3ds::sdArgs()) args.push_back(a);  // args.txt on the SD card (no command line there)
#endif
#if defined(__WII__) || defined(__WIIU__)
    // args.txt in the app's folder (Wii: next to boot.dol; Wii U: next to MultiverseRevival.pak). "MVR_NAME=value" words are
    // the dev switches that are environment variables on a PC. (Dolphin's -e passes no arguments; the Homebrew Channel's meta.xml <arguments> work too):
    // e.g. "--editor" or "--play SMB" for the emulator checks (tools/dolphin_hidden.ps1). Words; '#' skips one.
    if (FILE* f = std::fopen((vfs::baseDir() + "args.txt").c_str(), "r")) {
        char word[512];
        while (std::fscanf(f, "%511s", word) == 1)
            if (char* eq = std::strncmp(word, "MVR_", 4) == 0 ? std::strchr(word, '=') : nullptr) {
                *eq = 0;
                setenv(word, eq + 1, 1);
            } else if (word[0] != '#') args.push_back(word);
        std::fclose(f);
    }
#endif
    for (size_t i = 0; i < args.size(); ++i) {
        const std::string& a = args[i];
        if (a == "--snapshot" && i + 1 < args.size()) snapshotDir = args[++i];
        else if (a == "--pan" && i + 1 < args.size()) snapshotPan = std::atof(args[++i].c_str());
        else if (a == "--editor") startInEditor = true;
        else if (a == "--editor-style" && i + 1 < args.size()) { startInEditor = true; editorStyle = args[++i]; }
        else if (a == "--levels" && i + 1 < args.size()) startInLevels = std::atoi(args[++i].c_str());
        else if (a == "--options") startInOptions = true;
        else if (a == "--levels-discord") la.startOnDiscord = true;
        else if (a == "--my-levels") la.startInMyLevels = true;
        else if (a == "--stage-clear" && i + 1 < args.size()) la.startStageClear = args[++i];
        else if (a == "--editor-level" && i + 1 < args.size()) la.editorLevel = args[++i];
        else if (a == "--record" && i + 1 < args.size()) la.recordFile = args[++i];
        else if (a == "--bot-watch") la.botWatch = true;
        else if (a == "--bot-result" && i + 1 < args.size()) la.botResultFile = args[++i];
        else if (a == "--play-level" && i + 1 < args.size()) la.playLevel = args[++i];
        else if (a == "--dialogue-shot" && i + 1 < args.size()) la.startDialogueShot = args[++i];
        else if (a == "--game-over" && i + 1 < args.size()) la.startGameOver = args[++i];
        else if (a == "--classic-menus") la.classicMenus = true;
        else if (a == "--intro" && i + 1 < args.size()) la.startIntro = args[++i];
        else if (a == "--hidden") la.hidden = true;
        else if (a == "--play" && i + 1 < args.size()) startPlayStyle = args[++i];
        else if (a == "--hud-style" && i + 1 < args.size()) forceHudStyle = args[++i];
        else if (a == "--attract-style" && i + 1 < args.size()) attractStyle = args[++i];
        else if (a == "--kit-demo") startInKitDemo = true;
        else if (a == "--pad-script" && i + 1 < args.size()) la.padScript = args[++i];
        else if (a == "--profile") startInProfile = true;
        else if (a == "--profile-layout" && i + 1 < args.size()) profileLayout = args[++i];
        else if (a == "--profile-style" && i + 1 < args.size()) profileStyle = args[++i];
        else if (a == "--anim-slow") mvr::anim::setTimeScale(0.25f);  // UI animation at 1/4 speed (section 17.4)
        else if (a == "--size" && i + 1 < args.size()) {
            const std::string v = args[++i];
            const size_t xpos = v.find('x');
            if (xpos != std::string::npos) { forceW = std::atoi(v.c_str()); forceH = std::atoi(v.c_str() + xpos + 1); }
        }
        else if (packs::isPackFileArg(std::filesystem::u8path(a))) continue;  // installed above
        else dataDirs.push_back(a);
    }
    if (dataDirs.empty())
        if (const char* env = std::getenv("MVR_DATA")) {
            std::string list = env;
            for (size_t start = 0, end; start <= list.size(); start = end + 1) {
                end = list.find(';', start);
                if (end == std::string::npos) end = list.size();
                if (end > start) dataDirs.push_back(list.substr(start, end - start));
            }
        }
    // Double-click play: without arguments, read data_folders.txt next to the exe (one game folder per line,
    // '#' starts a comment). The first folder is the primary one, like on the command line.
    if (dataDirs.empty())
        for (const std::string& dir : listedDataFolders()) {
            // A listed folder that is neither on disk nor in a mounted pack is skipped quietly (Beta 5: e.g. the
            // Wonder add-on pak left out of a build); dropping the add-on in later brings it back.
            if (!mvr::vfs::exists(dir)) {
                SDL_Log("data folder not found, skipped: %s", dir.c_str());
                la.missingDataDirs.push_back(dir);
                continue;
            }
            dataDirs.push_back(dir);
        }
    // Unpacked theme packs (ThemePacks/<id>/Data/<folder>): each copy goes in front of the same data folder.
    dataDirs = packs::withFolderPacks(dataDirs, mvr::vfs::baseDir(), packs::lastMount().folderPacks);
    // A "Styles" line (a folder of community style packs) is not a game folder: hand it to the style catalog.
    for (auto it = dataDirs.begin(); it != dataDirs.end();)
        if (mvr::StyleCatalog::looksLikePackDir(*it)) { mvr::StyleCatalog::addPackDir(*it); it = dataDirs.erase(it); }
        else ++it;
    // Ours (data/ours, "Ours" next to the exe): the original Stickman style ships with every build. It goes in as the LAST data
    // folder, so the real games' styles win everywhere and it only fills in what is missing; with no other data at all it is
    // the whole game (oursOnly), playable without the separate graphics download.
    {
        namespace fs = std::filesystem;
        const std::string base = mvr::vfs::baseDir();
        const fs::path tries[] = {fs::path(base) / "Ours", fs::path(base) / ".." / "data" / "ours", fs::path("data") / "ours"};
        for (const fs::path& p : tries) {
            if (!mvr::vfs::exists(p / "Resources" / "GameThemes" / "Stickman")) continue;
            const std::string canon = p.lexically_normal().generic_string();  // plain text compare: no disk calls (pak paths on 3DS)
            bool listed = false;
            for (const std::string& d : dataDirs) {
                if (fs::path(d).lexically_normal().generic_string() == canon) listed = true;
            }
            if (!listed) { la.oursOnly = dataDirs.empty(); dataDirs.push_back(p.string()); }
            else la.oursOnly = dataDirs.size() == 1;
            break;
        }
    }
    // Beta 7 base game: the primary folder (menus, HUD, fonts: Resources/Sprite) must hold the shared sprites. With no
    // Mario data, the first folder is CandyArcade's, which has only its GameThemes; Ours has its own FontPP / Hud /
    // UIElement, so it becomes the primary one. With Mario Core installed, Demo 2.1 is first and nothing moves.
    {
        namespace fs = std::filesystem;
        auto hasUi = [](const std::string& d) { return mvr::vfs::exists(fs::path(d) / "Resources" / "Sprite" / "FontPP.sprite"); };
        if (!dataDirs.empty() && !hasUi(dataDirs.front())) {
            const auto it = std::find_if(dataDirs.begin(), dataDirs.end(), hasUi);
            if (it != dataDirs.end()) std::rotate(dataDirs.begin(), it, it + 1);
        }
    }
    if (snapshotDir.empty())
        if (const char* env = std::getenv("MVR_SNAPSHOT")) snapshotDir = env;
    return la;
}

}  // namespace mvr
