#pragma once
// One door for every game-data read. A single-file build carries its data folders as a pack appended to the exe
// (tools/make_pack.py; footer = pack start, index offset, index size, "MVRPACK1"). Pack paths are relative to the
// exe's folder, so "<exe dir>/Data/v7.8/Resources/Sprite/Mario.png" is found in the pack exactly where the loose file
// would be. Look-ups try the pack first, then the disk, so dev builds and data_folders.txt work unchanged.
// Writable things (config, MyLevels, caches) never go through here: they live in userDir().
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

struct SDL_RWops;
struct SDL_Surface;
struct SDL_Texture;
struct SDL_Renderer;

namespace mvr::vfs {

// Reads the pack appended to this exe, if any (call once at start; later calls do nothing). True when mounted.
// Call it on the main thread before any loader thread starts: the index is read without a lock afterwards, and
// packs are mounted only on the thread that called mountSelf (mount() from another thread is refused).
bool mountSelf();
// Mounts the pack appended to `file` with `base` as the folder its paths are relative to. Mounts stack (Beta 5): the
// first is the main data, later ones are add-ons laid over it (an add-on's path replaces the same path, new paths are
// added; folder listings merge). Every pack must use the same base. mountSelf() mounts the main pak and then every
// "MultiverseRevival.<Name>.pak" next to it (Android: the assets named in mvr_addons.txt); a missing add-on is silent.
// onlyPrefix (Beta 7): only the entries whose path starts with it (case folded), e.g. "Data/" of a Beta 6 exe kept next
// to the game (game/packs/Beta6Data.h): its old style data joins, its Ours/ never lays itself over the new game's files.
// Such a mount is FILL-ONLY: a path an earlier pack already has, or any file under a Data/<X> folder that is loose on
// disk in `base`, keeps the newer copy (review: the old exe never overrides the game's own data).
bool mount(const std::filesystem::path& file, const std::filesystem::path& base, const std::string& onlyPrefix = std::string());
// The files mounted so far (the main pack first), as given to mount() / found by mountSelf().
std::vector<std::string> mountedFiles();
int addonCount();  // packs mounted after the first
// Link entries (index method 2, Beta 7 theme packs): the entry's bytes are the path of a file an earlier mounted pack has
// (MarioCore); it mounts as that file under its own path. How many links found no target (their path is left out).
int missingLinks();
// Mounts "MultiverseRevival.<Name>.pak" from `dir` for each known add-on name (addonNames(), in that order) over what
// is mounted, paths relative to `base`. Other .pak files (a stray MultiverseRevival.old.pak) are never mounted. Returns
// how many mounted. mountSelf() calls it on each platform; a new platform branch only needs this call.
int mountAddons(const std::filesystem::path& dir, const std::filesystem::path& base);
const std::vector<std::string>& addonNames();  // known add-ons, e.g. "Wonder"
bool mounted();
size_t packFileCount();

// The exe's folder (SDL_GetBasePath), with a trailing separator.
std::string baseDir();
#ifdef __WII__
// Wii: the folder boot.dol was started from ("sd:/apps/MultiverseRevival/"), from argv[0]. Set it before the first baseDir().
void setWiiAppDir(const char* argv0);
const std::string& wiiAppDir();
#endif
// Where writable files go: the exe's folder when it can be written, else %APPDATA%\MultiverseRevival (made on demand).
std::string userDir();

// Read `to` whenever `from` is asked for (exists / isFile / fileSize / read / openRW, and listed in from's folder): a merged fan
// pack's preferred file stands in for the official style's (StyleCatalog, pack.json "preferFiles").
void redirect(const std::filesystem::path& from, const std::filesystem::path& to);
bool exists(const std::filesystem::path& p);  // file or folder, pack or disk
bool isDir(const std::filesystem::path& p);
bool isFile(const std::filesystem::path& p);
int64_t fileSize(const std::filesystem::path& p);  // -1 when missing
bool read(const std::filesystem::path& p, std::vector<uint8_t>& out);
bool readText(const std::filesystem::path& p, std::string& out);
SDL_RWops* openRW(const std::filesystem::path& p);  // whole file in memory; SDL_RWclose frees it
SDL_Surface* loadSurface(const std::filesystem::path& p);  // IMG_Load through the pack
SDL_Texture* loadTexture(SDL_Renderer* r, const std::filesystem::path& p);

// A folder's entries (pack and disk merged, pack first). Shaped like std::filesystem::directory_entry so loops stay.
struct Entry {
    std::filesystem::path full;
    bool dir = false;
    int64_t size = 0;
    const std::filesystem::path& path() const { return full; }
    bool is_directory() const { return dir; }
    bool is_regular_file() const { return !dir; }
    int64_t file_size() const { return size; }
};
std::vector<Entry> list(const std::filesystem::path& dir);
std::vector<Entry> listRecursive(const std::filesystem::path& dir);  // files only, every depth

// Writes a writable file (config, levels, saves) safely: the bytes go to "<path>.tmp", are flushed to the disk, then the
// tmp file is renamed over `path`. A kill or power loss mid-write leaves the old file whole, never an empty one (Beta 5).
// `path` is UTF-8. False (and no .tmp left behind) on any failure.
bool writeFileAtomic(const std::filesystem::path& path, const void* data, size_t size);
inline bool writeFileAtomic(const std::filesystem::path& path, const std::string& text) {
    return writeFileAtomic(path, text.data(), text.size());
}

// Save safety (1.0 polish, ours): every save of the profile / config, adventure saves, stage records and levels.
// writeFileSafe keeps the previous copy as the backup (default "<path>.bak") when it still passes `valid` (a damaged
// file never replaces a good backup), then writes `path` with writeFileAtomic; a NEW file drops any backup left by an
// older file of the same name. refreshBackup false: the main file only (frequent auto-saves, the backup stays).
// readFileSafe reads `path`, and when it EXISTS but is unreadable or fails `valid`, the backup (a missing file is not
// damaged: false); `usedBackup` says which. `valid` empty = "not empty".
using FileCheck = std::function<bool(std::string_view)>;
std::filesystem::path backupPathOf(const std::filesystem::path& path);  // "<path>.bak"
bool writeFileSafe(const std::filesystem::path& path, const void* data, size_t size, const FileCheck& valid = {},
                   const std::filesystem::path& backup = {}, bool refreshBackup = true);
inline bool writeFileSafe(const std::filesystem::path& path, const std::string& text, const FileCheck& valid = {},
                          const std::filesystem::path& backup = {}, bool refreshBackup = true) {
    return writeFileSafe(path, text.data(), text.size(), valid, backup, refreshBackup);
}
bool readFileSafe(const std::filesystem::path& path, std::string& out, const FileCheck& valid = {}, bool* usedBackup = nullptr,
                  const std::filesystem::path& backup = {});
// Files that were opened from their backup (readFileSafe, loadLevel): noted here (thread-safe), shown once by the game
// as "Recovered <name> from its backup (the last save was damaged)". takeRecovered empties the list.
void noteRecovered(const std::filesystem::path& path);
std::vector<std::string> takeRecovered();

}  // namespace mvr::vfs
