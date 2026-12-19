#include "game/packs/ThemePack.h"

#include <miniz.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstring>
#include <fstream>
#include <map>
#include <optional>
#include <sstream>
#include <thread>
#include <tuple>
#include <nlohmann/json.hpp>

#include "engine/ui/Lang.h"
#include "engine/assets/Theme.h"
#include "engine/assets/LevelWriter.h"
#include "engine/assets/LandTiles.h"
#include <SDL_image.h>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
#include "game/update/UpdateCheck.h"

namespace fs = std::filesystem;

namespace mvr::packs {

namespace {

constexpr char kMagic[8] = {'M', 'V', 'R', 'P', 'A', 'C', 'K', '1'};
constexpr int kFooter = 32;                        // u64 pack start, u64 index offset, u64 index size, magic (Vfs.cpp)
constexpr uint64_t kMaxIndex = 64ull << 20;        // a theme pack's index is a few hundred KB; refuse silly sizes
constexpr size_t kMaxManifest = 1u << 20;          // pack.json is a few KB
constexpr const char* kManifestName = "pack.json";

std::string lower(std::string_view s) {
    std::string out(s);
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

bool iequals(std::string_view a, std::string_view b) { return lower(a) == lower(b); }

uint64_t le(const uint8_t* p, int n) {
    uint64_t v = 0;
    for (int i = n - 1; i >= 0; --i) v = (v << 8) | p[i];
    return v;
}

// A relative path that stays inside the pack: no root, no drive, no "..", no backslash tricks.
bool safeRel(std::string_view rel) {
    if (rel.empty() || rel.front() == '/' || rel.front() == '\\') return false;
    if (rel.find(':') != std::string_view::npos) return false;
    size_t start = 0;
    while (start <= rel.size()) {
        size_t end = rel.find_first_of("/\\", start);
        if (end == std::string_view::npos) end = rel.size();
        const std::string_view part = rel.substr(start, end - start);
        if (part == "..") return false;
        start = end + 1;
    }
    return true;
}

struct PakEntry {
    std::string path;
    uint64_t off = 0, stored = 0, raw = 0;
    uint8_t method = 0;
};

// Reads a .pak's footer and index (the MVRPACK1 layout of tools/make_pack.py / Vfs.cpp) without mounting it.
bool readIndex(std::ifstream& f, std::vector<PakEntry>& out) {
    f.seekg(0, std::ios::end);
    const std::streamoff size = f.tellg();
    if (size < kFooter) return false;
    uint8_t foot[kFooter];
    f.seekg(size - kFooter);
    if (!f.read(reinterpret_cast<char*>(foot), kFooter) || std::memcmp(foot + 24, kMagic, 8) != 0) return false;
    const uint64_t start = le(foot, 8), indexOff = le(foot + 8, 8), indexSize = le(foot + 16, 8);
    const uint64_t fileSize = static_cast<uint64_t>(size);
    if (indexSize < 4 || indexSize > kMaxIndex || indexOff > fileSize || indexSize > fileSize - indexOff || start > fileSize)
        return false;
    std::vector<uint8_t> index(static_cast<size_t>(indexSize));
    f.seekg(static_cast<std::streamoff>(indexOff));
    if (!f.read(reinterpret_cast<char*>(index.data()), static_cast<std::streamsize>(index.size()))) return false;
    const uint8_t* p = index.data();
    const uint8_t* end = p + index.size();
    const uint32_t count = static_cast<uint32_t>(le(p, 4));
    p += 4;
    out.clear();
    out.reserve(std::min<uint32_t>(count, 1u << 16));
    for (uint32_t i = 0; i < count; ++i) {
        if (end - p < 2) return false;
        const uint16_t len = static_cast<uint16_t>(le(p, 2));
        p += 2;
        if (end - p < static_cast<std::ptrdiff_t>(len) + 25) return false;  // path + 3 x u64 + u8
        PakEntry e;
        e.path.assign(reinterpret_cast<const char*>(p), len);
        p += len;
        e.off = start + le(p, 8);
        e.stored = le(p + 8, 8);
        e.raw = le(p + 16, 8);
        e.method = p[24];
        p += 25;
        if (e.off > fileSize || e.stored > fileSize - e.off) return false;
        out.push_back(std::move(e));
    }
    return true;
}

bool readEntry(std::ifstream& f, const PakEntry& e, std::vector<uint8_t>& out, size_t maxBytes) {
    if (e.raw > maxBytes || e.stored > maxBytes * 2 + 1024) return false;
    std::vector<uint8_t> blob(static_cast<size_t>(e.stored));
    f.clear();
    f.seekg(static_cast<std::streamoff>(e.off));
    if (!blob.empty() && !f.read(reinterpret_cast<char*>(blob.data()), static_cast<std::streamsize>(blob.size()))) return false;
    if (e.method == 0) {
        if (e.stored != e.raw) return false;
        out = std::move(blob);
        return true;
    }
    if (e.method != 1) return false;
    out.assign(static_cast<size_t>(e.raw), 0);
    mz_ulong n = static_cast<mz_ulong>(e.raw);
    if (mz_uncompress(out.data(), &n, blob.data(), static_cast<mz_ulong>(blob.size())) != MZ_OK || n != e.raw) return false;
    return true;
}

// "ThemePacks/<id>/pack.json" (any case): the folder part, else "".
std::string manifestFolderOf(const std::string& path) {
    const std::string l = lower(path);
    const std::string head = "themepacks/";
    if (l.rfind(head, 0) != 0) return "";
    const std::string rest = path.substr(head.size());
    const size_t slash = rest.find('/');
    if (slash == std::string::npos || slash == 0) return "";
    if (!iequals(rest.substr(slash + 1), kManifestName)) return "";
    return rest.substr(0, slash);
}

std::vector<std::string> stringList(const nlohmann::json& j, const char* key) {
    std::vector<std::string> out;
    auto it = j.find(key);
    if (it == j.end()) return out;
    if (it->is_string()) {
        out.push_back(it->get<std::string>());
    } else if (it->is_array()) {
        for (const auto& v : *it)
            if (v.is_string() && !v.get<std::string>().empty()) out.push_back(v.get<std::string>());
    }
    return out;
}

std::string str(const nlohmann::json& j, const char* key) {
    auto it = j.find(key);
    return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
}

bool parseKind(const std::string& s, Kind& k) {
    const std::string l = lower(s);
    if (l.empty() || l == "style") k = Kind::Style;
    else if (l == "core") k = Kind::Core;
    else if (l == "music") k = Kind::Music;
    else if (l == "language") k = Kind::Language;
    else if (l == "levels") k = Kind::Levels;
    else if (l == "costume") k = Kind::Costume;
    else if (l == "icons") k = Kind::Icons;
    else return false;
    return true;
}

bool hasThemeSettings(const fs::path& dir) {
    std::error_code ec;
    return fs::is_regular_file(dir / "ThemeSettings.sfmb_theme", ec) || fs::is_regular_file(dir / "ThemeSettings.json", ec);
}

bool readSmallFile(const fs::path& p, std::string& out, size_t maxBytes) {
    std::error_code ec;
    const auto size = fs::file_size(p, ec);
    if (ec || size > maxBytes) return false;
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    out.assign(static_cast<size_t>(size), '\0');
    return size == 0 || static_cast<bool>(f.read(out.data(), static_cast<std::streamsize>(size)));
}

int64_t folderBytes(const fs::path& dir) {
    int64_t total = 0;
    std::error_code ec;
    for (fs::recursive_directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec), end; !ec && it != end;
         it.increment(ec)) {
        std::error_code ec2;
        if (it->is_regular_file(ec2)) {
            const auto n = it->file_size(ec2);
            if (!ec2) total += static_cast<int64_t>(n);
        }
    }
    return total;
}

void markBroken(Installed& p, std::string why) {
    p.status = Status::Broken;
    p.problem = std::move(why);
}

// The checks that need only the pack itself: format, game version, features.
void checkAlone(Installed& p, const ScanOptions& opt) {
    if (p.status != Status::Ok) return;
    const Manifest& m = p.manifest;
    if (m.format > kManifestFormat) {
        p.status = Status::NeedsNewerGame;
        p.problem = "Needs a newer version of the game (pack format " + std::to_string(m.format) + ")";
        return;
    }
    if (!opt.gameVersion.empty() && !m.gameVersion.empty() && update::compareVersions(m.gameVersion, opt.gameVersion) > 0) {
        p.status = Status::NeedsNewerGame;
        p.problem = "Needs game version " + m.gameVersion + " or newer";
        return;
    }
    const std::vector<std::string>& known = opt.features.empty() ? knownFeatures() : opt.features;
    for (const std::string& f : m.features) {
        const bool have = std::any_of(known.begin(), known.end(), [&](const std::string& k) { return iequals(k, f); });
        if (!have) p.missingFeatures.push_back(f);
    }
    if (!p.missingFeatures.empty()) {
        p.status = Status::NeedsNewerGame;
        std::string list;
        for (const std::string& f : p.missingFeatures) list += (list.empty() ? "" : ", ") + f;
        p.problem = "Needs a newer version of the game (" + list + ")";
    }
}

Installed scanPak(const fs::path& file) {
    Installed p;
    p.path = file;
    p.isPak = true;
    std::error_code ec;
    p.bytes = static_cast<int64_t>(fs::file_size(file, ec));
    std::ifstream f(file, std::ios::binary);
    std::vector<PakEntry> entries;
    if (!f || !readIndex(f, entries)) {
        markBroken(p, "Not a theme pack file (damaged or unfinished download?)");
        p.manifest.id = file.stem().string();
        return p;
    }
    const PakEntry* found = nullptr;
    std::string folder;
    for (const PakEntry& e : entries) {
        const std::string mf = manifestFolderOf(e.path);
        if (mf.empty()) continue;
        if (found) {
            markBroken(p, "More than one pack.json inside");
            p.manifest.id = file.stem().string();
            return p;
        }
        found = &e;
        folder = mf;
    }
    if (!found) {
        markBroken(p, "No ThemePacks/<id>/pack.json inside");
        p.manifest.id = file.stem().string();
        return p;
    }
    p.manifestPath = found->path;
    std::vector<uint8_t> bytes;
    if (!readEntry(f, *found, bytes, kMaxManifest)) {
        markBroken(p, "pack.json could not be read");
        p.manifest.id = folder;
        return p;
    }
    std::string error;
    if (!parseManifest(std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()), p.manifest, error)) {
        markBroken(p, "pack.json: " + error);
        if (p.manifest.id.empty()) p.manifest.id = folder;
        return p;
    }
    // Mounted, the pack's files sit under ThemePacks/<folder>/: the id must be that folder, or two packs could share one.
    if (!iequals(p.manifest.id, folder)) markBroken(p, "pack.json id \"" + p.manifest.id + "\" is not its folder \"" + folder + "\"");
    return p;
}

Installed scanFolder(const fs::path& dir, bool measure) {
    Installed p;
    p.path = dir;
    p.manifestPath = kManifestName;
    std::error_code ec;
    const fs::path mf = dir / kManifestName;
    const bool haveManifest = fs::is_regular_file(mf, ec);
    std::string text;
    if (haveManifest && !readSmallFile(mf, text, kMaxManifest)) {
        markBroken(p, "pack.json could not be read");
        p.manifest.id = dir.filename().string();
        return p;
    }
    if (measure) p.bytes = folderBytes(dir);
    std::string error;
    if (haveManifest) {
        nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
        const bool legacy = j.is_object() && !j.contains("format") && hasThemeSettings(dir);
        if (legacy) {  // an old Data/Styles pack.json (docs/style_packs.md): id defaults to the folder name
            if (!j.contains("id") || !j["id"].is_string() || !validId(j["id"].get<std::string>())) j["id"] = dir.filename().string();
            text = j.dump();
        }
        if (!parseManifest(text, p.manifest, error)) {
            markBroken(p, "pack.json: " + error);
            if (p.manifest.id.empty()) p.manifest.id = dir.filename().string();
            return p;
        }
        if (legacy) {
            p.manifest.kind = Kind::Legacy;
            if (p.manifest.styles.empty()) {
                const std::string style = str(j, "style");
                p.manifest.styles.push_back(style.empty() ? dir.filename().string() : style);
            }
        }
        return p;
    }
    // No pack.json: only an old style pack (ThemeSettings in the folder) counts.
    p.manifest.kind = Kind::Legacy;
    p.manifest.id = dir.filename().string();
    p.manifest.name = p.manifest.id;
    p.manifest.styles.push_back(p.manifest.id);
    if (!validId(p.manifest.id)) markBroken(p, "Folder name is not a usable pack id");
    return p;
}

}  // namespace

