#pragma once
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>
#include <nlohmann/json.hpp>
#include "engine/platform/Vfs.h"
#include "engine/ui/BitmapFont.h"

namespace mvr::lang {

// UI languages (ours, Revival; the original is English only). Anthony asked for the editor in many languages (2026-12-02).
//
// A language is one file "<ours>/lang/<code>.json" (data/ours/lang in the repo, "Ours" next to the exe):
//     {"name": "Español", "strings": {"Save": "Guardar", "Open": "Abrir", ...}}
// Keys are the English text itself, so a string nobody translated yet shows in English and adding a language is only
// a new file. English ("en") has no file.
//
// Fonts (checked 2026-12-02):
//   - the editor kit's smooth text (engine/ui/TrueTypeFont, Segoe UI / Resources/Font/ui.ttf) decodes UTF-8 and bakes
//     U+0000-017F (Latin-1 + Latin Extended-A), so Western, Central European and Turkish accents draw for real;
//   - the game's own Font.png (BitmapFont, the kit's pixel mode, the HUD) is ASCII only: codes 128-255 are icons, box
//     pieces, Greek and faces. Kit pixel text passes through pixelSafe(), which folds accents (é -> e, ß -> ss).
//   - Cyrillic, Greek, CJK, ...: neither font has them yet (TrueTypeFont bakes only up to U+017F; CJK needs a font
//     file). That is the open font decision.
// tr() gives the real UTF-8 text.
struct Language {
    std::string code, name;
};

namespace detail {
struct State {
    std::string dir;
    std::string code = "en";
    std::map<std::string, std::string, std::less<>> utf8;
};
inline State& state() {
    static State s;
    return s;
}

// Next code point of a UTF-8 string (a bad byte is taken as itself).
inline uint32_t next(std::string_view s, size_t& i) {
    const unsigned char c = static_cast<unsigned char>(s[i]);
    const int n = c < 0x80 ? 0 : (c >> 5) == 6 ? 1 : (c >> 4) == 14 ? 2 : (c >> 3) == 30 ? 3 : -1;
    if (n < 0) { ++i; return '?'; }  // a stray continuation byte
    if (n == 0) { ++i; return c; }
    if (i + static_cast<size_t>(n) >= s.size()) { i = s.size(); return '?'; }  // cut short
    uint32_t cp = n == 1 ? (c & 0x1fu) : n == 2 ? (c & 0x0fu) : (c & 0x07u);
    for (int k = 1; k <= n; ++k) cp = (cp << 6) | (static_cast<unsigned char>(s[i + static_cast<size_t>(k)]) & 0x3fu);
    i += static_cast<size_t>(n) + 1;
    return cp;
}
}  // namespace detail

// One code point as the ASCII font can draw it.
inline std::string fold(uint32_t cp) {
    if (cp < 0x80) return std::string(1, static_cast<char>(cp));
    // Latin-1 Supplement and Latin Extended-A, the letters Western, Central European and Turkish languages use.
    static const char* const kLatin1 =  // U+00C0 .. U+00FF
        "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
    if (cp >= 0xC0 && cp <= 0xFF) {
        if (cp == 0xC6) return "AE";
        if (cp == 0xE6) return "ae";
        if (cp == 0xDF) return "ss";
        return std::string(1, kLatin1[cp - 0xC0]);
    }
    if (cp >= 0x100 && cp <= 0x17F) {  // Latin Extended-A: pairs of capital / small, one base letter per pair run
        // U+0100..U+017F in order (128): A C D E G H I IJ J K L N ENG O OE R S T U W Y Z long-s.
        static const char* const kExtA =
            "AaAaAa" "CcCcCcCc" "DdDd" "EeEeEeEeEe" "GgGgGgGg" "HhHh" "IiIiIiIiIi" "Ii" "Jj" "Kkk" "LlLlLlLlLl"
            "NnNnNnn" "Nn" "OoOoOo" "Oo" "RrRrRr" "SsSsSsSs" "TtTtTt" "UuUuUuUuUuUu" "Ww" "YyY" "ZzZzZz" "s";
        const size_t k = cp - 0x100;
        return k < std::char_traits<char>::length(kExtA) ? std::string(1, kExtA[k]) : std::string("?");
    }
    switch (cp) {
        case 0xA1: return "!";
        case 0xBF: return "?";
        case 0xAB: return "<<";
        case 0xBB: return ">>";
        case 0x2018: case 0x2019: return "'";
        case 0x201C: case 0x201D: return "\"";
        case 0x2013: case 0x2014: return "-";
        case 0x2026: return "...";
        default: return "?";
    }
}

// A UTF-8 string as the ASCII font can draw it.
inline std::string foldText(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size();) out += fold(detail::next(s, i));
    return out;
}

