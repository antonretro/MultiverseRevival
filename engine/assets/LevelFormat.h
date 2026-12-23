#pragma once
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

// Level file kinds (#122, docs/MMR_FORMAT.md).
//
//   .mmr       "Multiverse Revival Map": every level Revival saves. "Multiverse Revival Map|" + MessagePack of the same
//              level JSON the .sfmb_map holds, plus a top-level "MMR" block ({"Format": 1}). Revival-only data (wings on
//              items, slopes, new objects and styles, MVR fields...) stays where it always was in that JSON.
//   .sfmb_map  the original's format (Demo 2.1, "Neoarc's bJson v0.1|"). Legacy: still opens (old, Discord and official
//              levels), written only by an explicit "Export for classic (2.1)", by the level-code / upload wire format,
//              and by the original-compat tool. Revival never saves over one: Save writes "<name>.mmr" next to it.
//   .map       older original formats (2019 JSON / encrypted). Opens, never written by a save (only by "Export for older versions").
//
// A folder holding both "X.mmr" and "X.sfmb_map" (a legacy level saved once in Revival) lists only X.mmr: the old file
// stays on disk untouched, as the classic copy.
namespace mvr::levelfile {

inline constexpr char kMmrExt[] = ".mmr";
inline constexpr char kClassicExt[] = ".sfmb_map";
inline constexpr char kOldMapExt[] = ".map";
inline constexpr char kMmrMagic[] = "Multiverse Revival Map|";  // file header, then MessagePack
inline constexpr char kMmrBlock[] = "MMR";                       // top-level key with the container's own data
inline constexpr int kMmrFormat = 1;                             // "MMR": {"Format": 1}

inline std::string lowerExt(const std::filesystem::path& p) {
    std::string e = p.extension().string();
    for (char& c : e) c = (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
    return e;
}

inline bool isMmrPath(const std::filesystem::path& p) { return lowerExt(p) == kMmrExt; }
inline bool isClassicPath(const std::filesystem::path& p) { return lowerExt(p) == kClassicExt; }

// Any extension a level file can have (.mmr, .sfmb_map, .map).
inline bool isLevelExt(const std::string& ext) {
    std::string e = ext;
    for (char& c : e) c = (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
    return e == kMmrExt || e == kClassicExt || e == kOldMapExt;
}
inline bool isLevelPath(const std::filesystem::path& p) { return isLevelExt(p.extension().string()); }

// The .mmr that replaced a legacy file in the same folder ("X.sfmb_map" / "X.map" -> "X.mmr"), when there is one.
// Lists skip a legacy file that has one, so a level saved once in Revival shows once.
inline bool hasMmrTwin(const std::filesystem::path& p) {
    if (isMmrPath(p)) return false;
    std::error_code ec;
    std::filesystem::path twin = p;
    twin.replace_extension(kMmrExt);
    return std::filesystem::exists(twin, ec);
}

// Whether "x.mmr" and "X.sfmb_map" name the same level: the file system's own rule. Windows (NTFS), the 3DS SD card
// (FAT32) and macOS (APFS default) ignore case; Linux / Android do not, where they are two different levels.
#if defined(_WIN32) || defined(__3DS__) || defined(__APPLE__)
inline constexpr bool kNamesIgnoreCase = true;
#else
inline constexpr bool kNamesIgnoreCase = false;
#endif

// A records key (a level file NAME such as "X.mmr", any case of the extension) -> the key its legacy file had
// ("X.sfmb_map"): best times and upload records of a level saved once in Revival carry over. "" for a non-.mmr key.
inline std::string legacyKeyOf(const std::string& key) {
    const size_t n = sizeof kMmrExt - 1;
    if (key.size() <= n) return std::string();
    std::string ext = key.substr(key.size() - n);
    for (char& c : ext) c = (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
    return ext == kMmrExt ? key.substr(0, key.size() - n) + kClassicExt : std::string();
}

// The same rule for a listing, without touching the disk (3DS: one stat per file is slow, CLAUDE.md): drops every
// legacy entry whose folder also lists "<stem>.mmr" (case ignored only where the file system ignores it, kNamesIgnoreCase).
// pathOf(item) -> std::filesystem::path. Order is kept.
template <class T, class PathOf>
void dropLegacyTwins(std::vector<T>& items, PathOf pathOf, bool ignoreCase = kNamesIgnoreCase) {
    auto key = [ignoreCase](const std::filesystem::path& p) {
        std::string k = (p.parent_path() / p.stem()).generic_string();
        if (ignoreCase)
            for (char& c : k) c = (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
        return k;
    };
    std::vector<std::string> mmr;
    for (const T& it : items)
        if (isMmrPath(pathOf(it))) mmr.push_back(key(pathOf(it)));
    if (mmr.empty()) return;
    std::vector<T> kept;
    kept.reserve(items.size());
    for (T& it : items) {
        const std::filesystem::path p = pathOf(it);
        bool twin = false;
        if (!isMmrPath(p))
            for (const auto& k : mmr)
                if (k == key(p)) { twin = true; break; }
        if (!twin) kept.push_back(std::move(it));
    }
    items = std::move(kept);
}

// True when "<dir>/<stem>" is taken by a level of any kind (a new .mmr must not hide a different legacy level).
inline bool stemTaken(const std::filesystem::path& dir, const std::string& stem) {
    std::error_code ec;
    for (const char* e : {kMmrExt, kClassicExt, kOldMapExt})
        if (std::filesystem::exists(dir / (stem + e), ec)) return true;
    return false;
}

inline bool isMmrBytes(const std::vector<uint8_t>& b) {
    const size_t n = sizeof kMmrMagic - 1;
    return b.size() >= n && std::memcmp(b.data(), kMmrMagic, n) == 0;
}

}  // namespace mvr::levelfile
