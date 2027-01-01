#include "engine/ui/UiKit.h"
#include "engine/platform/Screen.h"
#include <algorithm>
#include <SDL.h>
#include "engine/render/TextureCache.h"
#include "engine/ui/Kit.h"

namespace mvr {

namespace {

constexpr int kFillFrame = 4;    // 8x8 white tile
constexpr int kPixelFrame = 9;   // 1x1 white pixel (UIButton box)
constexpr int kNineSliceFirst[] = {-1, -1, 11, 20, 29, 38};  // indexed by PanelStyle

}  // namespace

UiSkin::UiSkin(TextureCache& tex, SpriteSheet elements, BitmapFont font)
    : tex_(tex), sheet_(std::move(elements)), font_(std::move(font)) {}

UiSkin UiSkin::load(TextureCache& tex, const std::string& spriteDir) {
    return UiSkin(tex, loadSprite(spriteDir, "UIElement"), BitmapFont::load(spriteDir));
}

void UiSkin::piece(SDL_Renderer* r, int index, int x, int y, int w, int h) const {
    if (index < 0 || index >= static_cast<int>(sheet_.frames.size()) || w <= 0 || h <= 0) return;
    SDL_Texture* t = tex_.get(sheet_.image);
    if (!t) return;
    const SpriteFrame& f = sheet_.frames[index];
    SDL_Rect src{f.x, f.y, f.w, f.h};
    SDL_Rect dst{x, y, w, h};
    drawUiPicture(r, t, &src, &dst, hd_);
}

void UiSkin::frame(SDL_Renderer* r, int index, int x, int y, unsigned argb) const {
    if (index < 0 || index >= static_cast<int>(sheet_.frames.size())) return;
    SDL_Texture* t = tex_.get(sheet_.image);
    if (!t) return;
    const SpriteFrame& f = sheet_.frames[index];
    setTextureTint(t, argb);
    piece(r, index, x - static_cast<int>(f.ox), y - static_cast<int>(f.oy), f.w, f.h);
    setTextureTint(t, 0xFFFFFFFF);
}

void UiSkin::panel(SDL_Renderer* r, UiRect rc, PanelStyle style, unsigned argb) const {
    SDL_Texture* t = tex_.get(sheet_.image);
    if (!t || rc.w <= 0 || rc.h <= 0) return;
    setTextureTint(t, argb);
    switch (style) {
    case PanelStyle::Fill:
        piece(r, kFillFrame, rc.x, rc.y, rc.w, rc.h);
        break;
    case PanelStyle::Rounded:
    case PanelStyle::Small: {
        // Four corners around a cross of fill: frames 0..3 + 4 (8 px) or 5..8 + 9 (7 px).
        const bool small = style == PanelStyle::Small;
        const int c = small ? 7 : 8, first = small ? 5 : 0, fill = small ? kPixelFrame : kFillFrame;
        const int cw = std::min(c, rc.w / 2), ch = std::min(c, rc.h / 2);
        piece(r, fill, rc.x + cw, rc.y, rc.w - 2 * cw, rc.h);
        piece(r, fill, rc.x, rc.y + ch, cw, rc.h - 2 * ch);
        piece(r, fill, rc.x + rc.w - cw, rc.y + ch, cw, rc.h - 2 * ch);
        piece(r, first + 0, rc.x, rc.y, cw, ch);
        piece(r, first + 1, rc.x + rc.w - cw, rc.y, cw, ch);
        piece(r, first + 2, rc.x, rc.y + rc.h - ch, cw, ch);
        piece(r, first + 3, rc.x + rc.w - cw, rc.y + rc.h - ch, cw, ch);
        break;
    }
    default: {
        const int b = kNineSliceFirst[static_cast<int>(style)];
        const int e = 8;  // corner size
        const int iw = std::max(0, rc.w - 2 * e), ih = std::max(0, rc.h - 2 * e);
        const int x1 = rc.x + e, x2 = rc.x + e + iw, y1 = rc.y + e, y2 = rc.y + e + ih;
        piece(r, b + 0, rc.x, rc.y, e, e);
        piece(r, b + 1, x1, rc.y, iw, e);
        piece(r, b + 2, x2, rc.y, e, e);
        piece(r, b + 3, rc.x, y1, e, ih);
        piece(r, b + 4, x1, y1, iw, ih);
        piece(r, b + 5, x2, y1, e, ih);
        piece(r, b + 6, rc.x, y2, e, e);
        piece(r, b + 7, x1, y2, iw, e);
        piece(r, b + 8, x2, y2, e, e);
        break;
    }
    }
    setTextureTint(t, 0xFFFFFFFF);
}

// The menus' icons are Phosphor glyphs now (Anthony 2026-11-30: "I want all of them updated"), the same set as the
// kit screens, in the old frames' colours: white, the focus yellow, the disabled grey. Without the icon font the
// UIElement frames (base, +1 focused, +2 disabled) are drawn as before.
void UiSkin::icon(SDL_Renderer* r, int base, int x, int y, bool focused, bool enabled) const {
    kit::Icon ic = kit::Icon::None;
    switch (base) {
        case UiIcon::Back: ic = kit::Icon::Back; break;
        case UiIcon::Play: ic = kit::Icon::Play; break;
        case UiIcon::Delete: ic = kit::Icon::Trash; break;
        case UiIcon::Retry: ic = kit::Icon::Reset; break;
        case UiIcon::Like: ic = kit::Icon::ThumbsUp; break;
        case UiIcon::Comment: ic = kit::Icon::Comment; break;
        case UiIcon::More: ic = kit::Icon::More; break;
        case UiIcon::Trophy: ic = kit::Icon::Trophy; break;
        case UiIcon::Help: ic = kit::Icon::Help; break;
        case UiIcon::Skip: ic = kit::Icon::SkipForward; break;
        case UiIcon::Search: ic = kit::Icon::Search; break;
        case 99: ic = kit::Icon::Reset; break;  // reset (the Levels hub's "Reset search options")
        case UiIcon::Filter: ic = kit::Icon::Funnel; break;
        case UiIcon::Music: ic = kit::Icon::Music; break;
        case UiIcon::Info: ic = kit::Icon::Info; break;
        case UiIcon::Lock: ic = kit::Icon::Lock; break;
        default: break;
    }
    const unsigned col = !enabled ? UiColor::TextDisabled : focused ? UiColor::TextFocus : UiColor::Text;
    if (ic != kit::Icon::None &&
        kit::iconAt(r, ic, x + kUiIconSize / 2.0f, y + kUiIconSize / 2.0f, 16, col, screenLayout().uiScale, focused))
        return;
    frame(r, base + (!enabled ? 2 : focused ? 1 : 0), x, y);
}

void UiSkin::text(SDL_Renderer* r, std::string_view s, int x, int y, unsigned argb, BitmapFont::Align a,
                  bool shadow) const {
    font_.draw(r, tex_, s, x, y, argb, a, shadow);
}

void UiSkin::text(SDL_Renderer* r, std::string_view s, int x, int y, unsigned argb, BitmapFont::Align a,
                  BitmapFont::Style style) const {
    font_.draw(r, tex_, s, x, y, argb, a, style);
}

void UiSkin::dim(SDL_Renderer* r, int w, int h, unsigned argb) const {
    // Covers the whole canvas even inside a menu area (Window::beginMenuArea sets a viewport).
    SDL_Rect area;
    SDL_RenderGetViewport(r, &area);
    SDL_RenderSetViewport(r, nullptr);
    const ScreenLayout& s = screenLayout();
    panel(r, {0, 0, std::max(w, s.uiW), std::max(h, s.uiH)}, PanelStyle::Fill, argb);
    SDL_RenderSetViewport(r, &area);
}

void UiSkin::scrollbar(SDL_Renderer* r, UiRect area, int first, int visible, int total) const {
    const UiRect track{area.x + 1, area.y, 8, area.h};
    panel(r, track, PanelStyle::Fill, UiColor::List);
    if (total <= visible || total <= 0) return;
    const int th = std::max(16, track.h * visible / total);
    const int span = track.h - th;
    const int ty = track.y + span * std::clamp(first, 0, total - visible) / (total - visible);
    panel(r, {track.x, ty, track.w, th}, PanelStyle::Fill, UiColor::ScrollThumb);
}

// --- UiMenu ---

void UiMenu::add(std::string label, int icon, bool enabled) {
    // Rebuilding a menu after items.clear() may leave focus on a removed row.
    if (items.empty()) focus_ = 0;
    items.push_back(UiButton{std::move(label), {}, icon, enabled});
    if (!items[focus_].enabled) setFocus(focus_);
}

void UiMenu::layout(int x, int y, int w, int h, int gap) {
    const int cols = std::max(1, columns);
    for (size_t i = 0; i < items.size(); ++i) {
        const int c = static_cast<int>(i) % cols, row = static_cast<int>(i) / cols;
        items[i].rect = {x + c * (w + gap), y + row * (h + gap), w, h};
    }
}

void UiMenu::layoutCentered(const BitmapFont& font, int cx, int top, int h, int gap, int padX) {
    int w = 0;
    for (const auto& b : items) w = std::max(w, font.textWidth(b.label));
    w += 2 * padX;
    columns = 1;
    layout(cx - w / 2, top, w, h, gap);
}

void UiMenu::setFocus(int i) {
    if (items.empty()) { focus_ = 0; return; }
    focus_ = std::clamp(i, 0, static_cast<int>(items.size()) - 1);
    if (!items[focus_].enabled) {
        // Land on the next enabled item, if any.
        for (size_t k = 1; k < items.size(); ++k) {
            const int j = (focus_ + static_cast<int>(k)) % static_cast<int>(items.size());
            if (items[j].enabled) { focus_ = j; return; }
        }
    }
}

void UiMenu::step(int delta) {
    const int n = static_cast<int>(items.size());
    int i = focus_;
    for (int k = 0; k < n; ++k) {
        int next = i + delta;
        if (next < 0 || next >= n) {
            if (!wrap) return;
            next = ((next % n) + n) % n;
        }
        i = next;
        if (items[i].enabled) { focus_ = i; return; }
    }
}

UiMenu::Event UiMenu::update(const UiInput& in) {
    if (in.cancel) return Event::Cancelled;
    if (items.empty()) return Event::None;
    if (in.confirm) return items[focus_].enabled ? Event::Activated : Event::None;
    const int cols = std::max(1, columns);
    const int before = focus_;
    if (in.up) step(-cols);
    else if (in.down) step(cols);
    else if (in.left && cols > 1) step(-1);
    else if (in.right && cols > 1) step(1);
    return focus_ != before ? Event::Moved : Event::None;
}

int UiMenu::hit(int px, int py) const {
    for (size_t i = 0; i < items.size(); ++i)
        if (items[i].enabled && items[i].rect.contains(px, py)) return static_cast<int>(i);
    return -1;
}

UiRect UiMenu::bounds() const {
    if (items.empty()) return {};
    int x1 = items[0].rect.x, y1 = items[0].rect.y, x2 = x1, y2 = y1;
    for (const auto& b : items) {
        x1 = std::min(x1, b.rect.x); y1 = std::min(y1, b.rect.y);
        x2 = std::max(x2, b.rect.x + b.rect.w); y2 = std::max(y2, b.rect.y + b.rect.h);
    }
    return {x1, y1, x2 - x1, y2 - y1};
}

void UiMenu::draw(SDL_Renderer* r, const UiSkin& skin) const {
    for (size_t i = 0; i < items.size(); ++i) {
        const UiButton& b = items[i];
        const bool focused = static_cast<int>(i) == focus_;
        if (b.icon >= 0 && b.label.empty()) {
            skin.icon(r, b.icon, b.rect.x, b.rect.y, focused, b.enabled);
            continue;
        }
        // Original: UIButton "RenderBox" (UIButton.c:233) — frame 9 at (x-4, y-4), (w+8, h+8).
        skin.panel(r, {b.rect.x - 4, b.rect.y - 4, b.rect.w + 8, b.rect.h + 8}, PanelStyle::Fill,
                   UiColor::ButtonBox);
        const unsigned col = !b.enabled ? UiColor::TextDisabled : focused ? UiColor::TextFocus : UiColor::Text;
        const int ty = b.rect.y + (b.rect.h - BitmapFont::kCell) / 2;
        int tx = b.rect.x + b.rect.w / 2;
        if (b.icon >= 0) {
            skin.icon(r, b.icon, b.rect.x, b.rect.y + (b.rect.h - kUiIconSize) / 2, focused, b.enabled);
            tx += (kUiIconSize + 2) / 2;
        }
        skin.text(r, b.label, tx, ty, col, BitmapFont::Align::Center);
        if (focused) skin.text(r, ">", b.rect.x - 2, ty, UiColor::TextFocus);
    }
}

void drawWindow(SDL_Renderer* r, const UiSkin& skin, UiRect rc, std::string_view title) {
    skin.panel(r, rc, PanelStyle::Brown);
    if (title.empty()) return;
    const int w = skin.font().textWidth(title) + 16;
    const UiRect plate{rc.x + (rc.w - w) / 2, rc.y - 8, w, 16};
    skin.panel(r, plate, PanelStyle::Block);
    skin.text(r, title, plate.x + plate.w / 2, plate.y + 4, UiColor::Text, BitmapFont::Align::Center);
}

}  // namespace mvr