const char* kindName(Kind k) {
    switch (k) {
        case Kind::Style: return "style";
        case Kind::Core: return "core";
        case Kind::Music: return "music";
        case Kind::Language: return "language";
        case Kind::Legacy: return "legacy";
        case Kind::Levels: return "levels";
        case Kind::Costume: return "costume";
        case Kind::Icons: return "icons";
    }
    return "style";
}

const char* statusName(Status s) {
    switch (s) {
        case Status::Ok: return "ok";
        case Status::NeedsNewerGame: return "needs-newer-game";
        case Status::MissingRequirement: return "missing-requirement";
        case Status::Duplicate: return "duplicate";
        case Status::Broken: return "broken";
    }
    return "broken";
}

static bool deviceName(std::string_view name) {
    std::string base = lower(name.substr(0, name.find('.')));
    while (!base.empty() && base.back() == ' ') base.pop_back();
    if (base == "con" || base == "prn" || base == "aux" || base == "nul" || base == "conin$" || base == "conout$") return true;
    if (!base.starts_with("com") && !base.starts_with("lpt")) return false;
    const auto number = base.substr(3);
    return (number.size() == 1 && number[0] >= '1' && number[0] <= '9') ||
           number == "\xc2\xb9" || number == "\xc2\xb2" || number == "\xc2\xb3";
}

