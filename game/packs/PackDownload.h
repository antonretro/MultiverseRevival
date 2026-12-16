#pragma once
// Theme pack downloads (docs/BETA7_MODULAR_PLAN.md section 5): the signed list from themes.antonretro.com and one pack at
// a time into ThemePacks/, resumable, checked against the list's sha256. Everything here blocks: run it on a worker
// thread (the Theme Packs screen does). Nothing is unpacked: the .mvrpack is mounted as it is at the next start.
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>
#include <utility>

namespace mvr::packs {

// The list's address. Every platform but the Wii uses https; the Wii has no TLS, so it reads the plain-http copy, which
// is just as safe because the list is signed (PackCrypto.h) and every pack is checked against its sha256.
std::string defaultListUrl();
// "wii", "3ds" or "" (PC, Android, Wii U): which build of a pack this platform takes (packs.json "platforms").
std::string platformKey();

struct ListEntry {
    std::string id, kind, name, version, gameVersion, description, icon;
    std::vector<std::string> requires_, styles, credits;
    uint64_t size = 0;
    std::string sha256;
    std::vector<std::string> urls;  // as in the list (relative to the list's folder, or absolute)
};

struct PackList {
    std::string updated;
    std::vector<ListEntry> packs;
    const ListEntry* find(const std::string& id) const;
    // The style or core pack that carries `style` (its id, or one of its "styles": SMB is in MarioCore). nullptr if none.
    const ListEntry* findStyle(const std::string& style) const;
};

// Parses packs.json for `platform` ("" = the main build; a pack whose platforms.<platform> is null is left out, one with
// a platforms.<platform> entry takes that build's size, sha256 and urls). False + error for a list it can't read.
bool parsePackList(const std::string& json, const std::string& platform, PackList& out, std::string& error);

// `rel` against the folder of `listUrl` ("packs/X.mvrpack" next to ".../packs.json"); an absolute url is returned only
// when it is https on the list's own host or Google Drive's download host (the list's host may be http on the Wii).
std::string resolveUrl(const std::string& listUrl, const std::string& rel);

// Downloads packs.json and packs.json.sig, accepts the list only when the signature checks out, then keeps both in
// `cacheDir` (so the Theme Packs screen can show the last list offline). With no network, the cached list (if its
// signature still checks) is returned with `fromCache` set.
bool fetchPackList(const std::string& listUrl, const std::filesystem::path& cacheDir, PackList& out, std::string& error,
                   bool* fromCache = nullptr);

// The last signed list kept in `cacheDir` (no network). False when there is none or its signature does not check.
bool cachedPackList(const std::filesystem::path& cacheDir, PackList& out);

enum class DownloadResult { Ok, Offline, ServerError, BadChecksum, NoSpace, Cancelled, WriteError };
const char* downloadResultText(DownloadResult r);

// Progress: bytes on disk so far, total. Return false to cancel (the .part stays, the next call resumes it).
using ProgressFn = std::function<bool(uint64_t done, uint64_t total)>;

// Downloads one pack into `dir` as <id>.mvrpack: Range requests of `chunk` bytes appended to <id>.mvrpack.part (resumed
// from its size; a .part made for another sha256 starts over), then the sha256 of the whole file. A wrong checksum
// deletes the .part. When <id>.mvrpack is in use (mounted) the new file waits as <id>.mvrpack.new and replaces it at the
// next start (promotePending).
DownloadResult downloadPack(const ListEntry& e, const std::string& listUrl, const std::filesystem::path& dir,
                            const ProgressFn& progress, std::string& error, uint64_t chunk = 4u << 20);

// The pack's picture (list "icon", a small PNG next to the list) into `file`, unless it is already there. Only a PNG of
// at most 256 KB is kept; anything else is refused. True when `file` holds the picture.
bool downloadIcon(const ListEntry& e, const std::string& listUrl, const std::filesystem::path& file);

// Start-up, before the scan: every <name>.new in `dir` replaces <name> (an update downloaded while the old pack was open).
int promotePending(const std::filesystem::path& dir);

// Installed packs (id, its manifest version) that are current against the signed list (Beta 7 review): an installed
// pack whose version is older than the list's is left out, so it is fetched again (an update); one the list does not
// carry stays "have" (nothing to update it from). An empty installed version counts as current.
using InstalledVersions = std::vector<std::pair<std::string, std::string>>;
std::vector<std::string> upToDate(const PackList& list, const InstalledVersions& installed);
// True when `id` is installed but older than the list's version (the Theme Packs screen's "Update").
bool outdated(const PackList& list, const InstalledVersions& installed, const std::string& id);

// Ids in the order to fetch them for `want`: what each needs first (MarioCore before a style), each once, skipping ids
// in `have` (already installed and usable). Unknown ids are left out.
std::vector<std::string> downloadOrder(const PackList& list, const std::vector<std::string>& want,
                                       const std::vector<std::string>& have);

}  // namespace mvr::packs
