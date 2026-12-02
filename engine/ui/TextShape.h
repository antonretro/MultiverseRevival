#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace mvr::text {

// World-language text helpers (ours, Revival 1.0; the original is English only). No shaping library: the game's
// renderers are stb_truetype (smooth UI text) and Font.png + Unifont (pixel text), so the few things the languages
// need are done here:
//   - UTF-8 decode / encode (a malformed byte reads as itself, Latin-1, like TrueTypeFont's old decoder);
//   - Arabic shaping: each letter takes its isolated / final / initial / medial form from Unicode's Arabic
//     Presentation Forms-B (U+FE70-FEFF; Noto Sans Arabic and Unifont both cover them), plus the four lam-alef
//     ligatures; harakat (U+064B-065F, U+0670) are transparent to joining;
//   - right-to-left order for display: a line with any RTL letter is laid out right to left, runs of Latin letters /
//     digits (and the spaces / marks between them) keep their own left-to-right order, brackets are mirrored. This is a
//     small subset of the Unicode bidi algorithm, enough for UI strings and player names;
//   - line-break tokens: spaces separate words, and every CJK character (Han, kana, Hangul, CJK punctuation, full-width
//     forms) is a break point of its own, with closing punctuation kept on the line before and opening punctuation kept
//     with the character after.

inline std::vector<uint32_t> decode(std::string_view s) {
    std::vector<uint32_t> out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size();) {
        const unsigned char c = static_cast<unsigned char>(s[i++]);
        if (c < 0x80) { out.push_back(c); continue; }
        const int n = (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : -1;
        bool ok = n > 0 && i + static_cast<size_t>(n) <= s.size();
        uint32_t cp = ok ? (c & (0x3Fu >> n)) : c;
        for (int k = 0; ok && k < n; ++k) {
            const unsigned char d = static_cast<unsigned char>(s[i + static_cast<size_t>(k)]);
            if ((d & 0xC0) != 0x80) ok = false;
            else cp = (cp << 6) | (d & 0x3Fu);
        }
        if (!ok) { out.push_back(c); continue; }
        i += static_cast<size_t>(n);
        out.push_back(cp);
    }
    return out;
}

inline void append(std::string& out, uint32_t cp) {
    if (cp < 0x80) out += static_cast<char>(cp);
    else if (cp < 0x800) { out += static_cast<char>(0xC0 | (cp >> 6)); out += static_cast<char>(0x80 | (cp & 0x3F)); }
    else if (cp < 0x10000) {
        out += static_cast<char>(0xE0 | (cp >> 12));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (cp >> 18));
        out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    }
}
inline std::string encode(const std::vector<uint32_t>& cps) {
    std::string out;
    for (uint32_t cp : cps) append(out, cp);
    return out;
}

// True when the text has at least one character above ASCII that decodes as real UTF-8 (a lone high byte is an old
// Font.png icon code, not text).
inline bool hasMultibyte(std::string_view s) {
    for (size_t i = 0; i < s.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x80) continue;
        const int n = (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : -1;
        if (n < 0 || i + static_cast<size_t>(n) >= s.size()) return false;
        for (int k = 1; k <= n; ++k)
            if ((static_cast<unsigned char>(s[i + static_cast<size_t>(k)]) & 0xC0) != 0x80) return false;
        return true;
    }
    return false;
}

inline bool isRtl(uint32_t cp) {
    return (cp >= 0x0590 && cp <= 0x08FF) || (cp >= 0xFB1D && cp <= 0xFDFF) || (cp >= 0xFE70 && cp <= 0xFEFF);
}
inline bool isArabicMark(uint32_t cp) { return (cp >= 0x064B && cp <= 0x065F) || cp == 0x0670; }
inline bool isCjk(uint32_t cp) {
    return (cp >= 0x1100 && cp <= 0x11FF) || (cp >= 0x2E80 && cp <= 0x9FFF) || (cp >= 0xA960 && cp <= 0xA97F) ||
           (cp >= 0xAC00 && cp <= 0xD7FF) || (cp >= 0xF900 && cp <= 0xFAFF) || (cp >= 0xFE30 && cp <= 0xFE4F) ||
           (cp >= 0xFF00 && cp <= 0xFFEF) || (cp >= 0x20000 && cp <= 0x3FFFF);
}
// Wide (two-cell) characters for the pixel font: CJK except the half-width forms.
inline bool isWide(uint32_t cp) { return isCjk(cp) && !(cp >= 0xFF61 && cp <= 0xFFDC); }

