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
    // The Beta 7 base game (tools/make_base_data.py: "# packs-fill"): no Nintendo data. Its listed Data folders come from
    // Theme Packs later (missing ones are fine), the default style is CandyArcade (with its own coin sound), the built-in
    // stages are Candy Nights' 28 and costumes are packs. Checked as the base, not as the full game.
    bool baseGame = false;
    for (size_t s = 0, e; s < text.size(); s = e + 1) {
        e = text.find('\n', s);
        if (e == std::string::npos) e = text.size();
        std::string l = text.substr(s, e - s);
        while (!l.empty() && (l.back() == '\r' || l.back() == ' ')) l.pop_back();
        if (l.rfind("# packs-fill", 0) == 0) baseGame = true;
        if (!l.empty() && l[0] != '#') dirs.push_back((fs::path(base) / l).string());
    }
    if (baseGame) std::printf("base game (packs-fill): checked without the Theme Pack data\n");
    check(dirs.size() >= (baseGame ? 1u : 3u), "data folders", std::to_string(dirs.size()));
    // Add-on folders (make_release.ps1 -AddonFolders, e.g. Data/Wonder) ship as their own .pak beside the exe, never in
    // the main pack: the extra arguments name them (their last folder part), and they are not checked here.
    auto isAddon = [&](const std::string& d) {
        const std::string leaf = fs::path(d).filename().string();
        for (int i = 2; i < argc; ++i)
            if (leaf == fs::path(argv[i]).filename().string()) return true;
        return false;
    };
    int present = 0;
    for (const auto& d : dirs) {
        if (isAddon(d)) { std::printf("skip add-on %s\n", d.c_str()); continue; }
        const bool has = vfs::isDir(fs::path(d) / "Resources");
        if (baseGame && !has && fs::path(d).parent_path().filename() == "Data") {
            std::printf("skip %s (a Theme Pack brings it)\n", d.c_str());
            continue;
        }
        present += has;
        check(has, "  Resources in", d);
    }
    if (baseGame) check(present >= 1, "base data folders present", std::to_string(present));

    StyleCatalog cat;
    cat.setDataDirs(dirs);
    const auto styles = cat.styles();
    const std::string mainStyle = baseGame ? "CandyArcade" : "SMB";
    check(styles.size() >= (baseGame ? 1u : 5u), "styles", std::to_string(styles.size()));
    check(cat.themes(mainStyle).size() > (baseGame ? 0u : 3u), (mainStyle + " themes").c_str(),
          std::to_string(cat.themes(mainStyle).size()));

    const auto levels = scanGameLevels(dirs);
    check(levels.size() >= (baseGame ? 28u : 101u), "game levels", std::to_string(levels.size()));
    if (!levels.empty()) {
        bool ok = false;
        try { ok = loadLevel(levels.front().path).widthTiles > 0; } catch (...) {}
        check(ok, "load level", levels.front().path);
    }

    if (baseGame) std::printf("costumes %zu (Theme Packs bring the rest)\n", costume::available(dirs).size());
    else check(costume::available(dirs).size() > 50, "costumes", std::to_string(costume::available(dirs).size()));
    check(!costume::oursDir().empty(), "Ours folder", costume::oursDir());
    costume::Sheet paintra;
    check(costume::load(dirs, costume::kPaintra, paintra), "Paintra costume");
    SDL_Surface* png = vfs::loadSurface(paintra.sheet.image + ".png");
    check(png != nullptr, "Paintra picture");
    if (png) SDL_FreeSurface(png);

    SoundLibrary lib;
    const auto seDirs = SoundLibrary::styleDirs(dirs, mainStyle, "", "Sound");
    const std::string coin = lib.findSound("coin", seDirs);
    check(!coin.empty(), "sound coin", coin);
    SDL_AudioSpec spec;
    Uint8* buf = nullptr;
    Uint32 len = 0;
    SDL_RWops* rw = vfs::openRW(coin);
    const bool wavOk = rw && SDL_LoadWAV_RW(rw, 1, &spec, &buf, &len) && len > 0;
    check(wavOk, "decode coin wav", std::to_string(len) + " bytes");
    if (buf) SDL_FreeWAV(buf);
    const auto bgmDirs = SoundLibrary::styleDirs(dirs, mainStyle, "", "BGM");
    check(!bgmDirs.empty() && !vfs::list(bgmDirs.front()).empty(), "BGM folder", bgmDirs.empty() ? "" : bgmDirs.front());

    std::printf("%s\n", fails ? "FAILED" : "all ok");
    return fails ? 1 : 0;
}