bool validId(std::string_view id) {
    if (id.empty() || id.size() > 48 || id == "." || id == "..") return false;
    if (id.front() == ' ' || id.back() == ' ' || id.back() == '.') return false;  // Windows drops trailing dots / spaces
    for (char c : id) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (!(std::isalnum(u) || c == ' ' || c == '.' || c == '_' || c == '-' || c == '+')) return false;
    }
    // Windows device names (CON, NUL, COM1 ...), also with an extension ("nul.txt"): the id becomes a file name.
    return !deviceName(id);
}

const std::vector<std::string>& knownFeatures() {
    // What a pack may switch on in this build: data the engine already reads from a style (docs/BETA7_MODULAR_PLAN.md
    // "Features"). A new engine feature adds its name here in the same change that adds the feature.
    static const std::vector<std::string> features{
        "ThemeSettings", "Sprites", "Sounds", "Music", "Soundfont", "Backgrounds", "Hud", "HdUi",
        "PhysicsMode", "PowerUps", "Characters", "Abilities", "Endings", "Levels",
    };
    return features;
}

bool parseManifest(std::string_view json, Manifest& out, std::string& error) {
    out = Manifest{};
    if (json.size() >= 3 && static_cast<unsigned char>(json[0]) == 0xEF && static_cast<unsigned char>(json[1]) == 0xBB &&
        static_cast<unsigned char>(json[2]) == 0xBF)
        json.remove_prefix(3);  // a UTF-8 BOM from Notepad
    const nlohmann::json j = nlohmann::json::parse(json.begin(), json.end(), nullptr, false);
    if (!j.is_object()) { error = "not valid JSON"; return false; }
    if (auto it = j.find("format"); it != j.end()) {
        if (!it->is_number_integer() || it->get<int64_t>() < 1 || it->get<int64_t>() > 1000) { error = "bad format"; return false; }
        out.format = static_cast<int>(it->get<int64_t>());
    }
    out.id = str(j, "id");
    if (!validId(out.id)) { error = out.id.empty() ? "no id" : "bad id \"" + out.id + "\""; return false; }
    if (!parseKind(str(j, "kind"), out.kind)) { error = "unknown kind \"" + str(j, "kind") + "\""; return false; }
    out.name = str(j, "name");
    if (out.name.empty()) out.name = out.id;
    out.version = str(j, "version");
    out.gameVersion = str(j, "gameVersion");
    out.styles = stringList(j, "styles");
    out.needs = stringList(j, "requires");
    for (const std::string& r : out.needs)
        if (!validId(r)) { error = "bad requires id \"" + r + "\""; return false; }
    out.features = stringList(j, "features");
    out.description = str(j, "description");
    out.author = str(j, "author");
    out.icon = str(j, "icon");
    if (!out.icon.empty() && !safeRel(out.icon)) { error = "icon path leaves the pack"; return false; }
    if (auto it = j.find("size"); it != j.end() && it->is_number_integer() && it->get<int64_t>() >= 0) out.size = it->get<int64_t>();
    if (auto it = j.find("credits"); it != j.end() && it->is_array()) {
        for (const auto& c : *it) {
            if (c.is_string() && !c.get<std::string>().empty()) out.credits.push_back({c.get<std::string>(), ""});
            else if (c.is_object() && !str(c, "name").empty()) out.credits.push_back({str(c, "name"), str(c, "role")});
        }
    }
    if (!out.author.empty() && out.credits.empty()) out.credits.push_back({out.author, ""});
    if (auto it = j.find("notice"); it != j.end()) {
        if (it->is_string() && !it->get<std::string>().empty()) out.notice["en"] = it->get<std::string>();
        else if (it->is_object())
            for (const auto& [lang, text] : it->items())
                if (text.is_string() && !text.get<std::string>().empty()) out.notice[lang] = text.get<std::string>();
    }
    return true;
}

std::string noticeFor(const Manifest& m, const std::string& lang) {
    if (m.notice.empty()) return m.id == "MarioCore" ? mvr::lang::tr(kNintendoNotice) : std::string();  // never a fan-made core
    if (auto it = m.notice.find(lang); it != m.notice.end()) return it->second;
    if (auto it = m.notice.find("en"); it != m.notice.end()) return it->second;
    return m.notice.begin()->second;
}

bool isPackFileName(std::string_view name) {
    const std::string l = lower(name);
    auto ends = [&](std::string_view ext) { return l.size() > ext.size() && l.compare(l.size() - ext.size(), ext.size(), ext) == 0; };
    return ends(".mvrpack") || ends(".pak");
}

static bool styleAsset(const fs::path& path) {
    const auto ext = lower(pathText(path.extension()));
    static const std::string allowed = " .png .jpg .jpeg .bmp .webp .sprite .bgm .mvb3 .ui .sfmb_theme .json .txt .wav .ogg .mp3 .flac .mid .midi .sf2 .mod .xm .it .s3m .ini .xml .csv .ttf .otf ";
    return !ext.empty() && ext.find(' ') == std::string::npos && allowed.find(" " + ext + " ") != std::string::npos;
}