// ---- Arabic shaping ----
namespace detail {
// U+0621..U+064A: the isolated form in Presentation Forms-B and the number of forms (1 none, 2 right-joining only:
// isolated / final, 4 dual-joining: isolated / final / initial / medial). 0 = not a joining letter.
struct ArForm { uint16_t iso; uint8_t forms; };
inline ArForm arabicForm(uint32_t cp) {
    static const ArForm k[] = {
        {0xFE80, 1}, {0xFE81, 2}, {0xFE83, 2}, {0xFE85, 2}, {0xFE87, 2}, {0xFE89, 4}, {0xFE8D, 2}, {0xFE8F, 4},  // 0621-0628
        {0xFE93, 2}, {0xFE95, 4}, {0xFE99, 4}, {0xFE9D, 4}, {0xFEA1, 4}, {0xFEA5, 4}, {0xFEA9, 2}, {0xFEAB, 2},  // 0629-0630
        {0xFEAD, 2}, {0xFEAF, 2}, {0xFEB1, 4}, {0xFEB5, 4}, {0xFEB9, 4}, {0xFEBD, 4}, {0xFEC1, 4}, {0xFEC5, 4},  // 0631-0638
        {0xFEC9, 4}, {0xFECD, 4},                                                                              // 0639-063A
    };
    static const ArForm k2[] = {
        {0xFED1, 4}, {0xFED5, 4}, {0xFED9, 4}, {0xFEDD, 4}, {0xFEE1, 4}, {0xFEE5, 4}, {0xFEE9, 4}, {0xFEED, 2},  // 0641-0648
        {0xFEEF, 2}, {0xFEF1, 4},                                                                              // 0649-064A
    };
    if (cp >= 0x0621 && cp <= 0x063A) return k[cp - 0x0621];
    if (cp >= 0x0641 && cp <= 0x064A) return k2[cp - 0x0641];
    return {0, 0};
}
inline bool joinsForward(uint32_t cp) { return cp == 0x0640 || arabicForm(cp).forms == 4; }      // links to the next letter
inline bool joinsBack(uint32_t cp) { return cp == 0x0640 || arabicForm(cp).forms >= 2; }         // links to the previous
}  // namespace detail

// Logical order in, logical order out, letters replaced by their contextual forms.
inline std::vector<uint32_t> shapeArabic(const std::vector<uint32_t>& in) {
    using namespace detail;
    std::vector<uint32_t> out;
    out.reserve(in.size());
    auto prevLetter = [&](size_t i) -> long {  // index of the previous non-mark character, -1 none
        for (size_t k = i; k-- > 0;) if (!isArabicMark(in[k])) return static_cast<long>(k);
        return -1;
    };
    auto nextLetter = [&](size_t i) -> long {
        for (size_t k = i + 1; k < in.size(); ++k) if (!isArabicMark(in[k])) return static_cast<long>(k);
        return -1;
    };
    for (size_t i = 0; i < in.size(); ++i) {
        const uint32_t cp = in[i];
        const ArForm f = arabicForm(cp);
        if (f.forms == 0) { out.push_back(cp); continue; }
        const long p = prevLetter(i), n = nextLetter(i);
        const bool linkPrev = p >= 0 && joinsForward(in[static_cast<size_t>(p)]) && joinsBack(cp);
        // Lam + alef: one ligature (U+FEF5-FEFC: isolated / final for alef madda, hamza above, hamza below, plain).
        if (cp == 0x0644 && n >= 0) {
            const uint32_t a = in[static_cast<size_t>(n)];
            const int lig = a == 0x0622 ? 0 : a == 0x0623 ? 1 : a == 0x0625 ? 2 : a == 0x0627 ? 3 : -1;
            if (lig >= 0) {
                out.push_back(static_cast<uint32_t>(0xFEF5 + lig * 2 + (linkPrev ? 1 : 0)));
                for (size_t k = i + 1; k < static_cast<size_t>(n); ++k) out.push_back(in[k]);  // marks between
                i = static_cast<size_t>(n);
                continue;
            }
        }
        const bool linkNext = n >= 0 && f.forms == 4 && joinsBack(in[static_cast<size_t>(n)]);
        int form = 0;  // isolated
        if (f.forms >= 2 && linkPrev) form = linkNext ? 3 : 1;
        else if (linkNext) form = 2;
        if (f.forms == 2 && form > 1) form = 1;
        out.push_back(static_cast<uint32_t>(f.iso + form));
    }
    return out;
}

// ---- display order ----
inline uint32_t mirror(uint32_t cp) {
    switch (cp) {
        case '(': return ')';
        case ')': return '(';
        case '[': return ']';
        case ']': return '[';
        case '{': return '}';
        case '}': return '{';
        case '<': return '>';
        case '>': return '<';
        case 0xAB: return 0xBB;
        case 0xBB: return 0xAB;
        default: return cp;
    }
}
inline bool isStrongLtr(uint32_t cp) {
    if ((cp >= 0x0660 && cp <= 0x0669) || (cp >= 0x06F0 && cp <= 0x06F9)) return true;  // Arabic-Indic digits read left to right
    if (cp < 0x80) return (cp >= 'A' && cp <= 'Z') || (cp >= 'a' && cp <= 'z') || (cp >= '0' && cp <= '9');
    return !isRtl(cp) && !isArabicMark(cp) && cp != 0x00A0 && !(cp >= 0x2000 && cp <= 0x206F);
}

