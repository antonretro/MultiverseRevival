// Checks a single-file build's pack: mvr_vfs_check <MultiverseRevival.exe made by tools/make_pack.py>
// Mounts it as if it sat next to this exe, then reads data_folders.txt, styles, themes, levels, costumes (Paintra too),
// a sound and a picture only through the pack. Prints one line per check; exit 1 on any failure.
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <SDL_image.h>
#include <cstdio>
#include <filesystem>
#include "engine/assets/Level.h"
#include "engine/assets/StyleCatalog.h"
#include "engine/audio/SoundLibrary.h"
#include "engine/platform/Vfs.h"
#include "game/levels/LevelLibrary.h"
#include "game/player/Costume.h"

namespace fs = std::filesystem;
using namespace mvr;

static int fails = 0;
static void check(bool ok, const char* what, const std::string& detail = {}) {
    std::printf("%s %s %s\n", ok ? "ok  " : "FAIL", what, detail.c_str());
    if (!ok) ++fails;
}

int main(int argc, char** argv) {
    if (argc < 2) { std::printf("usage: mvr_vfs_check <single exe>\n"); return 2; }
    SDL_Init(0);
    const std::string base = vfs::baseDir();
    const bool mountedOk = vfs::mount(argv[1], base);
    check(mountedOk, "mount", std::to_string(vfs::packFileCount()) + " files");

    std::string text;
    check(vfs::readText(base + "data_folders.txt", text), "data_folders.txt");
    std::vector<std::string> dirs;
    for (size_t s = 0, e; s < text.size(); s = e + 1) {
        e = text.find('\n', s);
        if (e == std::string::npos) e = text.size();
        std::string l = text.substr(s, e - s);
        while (!l.empty() && (l.back() == '\r' || l.back() == ' ')) l.pop_back();
        if (!l.empty() && l[0] != '#') dirs.push_back((fs::path(base) / l).string());
    }
    check(dirs.size() >= 3, "data folders", std::to_string(dirs.size()));
    // Add-on folders (make_release.ps1 -AddonFolders, e.g. Data/Wonder) ship as their own .pak beside the exe, never in
    // the main pack: the extra arguments name them (their last folder part), and they are not checked here.
    auto isAddon = [&](const std::string& d) {
        const std::string leaf = fs::path(d).filename().string();
        for (int i = 2; i < argc; ++i)
            if (leaf == fs::path(argv[i]).filename().string()) return true;
        return false;
    };
    for (const auto& d : dirs) {
        if (isAddon(d)) { std::printf("skip add-on %s\n", d.c_str()); continue; }
        check(vfs::isDir(fs::path(d) / "Resources"), "  Resources in", d);
    }

    StyleCatalog cat;
    cat.setDataDirs(dirs);
    const auto styles = cat.styles();
    check(styles.size() >= 5, "styles", std::to_string(styles.size()));
    check(cat.themes("SMB").size() > 3, "SMB themes", std::to_string(cat.themes("SMB").size()));

    const auto levels = scanGameLevels(dirs);
    check(levels.size() > 100, "game levels", std::to_string(levels.size()));
    if (!levels.empty()) {
        bool ok = false;
        try { ok = loadLevel(levels.front().path).widthTiles > 0; } catch (...) {}
        check(ok, "load level", levels.front().path);
    }

    check(costume::available(dirs).size() > 50, "costumes", std::to_string(costume::available(dirs).size()));
    check(!costume::oursDir().empty(), "Ours folder", costume::oursDir());
    costume::Sheet paintra;
    check(costume::load(dirs, costume::kPaintra, paintra), "Paintra costume");
    SDL_Surface* png = vfs::loadSurface(paintra.sheet.image + ".png");
    check(png != nullptr, "Paintra picture");
    if (png) SDL_FreeSurface(png);

    SoundLibrary lib;
    const auto seDirs = SoundLibrary::styleDirs(dirs, "SMB", "", "Sound");
    const std::string coin = lib.findSound("coin", seDirs);
    check(!coin.empty(), "sound coin", coin);
    SDL_AudioSpec spec;
    Uint8* buf = nullptr;
    Uint32 len = 0;
    SDL_RWops* rw = vfs::openRW(coin);
    const bool wavOk = rw && SDL_LoadWAV_RW(rw, 1, &spec, &buf, &len) && len > 0;
    check(wavOk, "decode coin wav", std::to_string(len) + " bytes");
    if (buf) SDL_FreeWAV(buf);
    const auto bgmDirs = SoundLibrary::styleDirs(dirs, "SMB", "", "BGM");
    check(!bgmDirs.empty() && !vfs::list(bgmDirs.front()).empty(), "BGM folder", bgmDirs.empty() ? "" : bgmDirs.front());

    std::printf("%s\n", fails ? "FAILED" : "all ok");
    return fails ? 1 : 0;
}
