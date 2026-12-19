#pragma once
#include <algorithm>
#include "engine/ui/Kit.h"
#include "game/packs/PackFetch.h"

namespace mvr::packs {
inline void drawPackProgress(SDL_Renderer* r, const PackFetch::Display& v) {
    if (v.status.empty()) return;
    kit::loadFonts(r);
    const auto cv = kit::begin(r);
    const float w = std::min(cv.w - 12.f, 296.f), x = (cv.w - w) / 2, y = 5;
    const float left = x + 10, right = x + w - 10;
    const auto bold = kit::Weight::Bold;
    const auto color = v.failed ? 0xffff9c93u : v.finished ? 0xff66efadu : 0xff6cdcffu;
    const bool bar = v.percent >= 0;
    const bool detail = !v.detail.empty();
    const float height = (bar || detail) ? 48.f : 34.f;
    kit::roundFill(r, {x, y+1, w, height}, 8, 0x80000000u);
    kit::roundFill(r, {x, y, w, height}, 8, 0xff151c30u);
    auto line = [&](const std::string& text, float top, float size, unsigned ink) {
        kit::textMid(r, kit::fit(text, size, right-left, bold), left, y+top, 13, size, ink, kit::Align::Left, bold);
    };
    line(v.name, 3, 9, 0xffffffffu);
    line(v.status, 16, 8, color);
    if (detail) line(v.detail, 30, 7, 0xfff2f4fbu);
    if (bar) {
        const float width = right-left-36;
        kit::roundFill(r, {left, y+32, width, 9}, 4.5f, 0xff424e67u);
        if (v.percent > 0) {
            const float fill = std::max(1.f, width * v.percent / 100.f);
            kit::roundFill(r, {left, y+32, fill, 9}, std::min(4.5f, fill/2), color);
        }
        kit::textMid(r, std::to_string(v.percent)+"%", right, y+29, 15, 9, 0xffffffffu, kit::Align::Right, bold);
    }
    kit::end(r);
}
}
