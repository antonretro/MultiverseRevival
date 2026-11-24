#include "game/editor/PixelArtEditor.h"
#include "game/editor/EditorLook.h"
#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <utility>
#include "engine/assets/Codec.h"

namespace mvr {

namespace pixelart {

const Colour kPalette[16] = {
    rgba(0x1f, 0x1f, 0x1f), rgba(0xff, 0xff, 0xff), rgba(0x80, 0x80, 0x80), rgba(0xc0, 0xc0, 0xc0),
    rgba(0x80, 0x00, 0x00), rgba(0xe0, 0x20, 0x20), rgba(0xff, 0x80, 0x00), rgba(0xff, 0xd8, 0x00),
    rgba(0x00, 0x60, 0x00), rgba(0x20, 0xc0, 0x20), rgba(0x20, 0xe0, 0xe0), rgba(0x00, 0x00, 0x80),
    rgba(0x20, 0x60, 0xff), rgba(0x80, 0x20, 0xc0), rgba(0xff, 0x80, 0xc0), rgba(0x8b, 0x5a, 0x2b),
};

int channel(Colour c, int i) { return static_cast<int>((c >> (24 - 8 * i)) & 255u); }

Colour withChannel(Colour c, int i, int v) {
    const int shift = 24 - 8 * i;
    const Colour value = static_cast<Colour>(std::clamp(v, 0, 255));
    return (c & ~(255u << shift)) | (value << shift);
}

Bitmap::Bitmap(int width, int height)
    : w(width), h(height), px(static_cast<size_t>(std::max(0, width)) * static_cast<size_t>(std::max(0, height)) * 4, 0) {}

Colour Bitmap::get(int x, int y) const {
    if (!inside(x, y)) return kClear;
    const size_t i = (static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)) * 4;
    return rgba(px[i], px[i + 1], px[i + 2], px[i + 3]);
}

void Bitmap::set(int x, int y, Colour c) {
    if (!inside(x, y)) return;
    const size_t i = (static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)) * 4;
    px[i] = static_cast<uint8_t>(c >> 24);
    px[i + 1] = static_cast<uint8_t>(c >> 16);
    px[i + 2] = static_cast<uint8_t>(c >> 8);
    px[i + 3] = static_cast<uint8_t>(c);
}

std::string encode(const Bitmap& b) { return codec::base64Encode(codec::zlibDeflate(b.px)); }

std::optional<Bitmap> decode(int width, int height, const std::string& data) {
    if (width <= 0 || height <= 0) return std::nullopt;
    std::vector<uint8_t> raw;
    try {
        raw = codec::zlibInflate(codec::base64Decode(data));
    } catch (...) {
        return std::nullopt;
    }
    const size_t need = static_cast<size_t>(width) * static_cast<size_t>(height) * 4;
    if (raw.size() < need) return std::nullopt;
    Bitmap b;
    b.w = width;
    b.h = height;
    b.px.assign(raw.begin(), raw.begin() + static_cast<std::ptrdiff_t>(need));
    return b;
}

std::optional<Bitmap> decodeEntry(const nlohmann::json& entry) {
    if (!entry.is_object() || !entry.contains("Data") || !entry["Data"].is_string()) return std::nullopt;
    return decode(entry.value("Width", 0), entry.value("Height", 0), entry["Data"].get<std::string>());
}

nlohmann::json makeEntry(const std::string& id, const Bitmap& b) {
    return {{"ID", id}, {"Width", b.w}, {"Height", b.h}, {"DataType", "ZippedBase64"}, {"Data", encode(b)}};
}

std::string nextId(const nlohmann::json& textures) {
    for (int n = 1;; ++n) {
        const std::string id = "Art" + std::to_string(n);
        bool used = false;
        if (textures.is_array())
            for (const nlohmann::json& t : textures)
                if (t.is_object() && t.contains("ID") && t["ID"].is_string() && t["ID"].get<std::string>() == id) used = true;
        if (!used) return id;
    }
}

