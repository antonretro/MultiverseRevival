#include "engine/platform/Vfs.h"
#include "engine/platform/LittleEndian.h"
#include <SDL.h>
#include <SDL_image.h>
#include <miniz.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#ifdef __3DS__
#include "platform/3ds/N3dsRender.h"
#endif
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace fs = std::filesystem;

namespace mvr::vfs {
namespace {

constexpr char kMagic[8] = {'M', 'V', 'R', 'P', 'A', 'C', 'K', '1'};
constexpr int kFooter = 32;  // u64 pack start, u64 index offset, u64 index size (all from the file start), magic

struct File { uint64_t off = 0, stored = 0, raw = 0; uint8_t method = 0; };  // method 0 = stored, 1 = zlib
struct Child { std::string name; bool dir = false; int64_t size = 0; };

struct Pack {
    bool tried = false, on = false;
    std::string baseKey;  // lower-case generic base folder with a trailing '/'
    std::ifstream f;
    SDL_RWops* rw = nullptr;  // Android: the pack is an uncompressed APK asset, read in place
    std::mutex m;
    std::unordered_map<std::string, File> files;  // lower-case relative path -> blob
    std::unordered_map<std::string, std::vector<Child>> dirs;  // lower-case relative folder ("" = base) -> children
};
Pack& pack() { static Pack p; return p; }

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// Lower-case, '/'-separated (generic_string keeps backslashes on some MinGW builds).
std::string keyText(const fs::path& p) {
    std::string s = lower(p.lexically_normal().string());
    std::replace(s.begin(), s.end(), '\\', '/');
    return s;
}

std::string genericBase(const fs::path& base) {
    std::string b = keyText(base);
    if (b.empty() || b.back() != '/') b += '/';
    return b;
}

// The pack key of a path, or false when it is not under the exe's folder.
bool keyOf(const fs::path& p, std::string& key) {
    Pack& pk = pack();
    if (!pk.on) return false;
    std::error_code ec;
    // On 3DS/Wii U (POSIX std::filesystem), "sdmc:/..." and "sd:/..." report is_absolute() == false;
    // calling fs::absolute() prepends CWD and breaks matching against pk.baseKey ("sdmc:/3ds/...").
    const std::string raw = p.string();
    const bool hasDevPrefix = raw.find(":/") != std::string::npos;
    const fs::path a = (p.is_absolute() || hasDevPrefix) ? p : fs::absolute(p, ec);
    std::string s = keyText(a);
    while (!s.empty() && s.back() == '/') s.pop_back();
    if (s + '/' == pk.baseKey) { key.clear(); return true; }
    if (s.size() <= pk.baseKey.size() || s.compare(0, pk.baseKey.size(), pk.baseKey) != 0) return false;
    key = s.substr(pk.baseKey.size());
    return true;
}

const File* packFile(const fs::path& p) {
    std::string k;
    if (!keyOf(p, k)) return nullptr;
    auto it = pack().files.find(k);
    return it != pack().files.end() ? &it->second : nullptr;
}

bool packDir(const fs::path& p) {
    std::string k;
    return keyOf(p, k) && pack().dirs.count(k);
}

bool readPack(const File& fl, std::vector<uint8_t>& out) {
    Pack& pk = pack();
    std::vector<uint8_t> blob(fl.stored);
    {
        std::lock_guard<std::mutex> lock(pk.m);
        if (pk.rw) {
            if (SDL_RWseek(pk.rw, static_cast<Sint64>(fl.off), RW_SEEK_SET) < 0) return false;
            if (!blob.empty() && SDL_RWread(pk.rw, blob.data(), 1, blob.size()) != blob.size()) return false;
        } else {
            pk.f.clear();
            pk.f.seekg(static_cast<std::streamoff>(fl.off));
            if (!pk.f.read(reinterpret_cast<char*>(blob.data()), static_cast<std::streamsize>(blob.size()))) return false;
        }
    }
    if (fl.method == 0) { out = std::move(blob); return true; }
    out.resize(fl.raw);
    mz_ulong n = static_cast<mz_ulong>(fl.raw);
    if (mz_uncompress(out.data(), &n, blob.data(), static_cast<mz_ulong>(blob.size())) != MZ_OK || n != fl.raw) return false;
    return true;
}

fs::path exePath() {
#ifdef _WIN32
    wchar_t buf[MAX_PATH * 4];
    const DWORD n = GetModuleFileNameW(nullptr, buf, static_cast<DWORD>(std::size(buf)));
    return n ? fs::path(std::wstring(buf, n)) : fs::path();
#else
    std::error_code ec;
    return fs::read_symlink("/proc/self/exe", ec);
#endif
}

// The pack is little-endian (tools/make_pack.py '<'): read byte by byte so big-endian PowerPC (Wii, Wii U) mounts it.
template <class T> T rd(const uint8_t*& p) { return readLEAdvance<T>(p); }

}  // namespace

namespace {
// Reads the footer + index through `readAt` (offset, buffer, bytes) and fills the pack's tables.
template <class ReadAt> bool mountWith(ReadAt readAt, int64_t size, const std::string& name) {
    Pack& pk = pack();
    if (size < kFooter) return false;
    uint8_t foot[kFooter];
    if (!readAt(static_cast<uint64_t>(size - kFooter), foot, kFooter) || std::memcmp(foot + 24, kMagic, 8) != 0) return false;
    const uint8_t* q = foot;
    const uint64_t start = rd<uint64_t>(q), indexOff = rd<uint64_t>(q), indexSize = rd<uint64_t>(q);
    if (indexOff + indexSize > static_cast<uint64_t>(size)) return false;
    std::vector<uint8_t> index(indexSize);
    if (!readAt(indexOff, index.data(), static_cast<size_t>(indexSize))) return false;
    const uint8_t* p = index.data();
    const uint8_t* end = p + index.size();
    const uint32_t count = rd<uint32_t>(p);
    pk.files.reserve(count);
    std::unordered_set<std::string> seenDirs{""};
    pk.dirs[""];
    for (uint32_t i = 0; i < count && p < end; ++i) {
        const uint16_t len = rd<uint16_t>(p);
        const std::string rel(reinterpret_cast<const char*>(p), len);
        p += len;
        File fl;
        fl.off = start + rd<uint64_t>(p);
        fl.stored = rd<uint64_t>(p);
        fl.raw = rd<uint64_t>(p);
        fl.method = rd<uint8_t>(p);
        const std::string key = lower(rel);
        pk.files[key] = fl;
        // Register the file in its folder and every folder up to the base.
        size_t slash = rel.rfind('/');
        std::string parent = slash == std::string::npos ? "" : key.substr(0, slash);
        pk.dirs[parent].push_back({slash == std::string::npos ? rel : rel.substr(slash + 1), false, static_cast<int64_t>(fl.raw)});
        while (!parent.empty() && seenDirs.insert(parent).second) {
            slash = parent.rfind('/');
            const std::string up = slash == std::string::npos ? "" : parent.substr(0, slash);
            const size_t from = slash == std::string::npos ? 0 : slash + 1;
            pk.dirs[up].push_back({rel.substr(from, parent.size() - from), true, 0});
            parent = up;
        }
    }
    SDL_Log("vfs: %u packed files mounted from %s", count, name.c_str());
    return true;
}
}  // namespace

bool mount(const fs::path& file, const fs::path& base) {
    Pack& pk = pack();
    pk.tried = true;
    std::ifstream f(file, std::ios::binary);
    if (!f) return false;
    f.seekg(0, std::ios::end);
    const int64_t size = f.tellg();
    auto readAt = [&f](uint64_t off, void* dst, size_t n) {
        f.clear();
        f.seekg(static_cast<std::streamoff>(off));
        return static_cast<bool>(f.read(static_cast<char*>(dst), static_cast<std::streamsize>(n)));
    };
    if (!mountWith(readAt, size, file.string())) return false;
    pk.f = std::move(f);
    pk.baseKey = genericBase(base);
    pk.on = true;
    return true;
}

bool mountSelf() {
    if (pack().tried) return pack().on;
#ifdef __3DS__
    // On 3DS, loose FAT32 files incur an FS IPC round-trip per stat/open (10-30 s boot).
    // Mounting a single MultiverseRevival.pak in sdmc:/3ds/MultiverseRevival/ keeps the whole index in RAM.
    const fs::path base = baseDir();
    const fs::path pak = base / "MultiverseRevival.pak";
    std::error_code ec;
    return fs::exists(pak, ec) && mount(pak, base);
#elif defined(__WIIU__)
    // Wii U (Beta 5): like the 3DS, all data in one MultiverseRevival.pak in the SD folder (wiiu/apps/multiverse/), so the
    // ~20k loose files are not stat'ed / opened one by one over the SD bus. The index stays in RAM. Loose files still work
    // when there is no pak. Kept under 2 GB by tools/make_release.ps1 (newlib's 32-bit seeks on this CPU).
    const fs::path base = baseDir();
    const fs::path pak = base / "MultiverseRevival.pak";
    std::error_code ec;
    if (fs::exists(pak, ec) && mount(pak, base)) return true;
    pack().tried = true;
    return false;
#elif defined(__WII__)
    // Wii: the same single pack, next to boot.dol on the SD card or a USB drive (apps/MultiverseRevival/, from the Homebrew
    // Channel). Loose files on FAT through libfat are as slow as on the 3DS, and the Wii has ~88 MB: never loose files.
    const fs::path base = baseDir();
    const fs::path pak = base / "MultiverseRevival.pak";
    // No fs::exists() first: on libfat std::filesystem's status() fails for files that open fine (seen in Dolphin);
    // mount() opens the file itself and says no when it isn't there.
    if (mount(pak, base)) return true;
    std::error_code ec;
    SDL_Log("vfs: can't mount %s (fs::exists says %d: %s)", pak.string().c_str(), fs::exists(pak, ec) ? 1 : 0,
            ec.message().c_str());
    pack().tried = true;
    return false;
#elif defined(__ANDROID__)
    // The pack ships as assets/mvr.pack (stored, not deflated, so seeks are cheap); SDL opens relative paths from
    // the APK's assets. Its paths are relative to baseDir() (internal storage), where loose files would sit.
    Pack& pk = pack();
    pk.tried = true;
    SDL_RWops* rw = SDL_RWFromFile("mvr.pack", "rb");
    if (!rw) { SDL_Log("vfs: no mvr.pack asset: %s", SDL_GetError()); return false; }
    auto readAt = [rw](uint64_t off, void* dst, size_t n) {
        return SDL_RWseek(rw, static_cast<Sint64>(off), RW_SEEK_SET) >= 0 && SDL_RWread(rw, dst, 1, n) == n;
    };
    if (!mountWith(readAt, SDL_RWsize(rw), "assets/mvr.pack")) { SDL_RWclose(rw); return false; }
    pk.rw = rw;
    pk.baseKey = genericBase(baseDir());
    pk.on = true;
    return true;
#else
    const fs::path exe = exePath();
    if (exe.empty()) return false;
    if (mount(exe, exe.parent_path())) return true;  // the one-file build: the pack is appended to this exe
    // The split build (docs/updates.md): a small exe plus its data in MultiverseRevival.pak next to it, so an update that only
    // changes the exe is a ~10 MB download. The pak is a pack file like the appended one (tools/make_pack.py with an empty exe).
    const fs::path pak = exe.parent_path() / "MultiverseRevival.pak";
    std::error_code ec;
    return fs::exists(pak, ec) && mount(pak, exe.parent_path());
#endif
}

bool mounted() { return pack().on; }

#ifdef __WII__
static std::string& wiiAppDirRef() { static std::string d; return d; }
const std::string& wiiAppDir() { return wiiAppDirRef(); }
void setWiiAppDir(const char* argv0) {
    if (!argv0) return;
    std::string s = argv0;
    const size_t colon = s.find(":/");
    const size_t slash = s.find_last_of('/');
    if (colon == std::string::npos || slash == std::string::npos || slash < colon) return;  // Dolphin's -e gives no device path
    wiiAppDirRef() = s.substr(0, slash + 1);
}
#endif
size_t packFileCount() { return pack().files.size(); }

std::string baseDir() {
    static const std::string dir = [] {
#ifdef __WIIU__
        const char* sd_candidates[] = {
            "fs:/vol/external01/wiiu/apps/multiverse/",
            "sd:/wiiu/apps/multiverse/",
            "fs:/vol/content/",
            nullptr
        };
        for (int i = 0; sd_candidates[i]; ++i) {
            std::error_code ec;
            if (fs::exists(std::string(sd_candidates[i]) + "data_folders.txt", ec) ||
                fs::exists(std::string(sd_candidates[i]) + "MultiverseRevival.pak", ec)) {  // Beta 5: the data is in the pak
                return std::string(sd_candidates[i]);
            }
        }
#endif
        std::string d;
#ifdef __WII__
        // The Homebrew Channel starts boot.dol with argv[0] = "sd:/apps/<folder>/boot.dol" (or "usb:/..."): app/main.cpp
        // passes that folder in through setWiiAppDir() before anything reads files. Without it: sd:, then usb:.
        if (!wiiAppDir().empty()) return wiiAppDir();
        for (const char* c : {"sd:/apps/MultiverseRevival/", "usb:/apps/MultiverseRevival/"}) {
            std::error_code ec;
            if (fs::exists(std::string(c) + "MultiverseRevival.pak", ec)) return std::string(c);
        }
        return std::string("sd:/apps/MultiverseRevival/");
#endif
#ifdef __3DS__
        return std::string("sdmc:/3ds/MultiverseRevival/");  // data_folders.txt, Data/, config and MyLevels (README: 3DS)
#endif
#ifdef __ANDROID__
        // No exe folder on Android: internal app storage is both the pack's base and the writable folder.
        if (const char* in = SDL_AndroidGetInternalStoragePath()) d = std::string(in) + "/";
        return d;
#endif
        if (char* b = SDL_GetBasePath()) { d = b; SDL_free(b); }
        return d;
    }();
    return dir;
}

std::string userDir() {
    static const std::string dir = [] {
        const std::string base = baseDir();
        if (!base.empty()) {
            const fs::path probe = fs::path(base) / ".mvr_write_test";
            bool ok = static_cast<bool>(std::ofstream(probe, std::ios::binary));
            std::error_code ec;
            fs::remove(probe, ec);
            if (ok) return base;
        }
        std::string d;
        if (const char* app = std::getenv("APPDATA")) d = (fs::path(app) / "MultiverseRevival").string() + "\\";
        else if (const char* home = std::getenv("HOME")) d = (fs::path(home) / ".multiverse_revival").string() + "/";
        else return base;
        std::error_code ec;
        fs::create_directories(d, ec);
        return d;
    }();
    return dir;
}

#ifdef __3DS__
// 3DS: every look-up on the SD card costs milliseconds and the game asks the same questions each frame, so the answers
// for the read-only game data (Data/ and Ours/ under the app folder) are kept: 0 = missing, 1 = file, 2 = folder.
static int sdKind(const fs::path& p) {
    static std::mutex m;
    static std::unordered_map<std::string, int> known;
    const std::string k = p.generic_string();
    const bool cache = k.find("/Data/") != std::string::npos || k.find("/Ours/") != std::string::npos;
    if (cache) {
        std::lock_guard<std::mutex> lock(m);
        if (auto it = known.find(k); it != known.end()) return it->second;
    }
    std::error_code ec;
    const fs::file_status st = fs::status(p, ec);
    const int kind = ec || !fs::exists(st) ? 0 : fs::is_directory(st) ? 2 : 1;
    if (cache) {
        std::lock_guard<std::mutex> lock(m);
        known[k] = kind;
    }
    return kind;
}
#endif

bool exists(const fs::path& p) {
    if (packFile(p) || packDir(p)) return true;
#ifdef __3DS__
    return sdKind(p) != 0;
#endif
    std::error_code ec;
    return fs::exists(p, ec);
}

bool isDir(const fs::path& p) {
    if (packDir(p)) return true;
#ifdef __3DS__
    return sdKind(p) == 2;
#endif
    std::error_code ec;
    return fs::is_directory(p, ec);
}

bool isFile(const fs::path& p) {
    if (packFile(p)) return true;
#ifdef __3DS__
    return sdKind(p) == 1;
#endif
    std::error_code ec;
    return fs::is_regular_file(p, ec);
}

int64_t fileSize(const fs::path& p) {
    if (const File* f = packFile(p)) return static_cast<int64_t>(f->raw);
    std::error_code ec;
    const auto n = fs::file_size(p, ec);
    return ec ? -1 : static_cast<int64_t>(n);
}

bool read(const fs::path& p, std::vector<uint8_t>& out) {
    if (const File* f = packFile(p)) return readPack(*f, out);
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return true;
}

bool readText(const fs::path& p, std::string& out) {
    std::vector<uint8_t> b;
    if (!read(p, b)) return false;
    out.assign(b.begin(), b.end());
    return true;
}

SDL_RWops* openRW(const fs::path& p) {
    if (!packFile(p)) return SDL_RWFromFile(p.string().c_str(), "rb");
    std::vector<uint8_t> b;
    if (!read(p, b)) return nullptr;
    void* mem = SDL_malloc(b.empty() ? 1 : b.size());
    if (!mem) return nullptr;
    std::memcpy(mem, b.data(), b.size());
    SDL_RWops* rw = SDL_RWFromConstMem(mem, static_cast<int>(b.size()));
    if (!rw) { SDL_free(mem); return nullptr; }
    rw->close = [](SDL_RWops* c) -> int {  // the buffer goes with the stream
        SDL_free(c->hidden.mem.base);
        SDL_FreeRW(c);
        return 0;
    };
    return rw;
}

SDL_Surface* loadSurface(const fs::path& p) {
    SDL_RWops* rw = openRW(p);
    return rw ? IMG_Load_RW(rw, 1) : nullptr;
}

#ifdef __3DS__
// 3DS: tools/make_3ds_data.py stores pictures too big for the console's memory at a fraction of their size and marks
// them with a PNG text chunk "MVR3DS" = "<width> <height>" (the original size). The texture keeps the original size, so
// the game draws it exactly as before; the GPU renderer stores the small picture (SDL_N3DS_SetNextTextureScale).
static bool pngOriginalSize(const std::vector<uint8_t>& b, int& w, int& h) {
    size_t at = 8;
    while (at + 12 <= b.size()) {
        const uint32_t len = (uint32_t(b[at]) << 24) | (uint32_t(b[at + 1]) << 16) | (uint32_t(b[at + 2]) << 8) | b[at + 3];
        const char* type = reinterpret_cast<const char*>(&b[at + 4]);
        if (std::memcmp(type, "IDAT", 4) == 0 || at + 12 + len > b.size()) return false;
        if (std::memcmp(type, "tEXt", 4) == 0 && len > 7 && std::memcmp(&b[at + 8], "MVR3DS", 7) == 0) {
            const std::string v(reinterpret_cast<const char*>(&b[at + 15]), len - 7);
            return std::sscanf(v.c_str(), "%d %d", &w, &h) == 2 && w > 0 && h > 0;
        }
        at += 12 + len;
    }
    return false;
}

SDL_Texture* loadTexture(SDL_Renderer* r, const fs::path& p) {
    std::vector<uint8_t> b;
    if (!read(p, b) || b.empty()) return nullptr;
    int ow = 0, oh = 0;
    const bool shrunk = pngOriginalSize(b, ow, oh);
    SDL_Surface* raw = IMG_Load_RW(SDL_RWFromConstMem(b.data(), static_cast<int>(b.size())), 1);
    if (!raw) return nullptr;
    SDL_Texture* tex = nullptr;
    if (!shrunk || raw->w <= 0) {
        tex = SDL_CreateTextureFromSurface(r, raw);
    } else if (SDL_Surface* s = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_ABGR8888, 0)) {
        const int scale = (ow + s->w - 1) / s->w;
        SDL_N3DS_SetNextTextureScale(scale);
        tex = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, ow, oh);
        if (tex) {
            SDL_UpdateTexture(tex, nullptr, s->pixels, s->pitch);
            SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
        }
        SDL_FreeSurface(s);
    }
    SDL_FreeSurface(raw);
    return tex;
}
#else
SDL_Texture* loadTexture(SDL_Renderer* r, const fs::path& p) {
    SDL_RWops* rw = openRW(p);
    return rw ? IMG_LoadTexture_RW(r, rw, 1) : nullptr;
}
#endif