// For the ASCII pixel font: valid UTF-8 with multi-byte characters is folded; anything else is returned as it is (single
// high bytes in old text are the font's own icon codes, e.g. '$' style glyphs, and must survive).
inline std::string pixelSafe(std::string_view s) {
    if (BitmapFont::unicodeReady()) return std::string(s);  // Unifont draws it as it is
    bool multi = false;
    for (size_t i = 0; i < s.size();) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x80) { ++i; continue; }
        const int n = (c >> 5) == 6 ? 1 : (c >> 4) == 14 ? 2 : (c >> 3) == 30 ? 3 : -1;
        if (n < 0 || i + static_cast<size_t>(n) >= s.size()) return std::string(s);
        for (int k = 1; k <= n; ++k)
            if ((static_cast<unsigned char>(s[i + static_cast<size_t>(k)]) & 0xC0) != 0x80) return std::string(s);
        multi = true;
        i += static_cast<size_t>(n) + 1;
    }
    return multi ? foldText(s) : std::string(s);
}

// Where the language files are (the "Ours" folder + "/lang"). Call once at start-up.
inline void setDirectory(std::string dir) { detail::state().dir = std::move(dir); }

inline const std::string& current() { return detail::state().code; }

// English first, then every language file found, by code.
inline std::vector<Language> available() {
    std::vector<Language> out{{"en", "English"}};
    const std::string& dir = detail::state().dir;
    if (dir.empty()) return out;
    std::vector<Language> found;
    for (const auto& e : vfs::list(dir)) {  // through the VFS: release builds keep Ours inside the pak
        if (e.is_directory() || e.path().extension() != ".json") continue;
        std::string text;
        if (!vfs::readText(e.path().string(), text)) continue;
        const nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
        if (!j.is_object()) continue;
        found.push_back({e.path().stem().string(), j.value("name", e.path().stem().string())});
    }
    std::sort(found.begin(), found.end(), [](const Language& a, const Language& b) { return a.code < b.code; });
    out.insert(out.end(), found.begin(), found.end());
    return out;
}

// Called after every switch with the language now in use (the kit picks its fallback fonts there).
inline std::function<void(const std::string&)>& onChange() {
    static std::function<void(const std::string&)> f;
    return f;
}

// Switches the UI language. "en" (or a missing / broken file) is English. True when the language is now `code`.
inline bool set(const std::string& code) {
    detail::State& s = detail::state();
    s.utf8.clear();
    s.code = "en";
    auto done = [&](bool ok) { if (onChange()) onChange()(s.code); return ok; };
    if (code.empty() || code == "en" || s.dir.empty()) return done(code.empty() || code == "en");
    std::string text;
    if (!vfs::readText((std::filesystem::path(s.dir) / (code + ".json")).string(), text)) return done(false);
    const nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
    if (!j.is_object()) return done(false);
    if (auto it = j.find("strings"); it != j.end() && it->is_object())
        for (auto kv = it->begin(); kv != it->end(); ++kv)
            if (kv.value().is_string() && !kv.value().get<std::string>().empty()) s.utf8[kv.key()] = kv.value().get<std::string>();
    s.code = code;
    return done(true);
}
// Right-to-left languages (Arabic): their strings draw right to left (engine/ui/TextShape.h).
inline bool rtl() { return current() == "ar"; }

// The UI text for `english` in the current language (UTF-8); `english` itself when untranslated. The kit's pixel mode
// folds it for the ASCII font (pixelSafe); a caller drawing straight with BitmapFont should do the same.
inline const char* tr(const char* english) {
    const auto& m = detail::state().utf8;
    if (m.empty() || !english) return english;
    auto it = m.find(std::string_view(english));
    return it == m.end() ? english : it->second.c_str();
}
inline std::string tr(const std::string& english) { return tr(english.c_str()); }
// The same for a view, without a copy (the kit's text calls translate through this: every kit string equal to a table
// key shows in the current language; English and untranslated text pass through).
inline std::string_view trv(std::string_view english) {
    const auto& m = detail::state().utf8;
    if (m.empty() || english.empty()) return english;
    auto it = m.find(english);
    return it == m.end() ? english : std::string_view(it->second);
}

}  // namespace mvr::lang
