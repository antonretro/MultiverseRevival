#include "game/ui/DialogueBox.h"
#include <SDL.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <utility>
#include <vector>
#include "engine/platform/GamePad.h"
#include "engine/platform/Screen.h"
#include "engine/ui/Anim.h"
#include "engine/ui/ButtonGlyph.h"
#include "engine/ui/Kit.h"
#include "engine/ui/UiKit.h"
#include "game/ui/DialoguePacing.h"
#include "game/ui/MenuPane.h"
#include "game/ui/MessageBox.h"

namespace mvr {

namespace {

// Beta 6 #62b: look variants for Anthony to pick from (0 = today's box, the default; 1 = clean modern panel; 2 = game-style box for retro
// styles). Chosen only by the MVR_DIALOGUE_VARIANT environment variable for now, so the shots can be rendered by the real kit.
// 3 = the speech bubble (Beta 6 #62c, Anthony: "why does the dialogue box have to be so garbage?"): one shape with its tail (same
// fill, one border all the way round, no seam), the tail at the speaker's x and the bubble above or below them so it points at who
// talks; no tail for a sign or a Message Block; the name in a plain tab (no icon); no portrait ("the arrow is pointing to that
// person anyways"), so the text has the full width; never over Mario. Variant 3 is the default from Beta 6 (Anthony's pick); the
// portrait panel of variant 1 is no longer selectable (1 shows 2, its no-portrait sibling); 0 / 2 stay for comparison shots.
int dlgVariant() {
    static const int v = [] {
        const char* e = std::getenv("MVR_DIALOGUE_VARIANT");
        const int n = e ? std::clamp(std::atoi(e), 0, 3) : 3;
        return n == 1 ? 2 : n;
    }();
    return v;
}

// Lines of the whole text: each "\n" paragraph word-wrapped to maxW at `size` (kit text); wrap false: one line each.
std::vector<std::string> wrapAll(const std::string& text, float maxW, float size, bool wrap = true) {
    std::vector<std::string> out;
    size_t start = 0;
    while (start <= text.size()) {
        const size_t nl = text.find('\n', start);
        const std::string para = text.substr(start, nl == std::string::npos ? std::string::npos : nl - start);
        // #62b: wrapped in the weight the text is drawn in (Bold; wrapping in Regular let words run past the edge). WordWrap off
        // keeps the author's own breaks, but a line wider than the box still wraps (it ran out of the box).
        if (para.empty() || (!wrap && kit::textW(para, size, kit::Weight::Bold) <= maxW)) out.push_back(para);
        else for (std::string& l : pane::wrap(para, size, maxW, 0, kit::Weight::Bold)) out.push_back(std::move(l));
        if (nl == std::string::npos) break;
        start = nl + 1;
    }
    while (!out.empty() && out.back().empty()) out.pop_back();  // no blank page at the end
    if (out.empty()) out.emplace_back();
    return out;
}

// The first `n` characters of `s`, never cutting a UTF-8 character in two.
std::string headChars(const std::string& s, int n) {
    if (n >= static_cast<int>(s.size())) return s;
    size_t k = static_cast<size_t>(std::max(0, n));
    while (k > 0 && k < s.size() && (static_cast<unsigned char>(s[k]) & 0xC0) == 0x80) --k;
    return s.substr(0, k);
}

struct Paged {
    std::vector<std::string> lines;  // the shown page's lines
    std::vector<size_t> offsets;     // where each of them starts in the text (effect tags are looked up there)
    DialogueLayout layout;
};

// emph: dlgpace::emphasisMask of `text` (or empty): its emphasis bits go into the page's flags, with a line-end bit on each
// line's last byte (the typewriter stops there).
Paged paginate(const std::string& text, float maxW, int perPage, int page, float size, bool wrap = true,
               const std::vector<unsigned char>& emph = {}) {
    const std::vector<std::string> all = wrapAll(text, maxW, size, wrap);
    std::vector<size_t> starts;  // each line's byte offset in `text` (wrapping drops the spaces it breaks at)
    for (size_t cursor = 0; const std::string& l : all) {
        const size_t at = l.empty() ? cursor : text.find(l, cursor);
        starts.push_back(at == std::string::npos ? cursor : at);
        cursor = (at == std::string::npos ? cursor : at) + l.size();
    }
    Paged p;
    perPage = std::max(1, perPage);
    p.layout.pages = std::max(1, static_cast<int>((all.size() + static_cast<size_t>(perPage) - 1) / static_cast<size_t>(perPage)));
    const int pg = std::clamp(page, 0, p.layout.pages - 1);
    for (int i = pg * perPage; i < std::min(static_cast<int>(all.size()), (pg + 1) * perPage); ++i) {
        p.lines.push_back(all[static_cast<size_t>(i)]);
        p.offsets.push_back(starts[static_cast<size_t>(i)]);
        const std::string& l = all[static_cast<size_t>(i)];
        p.layout.pageChars += static_cast<int>(l.size());
        p.layout.pageText += l;
        const size_t at = starts[static_cast<size_t>(i)];
        for (size_t k = 0; k < l.size(); ++k)
            p.layout.pageFlags.push_back(at + k < emph.size() ? static_cast<unsigned char>(emph[at + k] & dlgpace::kEmphasis) : 0);
        if (!l.empty()) p.layout.pageFlags.back() |= dlgpace::kLineEnd;
    }
    return p;
}

kit::Icon speakerIcon(DialogueView::Kind k) {
    switch (k) {
        case DialogueView::Kind::Npc: return kit::Icon::Comment;
        case DialogueView::Kind::Sign: return kit::Icon::Flag;
        case DialogueView::Kind::Princess: return kit::Icon::Heart;
        default: return kit::Icon::Info;
    }
}

// The speaker's colour (cast colours as in the roster: Mario red, Luigi green, Blue Toad blue, Yellow Toad yellow).
kit::Argb speakerColour(const std::string& name, DialogueView::Kind k, kit::Argb fallback) {
    std::string n = name;
    for (char& c : n) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    // Whole words only ("Toad" or "Blue Toad", not "Toadette" or "Designer").
    std::vector<std::string> words;
    std::string cur;
    for (char c : n + " ") {
        if (std::isalnum(static_cast<unsigned char>(c))) cur += c;
        else if (!cur.empty()) { words.push_back(cur); cur.clear(); }
    }
    auto has = [&](const char* s) { return std::find(words.begin(), words.end(), s) != words.end(); };
    if (has("yellow")) return kit::argb(0xF2C200);
    if (has("blue") || has("toad")) return kit::argb(0x2F7FE0);
    if (has("luigi")) return kit::argb(0x2E9E3E);
    if (has("mario")) return kit::argb(0xE52521);
    if (has("peach") || has("princess")) return kit::argb(0xF06FA8);
    if (k == DialogueView::Kind::Sign) return kit::argb(0x9A6A3A);  // by Kind, not by name
    return fallback;
}

}  // namespace

std::string fillDialogueTokens(const std::string& text, const DialogueTokens& t) {
    if (text.find_first_of("{$") == std::string::npos) return text;
    auto fixed = [](double v, int decimals) {
        char buf[32];
        SDL_snprintf(buf, sizeof buf, "%.*f", decimals, v);
        return std::string(buf);
    };
    std::string upper = t.userName;
    for (char& c : upper) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    const std::pair<const char*, std::string> tokens[] = {
        {"{Name}", t.name},          {"{UserName}", t.userName},      {"{USERNAME}", upper},
        {"{FPS}", fixed(t.fps, 0)},  {"{FPS.1}", fixed(t.fps, 1)},    {"{FPS.2}", fixed(t.fps, 2)},
        {"{SpriteCount}", std::to_string(t.spriteCount)}};
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size();) {
        bool hit = false;
        if (text[i] == '{') {
            for (const auto& [tok, value] : tokens) {
                const size_t n = std::char_traits<char>::length(tok);
                if (text.compare(i, n, tok) == 0) { out += value; i += n; hit = true; break; }
            }
        }
        if (!hit && text[i] == '$') {  // the original's coin icon (Demo 2.1 @0060df00: '$' = Font glyph 3 [C])
            out += glyph::utf8(glyph::kCoin);
            ++i;
            hit = true;
        }
        if (!hit) out += text[i++];  // not a token: as typed
    }
    return out;
}

