#include "game/screens/NoDataHelp.h"

#include <SDL.h>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>
#include "engine/platform/Vfs.h"

namespace fs = std::filesystem;

namespace mvr {

namespace {

constexpr const char* kPakName = "MultiverseRevival.pak";
// The Graphics Pack download (Anthony's Google Drive, "anyone with the link"): a zip with the pak and a readme.
constexpr const char* kGraphicsPackUrl = "https://drive.google.com/file/d/1yDMqE9YnEiktQAHmmdvgMUzJaWqYM5JR/view?usp=sharing";

// Looks for the pak in `dir` and up to `depth` folders below it (an extracted zip is often Downloads\<zip name>\<folder>\).
fs::path findPakIn(const fs::path& dir, int depth) {
    std::error_code ec;
    if (fs::is_regular_file(dir / kPakName, ec)) return dir / kPakName;
    if (depth <= 0) return {};
    for (fs::directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec), end; !ec && it != end;
         it.increment(ec)) {
        std::error_code ec2;
        if (!it->is_directory(ec2) || it->is_symlink(ec2)) continue;
        if (fs::path p = findPakIn(it->path(), depth - 1); !p.empty()) return p;
    }
    return {};
}

std::string exeFolder() {
    char* base = SDL_GetBasePath();
    const std::string folder = base ? base : "";
    if (base) SDL_free(base);
    return folder;
}

// Where a browser or Google Drive puts a download: Downloads, Desktop, Documents, and one folder deep in each
// (e.g. Downloads\Multiverse Revival\MultiverseRevival.pak).
fs::path findDownloadedPak() {
    const char* home = std::getenv("USERPROFILE");
    if (!home) home = std::getenv("HOME");
    if (!home) return {};
    for (const char* sub : {"Downloads", "Desktop", "Documents"})
        if (fs::path p = findPakIn(fs::path(home) / sub, 2); !p.empty()) return p;
    return {};
}

}  // namespace

bool offerFoundPak() {
#if defined(__WIIU__) || defined(__3DS__) || defined(__ANDROID__) || defined(__WII__)
    return false;
#else
    const std::string folder = exeFolder();
    if (folder.empty()) return false;
    const fs::path found = findDownloadedPak();
    if (found.empty()) return false;
    const std::string text = "Found the Graphics Pack:\n   " + found.string() + "\n\nMove it next to the game so it starts?\n   " +
                             folder;
    const SDL_MessageBoxButtonData buttons[] = {
        {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "No"},
        {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Yes, move it"},
    };
    const SDL_MessageBoxData box = {SDL_MESSAGEBOX_INFORMATION, nullptr, "Multiverse Revival: Graphics Pack found",
                                    text.c_str(), SDL_arraysize(buttons), buttons, nullptr};
    int pressed = 0;
    if (SDL_ShowMessageBox(&box, &pressed) != 0 || pressed != 1) return false;
    const fs::path dest = fs::path(folder) / kPakName;
    std::error_code ec;
    fs::rename(found, dest, ec);  // same drive: instant
    if (ec) {                     // another drive: copy, then remove the original
        ec.clear();
        fs::copy_file(found, dest, fs::copy_options::overwrite_existing, ec);
        if (ec) {
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Multiverse Revival",
                                     ("Couldn't move the Graphics Pack: " + ec.message() +
                                      "\n\nMove MultiverseRevival.pak next to the game yourself.").c_str(), nullptr);
            return false;
        }
        fs::remove(found, ec);
    }
    return vfs::mount(dest, fs::path(folder));
#endif
}

// Ours (open-source release): the code repo has no game data, so a fresh build starts without graphics. Instead of a
// bare error, say what to download and where it goes, with buttons for the download page and the exe's folder.
void showNoDataHelp() {
#if defined(__WIIU__) || defined(__WII__)
    SDL_Log("No game data! Put MultiverseRevival.pak (the Graphics Pack) in sd:/wiiu/apps/multiverse/");
#else
    const std::string folder = exeFolder();
    const std::string text =
        "The game's graphics, music and levels are missing.\n\n"
        "1. Download the Graphics Pack (MultiverseRevival.pak).\n"
        "2. Put it in this folder, next to the game (or just leave it in Downloads):\n   " + folder + "\n"
        "3. Start the game again.\n\n"
        "(Advanced: you can also point the game at a data folder with data_folders.txt or MVR_DATA.)";
    const SDL_MessageBoxButtonData buttons[] = {
        {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Close"},
        {0, 2, "Open folder"},
        {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Download"},
    };
    const SDL_MessageBoxData box = {SDL_MESSAGEBOX_INFORMATION, nullptr, "Multiverse Revival: Graphics Pack needed",
                                    text.c_str(), SDL_arraysize(buttons), buttons, nullptr};
    int pressed = 0;
    if (SDL_ShowMessageBox(&box, &pressed) != 0) return;
    if (pressed == 1) SDL_OpenURL(kGraphicsPackUrl);
    if (pressed == 2 && !folder.empty()) SDL_OpenURL(("file:///" + folder).c_str());
#endif
}

}  // namespace mvr