// The characters of one line in the order they are drawn, left to right (shaped). Pure LTR text comes back as is.
inline std::vector<uint32_t> visual(std::string_view s) {
    std::vector<uint32_t> v = decode(s);
    bool rtl = false;
    for (uint32_t cp : v) rtl = rtl || isRtl(cp);
    if (!rtl) return v;
    v = shapeArabic(v);
    // Base direction RTL: neutrals between two LTR characters belong to that LTR run; the rest read right to left.
    const size_t n = v.size();
    std::vector<char> ltr(n, 0);
    for (size_t i = 0; i < n; ++i) ltr[i] = isStrongLtr(v[i]) ? 1 : 0;
    for (size_t i = 0; i < n;) {
        if (!ltr[i]) { ++i; continue; }
        size_t j = i + 1, lastStrong = i;
        while (j < n && (ltr[j] || !isRtl(v[j]))) { if (ltr[j]) lastStrong = j; ++j; }
        for (size_t k = i; k <= lastStrong; ++k) ltr[k] = 1;
        i = lastStrong + 1;
    }
    std::vector<uint32_t> out(v.rbegin(), v.rend());
    std::vector<char> l(ltr.rbegin(), ltr.rend());
    for (size_t i = 0; i < n;) {
        if (!l[i]) { out[i] = mirror(out[i]); ++i; continue; }
        size_t j = i;
        while (j < n && l[j]) ++j;
        std::reverse(out.begin() + static_cast<long>(i), out.begin() + static_cast<long>(j));
        i = j;
    }
    return out;
}
inline bool hasRtl(std::string_view s) {
    for (uint32_t cp : decode(s)) if (isRtl(cp)) return true;
    return false;
}

// ---- line breaking ----
// Closing punctuation stays at the end of the previous line, opening punctuation with the next character.
inline bool noBreakBefore(uint32_t cp) {
    switch (cp) {
        case 0x3001: case 0x3002: case 0xFF0C: case 0xFF0E: case 0xFF01: case 0xFF1F: case 0xFF1A: case 0xFF1B:
        case 0x300D: case 0x300F: case 0x3011: case 0xFF09: case 0x30FC: case 0x3005: case 0x30FB: case 0x2026:
        case '!': case '?': case '.': case ',': case ':': case ';': case ')': case ']':
        case 0x3041: case 0x3043: case 0x3045: case 0x3047: case 0x3049: case 0x3063: case 0x3083: case 0x3085: case 0x3087:
        case 0x30A1: case 0x30A3: case 0x30A5: case 0x30A7: case 0x30A9: case 0x30C3: case 0x30E3: case 0x30E5: case 0x30E7:
            return true;
        default: return false;
    }
}
inline bool noBreakAfter(uint32_t cp) {
    return cp == 0x300C || cp == 0x300E || cp == 0x3010 || cp == 0xFF08 || cp == '(' || cp == '[';
}

// A line-break unit: its text and whether a space separates it from the unit before (joined with " " when on the same
// line). CJK characters make units of their own with no space between them.
struct Token {
    std::string text;
    bool spaceBefore = false;
};
inline std::vector<Token> tokens(std::string_view s) {
    std::vector<Token> out;
    const std::vector<uint32_t> cps = decode(s);
    bool space = false;
    std::string cur;
    bool curSpace = false;
    uint32_t prev = 0;
    auto flush = [&] { if (!cur.empty()) { out.push_back({cur, curSpace}); cur.clear(); } };
    for (uint32_t cp : cps) {
        if (cp == ' ' || cp == 0x3000) { flush(); space = true; prev = cp; continue; }
        const bool cjk = isCjk(cp);
        const bool breakHere = !cur.empty() && (cjk || isCjk(prev)) && !noBreakBefore(cp) && !noBreakAfter(prev);
        if (breakHere) flush();
        if (cur.empty()) { curSpace = space && !out.empty(); space = false; }
        append(cur, cp);
        prev = cp;
    }
    flush();
    return out;
}

// The longest prefix of `s` (whole characters) that `fits` accepts; at least one character.
template <class Fits>
size_t fittingPrefix(std::string_view s, Fits&& fits) {
    size_t best = 0;
    for (size_t i = 0; i < s.size();) {
        size_t j = i + 1;
        while (j < s.size() && (static_cast<unsigned char>(s[j]) & 0xC0) == 0x80) ++j;
        if (best > 0 && !fits(s.substr(0, j))) break;
        best = j;
        i = j;
    }
    return best;
}

}  // namespace mvr::text
