#include "game/ui/DialoguePacing.h"
#include <algorithm>
#include <cctype>

namespace mvr::dlgpace {

namespace {

bool isSpace(unsigned char c) { return c == ' ' || c == '\n' || c == '\t' || c == '\r'; }
bool isStop(unsigned char c) { return c == '.' || c == '!' || c == '?'; }
bool isComma(unsigned char c) { return c == ',' || c == ';' || c == ':'; }

// Whole words of the speaker's name, lower case ("Blue Toad" -> blue, toad).
bool nameHas(const std::string& name, const char* word) {
    std::string cur;
    for (char ch : name + " ") {
        const unsigned char c = static_cast<unsigned char>(ch);
        if (std::isalnum(c)) cur += static_cast<char>(std::tolower(c));
        else if (!cur.empty()) {
            if (cur == word) return true;
            cur.clear();
        }
    }
    return false;
}

}  // namespace

std::vector<unsigned char> emphasisMask(const std::string& text) {
    std::vector<unsigned char> mask(text.size(), 0);
    struct Word { size_t b, e; bool caps, bang; int letters; };
    std::vector<Word> words;
    int allLetters = 0, capsLetters = 0;
    for (size_t i = 0; i < text.size();) {
        if (isSpace(static_cast<unsigned char>(text[i]))) { ++i; continue; }
        Word w{i, i, false, false, 0};
        int lower = 0;
        while (w.e < text.size() && !isSpace(static_cast<unsigned char>(text[w.e]))) {
            const unsigned char c = static_cast<unsigned char>(text[w.e]);
            if (c < 0x80 && std::isalpha(c)) {
                ++w.letters;
                if (std::islower(c)) ++lower;
            }
            if (c == '!') w.bang = true;
            ++w.e;
        }
        w.caps = w.letters >= 2 && lower == 0;
        allLetters += w.letters;
        if (w.caps) capsLetters += w.letters;
        words.push_back(w);
        i = w.e;
    }
    // A text in capitals throughout is the writer's style, not shouting every word: then only the "!" words pop.
    const bool shouting = allLetters > 0 && capsLetters * 10 >= allLetters * 6;
    for (const Word& w : words)
        if ((w.caps && !shouting) || w.bang)
            for (size_t k = w.b; k < w.e; ++k) mask[k] = kEmphasis;
    return mask;
}

Voice voiceFor(int kind, const std::string& speaker, bool classic) {
    Voice v;
    if (classic) {  // the original's pace (v7.8 [C]); delayAfter applies its own stops
        v.charTicks = kind == 0 ? 5 : 2;
        v.longPause = v.shortPause = kind == 0 ? 25 : 10;
        v.linePause = 0;
        v.blipGap = 0;
        return v;
    }
    switch (kind) {
        case 0:  // a Message Block: the original's stops exactly (5 a letter, 25 after "." only: delayAfter); every letter ticks
            v = {5, 25, 5, 0, 0, 100};
            break;
        case 2:  // a Sign Board: read a little slower, a lower tick
            v = {3, 12, 6, 8, 4, 85};
            break;
        case 3:  // the princess
            v = {2, 10, 6, 6, 3, 130};
            break;
        default: {  // an NPC: its own voice by name (the roster's cast; anything else a middle voice)
            v = {2, 10, 6, 6, 3, 110};
            if (nameHas(speaker, "toad")) v.pitchPct = 125;
            else if (nameHas(speaker, "peach") || nameHas(speaker, "princess")) v.pitchPct = 130;
            else if (nameHas(speaker, "luigi")) v.pitchPct = 112;
            else if (nameHas(speaker, "mario")) v.pitchPct = 104;
            else if (nameHas(speaker, "neoarc") || nameHas(speaker, "flower")) v.pitchPct = 95;  // the Talking Flower keeps the voice it had under its old plate
            break;
        }
    }
    return v;
}

int delayAfter(const Voice& v, int kind, const std::string& page, const std::vector<unsigned char>& flags, int at, bool classic) {
    const unsigned char c = at >= 0 && at < static_cast<int>(page.size()) ? static_cast<unsigned char>(page[static_cast<size_t>(at)]) : ' ';
    // Classic, and a Message Block in either look (Demo 2.1 / v7.8 [C], the box's behaviour wins): the original's stops exactly.
    if (classic || kind == 0) {
        const bool pause = kind != 0 ? (c == '.' || c == ',' || c == '!') : c == '.';
        return pause ? v.longPause : v.charTicks;
    }
    if (at + 1 >= static_cast<int>(page.size())) return v.charTicks;  // the page's last letter: nothing follows
    const unsigned char next = static_cast<unsigned char>(page[static_cast<size_t>(at + 1)]);
    const bool lineEnd = at < static_cast<int>(flags.size()) && (flags[static_cast<size_t>(at)] & kLineEnd);
    // A stop only ends something when a space, a line end, a quote / bracket or more punctuation follows ("1.5", "www.x" don't).
    const bool boundary = lineEnd || isSpace(next) || next == '"' || next == '\'' || next == ')' || isStop(next) || isComma(next);
    int d = v.charTicks;
    if (isStop(c) && boundary) {
        // "?!" / "!!": stop after the last one; "..." stops on every dot (a trailing-off pause).
        const bool more = (c == '!' || c == '?') && (next == '!' || next == '?');
        d = more ? v.charTicks : v.longPause;
    } else if (isComma(c) && boundary) {
        d = v.shortPause;
    }
    if (lineEnd) d = std::max(d, v.linePause);
    return d;
}

Step Typewriter::tick(const Voice& v, int kind, const Page& p, bool press, bool held, bool instant, bool classic) {
    Step s;
    if (pageTicks < (1 << 20)) ++pageTicks;
    if (sinceBlip < (1 << 20)) ++sinceBlip;
    static const std::string kNone;
    static const std::vector<unsigned char> kNoFlags;
    const std::string& text = p.text ? *p.text : kNone;
    const std::vector<unsigned char>& flags = p.flags ? *p.flags : kNoFlags;
    const int chars = p.chars;
    if (instant && chars < (1 << 19) && reveal < chars) reveal = chars;  // Instant: no typing
    if (reveal < chars && (held || --wait <= 0)) {
        const int at = reveal;
        reveal = at + 1;
        idle = 0;
        wait = delayAfter(v, kind, text, flags, at, classic);
        s.typed = at;
        const unsigned char c = at < static_cast<int>(text.size()) ? static_cast<unsigned char>(text[static_cast<size_t>(at)]) : ' ';
        if (classic) {
            s.blip = true;  // the original ticks on every letter
        } else {
            // Letters and digits (and the first byte of a UTF-8 character) blip; spaces, punctuation and the rest of a
            // multi-byte character do not; never closer than blipGap ticks.
            const bool voiced = c >= 0xC0 || (c < 0x80 && std::isalnum(c));
            if (voiced && sinceBlip >= v.blipGap) {
                s.blip = true;
                sinceBlip = 0;
            }
            const bool emph = at < static_cast<int>(flags.size()) && (flags[static_cast<size_t>(at)] & kEmphasis);
            const bool prevEmph = at > 0 && at - 1 < static_cast<int>(flags.size()) && (flags[static_cast<size_t>(at - 1)] & kEmphasis);
            s.emphasis = emph && !prevEmph;
        }
    } else if (idle < (1 << 20)) {
        ++idle;
    }
    if (!press) return s;
    if (reveal < chars) {
        reveal = chars;  // the whole page at once
        idle = 0;
        s.action = Action::FinishPage;
    } else if (page + 1 < p.pages) {
        ++page;  // the next page, typed out again
        reveal = 0;
        wait = 0;
        idle = 0;
        pageTicks = 0;
        s.action = Action::NextPage;
    } else {
        s.action = Action::Close;
    }
    return s;
}

}  // namespace mvr::dlgpace
