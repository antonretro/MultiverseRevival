#include "game/ui/Hud.h"
#include <algorithm>
#include <SDL.h>
#include "engine/platform/Screen.h"
#include "engine/render/TextureCache.h"
#include "game/levels/WorldLabel.h"

namespace mvr {

namespace {

constexpr int kHeadFrame[] = {25, 40, 41, 43, 42};  // Mario, Luigi, Toad, Peach, Unknown
constexpr const char* kName[] = {"MARIO", "LUIGI", "TOAD", "PEACH", "?"};
constexpr int kReserveBox = 27;
constexpr unsigned kPCounterArgb = 0xFF0000FF;  // confirmed colour of the "P%03d" counter

}  // namespace

Hud Hud::load(const std::string& spriteDir) {
    return Hud(loadSprite(spriteDir, "Hud"), BitmapFont::fixedGrid());
}

std::string Hud::digits(int value, int width) {
    int maxv = 1;
    for (int i = 0; i < width; ++i) maxv *= 10;
    value = std::clamp(value, 0, maxv - 1);
    std::string s = std::to_string(value);
    if (static_cast<int>(s.size()) < width) s.insert(0, width - s.size(), '0');
    return s;
}

// Original: RenderManager::vfunction28 @ 0x0054A610 (2019 build). Status: confirmed.
// The coin cycles over 60 frames: 12 for 0-9, 13 for 10-19, 14 for 20-49, 13 for 50-59.
int Hud::frameFor(char c, int tick) {
    if (c >= '0' && c <= '9') return c - '0';
    switch (c) {
    case '$': {
        const int t = ((tick % 60) + 60) % 60;
        return t < 10 ? 12 : t < 20 ? 13 : t < 50 ? 14 : 13;
    }
    case '\x01': return 23;
    case '\x02': return 24;
    case '\x0F': return 11;
    case '*': return 26;
    case '+': return 16;
    case '-': return 10;
    case '/': return 28;
    case '=': return 17;
    case '[': return 19;
    case ']': return 22;
    case '`': return 21;
    case '{': return 15;
    case '}': return 18;
    case '~': return 20;
    default: return -1;
    }
}

namespace {
HudTreatment gTreatment = HudTreatment::Outline;
HudTreatment gLetters = HudTreatment::Outline;
unsigned gInk = 0xFFFFFFFFu;  // Hud::setInk
unsigned inked(unsigned argb) {
    if (gInk == 0xFFFFFFFFu) return argb;
    auto ch = [&](int s) { return (((argb >> s) & 0xFFu) * ((gInk >> s) & 0xFFu) / 0xFFu) << s; };
    return ch(24) | ch(16) | ch(8) | ch(0);
}
}  // namespace

void Hud::setInk(unsigned argb) { gInk = argb; }
unsigned Hud::ink() { return gInk; }
void Hud::setTreatment(HudTreatment t) { gTreatment = t; gLetters = t; }
void Hud::setLetterTreatment(HudTreatment t) { gLetters = t; }
HudTreatment Hud::letterTreatment() { return gLetters; }
HudTreatment Hud::treatment() { return gTreatment; }

void Hud::letters(SDL_Renderer* r, const BitmapFont& font, TextureCache& tex, std::string_view s, int x, int y, unsigned argb,
                  unsigned outlineArgb) {
    using S = BitmapFont::Style;
    argb = inked(argb);
    switch (gLetters) {
    case HudTreatment::None: font.draw(r, tex, s, x, y, argb, BitmapFont::Align::Left, S::Plain); break;
    case HudTreatment::Shadow: font.draw(r, tex, s, x, y, argb, BitmapFont::Align::Left, S::Shadow); break;
    case HudTreatment::OutlineShadow:
        font.draw(r, tex, s, x, y, argb, BitmapFont::Align::Left, S::Shadow);
        font.draw(r, tex, s, x, y, argb, BitmapFont::Align::Left, S::Outline, outlineArgb);
        break;
    default: font.draw(r, tex, s, x, y, argb, BitmapFont::Align::Left, S::Outline, outlineArgb); break;
    }
}

void Hud::frame(SDL_Renderer* r, TextureCache& tex, int index, int x, int y, unsigned argb) const {
    if (index >= static_cast<int>(sheet_.frames.size()) && fallback_ && fallbackTex_ && fallback_ != this) {
        fallback_->frame(r, *fallbackTex_, index, x, y, argb);
        return;
    }
    if (index < 0 || index >= static_cast<int>(sheet_.frames.size())) return;
    SDL_Texture* t = tex.get(sheet_.image);
    if (!t) return;
    argb = inked(argb);  // here, not before the fallback above (it would multiply twice)
    const SpriteFrame& f = sheet_.frames[index];
    SDL_Rect src{f.x, f.y, f.w, f.h};
    SDL_Rect dst{x - static_cast<int>(f.ox), y - static_cast<int>(f.oy), f.w, f.h};
    // A 1 px black outline under every HUD picture (ours, 1.0 Beta 4): digits, coin, icons and heads stay readable over
    // white clouds and busy tiles, like the outlined HUD text (BitmapFont::Style::Outline). Keeps the tint's alpha.
    const unsigned a = argb >> 24;
    if (gTreatment == HudTreatment::Outline || gTreatment == HudTreatment::OutlineShadow)  // (the letters may outline while the pictures do not)
        drawFrameOutline(r, t, sheet_.frames, static_cast<size_t>(index), dst.x, dst.y, ((a ? a : 0xFFu) << 24));
    const bool shadow = gTreatment == HudTreatment::Shadow || gTreatment == HudTreatment::OutlineShadow ||
                        (gTreatment == HudTreatment::Outline && !BitmapFont::outlineEnabled());  // Outline switched off: a shadow, as before
    if (gTreatment != HudTreatment::None && shadow && !bakedOutline_) {  // soft shadow (flat retro styles, Auto): the same soft 1 px shadow the HUD letters have, so white
        // digits stay readable over a white cloud (Anthony's SMB 1-3 shot: the HUD was on top but white on white). Ours.
        setTextureTint(t, (0x90u * (a ? a : 0xFFu) / 0xFFu) << 24);  // the shadow fades with its piece (no dark ghost when it blinks)
        const SDL_Rect sh{dst.x + 1, dst.y + 1, dst.w, dst.h};
        drawUiPicture(r, t, &src, &sh, hd_);
    }
    setTextureTint(t, argb);
    drawUiPicture(r, t, &src, &dst, hd_);
    setTextureTint(t, 0xFFFFFFFF);
}

void Hud::text(SDL_Renderer* r, TextureCache& tex, std::string_view s, int x, int y, int tick, unsigned argb,
               int pitch, unsigned outlineArgb) const {
    if (pitch <= 0) pitch = pitch_;
    int pen = x;
    for (char c : s) {
        if (c == '\n') { pen = x; y += BitmapFont::kCell; continue; }
        const int f = frameFor(c, tick);
        if (f >= 0) frame(r, tex, f, pen, y, argb);
        else if (c != ' ') letters(r, font_, tex, std::string_view(&c, 1), pen, y, argb, outlineArgb);
        pen += pitch;
    }
}

void Hud::draw(SDL_Renderer* r, TextureCache& tex, const HudValues& v, int tick, Layout layout, int screenW) const {
    // Safe area (ScreenLayout::hudInsetX): draw inside a viewport inset from the window edges, so nothing is cut at 1080p
    // full screen, on a TV or at any aspect. The HUD's own 16 px margins sit inside it.
    const ScreenLayout& sl = screenLayout();
    const int ix = sl.uiW == screenW ? sl.hudInsetX() : 0, iy = ix ? sl.hudInsetY() : 0;
    SDL_Rect old{};
    if (ix) {
        SDL_RenderGetViewport(r, &old);
        const SDL_Rect safe{old.x + ix, old.y + iy, screenW - 2 * ix, sl.uiH - 2 * iy};
        SDL_RenderSetViewport(r, &safe);
    }
    const int w = screenW - 2 * ix;
    if (layout == Layout::Classic) drawClassic(r, tex, v, w);
    else drawModern(r, tex, v, tick, w, layout == Layout::SharedHearts);
    if (ix) SDL_RenderSetViewport(r, &old);
}

// Original: FUN_00480900 and the helpers it calls (2019 build). Positions are confirmed from
// the call arguments; P = the pitch: the style's "HUDTextWidth" (inferred), 8 for the shared HUD.
void Hud::drawModern(SDL_Renderer* r, TextureCache& tex, const HudValues& v, int tick, int w, bool sharedHearts) const {
    const int P = pitch_;
    const int c = std::clamp(static_cast<int>(v.character), 0, 4);

    // HP row — v7.8 FUN_0054a210: FUN_0054a500(16, H + 6) with H = HUDHPSectionHeight; when it draws, the left
    // column starts at H + 20 instead of 14 (confirmed). Label frame 33 at (x + 4, y + 8), then one frame per slot,
    // each advancing by its width (confirmed; the half-label-width start is from the call, rounding inferred).
    int top = 14;
    int heartsBottom = -1000;  // the HP row's lowest drawn row (Beta 6.5 #5), so the left column can stay below it
    if (v.powerMeter) {  // SM64 style (ours): 64's meter, 40 px at the top centre (the 64x64 picture, or its @2x)
        constexpr int kMeter = 40;
        const SDL_Rect dst{w / 2 - kMeter / 2, 4, kMeter, kMeter};
        SDL_RenderCopy(r, v.powerMeter, nullptr, &dst);
    } else if (v.hpSlots > 0) {
        const int hy = v.hpSectionHeight + 6 + 8;
        int hx = 16 + 4;
        // Frame 33 is two overlapping white hearts with a red outline (2.1's Hud.png art). Beside the red hearts it read as
        // a broken icon (Anthony, build 7, row 60), so no label is drawn: the heart row alone is the HP meter. Ours.
        // SMEW uses narrow green ticks. Use the shared heart art and its own
        // anchors for all three slot states, leaving the rest of the HUD styled.
        const bool shared = sharedHearts && fallback_ && fallbackTex_ && fallback_->sheet_.frames.size() > 36;
        const Hud& hearts = shared ? *fallback_ : *this;
        auto& heartTex = shared ? *fallbackTex_ : tex;
        for (int i = 0; i < v.hpSlots; ++i) {
            const int f = i < v.hp ? 34 : i < v.hpMax ? 35 : 36;
            if (f >= static_cast<int>(hearts.sheet_.frames.size())) break;
            const auto& heart = hearts.sheet_.frames[f];
            hearts.frame(r, heartTex, f, hx + static_cast<int>(heart.ox), hy);
            heartsBottom = std::max(heartsBottom, hy - static_cast<int>(heart.oy) + heart.h);
            hx += heart.w;
        }
        top = v.hpSectionHeight + 20;
    }
    int dy = top - 14;

    // A tall head (SMEW's is 28 px, anchored 26 px above its foot) started above the screen and was cut off (Anthony,
    // SMEW "1-3 Skyland"): move the whole left column (lives, coins, P-meter) down until the head's top is inside the HUD
    // margin, so nothing overlaps. Ours; heads anchored 18 px or less above their foot (every other style) stay exactly
    // where the original puts them.
    {
        const Hud* h = this;
        const int hf = kHeadFrame[c];
        if (hf >= static_cast<int>(sheet_.frames.size()) && fallback_) h = fallback_;
        if (hf < static_cast<int>(h->sheet_.frames.size())) {
            constexpr int kMinTop = 4;
            const int headTop = 22 + dy - static_cast<int>(h->sheet_.frames[static_cast<size_t>(hf)].oy);
            if (headTop < kMinTop) dy += kMinTop - headTop;
            // Beta 6.5 #5 (SMW hearts, Blue Toad): the HP row's hearts (11 px tall, anchored 15 px up) reached below the
            // row the column starts on, and the head's kMinTop push above moved the head up into them. The whole left
            // column (head, lives, coins, P-meter) starts one pixel under the hearts' lowest row. Ours.
            const int colTop = std::min(22 + dy - static_cast<int>(h->sheet_.frames[static_cast<size_t>(hf)].oy), 14 + dy);
            if (colTop <= heartsBottom) dy += heartsBottom + 1 - colTop;
        }
    }

    // Lives — FUN_00481010(16, 14): text at (x+4, y), head at (x+4, y+8). The head goes UNDER the text: the original
    // queues the head at depth 0x50 and the " *%03d" text at 0x51 (confirmed; Demo 2.1's lives row at 0x005b26ee: 0x6d / 0x6e),
    // the higher one in front (inferred: NSMB's head frame 25 carries a teal brush stroke made to run under the digits).
    // Drawn last, that stroke covered the top half of "x 003" (Anthony, NSMB BlueBeach, Multiverse HUD).
    // A-139 (12-16, the "most authentic" pick): in a Game Boy ink (SML1's dark look) there is no head, only " *003", like
    // real SML1's HUD, which shows no face. The ink tinted the head to a flat silhouette anyway.
    if (gInk == 0xFFFFFFFFu) frame(r, tex, kHeadFrame[c], 20, 22 + dy);
    text(r, tex, " *" + digits(v.lives, 3), 20, 14 + dy, tick);

    // Coins — FUN_00480600(16, 28).
    text(r, tex, "$*" + digits(v.coins, 2), 16, 28 + dy, tick);

    // P-meter — FUN_004817F0(16, 42), pitch fixed at 8 on classic HUD; on taller HD HUDs (NSMBWii/NSMBU, P > 8)
    // drop below the coin row and space by P + 2 so the chevrons never overlap the coins or each other (Anthony).
    if (v.pMeter >= 0) {
        const int lit = std::min(6, v.pMeter / 10);
        const bool full = v.pMeter >= 70;
        const int pStep = P > 8 ? P + 2 : 8;
        const int pY = (P > 8 ? 52 : 42) + dy;
        for (int i = 0; i < 6; ++i) {
            const char arrow = full && (tick / 12) % 2 ? '\x02' : '\x01';
            text(r, tex, std::string(1, arrow), 16 + i * pStep, pY, tick, full || i < lit ? 0xFFFFFFFF : 0x80FFFFFF, pStep);
        }
    }

    // Score — FUN_00481540(-5P-16, 14): 8 digits ending 5P+16 from the right edge.
    text(r, tex, digits(v.score, 8), w - 13 * P - 16, 14, tick);

    // Time — FUN_00481B00(-16, 14): clock + 3 digits flush right, "---" without a limit.
    const std::string time = v.time < 0 || v.time > 999 ? std::string("---") : digits(v.time, 3);
    text(r, tex, "\x0F" + time, w - 16 - 4 * P, 14, tick);

    // Reserve box — FUN_00480ED0(W/2, 40); the item is drawn at (W/2, 34) by the caller.
    if (v.showReserve) frame(r, tex, kReserveBox, w / 2, 40);

    // Collectible bar — FUN_00481300(-16, 26): "{" + one '+' per collected, '=' per missing + "}"
    // when the max is under 7, else "+*n/max".
    bool barDrawn = false;
    int barY = 26;
    auto bar = [&](int collected, int collectMax) {
        const int n = std::clamp(collected, 0, collectMax);
        if (collectMax < 7) {
            const std::string b = "{" + std::string(n, '+') + std::string(collectMax - n, '=') + "}";
            text(r, tex, b, w - 16 - collectMax * P - 12, barY, tick);
        } else {
            // Status: inferred — x for the numeric form is not traced; right-aligned like the rest.
            const std::string s = "+*" + std::to_string(n) + "/" + std::to_string(collectMax);
            text(r, tex, s, w - 16 - static_cast<int>(s.size()) * P, barY, tick);
        }
        barDrawn = true;
        barY += 14;
    };
    if (v.collectMax > 0) bar(v.collected, v.collectMax);
    if (v.collectMax2 > 0) bar(v.collected2, v.collectMax2);  // KeyCoins and door keys both present: two rows

    // "P%03d" — FUN_004811B0(-16, 26 or 40), below the collectible bar when there is one.
    if (v.pSwitch >= 0) text(r, tex, "P" + digits(v.pSwitch, 3), w - 16 - 4 * P, barDrawn ? barY : 26, tick, kPCounterArgb);
}

// Original: FUN_00480030 (2019 build) — fixed 8 px Font, white, no shadow (ours, Beta 4: outlined, readable over any level). Status: positions
// confirmed; the world name follows Demo 2.1's layout (N-29, worldlabel::layout21: " %s", '&' + 4 characters, 5+ split "%s\n%s").
void Hud::drawClassic(SDL_Renderer* r, TextureCache& tex, const HudValues& v, int w) const {
    const int c = std::clamp(static_cast<int>(v.character), 0, 4);
    const auto put = [&](std::string_view s, int x, int y) {
        letters(r, font_, tex, s, x, y, 0xFFFFFFFF);
    };
    put(kName[c], 22, 14);
    put(digits(v.score, 6), 22, 24);
    put("$*" + digits(v.coins, 2), 88, 24);
    put("WORLD", w - 112, 14);
    if (!v.worldName.empty()) {  // N-29: " %s" / "&%s" (half a cell) / 5+ characters on two lines, as Demo 2.1 (FUN_005b1be0)
        const worldlabel::Lines l = worldlabel::layout21(v.worldName);
        put(fit(l.top, 6), w - 112 + l.indentHalves * 4, 24);  // the slot is 56 px: 7 cells of 8 px
        if (!l.bottom.empty()) put(fit(l.bottom, 7), w - 112, 34);
    }
    put("TIME", w - 56, 14);
    if (v.time >= 0 && v.time <= 999) {
        std::string t = std::to_string(v.time);
        t.insert(0, 3 - t.size(), ' ');  // "%3d"
        put(t, w - 48, 24);
    }
}

std::string Hud::fit(const std::string& s, int maxChars) {
    if (maxChars <= 0) return {};
    if (static_cast<int>(s.size()) <= maxChars) return s;
    if (maxChars <= 2) return s.substr(0, static_cast<size_t>(maxChars));
    return s.substr(0, static_cast<size_t>(maxChars - 2)) + "..";
}

void Hud::drawBanner(SDL_Renderer* r, TextureCache& tex, Banner b, int cx, int cy) const {
    // Banner frames are anchored bottom-centre (e.g. GAME OVER: 85x12, offset 43,12).
    const int i = static_cast<int>(b);
    if (i >= static_cast<int>(sheet_.frames.size())) return;
    // The banner stays on screen: a frame wider than its slot, or one whose anchor is not its centre (a style's own STAGE CLEAR picture
    // on a narrow layout), was cut off at the left edge. `cx` is the screen's centre, so the screen is 2 * cx wide.
    const SpriteFrame& f = sheet_.frames[i];
    int x = cx;
    if (x - static_cast<int>(f.ox) + f.w > cx * 2) x = cx * 2 - f.w + static_cast<int>(f.ox);
    if (x - static_cast<int>(f.ox) < 0) x = static_cast<int>(f.ox);
    frame(r, tex, i, x, cy + f.h / 2);
}

}  // namespace mvr