DialogueLayout layoutDialogue(const std::string& text, float maxTextW, int linesPerPage, int page, float textSize, bool wordWrap) {
    const std::string plain = stripDialogueTags(text);
    return paginate(plain, maxTextW, linesPerPage, page, textSize, wordWrap, dlgpace::emphasisMask(plain)).layout;
}

const char* const* textEffectNames() {
    static const char* const kNames[] = {"Typewriter", "Instant", "Pop", "Wave", "Shake", "Fade-in", "Rainbow"};
    return kNames;
}

std::string stripDialogueTags(const std::string& text, std::vector<unsigned char>* fx) {
    static const std::pair<const char*, unsigned char> kTags[] = {
        {"{pop}", 2}, {"{wave}", 3}, {"{shake}", 4}, {"{fade}", 5}, {"{rainbow}", 6}};
    if (text.find('{') == std::string::npos) {
        if (fx) fx->assign(text.size(), 0);
        return text;
    }
    std::string out;
    if (fx) fx->clear();
    unsigned char cur = 0;
    for (size_t i = 0; i < text.size();) {
        bool hit = false;
        if (text[i] == '{') {
            if (text.compare(i, 3, "{/}") == 0) { cur = 0; i += 3; continue; }
            for (const auto& [tag, code] : kTags) {
                const size_t n = std::char_traits<char>::length(tag);
                if (text.compare(i, n, tag) == 0) { cur = code; i += n; hit = true; break; }
            }
        }
        if (hit) continue;
        out += text[i++];
        if (fx) fx->push_back(cur);
    }
    return out;
}