std::string importStyle(const fs::path& settings, const fs::path& dir, std::string& error) {
    const auto leaf = lower(pathText(settings.filename()));
    error = "Choose ThemeSettings.sfmb_theme or ThemeSettings.json inside the style folder.";
    if (leaf != "themesettings.sfmb_theme" && leaf != "themesettings.json") return {};
    std::error_code ec;
    const auto src = fs::canonical(settings.parent_path(), ec);
    if (ec || !fs::is_regular_file(settings, ec) || fs::is_symlink(settings, ec)) return {};
    error = "Could not write to ThemePacks.";
    fs::create_directories(dir, ec);
    if (ec) return {};
    const auto dest = fs::canonical(dir, ec);
    if (ec) return {};
    for (auto p = dest; ; p = p.parent_path()) {
        if (fs::equivalent(src, p, ec)) { error = "Choose a separate style folder."; return {}; }
        if (p == p.parent_path()) break;
    }
    const auto temp = dest / (".import-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    if (!fs::create_directory(temp, ec)) return {};
    struct Cleanup {
        fs::path path;
        ~Cleanup() { if (!path.empty()) { std::error_code ignored; fs::remove_all(path, ignored); } }
    } cleanup{temp};
    error = "Could not copy the style. Check the files and free space.";
    uintmax_t remaining = 512u << 20;
    unsigned count = 0;
    for (fs::recursive_directory_iterator it(src, ec), end; !ec && it != end; it.increment(ec)) {
        const auto path = it->path();
        if (++count > 20000 || it.depth() > 16) { error = "Style folder is too large."; return {}; }
        bool link = it->is_symlink(ec);
#ifdef _WIN32
        link = link || (GetFileAttributesW(path.c_str()) & FILE_ATTRIBUTE_REPARSE_POINT);
#endif
        if (link) { it.disable_recursion_pending(); continue; }
        const auto name = lower(pathText(path.filename()));
        if (it->is_directory(ec)) {
            if (name.starts_with('.') || (it.depth() == 0 && name != "sprite" && name != "sound" && name != "bgm" &&
                name != "soundfont" && name != "themeaddons" && name != "background" && name != "font" && name != "music"))
                it.disable_recursion_pending();
            continue;
        }
        if (!it->is_regular_file(ec) || !styleAsset(path)) continue;
        if (it.depth() == 0 && (name == "themesettings.json" || name == "themesettings.sfmb_theme") && name != leaf) continue;
        const auto size = it->file_size(ec);
        if (ec || size > remaining || size > (64u << 20)) { error = "Style exceeds the file or folder size limit."; return {}; }
        remaining -= size;
        // The picker accepts mixed-case settings names. Store the canonical
        // name so the same imported folder works on case-sensitive devices.
        const auto target = it.depth() == 0 && name == leaf
            ? temp / (leaf == "themesettings.json" ? "ThemeSettings.json" : "ThemeSettings.sfmb_theme")
            : temp / path.lexically_relative(src);
        fs::create_directories(target.parent_path(), ec);
        if (ec || !fs::copy_file(path, target, fs::copy_options::none, ec)) return {};
    }
    if (ec) return {};
    error = "Unsupported or damaged ThemeSettings file.";
    ThemeSettings parsed;
    parsed.load(temp.string());
    if (!parsed.raw().is_object() || parsed.raw().empty()) return {};
    auto id = pathText(src.filename());
    if (!validId(id) || id.starts_with('.')) id = "Imported style";
    // SMB is always reserved by StyleCatalog. Original GameThemes directories may
    // share names with installed game styles; keep their editable copies distinct.
    if (iequals(id, "SMB") || iequals(pathText(src.parent_path().filename()), "GameThemes"))
        id = "My " + id.substr(0, 45);
    nlohmann::json meta = nlohmann::json::object();
    if (fs::exists(temp / "pack.json")) {
        std::string text;
        if (!readSmallFile(temp / "pack.json", text, kMaxManifest)) return {};
        meta = nlohmann::json::parse(text, nullptr, false);
        if (!meta.is_object()) { error = "Invalid pack.json in the style folder."; return {}; }
        for (auto key : {"format", "mergedInto", "styles", "requires", "gameVersion", "features"}) meta.erase(key);
    }
    error = "Could not save the imported style.";
    for (int i = 1; i <= 999; ++i) {
        const auto name = i == 1 ? id : id.substr(0, 42) + " " + std::to_string(i);
        if (fs::exists(dest / name) || fs::exists(dest / (name + ".mvrpack")) || fs::exists(dest / (name + ".pak"))) continue;
        meta["id"] = meta["style"] = meta["name"] = name;
        std::ofstream out(temp / "pack.json", std::ios::binary);
        out << meta.dump(2);
        out.close();
        if (!out.good()) return {};
        fs::rename(temp, dest / name, ec);
        if (ec) return {};
        cleanup.path.clear();
        error.clear();
        return name;
    }
    return {};
}

// Demo 2.1 reads explicit layer scroll values and a numbered roster.
// Match tools/orig_theme_io.py while preserving hand-authored definitions.
static void completeDemoSettings(nlohmann::json& settings) {
    using json = nlohmann::json;
    if (auto defs = settings.find("GameThemeDefinitions"); defs != settings.end() && defs->is_object()) {
        for (const char* key : {"BgColorDefinition", "BgLayerDefinition", "BgObjectDefinition",
                                "BgObjectSetDefinition", "ThemeDefinition"})
            if (!defs->contains(key)) (*defs)[key] = json::array();
        auto& layers = (*defs)["BgLayerDefinition"];
        if (layers.is_array()) for (auto& layer : layers) {
            if (!layer.is_object()) continue;
            if (!layer.contains("ScrollRatioY")) {
                const auto x = layer.find("ScrollRatio");
                layer["ScrollRatioY"] = x != layer.end() && x->is_number() ? x->get<double>() : 0.33;
            }
            if (!layer.contains("UseSameScrollRatioForXY")) layer["UseSameScrollRatioForXY"] = false;
        }
    }
    if (settings.contains("PlayableCharacterDefinitions")) return;
    const auto supported = settings.find("SupportedCharacters");
    if (supported != settings.end() && !supported->is_string()) return;
    std::istringstream names(supported == settings.end() ? "Mario,Luigi,Toad" : supported->get<std::string>());
    json roster = json::array();
    for (std::string name; std::getline(names, name, ',');) {
        name.erase(0, name.find_first_not_of(" \t\r\n"));
        name.erase(name.find_last_not_of(" \t\r\n") + 1);
        const int type = name == "Mario" ? 7001 : name == "Luigi" ? 7002 :
                         name == "Toad" ? 7003 : name == "Peach" ? 7004 : 0;
        if (type) roster.push_back({{"type", type}});
    }
    if (!roster.empty()) settings["PlayableCharacterDefinitions"] = std::move(roster);
}

std::string copyStyle(const Installed& source, const Installed* core, const fs::path& dir, std::string& error) {
    error = "Could not read this style pack.";
    if (!source.usable() || !source.isPak || source.manifest.kind != Kind::Style || !validId(source.manifest.id)) return {};
    std::ifstream file(source.path, std::ios::binary), shared;
    std::vector<PakEntry> entries, sharedEntries;
    if (!file || !readIndex(file, entries)) return {};

    std::error_code createError;
    fs::create_directories(dir, createError);
    if (createError) { error = "Cannot create the ThemePacks folder."; return {}; }

    // A pack can include several historical versions and add-ons. Prefer the main style, then
    // Demo 2.1 for editor compatibility, then the most complete single folder. Mixing versions can mismatch sprite sheets and frame data.
    std::map<std::string, size_t> counts;
    std::vector<std::string> candidates;
    for (const auto& e : entries) {
        if (!e.path.starts_with("Data/")) continue;
        constexpr std::string_view fan = "Data/Styles/", official = "/Resources/GameThemes/";
        const auto pos = e.path.find(official);
        if (!e.path.starts_with(fan) && pos == std::string::npos) continue;
        const auto slash = e.path.find('/', e.path.starts_with(fan) ? fan.size() : pos + official.size());
        if (slash == std::string::npos) continue;
        const auto prefix = e.path.substr(0, slash + 1);
        ++counts[prefix];
        const auto leaf = lower(e.path.substr(slash + 1));
        if (leaf == "themesettings.json" || leaf == "themesettings.sfmb_theme") candidates.push_back(prefix);
    }
    if (candidates.empty()) { error = "No editable style folder in this pack."; return {}; }
    const auto& m = source.manifest;
    const auto main = "/" + lower(m.styles.empty() ? m.id : m.styles.front()) + "/";
    auto score = [&](const std::string& prefix) {
        // v7.25 often contains a large set of SMB clone definitions. Prefer
        // the matching 7.8 artwork/settings pair when Demo 2.1 is absent.
        const int rank = prefix.starts_with("Data/Demo 2.1/") ? 2 : prefix.starts_with("Data/v7.8/") ? 1 : 0;
        return std::tuple{lower(prefix).ends_with(main), rank, counts.at(prefix)};
    };
    const auto prefix = *std::max_element(candidates.begin(), candidates.end(),
        [&](const auto& a, const auto& b) { return score(a) < score(b); });

    error = "Could not write the theme folder. Check free space and permissions.";
    std::error_code ec;
    const auto stage = dir / (".style-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    if (!fs::create_directory(stage, ec)) return {};
    struct Cleanup {
        fs::path path;
        ~Cleanup() { if (!path.empty()) { std::error_code ignored; fs::remove_all(path, ignored); } }
    } cleanup{stage};
    auto write = [&](const fs::path& path, const auto& bytes) {
        fs::create_directories(path.parent_path(), ec);
        if (ec || fs::exists(path, ec) || ec) return false;
        std::ofstream out(path, std::ios::binary);
        out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        out.close();
        return out.good();
    };
    nlohmann::json meta = nlohmann::json::object();
    std::map<std::string, const PakEntry*> links;
    size_t remaining = 512u << 20;
    for (const auto& e : entries) {
        if (!e.path.starts_with(prefix)) continue;
        const auto rel = e.path.substr(prefix.size());
        if (!safeRel(rel) || rel.find_first_of("\\<>\"|?*") != std::string::npos || rel.find("//") != std::string::npos ||
            std::any_of(rel.begin(), rel.end(), [](unsigned char c) { return c < 32; })) return {};
        const fs::path path(std::u8string(reinterpret_cast<const char8_t*>(rel.data()), rel.size()));
        for (const auto& part : path) {
            const auto name = pathText(part);
            if (name.empty() || name.back() == ' ' || name.back() == '.' || deviceName(name)) return {};
        }
        if (!styleAsset(path)) continue;
        std::vector<uint8_t> bytes;
        const PakEntry* data = &e;
        if (e.method == 2) {
            // Resolve shared files only against the installed core index, never against loose disk paths.
            if (!shared.is_open()) {
                if (!core || !core->usable() || !core->isPak || core->manifest.id != "MarioCore") {
                    error = "Install MarioCore before copying this style.";
                    return {};
                }
                shared.open(core->path, std::ios::binary);
                if (!shared || !readIndex(shared, sharedEntries)) return {};
                for (const auto& item : sharedEntries) links.emplace(item.path, &item);
            }
            if (e.stored > 4096) return {};
            PakEntry link = e;
            link.method = 0;
            link.raw = e.stored;
            if (!readEntry(file, link, bytes, 4096)) return {};
            auto it = links.find(std::string(bytes.begin(), bytes.end()));
            if (it == links.end()) { error = "Missing shared style files. Update MarioCore."; return {}; }
            data = it->second;
        }
        if (!readEntry(data == &e ? file : shared, *data, bytes, std::min<size_t>(remaining, 64u << 20))) return {};
        remaining -= bytes.size();
        if (iequals(rel, "pack.json")) {
            meta = nlohmann::json::parse(bytes, nullptr, false);
            if (!meta.is_object()) return {};
        } else {
            // Check PNG IHDR dimensions before decoding a potential legacy sheet.
            if (bytes.size() >= 24 && landtiles::candidate(pathText(path.filename())) &&
                std::memcmp(bytes.data() + 16, "\x00\x00\x01\x00\x00\x00\x02\x00", 8) == 0) {
                auto* rw = SDL_RWFromConstMem(bytes.data(), static_cast<int>(bytes.size()));
                SDL_Surface* s = rw ? IMG_Load_RW(rw, 1) : nullptr;
                if (landtiles::repair(s)) {
                    std::vector<uint8_t> png(1024 * 1024);
                    auto* out = SDL_RWFromMem(png.data(), static_cast<int>(png.size()));
                    const auto size = out && IMG_SavePNG_RW(s, out, 0) == 0 ? SDL_RWtell(out) : -1;
                    if (out) SDL_RWclose(out);
                    if (size <= 0) { SDL_FreeSurface(s); return {}; }
                    png.resize(static_cast<size_t>(size));
                    bytes.swap(png);
                }
                SDL_FreeSurface(s);
            }
            if (!write(stage / path, bytes)) return {};
        }
    }
    if (!hasThemeSettings(stage)) return {};
    ThemeSettings parsed;
    parsed.load(stage.string());
    auto settings = parsed.raw();
    if (!settings.is_object()) {
        error = "Cannot copy this style. Its theme settings could not be read.";
        return {};
    }
    completeDemoSettings(settings);
    for (const auto* field : {"format", "mergedInto", "styles", "requires", "gameVersion", "features"}) meta.erase(field);
    meta["source"] = m.id;
    meta["version"] = "1.0";
    if (!m.notice.empty()) meta["notice"] = m.notice;
    if (!m.credits.empty()) {
        meta["credits"] = nlohmann::json::array();
        for (const auto& c : m.credits) meta["credits"].push_back({{"name", c.name}, {"role", c.role}});
    }
    for (int i = 1; i <= 999; ++i) {
        const auto id = "My " + m.id.substr(0, 39) + (i == 1 ? "" : " " + std::to_string(i));
        if (!validId(id) || fs::exists(dir / id, ec) || fs::exists(dir / (id + ".mvrpack"), ec)) continue;
        // Demo reads only the binary settings and uses Theme as the key.
        // Reusing the original key makes two folders compete for one style.
        settings["Theme"] = id;
        settings["FullName"] = id;
        for (const auto* fileName : {"ThemeSettings.json", "ThemeSettings.sfmb_theme"}) {
            fs::remove(stage / fileName, ec);
            if (ec) return {};
        }
        if (!write(stage / "ThemeSettings.sfmb_theme", encodeBJson(settings))) return {};
        meta["id"] = meta["name"] = meta["style"] = id;
        if (!write(stage / "pack.json", meta.dump(2))) return {};
        fs::rename(stage, dir / id, ec);
        if (ec) return {};
        cleanup.path.clear();
        error.clear();
        return id;
    }
    return {};
}

bool pakEntries(const fs::path& pak, std::vector<std::string>& out) {
    std::ifstream f(pak, std::ios::binary);
    std::vector<PakEntry> entries;
    if (!f || !readIndex(f, entries)) return false;
    out.clear();
    for (PakEntry& e : entries) out.push_back(std::move(e.path));
    return true;
}

bool readPackFile(const Installed& pack, std::string_view rel, std::vector<uint8_t>& out, size_t maxBytes) {
    if (!safeRel(rel)) return false;
    if (!pack.isPak) {
        std::string text;
        const std::u8string u8(reinterpret_cast<const char8_t*>(rel.data()), rel.size());  // pack paths are UTF-8
        if (!readSmallFile(pack.path / fs::path(u8), text, maxBytes)) return false;
        out.assign(text.begin(), text.end());
        return true;
    }
    // In a pak the manifest folder is "ThemePacks/<id>/": the file is that folder + rel.
    const size_t slash = pack.manifestPath.rfind('/');
    if (slash == std::string::npos) return false;
    std::string want = pack.manifestPath.substr(0, slash + 1) + std::string(rel);
    std::replace(want.begin(), want.end(), '\\', '/');
    std::ifstream f(pack.path, std::ios::binary);
    std::vector<PakEntry> entries;
    if (!f || !readIndex(f, entries)) return false;
    for (const PakEntry& e : entries)
        if (iequals(e.path, want)) return readEntry(f, e, out, maxBytes);
    return false;
}

std::vector<Installed> scan(const fs::path& dir, const ScanOptions& opt) {
    std::vector<Installed> out;
    std::error_code ec;
    if (!fs::is_directory(dir, ec)) return out;
    std::vector<fs::directory_entry> entries;
    for (fs::directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec), end; !ec && it != end; it.increment(ec))
        entries.push_back(*it);
    std::sort(entries.begin(), entries.end(), [](const fs::directory_entry& a, const fs::directory_entry& b) {
        return lower(a.path().filename().string()) < lower(b.path().filename().string());
    });
    for (const fs::directory_entry& e : entries) {
        const std::string name = e.path().filename().string();
        if (name.empty() || name.front() == '.') continue;  // .DS_Store, .part downloads are hidden files elsewhere
        std::error_code ec2;
        if (e.is_directory(ec2)) {
            std::error_code ec3;
            if (!fs::is_regular_file(e.path() / kManifestName, ec3) && !hasThemeSettings(e.path())) continue;  // not a pack
            out.push_back(scanFolder(e.path(), opt.measureFolders));
        } else if (e.is_regular_file(ec2) && isPackFileName(name)) {
            out.push_back(scanPak(e.path()));
        }
    }
    for (Installed& p : out) checkAlone(p, opt);

    // Same id twice: the higher version wins (compareVersions), else the first by file name. The others are Duplicate.
    std::map<std::string, size_t> winner;  // lower-case id -> index in out
    for (size_t i = 0; i < out.size(); ++i) {
        if (out[i].status == Status::Broken) continue;
        const std::string key = lower(out[i].manifest.id);
        auto it = winner.find(key);
        if (it == winner.end()) { winner[key] = i; continue; }
        Installed& a = out[it->second];
        Installed& b = out[i];
        const bool bNewer = update::compareVersions(b.manifest.version, a.manifest.version) > 0;
        Installed& loser = bNewer ? a : b;
        const Installed& kept = bNewer ? b : a;
        if (bNewer) it->second = i;
        loser.status = Status::Duplicate;
        loser.problem = "Same pack as " + kept.path.filename().string() + ", which is used instead";
    }

    // Requirements, repeated until nothing changes (a pack whose requirement is itself missing one is missing too).
    for (bool changed = true; changed;) {
        changed = false;
        for (Installed& p : out) {
            if (p.status != Status::Ok) continue;
            for (const std::string& need : p.manifest.needs) {
                auto it = winner.find(lower(need));
                if (it == winner.end() || !out[it->second].usable()) p.missingPacks.push_back(need);
            }
            if (!p.missingPacks.empty()) {
                p.status = Status::MissingRequirement;
                std::string list;
                for (const std::string& n : p.missingPacks) list += (list.empty() ? "" : ", ") + n;
                p.problem = "Needs the " + list + " pack";
                changed = true;
            }
        }
    }
    return out;
}

bool looksLikeThemePack(const fs::path& file) {
    std::ifstream f(file, std::ios::binary);
    std::vector<PakEntry> entries;
    if (!f || !readIndex(f, entries)) return false;
    return std::any_of(entries.begin(), entries.end(), [](const PakEntry& e) { return !manifestFolderOf(e.path).empty(); });
}

std::string pathText(const fs::path& p) {
    const std::u8string u = p.u8string();
    return std::string(reinterpret_cast<const char*>(u.data()), u.size());
}

bool installedFromFile(const fs::path& packFile) {
    fs::path mark = packFile;
    mark += ".local";
    std::error_code ec;
    if (!fs::is_regular_file(mark, ec)) return false;
    if (!fs::exists(packFile, ec)) {  // the pack is gone: a stale mark (Beta 7 review nit)
        fs::remove(mark, ec);
        return false;
    }
    return true;
}

void clearInstalledFromFile(const fs::path& packFile) {
    fs::path mark = packFile, waiting = packFile;
    mark += ".local";
    waiting += ".new.local";  // a from-file update waiting for restart: the download replaces it too
    std::error_code ec;
    fs::remove(mark, ec);
    fs::remove(waiting, ec);
}

namespace {

// Folders a pack file from outside the signed list may write (the ones official packs use, tools/make_theme_packs.py):
// its own ThemePacks/<id>/, Data/ (data folders and Data/Styles), Music/, and the Ours sprite folders costumes, profile
// icons and MarioCore's ability cards / world map art live in. Anything else (Ours/lang, Base/, the game folder's own
// files) is refused: a pack only adds art and sound.
bool allowedFileEntry(std::string_view path, std::string_view id) {
    auto starts = [&](std::string_view pre) { return path.size() > pre.size() && path.substr(0, pre.size()) == pre; };
    if (starts("ThemePacks/")) {
        const std::string own = "ThemePacks/" + std::string(id) + "/";
        return path.size() > own.size() && iequals(path.substr(0, own.size()), own);
    }
    return starts("Data/") || starts("Music/") || starts("Ours/Resources/Sprite/") || starts("Ours/WorldMap/Art/");
}

// A name no other install / download uses: "<dir>/.from-file-<n>.file.part" (dot first: the scan skips it; ".file.part"
// so a paused download's "<id>.mvrpack.part" is never touched).
fs::path tempPart(const fs::path& dir) {
    static std::atomic<unsigned> counter{0};
    const auto now = static_cast<unsigned long long>(std::chrono::steady_clock::now().time_since_epoch().count());
    return dir / (".from-file-" + std::to_string(now) + "-" + std::to_string(counter++) + ".file.part");
}

// Removes one of our temp copies. Windows: a file written a moment ago can still be open in a virus scanner / the
// indexer, and the first remove fails (seen in the tests); a few short retries, then it is left to removeStaleFileParts.
void removeTemp(const fs::path& p) {
    for (int i = 0; i < 20; ++i) {
        std::error_code ec;
        if (fs::remove(p, ec) || !fs::exists(p, ec)) return;
        std::this_thread::sleep_for(std::chrono::milliseconds(25));
    }
}

enum class Copy { Ok, Failed, Cancelled };

// 1 MiB at a time, stopping when `cancel` is set (the game quitting) or more than `maxBytes` arrive (a file that grows
// while it is read). The destination is a temp name: a stopped copy is never in place.
Copy copyChunked(const fs::path& from, const fs::path& to, uint64_t maxBytes, const std::atomic<bool>* cancel) {
    std::ifstream in(from, std::ios::binary);
    std::ofstream out(to, std::ios::binary | std::ios::trunc);
    if (!in || !out) return Copy::Failed;
    std::vector<char> buf(1 << 20);
    uint64_t total = 0;
    while (in) {
        if (cancel && cancel->load()) return Copy::Cancelled;
        in.read(buf.data(), static_cast<std::streamsize>(buf.size()));
        const std::streamsize n = in.gcount();
        if (n <= 0) break;
        total += static_cast<uint64_t>(n);
        if (total > maxBytes) return Copy::Failed;
        out.write(buf.data(), n);
        if (!out) return Copy::Failed;
    }
    if (in.bad()) return Copy::Failed;
    out.close();
    return out ? Copy::Ok : Copy::Failed;
}

// Moves `from` to `to`, replacing it; across folders (another drive) by copying first.
bool moveOver(const fs::path& from, const fs::path& to, const std::atomic<bool>* cancel) {
    std::error_code ec;
    if (from.parent_path() == to.parent_path()) {
        for (int i = 0; i < 20; ++i) {  // a scanner may still hold the fresh copy for a moment (removeTemp)
            fs::rename(from, to, ec);
            if (!ec) return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(25));
        }
        return false;
    }
    const fs::path tmp = tempPart(to.parent_path());
    if (copyChunked(from, tmp, UINT64_MAX, cancel) != Copy::Ok) { removeTemp(tmp); return false; }
    fs::rename(tmp, to, ec);
    if (ec) { removeTemp(tmp); return false; }
    removeTemp(from);
    return true;
}

}  // namespace

