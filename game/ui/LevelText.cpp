#include "game/ui/LevelText.h"
#include "engine/ui/BitmapFont.h"
#include "engine/ui/TextShape.h"

namespace mvr {

std::string unescapeLevelText(std::string_view raw) {
    std::string out;
    out.reserve(raw.size());
    for (size_t i = 0; i < raw.size(); ++i) {
        const char c = raw[i];
        if (c == '\\' && i + 1 < raw.size()) {
            const char n = raw[i + 1];
            if (n == 'r' && i + 3 < raw.size() && raw[i + 2] == '\\' && raw[i + 3] == 'n') { out += '\n'; i += 3; continue; }
            if (n == 'n') { out += '\n'; ++i; continue; }  // [C] the original's only escape
            if (n == 'r') { ++i; continue; }
            if (n == 't') { out += ' '; ++i; continue; }
        }
        if (c == '\r') {
            if (i + 1 < raw.size() && raw[i + 1] == '\n') continue;  // CR LF -> the LF
            out += '\n';
            continue;
        }
        out += c == '\t' ? ' ' : c;
    }
    return out;
}

std::vector<std::string> wrapLevelText(const BitmapFont& font, std::string_view text, int width) {
    std::vector<std::string> lines;
    size_t start = 0;
    while (true) {  // each hard line
        const size_t nl = text.find('\n', start);
        const std::string_view para = text.substr(start, nl == std::string_view::npos ? std::string_view::npos : nl - start);
        std::string cur;
        bool any = false;
        // Break units: words at spaces, each CJK character on its own (engine/ui/TextShape.h).
        for (const text::Token& tok : text::tokens(para)) {
            std::string word = tok.text;
            const std::string trial = cur.empty() ? word : cur + (tok.spaceBefore ? " " : "") + word;
            if (font.textWidth(trial) <= width) { cur = trial; continue; }
            if (!cur.empty()) { lines.push_back(cur); any = true; cur.clear(); }
            while (font.textWidth(word) > width && word.size() > 1) {  // a word too long for one line: cut between characters
                const size_t n = text::fittingPrefix(word, [&](std::string_view p) { return font.textWidth(p) <= width; });
                if (n >= word.size()) break;
                lines.push_back(word.substr(0, n));
                any = true;
                word = word.substr(n);
            }
            cur = word;
        }
        if (!cur.empty() || !any) lines.push_back(cur);
        if (nl == std::string_view::npos) break;
        start = nl + 1;
    }
    while (!lines.empty() && lines.back().empty() && lines.size() > 1) lines.pop_back();
    return lines;
}

std::string fitText(const BitmapFont& font, std::string_view text, int width) {
    std::string s(text);
    if (font.textWidth(s) <= width) return s;
    const int dots = font.textWidth("...");
    while (!s.empty() && font.textWidth(s) + dots > width) {  // drop the last whole character (UTF-8)
        size_t k = s.size() - 1;
        while (k > 0 && (static_cast<unsigned char>(s[k]) & 0xC0) == 0x80) --k;
        s.erase(k);
    }
    while (!s.empty() && s.back() == ' ') s.pop_back();
    return s.empty() ? std::string() : s + "...";
}

}  // namespace mvr