void drawTalkPrompt(SDL_Renderer* r, const UiSkin& skin, float worldX, float worldY, const std::string& key, int tick, bool reduceMotion,
                    float alpha) {
    if (alpha <= 0.0f) return;
    kit::loadFonts(r);
    kit::setPixelFont(&skin);
    const kit::Canvas cv = kit::begin(r);
    const kit::Look& L = kit::look();
    const ScreenLayout& sl = screenLayout();
    const float k = static_cast<float>(sl.uiScale) / cv.scale;  // UI units -> kit units
    // Smooth text wherever a unit is 1.5+ pixels (the box is smooth there too); the 3DS's 1:1 screen keeps the pixel font.
    const kit::SmoothText smooth(cv.pixel && cv.scale >= 1.5f);
    const bool pixel = cv.pixel && !(cv.scale >= 1.5f && kit::smoothTextAvailable());
    const float ts = pixel ? pane::kSmall : 4.6f, h = pixel ? 13.0f : 11.0f;
    const char* word = "Talk";
    const float keyW = std::max(h - 3, kit::textW(key, ts, kit::Weight::Bold) + 5);
    const float w = 3 + keyW + 4 + kit::textW(word, ts, kit::Weight::Bold) + 6;
    // Smooth, not stepped: a sine bob (no rounding), the ease-out rise while it fades in, and the bubble placed from the fractional
    // world position through the UI scale (it used to be whole world pixels, so it stepped with Mario).
    // From real time (it was the 60 Hz tick: stepped at higher frame rates); the same 7.2 rad/s as 0.12 a tick.
    (void)tick;
    const float bob = reduceMotion ? 0.0f : std::sin(anim::now() * 7.2f) * 1.5f;
    const float a = std::clamp(alpha, 0.0f, 1.0f), ease = 1.0f - (1.0f - a) * (1.0f - a);
    const float rise = reduceMotion ? 0.0f : (1.0f - ease) * 4.0f;
    const float uiX = (static_cast<float>(sl.worldX) + worldX * static_cast<float>(sl.worldPx)) / static_cast<float>(sl.uiScale);
    const float uiY = (static_cast<float>(sl.worldY) + worldY * static_cast<float>(sl.worldPx)) / static_cast<float>(sl.uiScale);
    const float sx = uiX * k, sy = uiY * k;
    kit::Opacity fade(ease);
    kit::FRect b{pixel ? std::round(sx - w / 2) : sx - w / 2, sy - h - 6 + bob + rise, w, h};
    if (pixel) b.y = std::round(b.y);
    b.x = std::clamp(b.x, 2.0f, cv.w - w - 2);
    b.y = std::clamp(b.y, 2.0f, cv.h - h - 2);
    kit::shadow(r, b, h / 2, 2);
    kit::roundFill(r, b, h / 2, kit::argb(0x14182C));  // solid, as the dialogue box
    kit::roundFrame(r, b, h / 2, pixel ? 1.0f : 0.5f, L.accent);
    const float tx = std::clamp(sx, b.x + h / 2, b.r() - h / 2);
    kit::triangle(r, tx - 3, b.b() - 0.5f, tx + 3, b.b() - 0.5f, tx, b.b() + 3, L.accent);
    kit::badge(r, {b.x + 3, b.y + 1.5f, keyW, h - 3}, key, L.accent, L.inkDark);
    kit::textMid(r, word, b.x + 3 + keyW + 4, b.y, b.h, ts, kit::argb(0xFFFFFF), kit::Align::Left, kit::Weight::Bold);
    kit::end(r);
}

void drawClassicDialogueText(SDL_Renderer* r, const UiSkin& skin, const ClassicDialogueText& t) {
    if (t.lines.empty()) return;
    kit::loadFonts(r);
    kit::setPixelFont(&skin);
    const kit::Canvas cv = kit::begin(r);
    const kit::SmoothText smooth(true);
    const ScreenLayout& sl = screenLayout();
    const float wp = static_cast<float>(sl.worldPx) / cv.scale;  // kit units per world pixel
    const float lh = 8.0f * wp;                                   // the pixel font's 8 px line
    const float dev = 1.0f / cv.scale;                            // one device pixel
    const kit::Argb ink = kit::argb(t.argb & 0xFFFFFF, static_cast<uint8_t>((t.argb >> 24) ? (t.argb >> 24) : 0xFF));
    for (const ClassicDialogueText::Line& l : t.lines) {
        const float x = (static_cast<float>(sl.worldX) + static_cast<float>(l.x) * static_cast<float>(sl.worldPx)) / cv.scale;
        const float y = (static_cast<float>(sl.worldY) + static_cast<float>(l.y) * static_cast<float>(sl.worldPx)) / cv.scale;
        // As tall as the pixel font's letters; narrower if the smooth letters would run past the pixel line (the box fits that).
        float size = lh * 1.1f;
        const float room = static_cast<float>(l.w) * wp + 2 * wp, need = kit::textW(l.text, size, kit::Weight::Bold);
        if (need > room && need > 0) size *= room / need;
        if (t.outline)
            for (const auto [dx, dy] : {std::pair{-1.0f, 0.0f}, {1.0f, 0.0f}, {0.0f, -1.0f}, {0.0f, 1.0f}, {1.0f, 1.0f}})
                kit::textMid(r, l.text, x + dx * dev * 1.5f, y + dy * dev * 1.5f, lh, size, kit::argb(0x000000), kit::Align::Left, kit::Weight::Bold);
        kit::textMid(r, l.text, x, y, lh, size, ink, kit::Align::Left, kit::Weight::Bold);
    }
    kit::end(r);
}

