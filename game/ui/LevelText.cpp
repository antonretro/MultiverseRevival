#include "game/ui/LevelText.h"
#include "engine/ui/BitmapFont.h"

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
        size_t at = 0;
        bool any = false;
        while (at <= para.size()) {
            const size_t sp = para.find(' ', at);
            std::string word(para.substr(at, sp == std::string_view::npos ? std::string_view::npos : sp - at));
            at = sp == std::string_view::npos ? para.size() + 1 : sp + 1;
            if (word.empty()) continue;
            const std::string trial = cur.empty() ? word : cur + " " + word;
            if (font.textWidth(trial) <= width) { cur = trial; continue; }
            if (!cur.empty()) { lines.push_back(cur); any = true; cur.clear(); }
            while (font.textWidth(word) > width && word.size() > 1) {  // a word too long for one line
                size_t n = word.size() - 1;
                while (n > 1 && font.textWidth(word.substr(0, n)) > width) --n;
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
    while (!s.empty() && font.textWidth(s) + dots > width) s.pop_back();
    while (!s.empty() && s.back() == ' ') s.pop_back();
    return s.empty() ? std::string() : s + "...";
}

}  // namespace mvr
