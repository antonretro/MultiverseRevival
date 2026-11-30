#include "engine/audio/MusicLibrary.h"

#include <SDL.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <nlohmann/json.hpp>

#include "engine/audio/MidiSynth.h"
#include "engine/platform/Vfs.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace fs = std::filesystem;
using nlohmann::json;

namespace mvr::musiclib {

namespace {

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

int extRank(const std::string& ext) {  // lower = preferred; -1 = not music
    static const char* order[] = {".ogg", ".mp3", ".mid", ".midi", ".wav", ".aif", ".aiff"};
    for (int i = 0; i < 7; ++i) if (ext == order[i]) return i;
    return -1;
}

// Narrow (ANSI) paths, like the rest of the engine (Vfs, SDL_RWFromFile).
fs::path u8(const std::string& s) { return fs::path(s); }
std::string str(const fs::path& p) { return p.string(); }

struct State {
    std::vector<SongInfo> songs;
    std::map<std::string, std::vector<std::string>> credits;  // game -> lines
    std::map<std::string, TrackCredit> tracks;                // lower "<game>/<file name>" -> credit
    bool scanned = false;
};

std::string field(const json& t, const char* key) {
    if (auto it = t.find(key); it != t.end() && it->is_string()) {
        std::string v = it->get<std::string>();
        if (v != "unknown" && v != "Unknown") return v;
    }
    return {};
}

// credits.json "tracks": [{"file", "title", "original_game", "composer", "porter", "confidence"}]
void loadTrackCredits(const fs::path& dir, const std::string& game, std::map<std::string, TrackCredit>& out) {
    std::string text;
    if (!vfs::readText(dir / "credits.json", text)) return;
    try {
        const json j = json::parse(text);
        auto it = j.find("tracks");
        if (it == j.end() || !it->is_array()) return;
        for (const json& t : *it) {
            if (!t.is_object()) continue;
            const std::string file = field(t, "file");
            if (file.empty()) continue;
            TrackCredit c;
            c.title = field(t, "title");
            c.original = field(t, "original_game");
            if (c.original.empty()) c.original = field(t, "original_game_or_composer");
            c.composer = field(t, "composer");
            c.porter = field(t, "porter");
            c.unconfirmed = field(t, "confidence") == "unconfirmed";
            out[lower(game + "/" + file)] = std::move(c);
        }
    } catch (...) {}
}
State& state() {
    static State s;
    return s;
}

void ensureScanned() {
    if (!state().scanned) rescan();
}

std::vector<std::string> creditLinesFrom(const fs::path& dir) {
    std::vector<std::string> out;
    std::string text;
    if (vfs::readText(dir / "credits.json", text)) {
        try {
            const json j = json::parse(text);
            auto names = [&](const char* key) {
                std::string s;
                if (auto it = j.find(key); it != j.end() && it->is_array())
                    for (const auto& n : *it)
                        if (n.is_string() && n.get<std::string>() != "unknown") s += (s.empty() ? "" : ", ") + n.get<std::string>();
                return s;
            };
            if (std::string a = names("hack_authors"); !a.empty()) out.push_back("Hack: " + a);
            if (std::string a = names("music_porters"); !a.empty()) out.push_back("Music ports: " + a);
            if (std::string a = names("composers"); !a.empty()) out.push_back("Music: " + a);
            if (j.contains("note") && j["note"].is_string()) out.push_back(j["note"].get<std::string>());
        } catch (...) {}
        return out;
    }
    if (vfs::readText(dir / "credits.txt", text)) {
        size_t p = 0;
        while (p < text.size()) {
            size_t e = text.find('\n', p);
            if (e == std::string::npos) e = text.size();
            std::string line = text.substr(p, e - p);
            while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
            if (!line.empty()) out.push_back(line);
            p = e + 1;
        }
    }
    return out;
}

}  // namespace

std::string userRoot() {
    const fs::path p = u8(vfs::userDir()) / "Music";
    std::error_code ec;
    fs::create_directories(p, ec);
    return str(p);
}

std::string customDir() {
    const fs::path p = u8(userRoot()) / "Custom";
    std::error_code ec;
    fs::create_directories(p, ec);
    return str(p);
}

std::vector<std::string> roots() {
    std::vector<std::string> out;
    const std::string a = str(u8(vfs::baseDir()) / "Music");
    if (vfs::isDir(u8(a))) out.push_back(a);
    const std::string b = str(u8(vfs::userDir()) / "Music");
    std::error_code ec;
    if (lower(b) != lower(a) && fs::is_directory(u8(b), ec)) out.push_back(b);
    return out;
}

std::string soundFontDir() {
    for (const std::string& r : roots())
        if (vfs::isDir(u8(r) / "SoundFonts")) return str(u8(r) / "SoundFonts");
    return {};
}

void rescan() {
    State& s = state();
    s.songs.clear();
    s.credits.clear();
    s.tracks.clear();
    s.scanned = true;
    std::map<std::string, std::pair<int, SongInfo>> byId;  // lower id -> (ext rank, song)
    for (const std::string& root : roots()) {
        for (const vfs::Entry& e : vfs::listRecursive(u8(root))) {
            const fs::path rel = e.full.lexically_relative(u8(root));
            const std::string ext = lower(str(e.full.extension()));
            if (lower(str(e.full.filename())) == "credits.json" || lower(str(e.full.filename())) == "credits.txt") {
                const std::string game = rel.has_parent_path() ? str(*rel.begin()) : "Other";
                if (!s.credits.count(game)) {
                    s.credits[game] = creditLinesFrom(e.full.parent_path());
                    loadTrackCredits(e.full.parent_path(), game, s.tracks);
                }
                continue;
            }
            const int rank = extRank(ext);
            if (rank < 0) continue;
            auto it = rel.begin();
            std::string game = rel.has_parent_path() ? str(*it) : "Other";
            if (lower(game) == "soundfonts") continue;
            SongInfo song;
            song.game = game;
            song.title = str(e.full.stem());
            song.path = str(e.full);
            song.midi = ext == ".mid" || ext == ".midi";
            // id: everything under the game folder (deeper folders stay in the id), without the extension
            fs::path sub = rel.has_parent_path() ? rel.lexically_relative(*rel.begin()) : rel;
            sub.replace_extension();
            song.id = game + "/" + sub.generic_string();
            const SongMeta meta = readMeta(song.path);
            if (!meta.title.empty()) song.title = meta.title;
            auto [pos, fresh] = byId.try_emplace(lower(song.id), rank, song);
            if (!fresh && rank < pos->second.first) pos->second = {rank, song};  // first root wins on equal rank
        }
    }
    for (auto& [k, v] : byId) {
        SongInfo& song = v.second;
        // credits.json title when the sidecar has none (credits files are read in the same pass, possibly after the song)
        if (readMeta(song.path).title.empty())
            if (auto c = s.tracks.find(lower(song.game + "/" + str(u8(song.path).filename()))); c != s.tracks.end() && !c->second.title.empty())
                song.title = c->second.title + (c->second.unconfirmed ? " (?)" : "");
        s.songs.push_back(std::move(song));
    }
    std::stable_sort(s.songs.begin(), s.songs.end(), [](const SongInfo& a, const SongInfo& b) {
        const std::string ga = lower(a.game), gb = lower(b.game);
        if (ga != gb) {
            if (ga == "custom") return false;  // Custom last
            if (gb == "custom") return true;
            return ga < gb;
        }
        return lower(a.id) < lower(b.id);
    });
}

const std::vector<SongInfo>& songs() {
    ensureScanned();
    return state().songs;
}

const SongInfo* find(const std::string& id) {
    ensureScanned();
    const std::string l = lower(id);
    for (const SongInfo& s : state().songs) if (lower(s.id) == l) return &s;
    return nullptr;
}

std::vector<std::string> games() {
    std::vector<std::string> out;
    for (const SongInfo& s : songs()) if (out.empty() || out.back() != s.game) out.push_back(s.game);
    return out;
}

std::vector<std::string> credits(const std::string& game) {
    ensureScanned();
    auto it = state().credits.find(game);
    return it == state().credits.end() ? std::vector<std::string>{} : it->second;
}

std::optional<TrackCredit> trackCredit(const SongInfo& song) {
    ensureScanned();
    auto it = state().tracks.find(lower(song.game + "/" + str(u8(song.path).filename())));
    if (it == state().tracks.end()) return std::nullopt;
    return it->second;
}

std::string creditLine(const TrackCredit& c, const std::string& fallbackTitle) {
    std::string s = c.title.empty() ? fallbackTitle : c.title;
    if (!c.original.empty()) s += " - " + c.original;
    if (!c.composer.empty()) s += ", " + c.composer;
    if (!c.porter.empty()) s += ", ported by " + c.porter;
    if (c.unconfirmed) s += " (unconfirmed)";
    return s;
}

std::vector<std::pair<std::string, bool>> creditsScreenLines() {
    std::vector<std::pair<std::string, bool>> out;
    for (const std::string& g : games()) {
        const auto lines = credits(g);
        std::vector<std::string> tracks;
        for (const SongInfo& s : songs())
            if (s.game == g)
                if (auto c = trackCredit(s)) tracks.push_back(creditLine(*c, s.title));
        if (lines.empty() && tracks.empty()) continue;
        if (out.empty()) out.push_back({"Music Library", true});
        out.push_back({"* " + g + " *", false});
        for (const std::string& l : lines) out.push_back({l, false});
        for (const std::string& l : tracks) out.push_back({l, false});
        out.push_back({"", false});
    }
    if (!out.empty() && out.back().first.empty()) out.pop_back();
    return out;
}

bool isLibraryPath(const std::string& path) {
    const std::string p = lower(str(u8(path).lexically_normal()));
    for (const std::string& r : roots()) {
        const std::string rr = lower(str(u8(r).lexically_normal()));
        if (p.rfind(rr, 0) == 0) return true;
    }
    const std::string ur = lower(str(u8(userRoot()).lexically_normal()));
    return p.rfind(ur, 0) == 0;
}

std::string sidecarPath(const std::string& songPath) {
    fs::path p = u8(songPath);
    p.replace_extension(".bgm");
    return str(p);
}

std::recursive_mutex& metaMutex() {
    static std::recursive_mutex m;
    return m;
}

SongMeta readMeta(const std::string& songPath) {
    std::lock_guard<std::recursive_mutex> lock(metaMutex());
    SongMeta m;
    std::string text;
    if (!vfs::readText(u8(sidecarPath(songPath)), text)) return m;
    m.loop = parseLoopPoints(text);
    try {
        const json j = json::parse(text);
        m.soundFont = j.value("SoundFont", std::string());
        m.title = j.value("Title", std::string());
        m.autoLoop = j.value("Auto", false);
    } catch (...) {}
    return m;
}

bool writeMeta(const std::string& songPath, const SongMeta& meta) {
    std::lock_guard<std::recursive_mutex> lock(metaMutex());
    json j = json::object();
    std::string old;
    if (vfs::readText(u8(sidecarPath(songPath)), old)) {
        try { j = json::parse(old); } catch (...) { j = json::object(); }
        if (!j.is_object()) j = json::object();
    }
    if (meta.loop) { j["LoopBegin"] = meta.loop->beginMs; j["LoopEnd"] = meta.loop->endMs; }
    else { j.erase("LoopBegin"); j.erase("LoopEnd"); }
    if (!meta.soundFont.empty()) j["SoundFont"] = meta.soundFont; else j.erase("SoundFont");
    if (!meta.title.empty()) j["Title"] = meta.title;
    if (meta.autoLoop) j["Auto"] = true; else j.erase("Auto");
    std::ofstream f(u8(sidecarPath(songPath)), std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f << j.dump(1);
    return static_cast<bool>(f);
}

std::optional<LoopPoints> oggLoopTags(const std::vector<uint8_t>& b) {
    if (b.size() < 64 || std::memcmp(b.data(), "OggS", 4) != 0) return std::nullopt;
    // sample rate from the identification header ("\x01vorbis", version u32, channels u8, rate u32)
    long rate = 0;
    const size_t scan = std::min<size_t>(b.size(), 1 << 16);
    for (size_t i = 0; i + 16 < scan; ++i)
        if (b[i] == 1 && std::memcmp(&b[i + 1], "vorbis", 6) == 0) {
            rate = b[i + 12] | (b[i + 13] << 8) | (b[i + 14] << 16) | (long(b[i + 15]) << 24);
            break;
        }
    if (rate <= 0) return std::nullopt;
    auto tag = [&](const char* name) -> long long {
        const size_t n = std::strlen(name);
        for (size_t i = 0; i + n + 1 < scan; ++i) {
            bool eq = true;
            for (size_t k = 0; k < n && eq; ++k) eq = std::toupper(b[i + k]) == name[k];
            if (!eq || b[i + n] != '=') continue;
            long long v = 0;
            size_t k = i + n + 1;
            bool any = false;
            while (k < scan && std::isdigit(b[k])) { v = v * 10 + (b[k] - '0'); ++k; any = true; }
            if (any) return v;
        }
        return -1;
    };
    const long long start = tag("LOOPSTART");
    if (start < 0) return std::nullopt;
    long long end = -1;
    if (const long long len = tag("LOOPLENGTH"); len > 0) end = start + len;
    else end = tag("LOOPEND");
    if (end <= start) return std::nullopt;
    LoopPoints lp{static_cast<int>(start * 1000 / rate), static_cast<int>(end * 1000 / rate)};
    return lp.valid() ? std::optional<LoopPoints>(lp) : std::nullopt;
}

FoundLoop findLoop(const int16_t* pcm, int64_t frames, int channels, int rate) {
    FoundLoop out;
    if (!pcm || frames < int64_t(rate) * 20 || channels < 1) return out;
    // Features: log energy in 8 bands per 50 ms hop (cascaded one-pole low-passes).
    const int hop = static_cast<int>(std::max<int64_t>(std::max(1, rate / 20), frames / 6000));  // <= 6000 hops
    const int64_t n = frames / hop;
    constexpr int kBands = 8;
    static const double cut[kBands - 1] = {100, 200, 400, 800, 1600, 3200, 6400};
    double coef[kBands - 1];
    for (int i = 0; i < kBands - 1; ++i) coef[i] = 1.0 - std::exp(-2 * 3.14159265358979 * cut[i] / rate);
    std::vector<float> feat(size_t(n) * kBands);
    std::vector<float> loud(static_cast<size_t>(n));
    double lp[kBands - 1] = {};
    for (int64_t h = 0; h < n; ++h) {
        double e[kBands] = {};
        for (int k = 0; k < hop; ++k) {
            const int64_t f = h * hop + k;
            double x = 0;
            for (int c = 0; c < channels; ++c) x += pcm[f * channels + c];
            x /= 32768.0 * channels;
            double prev = 0;
            for (int i = 0; i < kBands - 1; ++i) {
                lp[i] += coef[i] * (x - lp[i]);
                const double band = lp[i] - prev;
                e[i] += band * band;
                prev = lp[i];
            }
            e[kBands - 1] += (x - prev) * (x - prev);
        }
        double tot = 0;
        for (int i = 0; i < kBands; ++i) { feat[size_t(h) * kBands + i] = static_cast<float>(std::log10(1e-9 + e[i] / hop)); tot += e[i]; }
        loud[size_t(h)] = static_cast<float>(tot / hop);
    }
    auto dist = [&](int64_t a, int64_t b) {
        float d = 0;
        for (int i = 0; i < kBands; ++i) d += std::fabs(feat[size_t(a) * kBands + i] - feat[size_t(b) * kBands + i]);
        return d;
    };
    // typical distance between unrelated moments (for the quality score)
    double typical = 0;
    int cnt = 0;
    for (int64_t i = 0; i < n; i += 7)
        for (int64_t j = i + n / 3; j < n; j += 997) { typical += dist(i, j); ++cnt; }
    typical = cnt ? typical / cnt : 1.0;
    if (typical <= 1e-6) return out;
    float maxLoud = 0;
    for (float l : loud) maxLoud = std::max(maxLoud, l);
    const float quiet = maxLoud * 1e-3f;

    const double hopSec = double(hop) / rate;
    const int64_t w = std::min<int64_t>(static_cast<int64_t>(8.0 / hopSec), n / 4);  // 8 s of matching music after both points
    const int64_t minLag = std::max<int64_t>(static_cast<int64_t>(10.0 / hopSec), w); // loops of 10 s or more
    double best = 1e30;
    int64_t bestA = -1, bestB = -1;
    std::vector<float> d(static_cast<size_t>(n));
    for (int64_t lag = minLag; lag + w <= n; ++lag) {
        const int64_t m = n - lag;  // i + lag < n
        for (int64_t i = 0; i < m; ++i) d[size_t(i)] = dist(i, i + lag);
        double sum = 0;
        int quietCount = 0;
        for (int64_t i = 0; i < w; ++i) { sum += d[size_t(i)]; quietCount += loud[size_t(i)] < quiet; }
        for (int64_t i = 0; i + w <= m; ++i) {
            if (i > 0) {
                sum += d[size_t(i + w - 1)] - d[size_t(i - 1)];
                quietCount += (loud[size_t(i + w - 1)] < quiet) - (loud[size_t(i - 1)] < quiet);
            }
            if (quietCount > w / 4) continue;  // silence matches silence: not a loop
            const int64_t b = i + lag;
            // prefer loops that end late (cover the song) and start early
            const double score = sum / w * (1.0 + 0.25 * (1.0 - double(b) / n) + 0.05 * double(i) / n);
            if (score < best) { best = score; bestA = i; bestB = b; }
        }
    }
    if (bestA < 0) return out;
    out.quality = std::clamp(1.0 - (best / typical), 0.0, 1.0);
    if (out.quality < 0.25) return out;

    // Sample-exact end: the offset around bestB whose following 0.5 s best matches the music after bestA.
    const int64_t a0 = bestA * hop;
    const int64_t len = std::min<int64_t>(rate / 2, frames - bestB * hop - hop - 1);
    if (len < rate / 10) return out;
    auto mono = [&](int64_t f) {
        int s = 0;
        for (int c = 0; c < channels; ++c) s += pcm[f * channels + c];
        return float(s) / channels;
    };
    auto corr = [&](int64_t b0, int stride) {
        double xy = 0, xx = 0, yy = 0;
        for (int64_t k = 0; k < len; k += stride) {
            const double x = mono(a0 + k), y = mono(b0 + k);
            xy += x * y; xx += x * x; yy += y * y;
        }
        return xx > 0 && yy > 0 ? xy / std::sqrt(xx * yy) : 0.0;
    };
    int64_t bestOff = bestB * hop;
    double bestC = -2;
    for (int64_t off = std::max<int64_t>(a0 + 1, bestB * hop - hop); off <= bestB * hop + hop && off + len < frames; off += 8) {
        const double c = corr(off, 4);
        if (c > bestC) { bestC = c; bestOff = off; }
    }
    for (int64_t off = bestOff - 8; off <= bestOff + 8; ++off) {
        if (off <= a0 || off + len >= frames) continue;
        const double c = corr(off, 1);
        if (c > bestC) { bestC = c; bestOff = off; }
    }
    out.begin = a0;
    out.end = bestOff;
    return out;
}

// ---- SoundFonts

namespace {
std::string familyFont(const std::string& style) {
    const std::string s = lower(style);
    auto starts = [&](const char* p) { return s.rfind(p, 0) == 0; };
    if (starts("smb") || starts("asmb") || s == "marioarcade") return "8bitsf.sf2";                  // NES
    if (starts("sml") || starts("wario") || starts("wl")) return "8bitsf.sf2";                        // Game Boy
    if (starts("smw") || starts("smas") || starts("yoshi") || starts("sma4")) return "super_nintendo_unofficial_update.sf2";  // SNES / GBA
    return {};
}

std::string findFile(const std::string& dir, const std::string& name) {
    if (dir.empty() || name.empty()) return {};
    for (const vfs::Entry& e : vfs::list(u8(dir)))
        if (!e.dir && lower(str(e.full.filename())) == lower(name)) return str(e.full);
    return {};
}
}  // namespace

std::vector<std::string> soundFontNames() {
    std::vector<std::string> out;
    const std::string dir = soundFontDir();
    if (dir.empty()) return out;
    for (const vfs::Entry& e : vfs::list(u8(dir)))
        if (!e.dir && lower(str(e.full.extension())) == ".sf2") out.push_back(str(e.full.filename()));
    std::sort(out.begin(), out.end(), [](const std::string& a, const std::string& b) { return lower(a) < lower(b); });
    return out;
}

std::string soundFontFor(const std::string& style, const std::string& songOverride, const std::vector<std::string>& dataRoots) {
    const std::string dir = soundFontDir();
    if (!songOverride.empty() && lower(songOverride) != "default")
        if (std::string p = findFile(dir, songOverride); !p.empty()) return p;
    if (lower(songOverride) != "default" && !dir.empty()) {
        std::string text;
        if (vfs::readText(u8(dir) / "soundfonts.json", text)) {
            try {
                const json j = json::parse(text);
                if (auto st = j.find("styles"); st != j.end() && st->is_object())
                    for (auto it = st->begin(); it != st->end(); ++it)
                        if (lower(it.key()) == lower(style) && it->is_string())
                            if (std::string p = findFile(dir, it->get<std::string>()); !p.empty()) return p;
                if (j.contains("default") && j["default"].is_string())
                    if (std::string p = findFile(dir, j["default"].get<std::string>()); !p.empty() && familyFont(style).empty()) return p;
            } catch (...) {}
        }
        if (std::string p = findFile(dir, familyFont(style)); !p.empty()) return p;
    }
    for (const std::string& r : dataRoots) {
        if (std::string p = findFile(str(u8(r) / "Resources" / "Soundfont"), "default.sf2"); !p.empty()) return p;
    }
    if (std::string p = findFile(dir, "default.sf2"); !p.empty()) return p;
    const auto names = soundFontNames();  // last resort: any font in Music/SoundFonts
    return names.empty() ? std::string() : findFile(dir, names.front());
}

std::shared_ptr<SoundFont> loadSoundFont(const std::string& path) {
    static std::mutex mu;
    static std::vector<std::pair<std::string, std::shared_ptr<SoundFont>>> cache;
    std::lock_guard<std::mutex> lock(mu);
    for (auto& [p, sf] : cache) if (p == path) return sf;
    std::vector<uint8_t> bytes;
    if (path.empty() || !vfs::read(u8(path), bytes)) return nullptr;
    auto sf = SoundFont::load(bytes);
    if (!sf) { SDL_Log("Music: %s is not a SoundFont 2 file", path.c_str()); return nullptr; }
    cache.insert(cache.begin(), {path, sf});
    if (cache.size() > 2) cache.pop_back();
    return sf;
}

// ---- import

namespace {
std::string safeName(std::string s) {
    for (char& c : s)
        if (c == '<' || c == '>' || c == ':' || c == '"' || c == '|' || c == '?' || c == '*' || c == '/' || c == '\\') c = '_';
    while (!s.empty() && (s.back() == '.' || s.back() == ' ')) s.pop_back();
    return s.empty() ? std::string("Song") : s;
}

#ifdef _WIN32
bool runFfmpeg(const fs::path& in, const fs::path& out) {
    wchar_t exe[MAX_PATH];
    if (!SearchPathW(nullptr, L"ffmpeg.exe", nullptr, MAX_PATH, exe, nullptr)) return false;
    std::wstring cmd = L"\"" + std::wstring(exe) + L"\" -y -loglevel error -i \"" + in.wstring() +
                       L"\" -vn -c:a libvorbis -q:a 5 \"" + out.wstring() + L"\"";
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) return false;
    WaitForSingleObject(pi.hProcess, 120000);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    std::error_code ec;
    return code == 0 && fs::file_size(out, ec) > 0;
}
#else
bool runFfmpeg(const fs::path&, const fs::path&) { return false; }
#endif
}  // namespace

std::string importSong(const std::string& srcPath, std::string& error, std::string& note) {
    const fs::path src = u8(srcPath);
    std::error_code ec;
    if (!fs::is_regular_file(src, ec)) { error = "file not found"; return {}; }
    std::string ext = lower(str(src.extension()));
    if (extRank(ext) < 0) { error = "not a song (ogg, mp3, wav, aif, mid)"; return {}; }
    const fs::path dir = u8(customDir());
    std::string stem = safeName(str(src.stem()));
    // a free name
    auto taken = [&](const std::string& s) {
        for (const char* e : {".ogg", ".mp3", ".mid", ".midi", ".wav", ".aif", ".aiff"})
            if (fs::exists(dir / u8(s + e), ec)) return true;
        return false;
    };
    std::string name = stem;
    for (int i = 2; taken(name); ++i) name = stem + " " + std::to_string(i);
    fs::path dst;
    if (ext == ".wav" || ext == ".aif" || ext == ".aiff") {
        dst = dir / u8(name + ".ogg");
        if (!runFfmpeg(src, dst)) {
            fs::remove(dst, ec);
            dst = dir / u8(name + ext);
            note = "kept as " + ext.substr(1) + " (install ffmpeg to shrink it to OGG)";
        } else {
            note = "converted to OGG";
        }
    } else {
        dst = dir / u8(name + (ext == ".midi" ? std::string(".mid") : ext));
    }
    if (!fs::exists(dst, ec) && !fs::copy_file(src, dst, ec)) { error = "could not copy: " + ec.message(); return {}; }
    rescan();
    return "Custom/" + name;
}

// ---- base64

std::string base64Encode(const std::vector<uint8_t>& b) {
    static const char* t = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve((b.size() + 2) / 3 * 4);
    for (size_t i = 0; i < b.size(); i += 3) {
        const uint32_t v = (uint32_t(b[i]) << 16) | (i + 1 < b.size() ? b[i + 1] << 8 : 0) | (i + 2 < b.size() ? b[i + 2] : 0);
        out += t[(v >> 18) & 63];
        out += t[(v >> 12) & 63];
        out += i + 1 < b.size() ? t[(v >> 6) & 63] : '=';
        out += i + 2 < b.size() ? t[v & 63] : '=';
    }
    return out;
}

std::vector<uint8_t> base64Decode(const std::string& s) {
    std::vector<uint8_t> out;
    uint32_t v = 0;
    int bits = 0;
    for (char c : s) {
        int d;
        if (c >= 'A' && c <= 'Z') d = c - 'A';
        else if (c >= 'a' && c <= 'z') d = c - 'a' + 26;
        else if (c >= '0' && c <= '9') d = c - '0' + 52;
        else if (c == '+') d = 62;
        else if (c == '/') d = 63;
        else continue;
        v = (v << 6) | uint32_t(d);
        bits += 6;
        if (bits >= 8) { bits -= 8; out.push_back(static_cast<uint8_t>((v >> bits) & 0xFF)); }
    }
    return out;
}

std::string resolve(const std::string& id, const std::string& embedded) {
    const SongInfo* s = find(id);
    if (embedded.empty()) return s ? s->path : std::string();
    const std::vector<uint8_t> bytes = base64Decode(embedded);
    if (!isMidi(bytes)) return s ? s->path : std::string();
    if (s) {
        std::vector<uint8_t> local;
        if (vfs::read(u8(s->path), local) && local == bytes) return s->path;
    }
    // write the level's own copy
    const fs::path dir = u8(userRoot()) / "Downloaded";
    std::error_code ec;
    fs::create_directories(dir, ec);
    const fs::path p = dir / u8(safeName(id) + ".mid");
    std::vector<uint8_t> have;
    if (!(vfs::read(p, have) && have == bytes)) {
        std::ofstream f(p, std::ios::binary | std::ios::trunc);
        if (!f) return s ? s->path : std::string();
        f.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    }
    return str(p);
}

}  // namespace mvr::musiclib
