#include "game/ui/MessageBox.h"
#include <algorithm>
#include <cmath>
#include <vector>
#include "engine/ui/BitmapFont.h"
#include "game/ui/LevelText.h"

namespace mvr {

namespace {
constexpr int kPad = 8, kLineGap = 3, kTop = 36, kMargin = 8;  // kTop: under the HUD
void fillRect(SDL_Renderer* r, SDL_Color c, int x, int y, int w, int h, int alpha = 255) {
    if (w <= 0 || h <= 0) return;
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, static_cast<Uint8>(c.a * alpha / 255));
    const SDL_Rect rc{x, y, w, h};
    SDL_RenderFillRect(r, &rc);
}
// A rectangle with its corners cut by `cut` px on a stair (rounded look at pixel size).
void roundRect(SDL_Renderer* r, SDL_Color c, SDL_Rect b, int cut, int alpha) {
    for (int i = 0; i < cut; ++i) fillRect(r, c, b.x + cut - i, b.y + i, b.w - 2 * (cut - i), 1, alpha);
    fillRect(r, c, b.x, b.y + cut, b.w, b.h - 2 * cut, alpha);
    for (int i = 0; i < cut; ++i) fillRect(r, c, b.x + i + 1, b.y + b.h - cut + i, b.w - 2 * (i + 1), 1, alpha);
}
}  // namespace

bool smbEraStyle(const std::string& s) {
    for (const char* k : {"SMB", "SMB1E", "SMBLL", "SMB2", "SMB3", "SML", "SML2", "SMBS", "SMAS"})
        if (s == k) return true;
    return s.rfind("SMB1", 0) == 0 || s.rfind("SMB3", 0) == 0;
}

MessageBoxStyle messageBoxStyle(const std::string& gameStyle) {
    if (smbEraStyle(gameStyle))
        return {{252, 244, 218, 245}, {46, 46, 75, 255}, {255, 255, 255, 255}, 0xFF2E2E4B, false};
    return {{20, 24, 44, 235}, {240, 240, 255, 255}, {90, 100, 150, 255}, 0xFFFFFFFF, true};
}

SDL_Rect messageBoxRect(int w, int h, const MessageBoxParams& p) {
    const bool bottom = p.playerY >= 0 && p.playerY < p.screenH / 3 + h / 2;
    const int x = std::clamp(p.screenW / 2 - w / 2, kMargin, std::max(kMargin, p.screenW - w - kMargin));
    const int y = bottom ? std::max(kTop, p.screenH - h - kMargin) : kTop;
    return {x, y, w, h};
}

SDL_Rect drawMessageBox(SDL_Renderer* r, TextureCache& tex, const BitmapFont& font, const std::string& text,
                        const MessageBoxStyle& st, const MessageBoxParams& p) {
    const int maxW = p.maxTextWidth > 0 ? p.maxTextWidth : std::max(48, p.screenW - 64);
    const std::vector<std::string> lines = wrapLevelText(font, text, maxW);
    int tw = 24;
    for (const std::string& l : lines) tw = std::max(tw, font.textWidth(l));
    const int lineH = font.lineHeight() + kLineGap;
    const int maxLines = std::max(1, (p.screenH - kTop - kMargin - 2 * kPad) / lineH);
    const int shown = std::min(static_cast<int>(lines.size()), maxLines);
    const SDL_Rect box = messageBoxRect(tw + 2 * kPad + (p.prompt ? 8 : 0), shown * lineH - kLineGap + 2 * kPad, p);

    // Pop-in: 8 frames of scale 0.85 -> 1 and fade (ours); Reduce motion shows it at once.
    const double t = p.reduceMotion ? 1.0 : std::clamp(p.openFrames / 8.0, 0.0, 1.0);
    const double sc = 0.85 + 0.15 * (1 - (1 - t) * (1 - t));
    const int alpha = static_cast<int>(std::lround(255 * t));
    const SDL_Rect b{box.x + static_cast<int>(std::lround(box.w * (1 - sc) / 2)), box.y + static_cast<int>(std::lround(box.h * (1 - sc) / 2)),
                     static_cast<int>(std::lround(box.w * sc)), static_cast<int>(std::lround(box.h * sc))};

    // Tail towards the source when it is on screen and on the side the box faces.
    const bool tailDown = p.sourceY > b.y + b.h, tailUp = p.sourceY >= 0 && p.sourceY < b.y;
    const bool tail = p.sourceX >= b.x + 6 && p.sourceX <= b.x + b.w - 6 && (tailDown || tailUp) && t >= 1.0;
    roundRect(r, SDL_Color{0, 0, 0, 255}, {b.x + 3, b.y + 3, b.w, b.h}, 2, alpha * 90 / 255);  // drop shadow
    roundRect(r, st.border, b, 2, alpha);
    roundRect(r, st.fill, {b.x + 1, b.y + 1, b.w - 2, b.h - 2}, 1, alpha);
    fillRect(r, st.highlight, b.x + 3, b.y + 2, b.w - 6, 1, alpha * 120 / 255);  // inner top highlight
    if (tail) {
        for (int i = 0; i < 5; ++i) {
            const int y = tailDown ? b.y + b.h - 1 + i : b.y - i;
            fillRect(r, st.border, p.sourceX - 5 + i, y, 11 - 2 * i, 1, alpha);
            if (i < 4) fillRect(r, st.fill, p.sourceX - 4 + i, tailDown ? y - 1 : y + 1, 9 - 2 * i, 1, alpha);
        }
    }
    if (t < 1.0) return box;  // text once the box is up
    if (p.textOut) {  // the UI pass draws the text smooth (Beta 6 #29)
        for (int i = 0; i < shown; ++i) {
            const std::string& l = lines[static_cast<size_t>(i)];
            p.textOut->push_back({l, box.x + kPad, box.y + kPad + i * lineH, font.textWidth(l)});
        }
        if (p.prompt && (p.tick / 20) % 2 == 0)
            p.textOut->push_back({">", box.x + box.w - kPad - 4, box.y + box.h - kPad - font.lineHeight() + 1, font.textWidth(">")});
        return box;
    }

    SDL_Rect oldClip;
    SDL_RenderGetClipRect(r, &oldClip);
    const SDL_Rect clip{box.x + 2, box.y + 2, box.w - 4, box.h - 4};
    SDL_RenderSetClipRect(r, &clip);
    const auto style = st.outline ? BitmapFont::Style::Outline : BitmapFont::Style::Plain;
    for (int i = 0; i < shown; ++i)
        font.draw(r, tex, lines[static_cast<size_t>(i)], box.x + kPad, box.y + kPad + i * lineH, st.text, BitmapFont::Align::Left, style);
    if (p.prompt && (p.tick / 20) % 2 == 0)
        font.draw(r, tex, ">", box.x + box.w - kPad - 4, box.y + box.h - kPad - font.lineHeight() + 1, st.text, BitmapFont::Align::Left, style);
    SDL_RenderSetClipRect(r, oldClip.w > 0 ? &oldClip : nullptr);
    return box;
}

}  // namespace mvr