bool isPackFileArg(const fs::path& p) {
    const std::string ext = lower(p.extension().string());
    if (ext == ".mvrpack") return true;
    std::error_code ec;
    return ext == ".pak" && fs::is_regular_file(p, ec) && looksLikeThemePack(p);
}

std::vector<std::string> withoutPackFiles(const std::vector<std::string>& args, const std::vector<std::string>& valueFlags) {
    std::vector<std::string> out;
    for (size_t i = 0; i < args.size(); ++i) {
        const bool flag = std::find(valueFlags.begin(), valueFlags.end(), args[i]) != valueFlags.end();
        if (flag && i + 1 < args.size()) {  // a flag and its value stay together
            out.push_back(args[i]);
            out.push_back(args[++i]);
            continue;
        }
        if (!isPackFileArg(fs::u8path(args[i]))) out.push_back(args[i]);
    }
    return out;
}

void removeStaleFileParts(const std::vector<fs::path>& dirs) {
    std::error_code ec;
    for (const fs::path& d : dirs)
        for (fs::directory_iterator it(d, ec), end; !ec && it != end; it.increment(ec)) {
            const std::string n = pathText(it->path().filename());
            if (n.rfind(".from-file-", 0) != 0 || n.size() <= 10 || n.compare(n.size() - 10, 10, ".file.part") != 0) continue;
            // Older than a minute since its last write: a copy in progress writes every 1 MiB, so it is never this old.
            std::error_code t;
            const auto when = fs::last_write_time(it->path(), t);
            if (t || fs::file_time_type::clock::now() - when < std::chrono::seconds(60)) continue;
            std::error_code rm;
            fs::remove(it->path(), rm);
        }
}

