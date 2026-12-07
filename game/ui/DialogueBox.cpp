#include "game/ui/DialogueBox.h"
#include <SDL.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <utility>
#include <vector>
#include "engine/platform/GamePad.h"
#include "engine/platform/Screen.h"
#include "engine/ui/Anim.h"
#include "engine/ui/ButtonGlyph.h"
#include "engine/ui/Kit.h"
#include "engine/ui/UiKit.h"
#include "game/ui/MenuPane.h"
#include "game/ui/MessageBox.h"

namespace mvr {

namespace {

// Lines of the whole text: each "\n" paragraph word-wrapped to maxW at `size` (kit text); wrap false: one line each.
std::vector<std::string> wrapAll(const std::string& text, float maxW, float size, bool wrap = true) {
    std::vector<std::string> out;
    size_t start = 0;
    while (start <= text.size()) {
        const size_t nl = text.find('\n', start);
        const std::string para = text.substr(start, nl == std::string::npos ? std::string::npos : nl - start);
        if (para.empty() || !wrap) out.push_back(para);
        else for (std::string& l : pane::wrap(para, size, maxW)) out.push_back(std::move(l));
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
    DialogueLayout layout;
};

Paged paginate(const std::string& text, float maxW, int perPage, int page, float size, bool wrap = true) {
    const std::vector<std::string> all = wrapAll(text, maxW, size, wrap);
    Paged p;
    perPage = std::max(1, perPage);
    p.layout.pages = std::max(1, static_cast<int>((all.size() + static_cast<size_t>(perPage) - 1) / static_cast<size_t>(perPage)));
    const int pg = std::clamp(page, 0, p.layout.pages - 1);
    for (int i = pg * perPage; i < std::min(static_cast<int>(all.size()), (pg + 1) * perPage); ++i) {
        p.lines.push_back(all[static_cast<size_t>(i)]);
        p.layout.pageChars += static_cast<int>(all[static_cast<size_t>(i)].size());
        p.layout.pageText += all[static_cast<size_t>(i)];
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
    return paginate(text, maxTextW, linesPerPage, page, textSize, wordWrap).layout;
}

void drawTalkPrompt(SDL_Renderer* r, const UiSkin& skin, int worldX, int worldY, const std::string& key, int tick, bool reduceMotion) {
    kit::loadFonts(r);
    kit::setPixelFont(&skin);
    const kit::Canvas cv = kit::begin(r);
    const kit::Look& L = kit::look();
    const ScreenLayout& sl = screenLayout();
    const float k = static_cast<float>(sl.uiScale) / cv.scale;  // UI units -> kit units
    const bool pixel = cv.pixel;
    const float ts = pixel ? pane::kSmall : 4.6f, h = pixel ? 13.0f : 11.0f;
    const char* word = "Talk";
    const float keyW = std::max(h - 3, kit::textW(key, ts, kit::Weight::Bold) + 5);
    const float w = 3 + keyW + 4 + kit::textW(word, ts, kit::Weight::Bold) + 6;
    const float bob = reduceMotion ? 0.0f : std::round(std::sin(static_cast<float>(tick) * 0.12f) * 1.5f);
    const float sx = static_cast<float>(sl.worldToUiX(worldX)) * k, sy = static_cast<float>(sl.worldToUiY(worldY)) * k;
    kit::FRect b{std::round(sx - w / 2), std::round(sy - h - 6 + bob), w, h};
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

DialogueLayout drawDialogue(SDL_Renderer* r, const UiSkin& skin, const DialogueView& d, bool reduceMotion) {
    if (!d.on) return {};
    kit::loadFonts(r);
    kit::setPixelFont(&skin);
    const kit::Canvas cv = kit::begin(r);
    const kit::Look& L = kit::look();
    const ScreenLayout& sl = screenLayout();
    const float k = static_cast<float>(sl.uiScale) / cv.scale;  // UI units -> kit units
    const bool pixel = cv.pixel;

    // Size: text big enough to read (16 px at 720p), the box at most a third of the screen.
    // b55 redo: a portrait / icon area on the left, bigger text, a thick name pill over the top-left edge, a bouncing "next" button.
    const float size = (pixel ? pane::kBody + 0.8f : 6.6f) * std::clamp(d.textScale, 0.5f, 2.0f);  // an NPC's TextFont
    const float lineH = kit::lineH(size) + (pixel ? 1.0f : 1.5f);
    const float pad = pixel ? 7.0f : 10.0f, nameH = d.speaker.empty() ? 0.0f : (pixel ? 15.0f : 15.0f);
    const float hintH = d.blocking ? (pixel ? 13.0f : 12.0f) : 0.0f;
    const float iconW = pixel ? 20.0f : 26.0f, iconGap = pixel ? 6.0f : 8.0f;  // the portrait disc and its gap
    const float inset = static_cast<float>(sl.hudInsetX()) * k;  // TV-safe margins follow the HUD's
    const float W = std::min(cv.w - 2 * std::max(pixel ? 6.0f : 20.0f, inset), pixel ? cv.w - 12 : 320.0f);
    const float textX0 = pad + iconW + iconGap;  // the text's left edge inside the box
    const float textW = W - textX0 - pad;
    const int perPage = std::max(2, static_cast<int>(std::floor((cv.h / 3 - 2 * pad - nameH / 2 - hintH) / lineH)));
    const Paged pg = paginate(d.text, textW, perPage, d.page, size, d.wordWrap);
    const int nLines = static_cast<int>(pg.lines.size());
    // Compact: as wide as the longest line of this page (at least a third of the screen), as tall as its lines.
    float longest = 0;
    for (const std::string& l : pg.lines) longest = std::max(longest, kit::textW(l, size));
    const float boxW = std::clamp(longest + textX0 + pad, std::min(W, cv.w / 3), W);
    const float textH = static_cast<float>(nLines) * lineH;
    const float boxH = std::max(nameH * 0.6f + pad + textH + hintH + pad * 0.5f, nameH * 0.6f + pad * 2 + iconW);
    // Always at the top, under the HUD (Anthony: "never below Mario"); never moves.
    const float hudBottom = std::max(static_cast<float>(sl.worldToUiY(36)) * k, cv.h * 0.15f);
    const float y = std::round(std::max(pixel ? 4.0f : 8.0f, std::min(hudBottom, cv.h * 0.2f)) + nameH * 0.6f);
    const kit::FRect box{std::round((cv.w - boxW) / 2), y, boxW, boxH};

    // Pop-in: 8 ticks of fade + a small drop (none with Reduce motion).
    const float t = reduceMotion ? 1.0f : std::clamp(static_cast<float>(d.openTicks) / 8.0f, 0.0f, 1.0f);
    const float ease = anim::kOut.at(t);
    kit::Opacity op(ease);
    const kit::FRect b = box.moved(0, (1 - ease) * -4);

    const bool cream = smbEraStyle(d.style);
    // Solid: a see-through box let bright blocks behind it read as drawn over the box (Anthony's NSMBU shot).
    const kit::Argb fill = cream ? kit::argb(0xFCF4DA) : kit::argb(0x14182C);
    const kit::Argb ink = cream ? kit::argb(0x2E2E4B) : kit::argb(0xFFFFFF);
    const kit::Argb rim = cream ? kit::argb(0x2E2E4B) : kit::withAlpha(kit::argb(0xF0F0FF), 0.55f);
    const float rad = pixel ? 3.0f : 4.0f, px1 = 1.0f / cv.scale;

    kit::shadow(r, b, rad, 2);
    // The tail to the speaker, when it is below the box on screen.
    if (d.srcX >= 0 && d.srcY >= 0) {
        const float sx = static_cast<float>(sl.worldToUiX(d.srcX)) * k, sy = static_cast<float>(sl.worldToUiY(d.srcY)) * k;
        if (sy > b.b() + 4 && sx > b.x + 8 && sx < b.r() - 8 && ease >= 1) {
            const float tw = pixel ? 5.0f : 6.0f, th = pixel ? 5.0f : 6.0f;
            kit::triangle(r, sx - tw, b.b() - 1, sx + tw, b.b() - 1, sx, b.b() + th, rim);
            kit::triangle(r, sx - tw + 1.5f, b.b() - 1.5f, sx + tw - 1.5f, b.b() - 1.5f, sx, b.b() + th - 1.6f, fill);
        }
    }
    kit::roundFill(r, b, rad, fill);
    kit::roundFrame(r, b, rad, pixel ? 1.0f : std::max(px1, 2.0f / 3), rim);

    // The speaker's colour: the portrait disc and the name pill (Message Blocks and the like: the style's accent, no pill).
    const kit::Argb pc = speakerColour(d.speaker, d.kind, L.accent);
    const kit::Argb pink = kit::argb(kit::textOn(pc & 0xFFFFFF));
    {   // The portrait / icon area, left: a disc in the speaker's colour with its icon.
        const kit::FRect disc{b.x + pad, b.y + nameH * 0.6f + (boxH - nameH * 0.6f - iconW) / 2 - (hintH > 0 ? hintH * 0.15f : 0.0f), iconW, iconW};
        kit::circle(r, disc.cx(), disc.cy(), iconW / 2 + px1, kit::withAlpha(kit::argb(0x000000), 0.25f));
        kit::circle(r, disc.cx(), disc.cy(), iconW / 2 - px1, pc);
        kit::icon(r, speakerIcon(d.kind), disc.cx(), disc.cy(), iconW * 0.55f, pink, true);
    }
    // The name pill: BOLD, thick, overlapping the top-left edge of the box.
    if (!d.speaker.empty()) {
        const float ns = pixel ? pane::kBody : 5.6f, iw = pixel ? 8.0f : 7.0f;
        const float pw = 8 + iw + 4 + kit::textW(d.speaker, ns, kit::Weight::Heavy) + 10;
        const kit::FRect plate{b.x + pad - 2, b.y - nameH * 0.6f, pw, nameH};
        kit::roundFill(r, plate.inset(-px1 * 2), nameH / 2 + px1 * 2, fill);  // a ring in the box colour, so it cuts into the edge
        kit::roundFill(r, plate, nameH / 2, pc);
        kit::roundFrame(r, plate, nameH / 2, pixel ? 1.0f : 1.2f, kit::withAlpha(kit::argb(0x000000), 0.4f));
        kit::icon(r, speakerIcon(d.kind), plate.x + 8 + iw / 2, plate.cy(), iw, pink, true);
        kit::textMid(r, d.speaker, plate.x + 8 + iw + 4, plate.y, plate.h, ns, pink, kit::Align::Left, kit::Weight::Heavy);
    }

    // The text, typed out: `reveal` characters of this page.
    float ty = b.y + nameH * 0.6f + pad * 0.8f;
    int left = d.reveal;
    for (const std::string& line : pg.lines) {
        const std::string shown = headChars(line, left);
        left -= static_cast<int>(line.size());
        if (!shown.empty()) kit::text(r, shown, b.x + textX0, ty, size, ink, kit::Align::Left, kit::Weight::Bold);
        ty += lineH;
        if (left <= 0) break;
    }

    // Bottom right: the page count, and a real button (a bouncing key badge + "Next" / "Close") when the page is typed.
    if (d.blocking && d.reveal >= pg.layout.pageChars) {
        const bool more = d.page + 1 < pg.layout.pages;
        const float hs = pixel ? pane::kSmall : 4.6f;
        const std::string key = Prompt::fmt("{OK}"), word = more ? "Next" : "Close";
        const kit::Argb soft = cream ? kit::withAlpha(ink, 0.75f) : kit::withAlpha(ink, 0.8f);
        const float bob = reduceMotion ? 0.0f : std::round(std::abs(std::sin(anim::now() * 5.0f)) * 1.5f * 2) / 2 * -1;
        const float keyW = std::max(hintH - 3, kit::textW(key, hs, kit::Weight::Bold) + 5);
        const float bw = 4 + keyW + 4 + kit::textW(word, hs, kit::Weight::Bold) + (more ? 12.0f : 6.0f);
        const kit::FRect btn{b.r() - pad - bw, b.b() - hintH - pad * 0.45f + bob, bw, hintH};
        kit::roundFill(r, btn, hintH / 2, L.accent);
        kit::badge(r, {btn.x + 3, btn.y + 1.5f, keyW, hintH - 3}, key, kit::argb(0x000000, 70), L.accentText);
        kit::textMid(r, word, btn.x + 4 + keyW + 4, btn.y, btn.h, hs, L.accentText, kit::Align::Left, kit::Weight::Bold);
        if (more) kit::icon(r, kit::Icon::Right, btn.r() - 7, btn.cy(), 6, L.accentText, true);
        if (pg.layout.pages > 1)
            kit::textMid(r, std::to_string(d.page + 1) + " / " + std::to_string(pg.layout.pages), btn.x - 6, btn.y, btn.h, hs, soft, kit::Align::Right,
                         kit::Weight::Bold);
    }
    kit::end(r);
    return pg.layout;
}

}  // namespace mvr
