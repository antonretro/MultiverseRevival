#pragma once
#include <functional>
#include <string>
#include <vector>

// "Restart now" (Options > Wonder 3D backgrounds, Beta 6; Anthony: "Shouldn't it restart it for me?"): the renderer is
// picked before the window opens (app/main.cpp), so that option needs a fresh start. This starts a new copy of the game
// (the same exe, the same arguments, the same working folder) after the config is saved; the caller then quits cleanly.
// Windows, Linux, and Android 7-9 (N-14). It never waits for, signals or closes any other process.
namespace mvr::platform {
// Android: Wi-Fi drops broadcast packets unless the app holds a multicast lock, so a phone that hosts a LAN room takes one
// (game/screens/FriendPlay.h) and lets it go when the room closes. Nothing to do elsewhere.
void lanHosting(bool on);
}

namespace mvr::relaunch {

struct Plan {
    std::string exe;                // full path of the running exe (UTF-8)
    std::vector<std::string> args;  // the arguments after the exe (UTF-8), as the game got them
    std::string workDir;            // the working folder the game started in
};

// Records the running exe, its arguments and the working folder (AppContext calls it at start; launchPlan() does on first
// use otherwise; the game never changes its working folder). Windows: GetModuleFileNameW + GetCommandLineW (non-ASCII
// paths survive); Linux: /proc/self/exe + /proc/self/cmdline.
void captureLaunch();
const Plan& launchPlan();
bool supported();  // desktop builds, and Android 7-9 (N-14: the activity restarts itself; Android 10+ blocks it)
// N-14: leaving Theme Packs offers "Restart now?" only when a pack needs it, it was not asked yet this run, the game can
// restart itself, and (review) never from the editor (unsaved work) and never while another pack is still downloading.
inline bool offerRestart(bool needsRestart, bool askedBefore, bool canRestart, bool fromEditor, bool downloading) {
    return needsRestart && !askedBefore && canRestart && !fromEditor && !downloading;
}
// Android: true after a restart was scheduled; the process must exit once the game has quit cleanly (app/main.cpp).
bool exitAfterQuit();

// Windows command-line quoting (the rules CommandLineToArgvW / the MSVC and MinGW C runtimes undo).
std::string quoteArg(const std::string& a);
// The whole command line: the exe (as argv[0]) and every argument, quoted.
std::string commandLine(const Plan& p);

using Spawner = std::function<bool(const Plan&)>;
bool spawnProcess(const Plan& p);  // the real start (CreateProcessW / fork + exec); false when it did not start

// Saves first (`save` must return true, so the new copy reads the new setting), then starts the new copy. True: it
// started, and the caller should quit. False: nothing started (save or spawn failed); keep running.
bool restart(const std::function<bool()>& save, const Plan& plan, const Spawner& spawn = spawnProcess);

}  // namespace mvr::relaunch