void stroke(Bitmap& b, int x0, int y0, int x1, int y1, Colour c) {
    // Bresenham's line.
    const int dx = std::abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    const int dy = -std::abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        b.set(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        const int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void fill(Bitmap& b, int x, int y, Colour c) {
    if (!b.inside(x, y)) return;
    const Colour target = b.get(x, y);
    if (target == c) return;
    std::vector<std::pair<int, int>> todo{{x, y}};
    while (!todo.empty()) {
        const auto [px, py] = todo.back();
        todo.pop_back();
        if (!b.inside(px, py) || b.get(px, py) != target) continue;
        b.set(px, py, c);
        todo.push_back({px + 1, py});
        todo.push_back({px - 1, py});
        todo.push_back({px, py + 1});
        todo.push_back({px, py - 1});
    }
}

void flipH(Bitmap& b) {
    for (int y = 0; y < b.h; ++y)
        for (int x = 0; x < b.w / 2; ++x) {
            const Colour left = b.get(x, y);
            b.set(x, y, b.get(b.w - 1 - x, y));
            b.set(b.w - 1 - x, y, left);
        }
}

void flipV(Bitmap& b) {
    const size_t row = static_cast<size_t>(b.w) * 4;
    for (int y = 0; y < b.h / 2; ++y)
        std::swap_ranges(b.px.begin() + static_cast<std::ptrdiff_t>(y * row), b.px.begin() + static_cast<std::ptrdiff_t>((y + 1) * row),
                         b.px.begin() + static_cast<std::ptrdiff_t>((b.h - 1 - y) * row));
}

void clear(Bitmap& b) { std::fill(b.px.begin(), b.px.end(), uint8_t{0}); }

}  // namespace pixelart

// ---------------------------------------------------------------- layout (416x240 menu area)

namespace {

constexpr UiRect kCanvasBox{10, 24, 250, 196};
constexpr int kMaxZoom = 12;

void fillBox(SDL_Renderer* r, UiRect rc, uint8_t cr, uint8_t cg, uint8_t cb, uint8_t a = 255) {
    SDL_SetRenderDrawColor(r, cr, cg, cb, a);
    const SDL_Rect s{rc.x, rc.y, rc.w, rc.h};
    SDL_RenderFillRect(r, &s);
}

void frameBox(SDL_Renderer* r, UiRect rc, uint8_t cr, uint8_t cg, uint8_t cb, uint8_t a = 255) {
    SDL_SetRenderDrawColor(r, cr, cg, cb, a);
    const SDL_Rect s{rc.x, rc.y, rc.w, rc.h};
    SDL_RenderDrawRect(r, &s);
}
void fillBox(SDL_Renderer* r, UiRect rc, uint32_t rgb) { edlook::fill(r, rc, rgb); }  // editor theme token

void drawButton(SDL_Renderer* r, const UiSkin& skin, UiRect rc, const char* label, bool on) {
    edlook::rowBack(r, rc, on, false);
    edlook::frame(r, rc, edlook::cur().border);
    skin.text(r, label, rc.x + rc.w / 2, rc.y + 2, on ? edlook::accentText() : edlook::text(), BitmapFont::Align::Center, false);
}

// A pixel as the picture shows it: transparent pixels over a light / dark check.
void drawCell(SDL_Renderer* r, UiRect cell, pixelart::Colour c, int x, int y) {
    const uint8_t check = ((x + y) & 1) == 0 ? 0xA8 : 0x78;
    fillBox(r, cell, check, check, check);
    const int alpha = pixelart::channel(c, 3);
    if (alpha > 0) {
        SDL_SetRenderDrawColor(r, static_cast<uint8_t>(pixelart::channel(c, 0)), static_cast<uint8_t>(pixelart::channel(c, 1)),
                               static_cast<uint8_t>(pixelart::channel(c, 2)), static_cast<uint8_t>(alpha));
        const SDL_Rect s{cell.x, cell.y, cell.w, cell.h};
        SDL_RenderFillRect(r, &s);
    }
}

constexpr const char* kToolNames[4] = {"Pen", "Erase", "Fill", "Pick"};
constexpr const char* kBarNames = "RGBA";

}  // namespace

UiRect PixelArtEditor::buttonRect(Btn b) {
    switch (b) {
        case Btn::Undo: return {272, 126, 64, 12};
        case Btn::Redo: return {340, 126, 64, 12};
        case Btn::FlipH: return {272, 142, 64, 12};
        case Btn::FlipV: return {340, 142, 64, 12};
        case Btn::Clear: return {272, 158, 64, 12};
        case Btn::Save: return {272, 200, 64, 12};
        case Btn::Cancel: return {340, 200, 64, 12};
    }
    return {};
}

UiRect PixelArtEditor::toolRect(int i) { return {272 + i * 34, 24, 32, 12}; }
UiRect PixelArtEditor::swatchRect(int i) { return {272 + (i % 8) * 16, 42 + (i / 8) * 16, 14, 14}; }
UiRect PixelArtEditor::barRect(int ch) { return {284, 107 + ch * 14, 96, 8}; }
UiRect PixelArtEditor::canvasRect() const { return kCanvasBox; }

int PixelArtEditor::zoom() const {
    const int z = std::min(kCanvasBox.w / std::max(1, bmp_.w), kCanvasBox.h / std::max(1, bmp_.h));
    return std::clamp(z, 1, kMaxZoom);
}

UiRect PixelArtEditor::pictureRect() const {
    const int z = zoom();
    const UiRect cr = canvasRect();
    return {cr.x + (cr.w - bmp_.w * z) / 2, cr.y + (cr.h - bmp_.h * z) / 2, bmp_.w * z, bmp_.h * z};
}

bool PixelArtEditor::pixelAt(int mx, int my, int& x, int& y) const {
    const UiRect pr = pictureRect();
    const int fx = mx - pr.x, fy = my - pr.y;
    if (fx < 0 || fy < 0 || fx >= pr.w || fy >= pr.h) return false;
    const int z = zoom();
    x = fx / z;
    y = fy / z;
    return bmp_.inside(x, y);
}

// ---------------------------------------------------------------- open, undo, editing

bool PixelArtEditor::open(const nlohmann::json& textures, int index) {
    undo_.clear();
    redo_.clear();
    stroking_ = false;
    lastX_ = lastY_ = -1;
    barDrag_ = -1;
    focusRgba_ = false;
    cursorX_ = cursorY_ = 0;
    index_ = index;
    if (index < 0) {
        id_ = pixelart::nextId(textures);
        sizing_ = true;
        sizeW_ = sizeH_ = 16;
        sizeFocus_ = 0;
        bmp_ = pixelart::Bitmap();
        return true;
    }
    if (!textures.is_array() || index >= static_cast<int>(textures.size())) return false;
    const nlohmann::json& entry = textures[static_cast<size_t>(index)];
    std::optional<pixelart::Bitmap> b = pixelart::decodeEntry(entry);
    if (!b) return false;
    bmp_ = std::move(*b);
    id_ = entry.value("ID", std::string());
    sizing_ = false;
    return true;
}

void PixelArtEditor::record(const pixelart::Bitmap& before) {
    if (before.w == bmp_.w && before.h == bmp_.h && before.px == bmp_.px) return;
    undo_.push_back(before);
    if (undo_.size() > 100) undo_.erase(undo_.begin());
    redo_.clear();
}

void PixelArtEditor::beginStroke(Tool t) {
    endStroke();
    strokeTool_ = t;
    stroking_ = true;
    lastX_ = lastY_ = -1;
    before_ = bmp_;
}

void PixelArtEditor::paintAt(int x, int y) {
    switch (strokeTool_) {
        case Tool::Pencil:
        case Tool::Eraser: {
            const pixelart::Colour c = strokeTool_ == Tool::Pencil ? colour_ : pixelart::kClear;
            if (lastX_ < 0) pixelart::stroke(bmp_, x, y, x, y, c);
            else pixelart::stroke(bmp_, lastX_, lastY_, x, y, c);
            lastX_ = x;
            lastY_ = y;
            break;
        }
        case Tool::Fill: pixelart::fill(bmp_, x, y, colour_); break;
        case Tool::Pick:
            if (bmp_.inside(x, y)) colour_ = bmp_.get(x, y);
            break;
    }
}

void PixelArtEditor::endStroke() {
    if (!stroking_) return;
    stroking_ = false;
    lastX_ = lastY_ = -1;
    if (strokeTool_ != Tool::Pick) record(before_);
    before_ = pixelart::Bitmap();
}

void PixelArtEditor::flipH() {
    endStroke();
    const pixelart::Bitmap before = bmp_;
    pixelart::flipH(bmp_);
    record(before);
}

void PixelArtEditor::flipV() {
    endStroke();
    const pixelart::Bitmap before = bmp_;
    pixelart::flipV(bmp_);
    record(before);
}

void PixelArtEditor::clearAll() {
    endStroke();
    const pixelart::Bitmap before = bmp_;
    pixelart::clear(bmp_);
    record(before);
}

void PixelArtEditor::undo() {
    endStroke();
    if (undo_.empty()) return;
    redo_.push_back(bmp_);
    bmp_ = undo_.back();
    undo_.pop_back();
}

void PixelArtEditor::redo() {
    endStroke();
    if (redo_.empty()) return;
    undo_.push_back(bmp_);
    bmp_ = redo_.back();
    redo_.pop_back();
}

void PixelArtEditor::setSize(int w, int h) {
    sizeW_ = std::clamp(w, pixelart::kMinSide, pixelart::kMaxSide);
    sizeH_ = std::clamp(h, pixelart::kMinSide, pixelart::kMaxSide);
    bmp_ = pixelart::Bitmap(sizeW_, sizeH_);
    sizing_ = false;
    undo_.clear();
    redo_.clear();
}

void PixelArtEditor::sizeStep(int which, int delta) {
    int& v = which == 0 ? sizeW_ : sizeH_;
    v = std::clamp(v + delta, pixelart::kMinSide, pixelart::kMaxSide);
}

void PixelArtEditor::setBar(int ch, int mx) {
    const UiRect b = barRect(ch);
    const int v = std::clamp((mx - b.x) * 255 / (b.w - 1), 0, 255);
    colour_ = pixelart::withChannel(colour_, ch, v);
}

PixelArtEditor::Result PixelArtEditor::doButton(Btn b) {
    switch (b) {
        case Btn::Undo: undo(); break;
        case Btn::Redo: redo(); break;
        case Btn::FlipH: flipH(); break;
        case Btn::FlipV: flipV(); break;
        case Btn::Clear: clearAll(); break;
        case Btn::Save: return Result::Save;
        case Btn::Cancel: return Result::Cancel;
    }
    return Result::None;
}

// ---------------------------------------------------------------- events

PixelArtEditor::Result PixelArtEditor::handleSizingEvent(const SDL_Event& e) {
    if (e.type == SDL_MOUSEBUTTONDOWN) {
        const int mx = e.button.x, my = e.button.y;
        for (int row = 0; row < 2; ++row) {
            const int y = 80 + row * 22;
            if (UiRect{108, y - 4, 200, 16}.contains(mx, my)) {
                sizeFocus_ = row;
                if (UiRect{222, y - 3, 16, 14}.contains(mx, my)) sizeStep(row, -1);
                else if (UiRect{242, y - 3, 16, 14}.contains(mx, my)) sizeStep(row, 1);
                return Result::None;
            }
        }
        if (UiRect{150, 130, 116, 16}.contains(mx, my)) setSize(sizeW_, sizeH_);
        return Result::None;
    }
    if (e.type != SDL_KEYDOWN) return Result::None;
    const SDL_Keycode key = e.key.keysym.sym;
    const bool shift = (SDL_GetModState() & KMOD_SHIFT) != 0;
    switch (key) {
        case SDLK_ESCAPE: return Result::Cancel;
        case SDLK_RETURN: case SDLK_KP_ENTER: setSize(sizeW_, sizeH_); return Result::None;
        case SDLK_UP: sizeFocus_ = 0; return Result::None;
        case SDLK_DOWN: sizeFocus_ = 1; return Result::None;
        case SDLK_LEFT: sizeStep(sizeFocus_, shift ? -8 : -1); return Result::None;
        case SDLK_RIGHT: sizeStep(sizeFocus_, shift ? 8 : 1); return Result::None;
        default: return Result::None;
    }
}

PixelArtEditor::Result PixelArtEditor::handleEvent(const SDL_Event& e) {
    if (sizing_) return handleSizingEvent(e);

    if (e.type == SDL_MOUSEBUTTONDOWN) {
        const int mx = e.button.x, my = e.button.y;
        for (int i = 0; i < 4; ++i)
            if (toolRect(i).contains(mx, my)) { tool_ = static_cast<Tool>(i); return Result::None; }
        for (int i = 0; i < 16; ++i)
            if (swatchRect(i).contains(mx, my)) { colour_ = pixelart::kPalette[i]; return Result::None; }
        for (int ch = 0; ch < 4; ++ch) {
            const UiRect b = barRect(ch);
            if (mx >= b.x && mx < b.x + b.w && my >= b.y - 3 && my < b.y + b.h + 3) {
                focusRgba_ = true;
                rgbaFocus_ = ch;
                barDrag_ = ch;
                setBar(ch, mx);
                return Result::None;
            }
        }
        for (int b = 0; b < 7; ++b)
            if (buttonRect(static_cast<Btn>(b)).contains(mx, my)) return doButton(static_cast<Btn>(b));
        int x = 0, y = 0;
        if (pixelAt(mx, my, x, y)) {
            focusRgba_ = false;
            cursorX_ = x;
            cursorY_ = y;
            // Right button erases whatever the left tool is.
            beginStroke(e.button.button == SDL_BUTTON_RIGHT ? Tool::Eraser : tool_);
            paintAt(x, y);
        }
        return Result::None;
    }
    if (e.type == SDL_MOUSEMOTION) {
        if (barDrag_ >= 0) {
            if (e.motion.state & SDL_BUTTON_LMASK) setBar(barDrag_, e.motion.x);
            else barDrag_ = -1;
            return Result::None;
        }
        if (stroking_ && (strokeTool_ == Tool::Pencil || strokeTool_ == Tool::Eraser)) {
            if (!(e.motion.state & (SDL_BUTTON_LMASK | SDL_BUTTON_RMASK))) { endStroke(); return Result::None; }
            int x = 0, y = 0;
            if (pixelAt(e.motion.x, e.motion.y, x, y)) {
                cursorX_ = x;
                cursorY_ = y;
                paintAt(x, y);
            }
        }
        return Result::None;
    }
    if (e.type == SDL_MOUSEBUTTONUP) {
        barDrag_ = -1;
        endStroke();
        return Result::None;
    }
    if (e.type == SDL_KEYUP) {
        const SDL_Keycode key = e.key.keysym.sym;
        if (key == SDLK_SPACE || key == SDLK_LSHIFT || key == SDLK_RSHIFT) endStroke();
        return Result::None;
    }
    if (e.type != SDL_KEYDOWN) return Result::None;

    const SDL_Keycode key = e.key.keysym.sym;
    const bool ctrl = (SDL_GetModState() & KMOD_CTRL) != 0, shift = (SDL_GetModState() & KMOD_SHIFT) != 0;
    switch (key) {
        case SDLK_ESCAPE: endStroke(); return Result::Cancel;
        case SDLK_RETURN: case SDLK_KP_ENTER: endStroke(); return Result::Save;
        case SDLK_s:
            if (ctrl) { endStroke(); return Result::Save; }
            return Result::None;
        case SDLK_TAB: endStroke(); focusRgba_ = !focusRgba_; return Result::None;
        case SDLK_1: case SDLK_2: case SDLK_3: case SDLK_4: tool_ = static_cast<Tool>(key - SDLK_1); return Result::None;
        case SDLK_LEFTBRACKET: case SDLK_RIGHTBRACKET: {
            int idx = -1;
            for (int i = 0; i < 16; ++i)
                if (pixelart::kPalette[i] == colour_) idx = i;
            const int step = key == SDLK_RIGHTBRACKET ? 1 : -1;
            colour_ = pixelart::kPalette[idx < 0 ? (step > 0 ? 0 : 15) : (idx + step + 16) % 16];
            return Result::None;
        }
        case SDLK_z:
            if (ctrl) { if (shift) redo(); else undo(); }
            return Result::None;
        case SDLK_y:
            if (ctrl) redo();
            return Result::None;
        case SDLK_h: if (!ctrl) flipH(); return Result::None;
        case SDLK_v: if (!ctrl) flipV(); return Result::None;
        case SDLK_BACKSPACE: case SDLK_DELETE: clearAll(); return Result::None;
        case SDLK_UP: case SDLK_DOWN: case SDLK_LEFT: case SDLK_RIGHT: {
            const int dx = key == SDLK_LEFT ? -1 : key == SDLK_RIGHT ? 1 : 0;
            const int dy = key == SDLK_UP ? -1 : key == SDLK_DOWN ? 1 : 0;
            if (focusRgba_) {
                if (dy) rgbaFocus_ = (rgbaFocus_ + dy + 4) % 4;
                else colour_ = pixelart::withChannel(colour_, rgbaFocus_, pixelart::channel(colour_, rgbaFocus_) + dx * (shift ? 16 : 1));
                return Result::None;
            }
            if (shift && !stroking_) {
                beginStroke(tool_ == Tool::Eraser ? Tool::Eraser : Tool::Pencil);
                paintAt(cursorX_, cursorY_);
            } else if (!shift) {
                endStroke();
            }
            cursorX_ = std::clamp(cursorX_ + dx, 0, std::max(0, bmp_.w - 1));
            cursorY_ = std::clamp(cursorY_ + dy, 0, std::max(0, bmp_.h - 1));
            if (shift) paintAt(cursorX_, cursorY_);
            return Result::None;
        }
        case SDLK_SPACE:
            if (!e.key.repeat && !focusRgba_) {
                beginStroke(tool_);
                paintAt(cursorX_, cursorY_);
            }
            return Result::None;
        default: return Result::None;
    }
}

// ---------------------------------------------------------------- drawing

void PixelArtEditor::drawSizing(SDL_Renderer* r, const UiSkin& skin) const {
    const UiRect win{90, 36, 236, 170};
    edlook::window(r, skin, win, "New pixel art");
    const char* names[2] = {"Width", "Height"};
    const int values[2] = {sizeW_, sizeH_};
    for (int row = 0; row < 2; ++row) {
        const int y = 80 + row * 22;
        if (row == sizeFocus_) fillBox(r, {108, y - 4, 200, 16}, edlook::cur().hover);
        skin.text(r, names[row], 114, y, row == sizeFocus_ ? edlook::focus() : edlook::text(), BitmapFont::Align::Left, false);
        skin.text(r, std::to_string(values[row]), 200, y, edlook::text(), BitmapFont::Align::Center, false);
        drawButton(r, skin, {222, y - 3, 16, 14}, "<", false);
        drawButton(r, skin, {242, y - 3, 16, 14}, ">", false);
    }
    drawButton(r, skin, {150, 130, 116, 16}, "Create", true);
    skin.text(r, "Up/Down row  Left/Right size  Enter create  Esc cancel", 208, 160, edlook::textDim(),
              BitmapFont::Align::Center, false);
}

void PixelArtEditor::draw(SDL_Renderer* r, const UiSkin& skin) const {
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    if (sizing_) {
        drawSizing(r, skin);
        return;
    }
    edlook::window(r, skin, {2, 2, 412, 236}, id_.empty() ? std::string("Pixel art") : "Pixel art: " + id_);

    const UiRect cr = canvasRect();
    const UiRect pr = pictureRect();
    const int z = zoom();
    fillBox(r, cr, edlook::cur().bg);
    for (int y = 0; y < bmp_.h; ++y)
        for (int x = 0; x < bmp_.w; ++x)
            drawCell(r, {pr.x + x * z, pr.y + y * z, z, z}, bmp_.get(x, y), x, y);
    if (z >= 4) {
        for (int x = 0; x <= bmp_.w; ++x) SDL_SetRenderDrawColor(r, 0, 0, 0, 0x50), SDL_RenderDrawLine(r, pr.x + x * z, pr.y, pr.x + x * z, pr.y + pr.h);
        for (int y = 0; y <= bmp_.h; ++y) SDL_SetRenderDrawColor(r, 0, 0, 0, 0x50), SDL_RenderDrawLine(r, pr.x, pr.y + y * z, pr.x + pr.w, pr.y + y * z);
    }
    frameBox(r, pr, 0xE0, 0xE0, 0xE0);
    if (!focusRgba_) frameBox(r, {pr.x + cursorX_ * z, pr.y + cursorY_ * z, z, z}, 0xFF, 0xD8, 0x00);
    frameBox(r, cr, 0x60, 0x60, 0x80);

    for (int i = 0; i < 4; ++i) drawButton(r, skin, toolRect(i), kToolNames[i], tool_ == static_cast<Tool>(i));
    for (int i = 0; i < 16; ++i) {
        const UiRect s = swatchRect(i);
        fillBox(r, s, static_cast<uint8_t>(pixelart::channel(pixelart::kPalette[i], 0)), static_cast<uint8_t>(pixelart::channel(pixelart::kPalette[i], 1)),
                static_cast<uint8_t>(pixelart::channel(pixelart::kPalette[i], 2)));
        if (pixelart::kPalette[i] == colour_) frameBox(r, s, 0xFF, 0xFF, 0xFF);
        else frameBox(r, s, 0x40, 0x40, 0x50);
    }
    const UiRect preview{272, 78, 40, 20};
    drawCell(r, preview, colour_, 0, 0);
    frameBox(r, preview, 0xA0, 0xA0, 0xB8);
    char hex[16];
    std::snprintf(hex, sizeof hex, "#%08X", static_cast<unsigned>(colour_));
    skin.text(r, hex, 318, 82, edlook::text(), BitmapFont::Align::Left, false);

    static constexpr uint8_t kBarColour[4][3] = {{0xE0, 0x40, 0x40}, {0x40, 0xD0, 0x40}, {0x50, 0x80, 0xFF}, {0xE0, 0xE0, 0xE0}};
    for (int ch = 0; ch < 4; ++ch) {
        const UiRect b = barRect(ch);
        const int v = pixelart::channel(colour_, ch);
        skin.text(r, std::string(1, kBarNames[ch]), 272, b.y - 1, ch == rgbaFocus_ && focusRgba_ ? edlook::focus() : edlook::text(),
                  BitmapFont::Align::Left, false);
        fillBox(r, b, edlook::cur().bg);
        fillBox(r, {b.x, b.y, b.w * v / 255, b.h}, kBarColour[ch][0], kBarColour[ch][1], kBarColour[ch][2]);
        if (ch == rgbaFocus_ && focusRgba_) frameBox(r, {b.x - 1, b.y - 1, b.w + 2, b.h + 2}, 0xFF, 0xD8, 0x00);
        skin.text(r, std::to_string(v), 386, b.y - 1, edlook::text(), BitmapFont::Align::Left, false);
    }

    drawButton(r, skin, buttonRect(Btn::Undo), "Undo", false);
    drawButton(r, skin, buttonRect(Btn::Redo), "Redo", false);
    drawButton(r, skin, buttonRect(Btn::FlipH), "Flip H", false);
    drawButton(r, skin, buttonRect(Btn::FlipV), "Flip V", false);
    drawButton(r, skin, buttonRect(Btn::Clear), "Clear", false);
    drawButton(r, skin, buttonRect(Btn::Save), "Save", true);
    drawButton(r, skin, buttonRect(Btn::Cancel), "Cancel", false);

    skin.text(r, focusRgba_ ? "Up/Down channel  Left/Right value  Tab canvas"
                            : "Arrows/Space paint  Tab colour  Enter save  Esc cancel",
              208, 226, edlook::textDim(), BitmapFont::Align::Center, false);
}

}  // namespace mvr