DialogueLayout drawDialogue(SDL_Renderer* r, const UiSkin& skin, const DialogueView& d, bool reduceMotion) {
    if (!d.on) return {};
    kit::loadFonts(r);
    kit::setPixelFont(&skin);
    const kit::Canvas cv = kit::begin(r);
    const kit::Look& L = kit::look();
    const ScreenLayout& sl = screenLayout();
    const float k = static_cast<float>(sl.uiScale) / cv.scale;  // UI units -> kit units
    // Beta 6 #29 (Anthony: the text was "stuck in the grid mode" while the box drew smooth): the text is drawn in the smooth font
    // at the output's resolution whenever a unit is 1.5+ pixels, whatever Options > Menu text says (Auto / HD / Pixel) and in
    // every style's colours. Only the 3DS's 1:1 screen (and a tiny window) keeps the pixel font, where the box is 1:1 too.
    const kit::SmoothText smooth(cv.pixel && cv.scale >= 1.5f);
    const bool pixel = cv.pixel && !(cv.scale >= 1.5f && kit::smoothTextAvailable());

    // Size: text big enough to read (16 px at 720p), the box at most a third of the screen.
    // b55 redo: a portrait / icon area on the left, bigger text, a thick name pill over the top-left edge, a bouncing "next" button.
    const float size = (pixel ? pane::kBody + 0.8f : 6.6f) * std::clamp(d.textScale, 0.5f, 2.0f);  // an NPC's TextFont
    const float lineH = kit::lineH(size) + (pixel ? 1.0f : 1.5f);
    const int var = dlgVariant();
    // #62b (Anthony: "the text goes way too close to the edge"): ONE inner padding on all four sides, about a text line (at least 16
    // units, 10 on the 1:1 pixel screens); the wrap width is the box minus 2 pads, the portrait-to-text gap is the same pad.
    const float pad = var == 3 ? (pixel ? 8.0f : 12.0f) : std::max(pixel ? 10.0f : 16.0f, lineH);
    const float nameH = d.speaker.empty() ? 0.0f : var == 3 ? (pixel ? 13.0f : 14.0f) : 15.0f;
    const float hintH = d.blocking ? (pixel ? 13.0f : 12.0f) : 0.0f;
    // The portrait disc and its gap (variants 2 and 3 have none: the text takes the full width).
    const float iconW = var == 1 ? 18.0f : var >= 2 ? 0.0f : (pixel ? 20.0f : 26.0f), iconGap = var >= 2 ? 0.0f : pad;
    const float lineGap = var > 0 ? 0.4f : 1.0f;  // an empty line (a paragraph break) is this fraction of a line: the title sits close to its body
    const float inset = static_cast<float>(sl.hudInsetX()) * k;  // TV-safe margins follow the HUD's
    const float W = std::min(cv.w - 2 * std::max(pixel ? 6.0f : 20.0f, inset), pixel ? cv.w - 12 : 320.0f);
    const float textX0 = pad + iconW + iconGap;  // the text's left edge inside the box
    const float textW = W - textX0 - pad;
    const float btnGap = d.blocking ? 6.0f : 0.0f;  // the button row sits under the text, right-aligned on the padding line
    const int perPage = std::max(2, static_cast<int>(std::floor((cv.h / 3 - 2 * pad - btnGap - hintH) / lineH)));
    std::vector<unsigned char> tagFx;
    const std::string plain = stripDialogueTags(d.text, &tagFx);  // effect tags are not typed, wrapped or counted
    // Emphasis (Beta 6 #29): ALL-CAPS and "!" words pop in as they type; the mask also goes back to the typewriter (box shake).
    const std::vector<unsigned char> emph = d.emphasis ? dlgpace::emphasisMask(plain) : std::vector<unsigned char>{};
    const Paged pg = paginate(plain, textW, perPage, d.page, size, d.wordWrap, emph);
    const int baseEffect = std::clamp(d.effect, 0, static_cast<int>(TextEffect::Count) - 1);
    const int nLines = static_cast<int>(pg.lines.size());
    // A comfortable width: between 80% and all of the allowed width, measured with the weight the text is drawn in (Bold; it was
    // measured in Regular, so the drawn line ran past the box edge), so a short line never makes a tight box.
    float longest = 0;
    for (const std::string& l : pg.lines) longest = std::max(longest, kit::textW(l, size, kit::Weight::Bold));
    // Variant 3: a bubble as wide as its text (at least room for the button and the name), not a full-width card.
    const float minW3 = std::min(W, std::max(pixel ? 96.0f : 120.0f, (d.speaker.empty() ? 0.0f : kit::textW(d.speaker, pixel ? pane::kBody : 6.0f, kit::Weight::Heavy) + 4 * pad)));
    const float boxW = var == 3 ? std::round(std::clamp(longest + textX0 + pad + 1, minW3, W)) : std::clamp(longest + textX0 + pad, W * 0.8f, W);
    auto lineAdv = [&](size_t li) { return pg.lines[li].empty() ? lineH * lineGap : lineH; };  // a paragraph break is a short step in variants 1 / 2
    float textH = 0;
    for (size_t li = 0; li < pg.lines.size(); ++li) textH += lineAdv(li);
    const float contentH = std::max(textH, iconW);  // the text block is centred against the portrait in this height
    const float boxH = pad + contentH + (hintH > 0 ? btnGap + hintH : 0.0f) + pad;
    // Always at the top, under the HUD (Anthony: "never below Mario"); never moves.
    const float hudBottom = std::max(static_cast<float>(sl.worldToUiY(36)) * k, cv.h * 0.15f);
    const float y = std::round(std::max(pixel ? 4.0f : 8.0f, std::min(hudBottom, cv.h * 0.2f)) + nameH * 0.6f);
    kit::FRect box{std::round((cv.w - boxW) / 2), y, boxW, boxH};

    // Variant 3: where the bubble goes and where its tail points (kit units). A speaker (an NPC, the princess) gets the bubble just
    // above their head, the tail pointing down at them; if that does not fit under the HUD or would cover Mario, just below their
    // feet with the tail pointing up. A sign / Message Block: no tail, at the top (at the bottom when Mario is up there).
    const float bw3 = pixel ? 1.0f : 1.5f;      // the border, all the way round bubble + tail
    const float rad3 = pixel ? 4.0f : 6.0f;     // corner radius (a rectangle holds things: small, not a pill)
    const float tw3 = pixel ? 5.0f : 7.0f;      // the tail's half width where it meets the bubble
    bool tail3 = false, tailUp3 = false;
    float tailOffX3 = 0, tailLen3 = 0;           // tail x from the bubble's left; length from the bubble's edge to the tip
    if (var == 3) {
        const float margin = std::max(pixel ? 4.0f : 8.0f, inset);
        // Clear of every style's HUD rows (NSMB's coin row ends near world y 44) with the name tab over the top edge.
        const float topMin = std::max(y, std::round(static_cast<float>(sl.worldToUiY(46)) * k + nameH * 0.6f + bw3)), botMax = cv.h - margin;
        kit::FRect me{-1e4f, -1e4f, 0, 0};       // Mario (about 16 x 30 world pixels over his feet)
        if (d.playerX >= 0 && d.playerY >= 0) {
            const float x0 = static_cast<float>(sl.worldToUiX(d.playerX - 9)) * k, x1 = static_cast<float>(sl.worldToUiX(d.playerX + 9)) * k;
            const float y0 = static_cast<float>(sl.worldToUiY(d.playerY - 30)) * k, y1 = static_cast<float>(sl.worldToUiY(d.playerY)) * k;
            me = {x0, y0, x1 - x0, y1 - y0};
        }
        auto hitsMe = [&](const kit::FRect& a) { return a.x < me.r() && me.x < a.r() && a.y - nameH < me.b() && me.y < a.b(); };
        const bool speaks = (d.kind == DialogueView::Kind::Npc || d.kind == DialogueView::Kind::Princess) && d.srcX >= 0 && d.srcY >= 0;
        bool placed = false;
        if (speaks) {
            const float sx = static_cast<float>(sl.worldToUiX(d.srcX)) * k;
            const float head = static_cast<float>(sl.worldToUiY(d.srcY - 2)) * k, feet = static_cast<float>(sl.worldToUiY(d.srcY + 26)) * k;
            const float tailMin = pixel ? 7.0f : 10.0f;
            box.x = std::round(std::clamp(sx - boxW / 2, margin, std::max(margin, cv.w - margin - boxW)));
            const float edge = rad3 + tw3 + bw3 + 1;  // the tail stays clear of the rounded corners
            tailOffX3 = std::clamp(sx - box.x, edge, boxW - edge);
            // Above the speaker: the bubble's bottom border tailMin over the head; up to the HUD line if needed (a longer tail).
            const float above = std::round(head - tailMin - bw3 - boxH);
            const kit::FRect aboveBox{box.x, std::max(topMin, above), boxW, boxH};
            const float aboveLen = head - (aboveBox.b() + bw3);
            const float below = std::round(feet + tailMin + bw3 + nameH * 0.6f);
            const kit::FRect belowBox{box.x, below, boxW, boxH};
            if (aboveLen >= tailMin * 0.6f && !hitsMe(aboveBox)) {
                box.y = aboveBox.y; tail3 = true; tailUp3 = false; tailLen3 = aboveLen; placed = true;
            } else if (belowBox.b() + bw3 <= botMax && !hitsMe(belowBox)) {
                box.y = belowBox.y; tail3 = true; tailUp3 = true; tailLen3 = belowBox.y - bw3 - feet; placed = true;
            } else if (aboveLen >= tailMin * 0.6f) {  // both cover Mario: above the speaker anyway (the speaker is the point)
                box.y = aboveBox.y; tail3 = true; tailUp3 = false; tailLen3 = aboveLen; placed = true;
            }
        }
        if (!placed) {
            box.x = std::round((cv.w - boxW) / 2);
            box.y = topMin;
            if (hitsMe(box)) box.y = std::round(botMax - bw3 - boxH);
        }
    }

    // Pop-in: 8 ticks of fade + a small drop (none with Reduce motion).
    const float t = reduceMotion ? 1.0f : std::clamp(static_cast<float>(d.openTicks) / 8.0f, 0.0f, 1.0f);
    const float ease = anim::kOut.at(t);
    kit::Opacity op(ease);
    // A small sideways shake when an emphasised word starts (Beta 6 #29; 1.5 units at most, none with Reduce motion).
    const float shakeX = reduceMotion || d.shake <= 0 ? 0.0f : std::sin(anim::now() * 55.0f) * 1.5f * std::clamp(d.shake, 0.0f, 1.0f);
    const kit::FRect b = box.moved(shakeX, (1 - ease) * -4);
    // The name pill and the portrait hop once as a page starts (Beta 6 #29): 3 units up and back over 14 ticks.
    const float hop = reduceMotion || d.pageTicks >= 14 ? 0.0f
                                                        : std::sin(static_cast<float>(d.pageTicks) / 14.0f * 3.14159265f) * (pixel ? 2.0f : 3.0f);

    const bool cream = smbEraStyle(d.style);
    // Solid: a see-through box let bright blocks behind it read as drawn over the box (Anthony's NSMBU shot).
    // Variant 3: a speech bubble as in the Mario games: cream paper with navy ink for the SMB-era styles (their message box's
    // colours), a white bubble with dark ink for the rest (NSMB / Wonder speech bubbles); one dark border round bubble and tail.
    const kit::Argb fill = var == 3 ? (cream ? kit::argb(0xFCF4DA) : kit::argb(0xFFFFFF)) : cream ? kit::argb(0xFCF4DA) : kit::argb(0x14182C);
    const kit::Argb ink = var == 3 ? (cream ? kit::argb(0x2E2E4B) : kit::argb(0x1F2238)) : cream ? kit::argb(0x2E2E4B) : kit::argb(0xFFFFFF);
    const kit::Argb rim = var == 3 ? ink : cream ? kit::argb(0x2E2E4B) : kit::withAlpha(kit::argb(0xF0F0FF), 0.55f);
    const float rad = var == 1 ? (pixel ? 5.0f : 8.0f) : var == 2 ? 1.0f : var == 3 ? rad3 : (pixel ? 3.0f : 4.0f), px1 = 1.0f / cv.scale;

    if (var == 3) {
        // ONE shape: the border colour first (bubble grown by the border + the tail grown by the border, its tip pushed out so the
        // sides stay as thick as the rest), then the fill (bubble + tail, the tail's base reaching inside the bubble so it covers
        // the border line where they join): no seam, no gap, the border runs on round the tail.
        kit::shadow(r, b.inset(-bw3), rad + bw3, 1);
        const float dir = tailUp3 ? -1.0f : 1.0f;
        const float e = tailUp3 ? b.y : b.b();  // the fill's edge the tail grows from
        const float tx = b.x + tailOffX3, L = std::max(4.0f, tailLen3 - bw3 * 0.5f);
        const float a = bw3 * std::sqrt(tw3 * tw3 + L * L) / tw3;  // the outer tip's extra length for an even border
        const float in = bw3 + 1.0f;                                // how far the tail's base reaches into the bubble
        const float hwIn = tw3 * (L + in) / L, hwOut = tw3 * (L + in + a) / L;
        kit::roundFill(r, b.inset(-bw3), rad + bw3, rim);
        if (tail3) kit::triangle(r, tx - hwOut, e - dir * in, tx + hwOut, e - dir * in, tx, e + dir * (L + a), rim);
        kit::roundFill(r, b, rad, fill);
        if (tail3) kit::triangle(r, tx - hwIn, e - dir * in, tx + hwIn, e - dir * in, tx, e + dir * L, fill);
    }
    if (var != 3) kit::shadow(r, b, rad, 2);
    // The tail to the speaker, when it is below the box on screen.
    if (var != 3 && d.srcX >= 0 && d.srcY >= 0) {
        const float sx = static_cast<float>(sl.worldToUiX(d.srcX)) * k, sy = static_cast<float>(sl.worldToUiY(d.srcY)) * k;
        if (sy > b.b() + 4 && sx > b.x + 8 && sx < b.r() - 8 && ease >= 1) {
            const float tw = pixel ? 5.0f : 6.0f, th = pixel ? 5.0f : 6.0f;
            kit::triangle(r, sx - tw, b.b() - 1, sx + tw, b.b() - 1, sx, b.b() + th, rim);
            kit::triangle(r, sx - tw + 1.5f, b.b() - 1.5f, sx + tw - 1.5f, b.b() - 1.5f, sx, b.b() + th - 1.6f, fill);
        }
    }
    if (var != 3) {
        kit::roundFill(r, b, rad, fill);
        kit::roundFrame(r, b, rad, var == 2 ? 2.0f : pixel ? 1.0f : std::max(px1, 2.0f / 3), rim);
    }

    // The speaker's colour: the portrait disc and the name pill (Message Blocks and the like: the style's accent, no pill).
    const kit::Argb pc = speakerColour(d.speaker, d.kind, L.accent);
    const kit::Argb pink = kit::argb(kit::textOn(pc & 0xFFFFFF));
    if (iconW > 0) {   // The portrait / icon area, left: a disc in the speaker's colour with its icon.
        const float hopPx = pixel ? std::round(hop) : hop;
        const kit::FRect disc{b.x + pad, b.y + pad + (contentH - iconW) / 2 - hopPx, iconW, iconW};
        kit::circle(r, disc.cx(), disc.cy(), iconW / 2 + px1, kit::withAlpha(kit::argb(0x000000), 0.25f));
        kit::circle(r, disc.cx(), disc.cy(), iconW / 2 - px1, pc);
        if (d.portrait && d.portraitW > 0 && d.portraitH > 0) {
            // The speaker's own sprite frame (Beta 6 #29): fitted into the disc, whole pixels where it can (crisp pixel art).
            const float fitPx = (iconW - 4) * cv.scale;  // the disc's inside in screen pixels
            float s = fitPx / static_cast<float>(std::max(d.portraitW, d.portraitH));
            if (s >= 1.0f) s = std::floor(s);
            const float w = static_cast<float>(d.portraitW) * s / cv.scale, h = static_cast<float>(d.portraitH) * s / cv.scale;
            const SDL_Rect src{d.portraitX, d.portraitY, d.portraitW, d.portraitH};
            const SDL_FRect dst{disc.cx() - w / 2, disc.cy() - h / 2, w, h};
            SDL_SetTextureAlphaMod(d.portrait, static_cast<Uint8>(std::clamp(kit::opacity(), 0.0f, 1.0f) * 255));
            SDL_RenderCopyExF(r, d.portrait, &src, &dst, 0.0, nullptr, d.portraitFlip ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
            SDL_SetTextureAlphaMod(d.portrait, 255);
        } else {
            kit::icon(r, speakerIcon(d.kind), disc.cx(), disc.cy(), iconW * 0.55f, pink, true);
        }
    }
    // Variant 3: the name in a plain tab on the bubble's top edge (no icon; a rectangle with the bubble's border, in the speaker's
    // colour). It moves to the right end when the tail comes out of the top-left.
    if (var == 3 && !d.speaker.empty()) {
        const float ns = pixel ? pane::kBody : 6.0f;
        const float pw = std::round(kit::textW(d.speaker, ns, kit::Weight::Heavy) + (pixel ? 10.0f : 14.0f));
        const float hopPx = pixel ? std::round(hop) : hop;
        float px = b.x + pad - 2;
        if (tail3 && tailUp3 && b.x + tailOffX3 - tw3 - 3 < px + pw + bw3) px = b.r() - pad + 2 - pw;
        const kit::FRect tab{px, b.y - nameH * 0.6f - hopPx, pw, nameH};
        kit::roundFill(r, tab.inset(-bw3), 3.0f + bw3, rim);
        kit::roundFill(r, tab, 3.0f, pc);
        kit::textMid(r, d.speaker, tab.cx(), tab.y, tab.h, ns, pink, kit::Align::Center, kit::Weight::Heavy);
    }
    // The name pill: BOLD, thick, overlapping the top-left edge of the box.
    if (var != 3 && !d.speaker.empty()) {
        const float ns = pixel ? pane::kBody : 5.6f, iw = pixel ? 8.0f : 7.0f;
        const float pw = 8 + iw + 4 + kit::textW(d.speaker, ns, kit::Weight::Heavy) + 10;
        const kit::FRect plate{b.x + pad - 2, b.y - nameH * 0.6f - (pixel ? std::round(hop) : hop), pw, nameH};
        kit::roundFill(r, plate.inset(-px1 * 2), nameH / 2 + px1 * 2, fill);  // a ring in the box colour, so it cuts into the edge
        kit::roundFill(r, plate, nameH / 2, pc);
        kit::roundFrame(r, plate, nameH / 2, pixel ? 1.0f : 1.2f, kit::withAlpha(kit::argb(0x000000), 0.4f));
        kit::icon(r, speakerIcon(d.kind), plate.x + 8 + iw / 2, plate.cy(), iw, pink, true);
        kit::textMid(r, d.speaker, plate.x + 8 + iw + 4, plate.y, plate.h, ns, pink, kit::Align::Left, kit::Weight::Heavy);
    }

    // The text, typed out: `reveal` characters of this page.
    float ty = b.y + pad + (contentH - textH) / 2;
    const int revealAll = baseEffect == static_cast<int>(TextEffect::Instant) ? (1 << 20) : d.reveal;  // Instant: the whole page at once
    int left = revealAll;
    for (size_t li = 0; li < pg.lines.size(); ++li) {
        const std::string& line = pg.lines[li];
        const std::string shown = headChars(line, left);
        const int leftBefore = left;  // bytes still to type at this line's start: a letter's age is leftBefore - its index
        left -= static_cast<int>(line.size());
        // The effect of each letter: an inline tag, else the message's own; Reduce motion keeps the plain typewriter.
        // Seconds since a letter was typed: the speaker's ticks per letter for each letter after it, plus the time since the last one.
        const float idleSec = static_cast<float>(std::min(d.idleTicks, 600)) / 60.0f;
        const float secPerLetter = static_cast<float>(std::clamp(d.charTicks, 1, 30)) / 60.0f;
        auto ageAt = [&](size_t bi) { return static_cast<float>(std::max(0, leftBefore - static_cast<int>(bi))) * secPerLetter + idleSec; };
        auto effectAt = [&](size_t bi) {
            const size_t at = pg.offsets[li] + bi;
            int e = at < tagFx.size() && tagFx[at] ? tagFx[at] : baseEffect;
            // An emphasised word with the plain typewriter pops in (Beta 6 #29); once popped it draws plainly (cheap on the 3DS).
            if (e == static_cast<int>(TextEffect::Typewriter) && at < emph.size() && emph[at] && ageAt(bi) < 0.2f) e = static_cast<int>(TextEffect::Pop);
            return (reduceMotion || e < static_cast<int>(TextEffect::Pop)) ? 0 : e;
        };
        bool fancy = false;
        for (size_t bi = 0; bi < shown.size() && !fancy; ++bi) fancy = effectAt(bi) != 0;
        if (!fancy) {
            if (!shown.empty()) kit::text(r, shown, b.x + textX0, ty, size, ink, kit::Align::Left, kit::Weight::Bold);
        } else {
            const float now = anim::now();
            for (size_t bi = 0; bi < shown.size();) {
                size_t len = 1;
                while (bi + len < shown.size() && (static_cast<unsigned char>(shown[bi + len]) & 0xC0) == 0x80) ++len;
                const std::string ch = shown.substr(bi, len);
                const int e = effectAt(bi);
                const float age = ageAt(bi);  // seconds since it was typed
                float cx = b.x + textX0 + kit::textW(shown.substr(0, bi), size, kit::Weight::Bold), cy = ty, cs = size, ca = 1.0f;
                kit::Argb col = ink;
                const int idx = static_cast<int>(pg.offsets[li] + bi);
                if (e == static_cast<int>(TextEffect::Pop)) {
                    const float t = std::clamp(age / 0.14f, 0.0f, 1.0f), s = 0.4f + 0.6f * anim::kBack.at(t);
                    cs = size * s;
                    cx += kit::textW(ch, size, kit::Weight::Bold) * (1 - s) / 2;
                    cy += lineH * (1 - s) * 0.4f;
                } else if (e == static_cast<int>(TextEffect::Wave)) {
                    cy += std::sin(now * 7.0f + static_cast<float>(idx) * 0.7f) * 1.5f;
                } else if (e == static_cast<int>(TextEffect::Shake)) {
                    const unsigned h = static_cast<unsigned>(idx * 2654435761u) ^ static_cast<unsigned>(now * 30.0f) * 40503u;
                    cx += (static_cast<float>(h % 100) / 100.0f - 0.5f) * 1.6f;
                    cy += (static_cast<float>((h / 100) % 100) / 100.0f - 0.5f) * 1.6f;
                } else if (e == static_cast<int>(TextEffect::Fade)) {
                    ca = std::clamp(age / 0.2f, 0.0f, 1.0f);
                } else if (e == static_cast<int>(TextEffect::Rainbow)) {
                    const float hue = std::fmod(now * 0.6f + static_cast<float>(idx) * 0.07f, 1.0f) * 6.0f;
                    const float x = 1 - std::fabs(std::fmod(hue, 2.0f) - 1);
                    const float rr[6] = {1, x, 0, 0, x, 1}, gg[6] = {x, 1, 1, x, 0, 0}, bb[6] = {0, 0, x, 1, 1, x};
                    const int k6 = std::clamp(static_cast<int>(hue), 0, 5);
                    auto ch8 = [&](float v) { return static_cast<uint32_t>((cream ? 0.15f + 0.65f * v : 0.35f + 0.65f * v) * 255); };
                    col = kit::argb((ch8(rr[k6]) << 16) | (ch8(gg[k6]) << 8) | ch8(bb[k6]));
                }
                {
                    kit::Opacity glyphOp(ease * ca);
                    kit::text(r, ch, cx, cy, cs, col, kit::Align::Left, kit::Weight::Bold);
                }
                bi += len;
            }
        }
        ty += lineAdv(li);
        if (left <= 0) break;
    }

    // Bottom right: the page count, and a real button (a bouncing key badge + "Next" / "Close") when the page is typed.
    if (d.blocking && revealAll >= pg.layout.pageChars) {
        const bool more = d.page + 1 < pg.layout.pages;
        const float hs = pixel ? pane::kSmall : 4.6f;
        const std::string key = Prompt::fmt("{OK}"), word = more ? "Next" : "Close";
        const kit::Argb soft = cream ? kit::withAlpha(ink, 0.75f) : kit::withAlpha(ink, 0.8f);
        // The idle hop (Anthony: "make its bobbing smooth"): a sine-eased rise and fall, 1.5 u, every frame from real time, at
        // the kit's sub-pixel positions. It was |sin| rounded to half units: 4 visible steps and a hard bounce at the bottom.
        const float bob = reduceMotion ? 0.0f : idleHop(anim::now());
        const float keyW = std::max(hintH - 3, kit::textW(key, hs, kit::Weight::Bold) + 5);
        const float bw = 4 + keyW + 4 + kit::textW(word, hs, kit::Weight::Bold) + (more ? 12.0f : 6.0f);
        const kit::FRect btn{b.r() - pad - bw, b.b() - pad - hintH + bob, bw, hintH};  // on the same right padding line as the text
        kit::roundFill(r, btn, var == 2 ? 2.0f : hintH / 2, var == 2 ? ink : L.accent);
        const kit::Argb btnText = var == 2 ? fill : L.accentText;
        kit::badge(r, {btn.x + 3, btn.y + 1.5f, keyW, hintH - 3}, key, kit::argb(0x000000, 70), btnText);
        kit::textMid(r, word, btn.x + 4 + keyW + 4, btn.y, btn.h, hs, btnText, kit::Align::Left, kit::Weight::Bold);
        if (more) kit::icon(r, kit::Icon::Right, btn.r() - 7, btn.cy(), 6, btnText, true);
        if (pg.layout.pages > 1)
            kit::textMid(r, std::to_string(d.page + 1) + " / " + std::to_string(pg.layout.pages), b.x + textX0, btn.y, btn.h, hs, soft,
                         kit::Align::Left, kit::Weight::Bold);
    }
    kit::end(r);
    return pg.layout;
}

}  // namespace mvr