static std::vector<Entry> listUncached(const fs::path& dir);

std::vector<Entry> list(const fs::path& dir) {
#ifdef __3DS__
    // 3DS: listing a folder on the SD card takes many milliseconds and some screens ask every frame (the editor's style
    // list): listings of the read-only game data (Data/ and Ours/) are kept, like sdKind above.
    static std::mutex listMutex;
    static std::unordered_map<std::string, std::vector<Entry>> listed;
    const std::string key = dir.generic_string();
    if (key.find("/Data/") != std::string::npos || key.find("/Ours/") != std::string::npos) {
        {
            std::lock_guard<std::mutex> lock(listMutex);
            if (auto it = listed.find(key); it != listed.end()) return it->second;
        }
        std::vector<Entry> out = listUncached(dir);
        std::lock_guard<std::mutex> lock(listMutex);
        listed[key] = out;
        return out;
    }
#endif
    return listUncached(dir);
}

static std::vector<Entry> listUncached(const fs::path& dir) {
    std::vector<Entry> out;
    std::unordered_set<std::string> names;
    std::string k;
    if (keyOf(dir, k))
        if (auto it = pack().dirs.find(k); it != pack().dirs.end())
            for (const Child& c : it->second) {
                out.push_back({dir / c.name, c.dir, c.size});
                names.insert(lower(c.name));
            }
    std::error_code ec;
    for (fs::directory_iterator d(dir, ec), end; !ec && d != end; d.increment(ec)) {
        const std::string n = d->path().filename().string();
        if (names.count(lower(n))) continue;
        std::error_code e2;
        const bool isD = d->is_directory(e2);
        out.push_back({d->path(), isD, isD ? 0 : static_cast<int64_t>(d->file_size(e2))});
    }
    return out;
}

std::vector<Entry> listRecursive(const fs::path& dir) {
    std::vector<Entry> out;
    for (Entry& e : list(dir)) {
        if (e.dir) {
            auto sub = listRecursive(e.full);
            out.insert(out.end(), std::make_move_iterator(sub.begin()), std::make_move_iterator(sub.end()));
        } else {
            out.push_back(std::move(e));
        }
    }
    return out;
}

}  // namespace mvr::vfs