FileInstall installPackFile(const fs::path& file, const std::vector<fs::path>& dirs, const std::vector<std::string>& inUse,
                            const ScanOptions& opt, bool replaceOk, uint64_t maxBytes, const std::atomic<bool>* cancel) {
    FileInstall r;
    std::error_code ec;
    if (!fs::is_regular_file(file, ec)) { r.error = "That file could not be found."; return r; }
    if (dirs.empty()) { r.error = "No ThemePacks folder."; return r; }
    if (fs::file_size(file, ec) > maxBytes || ec) { r.error = "The file is too big to be a theme pack."; return r; }

    // The installed pack with this id (any ThemePacks folder, any file name), if any.
    ScanOptions quick = opt;
    quick.measureFolders = false;
    auto findMatch = [&](const std::string& id) -> std::optional<Installed> {
        for (const fs::path& d : dirs)
            for (const Installed& q : scan(d, quick))
                if (q.status != Status::Broken && q.status != Status::Duplicate && iequals(q.manifest.id, id)) return q;
        return std::nullopt;
    };

    // 0. Would this replace a downloaded / official pack? Then ask before copying anything (review): the source's own
    //    manifest names it. Only a hint for the question; after "Replace" everything below runs on the copy again.
    {
        const Installed s = scanPak(file);
        if (s.status != Status::Broken && validId(s.manifest.id))
            if (const std::optional<Installed> m = findMatch(s.manifest.id); m && m->isPak) {
                r.id = s.manifest.id;
                r.name = s.manifest.name.empty() ? s.manifest.id : s.manifest.name;
                r.version = s.manifest.version;
                r.needs = s.manifest.needs;
                if (fs::equivalent(file, m->path, ec)) {  // the installed file itself: nothing to copy
                    r.ok = r.alreadyThere = true;
                    r.dest = m->path;
                    return r;
                }
                if (!replaceOk && !installedFromFile(m->path)) {
                    r.needsConfirm = true;
                    return r;
                }
            }
    }

    // 1. Copy first (review: no check-then-copy race): every check below reads OUR copy, which nobody else can swap.
    //    The first folder that takes it wins (the game folder can be read-only: then the user folder).
    fs::path part, tempDir;
    for (const fs::path& d : dirs) {
        fs::create_directories(d, ec);
        const fs::path t = tempPart(d);
        const Copy c = copyChunked(file, t, maxBytes, cancel);
        if (c == Copy::Ok) { part = t; tempDir = d; break; }
        removeTemp(t);
        if (c == Copy::Cancelled) { r.error = "Cancelled."; return r; }
    }
    if (part.empty()) { r.error = "Could not copy the pack (disk full, too big, or the ThemePacks folder is read-only?)."; return r; }
    auto fail = [&](std::string why) {
        removeTemp(part);
        r.error = std::move(why);
        return r;
    };

    // 2. Check the copy: size, footer + index bounds, every entry path, the manifest.
    if (fs::file_size(part, ec) > maxBytes || ec) return fail("The file is too big to be a theme pack.");
    std::vector<PakEntry> entries;
    bool indexOk = false;
    {
        std::ifstream f(part, std::ios::binary);  // closed before fail(): Windows cannot delete a file that is open
        indexOk = f && readIndex(f, entries);
    }
    if (!indexOk) return fail("Not a theme pack file (damaged or unfinished download?)");
    for (const PakEntry& e : entries)
        if (!safeRel(e.path) || e.path.find('\\') != std::string::npos) return fail("The pack has an unsafe file path inside.");
    Installed p = scanPak(part);
    checkAlone(p, opt);
    r.id = p.manifest.id;
    r.name = p.manifest.name.empty() ? p.manifest.id : p.manifest.name;
    r.version = p.manifest.version;
    r.needs = p.manifest.needs;
    if (p.status == Status::Broken) return fail(p.problem);
    if (p.status == Status::NeedsNewerGame) return fail(r.name + ": " + p.problem);
    if (!validId(r.id) || r.id.front() == '.') return fail("The pack's id is not valid.");
    for (const PakEntry& e : entries)
        if (!allowedFileEntry(e.path, r.id)) return fail("The pack has files outside the folders a theme pack may use.");

    // 3. A pack with this id already installed? Replace THAT pack (whatever its file name), asking first unless it came
    //    from a file too. A folder / legacy pack is never touched: say so.
    const std::optional<Installed> match = findMatch(r.id);
    fs::path target;
    bool open = false;
    if (match) {
        if (fs::equivalent(file, match->path, ec)) {
            removeTemp(part);
            r.ok = r.alreadyThere = true;
            r.dest = match->path;
            return r;
        }
        if (!match->isPak)
            return fail(r.name + " is installed as a folder (" + pathText(match->path.filename()) +
                        "). Remove that folder first to install this file.");
        if (!replaceOk && !installedFromFile(match->path)) {
            removeTemp(part);
            r.needsConfirm = true;
            return r;
        }
        target = match->path;  // that file, keeping its name: the replaced pack never stays beside it and wins
        open = std::any_of(inUse.begin(), inUse.end(), [&](const std::string& id) { return iequals(id, r.id); });
    } else {
        target = tempDir / (r.id + ".mvrpack");  // validId: a plain file name (no separators, ':' or device names)
    }

    // 4. In place: over the old pack, or as "<file>.new" when it is open (promoted at the next start).
    fs::path dest = target;
    if (open) dest += ".new";
    if (cancel && cancel->load()) return fail("Cancelled.");  // quitting: the copy is complete, but nothing is moved
    if (!moveOver(part, dest, cancel)) return fail("Could not install the pack (is the old one open?).");
    // The "installed from file" mark belongs to the file it describes: "<pack>.local" when live, "<pack>.new.local" while
    // it waits (promotePending moves it with the pack), so a .new that never goes live never marks the pack in use.
    fs::path mark = dest;
    mark += ".local";
    std::ofstream(mark, std::ios::binary) << pathText(file.filename()) << "\n";
    // Stale marks of packs that are gone (review nit): one sweep per install.
    for (const fs::path& d : dirs)
        for (fs::directory_iterator it(d, ec), end; !ec && it != end; it.increment(ec)) {
            const fs::path m = it->path();
            if (m.extension() != ".local") continue;
            fs::path packFile = m;
            packFile.replace_extension();
            installedFromFile(packFile);  // removes the mark when its pack is gone
        }
    r.ok = true;
    r.waiting = open;
    r.dest = dest;
    return r;
}

}  // namespace mvr::packs
