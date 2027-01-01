#include "game/editor/PixelArtEditor.h"
#ifdef _WIN32
#include "game/editor/PaintImage.h"
#include "engine/platform/FileDialog.h"
#endif
#include "engine/platform/GamePad.h"
#include "game/editor/EditorLook.h"
#include <vector>
#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <utility>
#include "engine/assets/Codec.h"
#include "engine/platform/Screen.h"
#include "engine/ui/Anim.h"
#include "engine/ui/Kit.h"

namespace mvr {

namespace pixelart {

const Colour kPalette[kPaletteSize] = {
    rgba(0x1f, 0x1f, 0x1f), rgba(0xff, 0xff, 0xff), rgba(0x80, 0x80, 0x80), rgba(0xc0, 0xc0, 0xc0),
    rgba(0x80, 0x00, 0x00), rgba(0xe0, 0x20, 0x20), rgba(0xff, 0x80, 0x00), rgba(0xff, 0xd8, 0x00),
    rgba(0x00, 0x60, 0x00), rgba(0x20, 0xc0, 0x20), rgba(0x20, 0xe0, 0xe0), rgba(0x00, 0x00, 0x80),
    rgba(0x20, 0x60, 0xff), rgba(0x80, 0x20, 0xc0), rgba(0xff, 0x80, 0xc0), rgba(0x8b, 0x5a, 0x2b),
    0x10142bff, 0x323959ff, 0x666e91ff, 0xa8b5d6ff, 0x551f42ff, 0xc94467ff, 0xf98064ff, 0xffdaacff,
    0x143f44ff, 0x158567ff, 0x85e68bff, 0xe6fa99ff, 0x2355a1ff, 0x41bcedff, 0xb3efffff, 0xc392ffff,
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

// The file stores rows bottom-up (OpenGL / DIB order, as every shipped level and game/objects/PixelArt.cpp read it);
// the editor's Bitmap is top-down. Swapping the rows is its own inverse, so encode and decode share it.
static void swapRows(std::vector<uint8_t>& px, int w, int h) {
    const size_t rowBytes = static_cast<size_t>(w) * 4;
    for (int y = 0; y < h / 2; ++y)
        std::swap_ranges(px.begin() + static_cast<std::ptrdiff_t>(y * rowBytes),
                         px.begin() + static_cast<std::ptrdiff_t>((y + 1) * rowBytes),
                         px.begin() + static_cast<std::ptrdiff_t>((h - 1 - y) * rowBytes));
}

std::string encode(const Bitmap& b) {
    std::vector<uint8_t> rows = b.px;
    swapRows(rows, b.w, b.h);
    return codec::base64Encode(codec::zlibDeflate(rows));
}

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
    swapRows(b.px, width, height);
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

// The painter's width in UI units: 416 (the menu area), 400 (the 3DS top screen) or 320 (its bottom screen). The right
// column hugs the right edge and the canvas takes what is left, so nothing is clipped on the 3DS (design pass, 3DS fit).
int g_layoutW = 416;
int colX() { return g_layoutW - 144; }  // 272 at 416
#ifdef _WIN32
UiRect imageButton(bool save) { return {colX() + (save ? 90 : 45), 180, 42, 12}; }
#endif
UiRect canvasBox() { return {10, 24, colX() - 22, 196}; }
constexpr int kMaxZoom = 12;

void fillBox(SDL_Renderer* r, UiRect rc, uint8_t cr, uint8_t cg, uint8_t cb, uint8_t a = 255) {
    SDL_SetRenderDrawColor(r, cr, cg, cb, a);
    const SDL_Rect s{rc.x, rc.y, rc.w, rc.h};
    SDL_RenderFillRect(r, &s);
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

constexpr int kToolCount = static_cast<int>(PixelArtEditor::Tool::Count);
constexpr const char* kToolNames[kToolCount] = {"Pen", "Erase", "Fill", "Pick", "Line", "Box"};
constexpr const char* kBarNames = "RGBA";

}  // namespace

UiRect PixelArtEditor::buttonRect(Btn b) {
    switch (b) {
        // Under the R G B A sliders (which end at y 144): they used to share y 121-157 with these (design pass polish).
        case Btn::Undo: return {colX(), 150, 64, 12};
        case Btn::Redo: return {colX() + 68, 150, 64, 12};
        case Btn::FlipH: return {colX(), 165, 42, 12};
        case Btn::FlipV: return {colX() + 45, 165, 42, 12};
        case Btn::Rotate: return {colX() + 90, 165, 42, 12};
        case Btn::Clear: return {colX(), 180, 42, 12};
        case Btn::Save: return {colX(), 200, 64, 12};
        case Btn::Cancel: return {colX() + 68, 200, 64, 12};
    }
    return {};
}

UiRect PixelArtEditor::toolRect(int i) { return {colX() + i * 22, 24, 21, 12}; }
UiRect PixelArtEditor::swatchRect(int i) { return {colX() + (i % 8) * 16, 40 + (i / 8) * 9, 15, 8}; }
UiRect PixelArtEditor::barRect(int ch) { return {colX() + 12, 104 + ch * 11, 96, 7}; }
void PixelArtEditor::setLayoutWidth(int w) { g_layoutW = std::clamp(w, 300, 416); }
int PixelArtEditor::layoutWidth() { return g_layoutW; }

bool PixelArtEditor::layoutClean() {
    auto hit = [](const UiRect& a, const UiRect& b) { return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h; };
    std::vector<UiRect> parts;
    for (int i = 0; i < kToolCount; ++i) parts.push_back(toolRect(i));
    for (int i = 0; i < pixelart::kPaletteSize; ++i) parts.push_back(swatchRect(i));
    parts.push_back({colX(), 78, 40, 20});  // the current colour (draw())
    for (int ch = 0; ch < 4; ++ch) parts.push_back({colX(), barRect(ch).y - 2, 130, barRect(ch).h + 4});  // label, track, value
    parts.push_back(canvasBox());
    for (const UiRect& p : parts)  // inside the window (2 .. layout width - 2)
        if (p.x < 2 || p.x + p.w > g_layoutW - 2) return false;
    for (int b = 0; b <= static_cast<int>(Btn::Cancel); ++b) parts.push_back(buttonRect(static_cast<Btn>(b)));
#ifdef _WIN32
    parts.push_back(imageButton(false));
    parts.push_back(imageButton(true));
#endif
    for (size_t i = 0; i < parts.size(); ++i)
        for (size_t j = i + 1; j < parts.size(); ++j)
            if (hit(parts[i], parts[j])) return false;
    return true;
}
UiRect PixelArtEditor::canvasRect() const { return canvasBox(); }

int PixelArtEditor::zoom() const {
    const int z = std::min(canvasBox().w / std::max(1, bmp_.w), canvasBox().h / std::max(1, bmp_.h));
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
        case Tool::Line:
        case Tool::Box:
            // Keep the anchor fixed and discard only the previous drag preview.
            if (lastX_ < 0) { lastX_ = x; lastY_ = y; }
            bmp_ = before_;
            if (strokeTool_ == Tool::Line) {
                pixelart::stroke(bmp_, lastX_, lastY_, x, y, colour_);
            } else {
                pixelart::stroke(bmp_, lastX_, lastY_, x, lastY_, colour_);
                pixelart::stroke(bmp_, lastX_, y, x, y, colour_);
                pixelart::stroke(bmp_, lastX_, lastY_, lastX_, y, colour_);
                pixelart::stroke(bmp_, x, lastY_, x, y, colour_);
            }
            break;
        case Tool::Count: break;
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

void PixelArtEditor::rotateClockwise() {
    endStroke();
    pixelart::Bitmap before = std::move(bmp_);
    bmp_ = pixelart::Bitmap(before.h, before.w);
    for (int y=0; y<before.h; ++y)
        for (int x=0; x<before.w; ++x)
            bmp_.set(before.h-1-y, x, before.get(x,y));
    const int x = cursorX_;
    cursorX_ = before.h-1-cursorY_;
    cursorY_ = x;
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
    cursorX_ = std::min(cursorX_, bmp_.w-1);
    cursorY_ = std::min(cursorY_, bmp_.h-1);
    undo_.pop_back();
}

void PixelArtEditor::redo() {
    endStroke();
    if (redo_.empty()) return;
    undo_.push_back(bmp_);
    bmp_ = redo_.back();
    cursorX_ = std::min(cursorX_, bmp_.w-1);
    cursorY_ = std::min(cursorY_, bmp_.h-1);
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
        case Btn::Rotate: rotateClockwise(); break;
        case Btn::Clear: clearAll(); break;
        case Btn::Save: return Result::Save;
        case Btn::Cancel: return Result::Cancel;
    }
    return Result::None;
}

// ---------------------------------------------------------------- events

PixelArtEditor::SizingLayout PixelArtEditor::sizingLayout() {
    SizingLayout l;
    constexpr int uw = 416, uh = 240;  // the painter's area (events come in these units)
    const int w = 180, h = 104;
    l.headH = 18;
    l.win = {(uw - w) / 2, (uh - h) / 2, w, h};
    for (int row = 0; row < 2; ++row) {
        l.row[row] = {l.win.x + 8, l.win.y + l.headH + 6 + row * 20, w - 16, 18};
        l.plus[row] = {l.row[row].x + l.row[row].w - 17, l.row[row].y + 2, 14, 14};
        l.minus[row] = {l.plus[row].x - 46, l.row[row].y + 2, 14, 14};
    }
    l.create = {l.win.x + w - 8 - 54, l.win.y + h - 8 - 16, 54, 16};
    l.cancel = {l.create.x - 4 - 54, l.create.y, 54, 16};
    return l;
}

PixelArtEditor::Result PixelArtEditor::handleSizingEvent(const SDL_Event& e) {
    if (e.type == SDL_MOUSEMOTION) {
        sizeHoverX_ = e.motion.x;
        sizeHoverY_ = e.motion.y;
        return Result::None;
    }
    if (e.type == SDL_MOUSEWHEEL) {  // the wheel steps the focused size
        if (e.wheel.y != 0) sizeStep(sizeFocus_, e.wheel.y > 0 ? 1 : -1);
        return Result::None;
    }
    if (e.type == SDL_MOUSEBUTTONDOWN) {  // mouse, and touch (SDL turns taps into mouse events)
        const int mx = e.button.x, my = e.button.y;
        const SizingLayout l = sizingLayout();
        for (int row = 0; row < 2; ++row) {
            if (l.row[row].contains(mx, my)) {
                sizeFocus_ = row;
                if (l.minus[row].contains(mx, my)) sizeStep(row, -1);
                else if (l.plus[row].contains(mx, my)) sizeStep(row, 1);
                return Result::None;
            }
        }
        if (l.create.contains(mx, my)) setSize(sizeW_, sizeH_);
        else if (l.cancel.contains(mx, my)) return Result::Cancel;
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
    if (e.type == SDL_MOUSEMOTION) { sizeHoverX_ = e.motion.x; sizeHoverY_ = e.motion.y; }  // hover looks
    if (sizing_) return handleSizingEvent(e);

    if (e.type == SDL_MOUSEBUTTONDOWN) {
        const int mx = e.button.x, my = e.button.y;
        for (int i = 0; i < kToolCount; ++i)
            if (toolRect(i).contains(mx, my)) { tool_ = static_cast<Tool>(i); return Result::None; }
        for (int i = 0; i < pixelart::kPaletteSize; ++i)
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
#ifdef _WIN32
        if (imageButton(false).contains(mx, my) || imageButton(true).contains(mx, my)) {
            endStroke();
            if (imageButton(false).contains(mx, my)) {
                static constexpr char filter[] = "Pictures (PNG, JPG, BMP)\0*.png;*.jpg;*.jpeg;*.bmp\0";
                const auto path = openFileDialog("Import picture", std::string(filter, sizeof filter));
                if (path.empty()) return Result::None;
                if (auto picture = pixelart::importPicture(path, bmp_.w, bmp_.h)) {
                    auto before = std::move(bmp_);
                    bmp_ = std::move(*picture);
                    record(before);
                } else SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Import picture", "Could not read this picture. Try a PNG.", nullptr);
            } else {
                static constexpr char filter[] = "PNG image\0*.png\0";
                const auto path = saveFileDialog("Export picture", std::string(filter, sizeof filter), "Artwork.png", "", ".png");
                if (!path.empty() && !pixelart::exportPicture(path, bmp_))
                    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Export picture", "Could not save the PNG. Try another folder.", nullptr);
            }
            return Result::None;
        }
#endif
        for (int b = 0; b <= static_cast<int>(Btn::Cancel); ++b)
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
        if (stroking_ && strokeTool_ != Tool::Fill && strokeTool_ != Tool::Pick) {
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
        case SDLK_1: case SDLK_2: case SDLK_3: case SDLK_4: case SDLK_5: case SDLK_6: tool_ = static_cast<Tool>(key - SDLK_1); return Result::None;
        case SDLK_LEFTBRACKET: case SDLK_RIGHTBRACKET: {
            int idx = -1;
            for (int i = 0; i < pixelart::kPaletteSize; ++i)
                if (pixelart::kPalette[i] == colour_) idx = i;
            const int step = key == SDLK_RIGHTBRACKET ? 1 : -1;
            colour_ = pixelart::kPalette[idx < 0 ? (step > 0 ? 0 : pixelart::kPaletteSize-1) : (idx + step + pixelart::kPaletteSize) % pixelart::kPaletteSize];
            return Result::None;
        }
        case SDLK_z:
            if (ctrl) { if (shift) redo(); else undo(); }
            return Result::None;
        case SDLK_y:
            if (ctrl) redo();
            return Result::None;
        case SDLK_r: if (!ctrl) rotateClockwise(); return Result::None;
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
                beginStroke(tool_ == Tool::Pick || tool_ == Tool::Fill ? Tool::Pencil : tool_);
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

PixelArtEditor::Result PixelArtEditor::pad(int b, bool down) {
    using namespace PadButton;
    auto key = [&](SDL_Keycode k, bool d, int mod) {  // the painter's own keys, with the modifier it reads
        SDL_Event e{};
        e.type = d ? SDL_KEYDOWN : SDL_KEYUP;
        e.key.state = d ? SDL_PRESSED : SDL_RELEASED;
        e.key.keysym.sym = k;
        e.key.keysym.mod = static_cast<Uint16>(mod);
        const SDL_Keymod old = SDL_GetModState();
        SDL_SetModState(static_cast<SDL_Keymod>(mod));
        const Result r = handleEvent(e);
        SDL_SetModState(old);
        return r;
    };
    auto arrow = [](int btn) -> SDL_Keycode {
        return btn == DpadLeft ? SDLK_LEFT : btn == DpadRight ? SDLK_RIGHT : btn == DpadUp ? SDLK_UP : btn == DpadDown ? SDLK_DOWN : SDLK_UNKNOWN;
    };
    if (sizing_) {
        if (!down) return Result::None;
        if (SDL_Keycode k = arrow(b); k != SDLK_UNKNOWN) return key(k, true, 0);
        if (b == A || b == Start) return key(SDLK_RETURN, true, 0);
        if (b == B || b == Back) return key(SDLK_ESCAPE, true, 0);
        return Result::None;
    }
    if (b == A) {  // hold to paint (Space)
        padPaint_ = down;
        return key(SDLK_SPACE, down, 0);
    }
    if (!down) return Result::None;
    if (SDL_Keycode k = arrow(b); k != SDLK_UNKNOWN) return key(k, true, padPaint_ && !focusRgba_ ? KMOD_SHIFT : 0);
    switch (b) {
        case X: endStroke(); tool_ = static_cast<Tool>((static_cast<int>(tool_) + 1) % kToolCount); return Result::None;
        case Y: return key(SDLK_TAB, true, 0);
        case LeftShoulder: return key(SDLK_LEFTBRACKET, true, 0);
        case RightShoulder: return key(SDLK_RIGHTBRACKET, true, 0);
        case B: return key(SDLK_z, true, KMOD_CTRL);  // undo
        case LeftTrigger: return key(SDLK_h, true, 0);
        case RightTrigger: return key(SDLK_v, true, 0);
        case Start: padPaint_ = false; return key(SDLK_RETURN, true, 0);
        case Back: padPaint_ = false; return key(SDLK_ESCAPE, true, 0);
        default: return Result::None;
    }
}

// ---------------------------------------------------------------- drawing

void PixelArtEditor::drawSizing(SDL_Renderer* r, const UiSkin& skin) const {
    // Kit look (docs/modals.md; Anthony: "fix these menus too"): a centred window over a scrim, Phosphor icons, focus
    // ring on the focused row, Cancel / Create buttons; every rect comes from sizingLayout() (shared with the clicks).
    (void)skin;  // draw() started the kit canvas
    const kit::Look& K = kit::look();
    SizingLayout l = sizingLayout();
    for (UiRect* u : {&l.win, &l.row[0], &l.row[1], &l.minus[0], &l.minus[1], &l.plus[0], &l.plus[1], &l.cancel, &l.create}) {
        u->x += originX_;
        u->y += originY_;
    }
    const int ox = originX_, oy = originY_;
    auto F = [](const UiRect& u) { return kit::FRect{static_cast<float>(u.x), static_cast<float>(u.y), static_cast<float>(u.w), static_cast<float>(u.h)}; };
    auto hot = [&](const UiRect& u) { return u.contains(sizeHoverX_ + ox, sizeHoverY_ + oy); };
    const bool held = (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_LMASK) != 0;
    constexpr float kTxt = 6.0f, kTiny = 5.0f;
    kit::scrim(r, 0.45f);
    kit::window(r, F(l.win));
    kit::headerStrip(r, {F(l.win).x, F(l.win).y, F(l.win).w, static_cast<float>(l.headH)});
    kit::icon(r, kit::Icon::Picture, l.win.x + 10.0f, l.win.y + l.headH / 2.0f, 8, K.accent, true);
    kit::textMid(r, "New pixel art", l.win.x + 18.0f, static_cast<float>(l.win.y), static_cast<float>(l.headH), 7, K.text, kit::Align::Left, kit::Weight::Bold);
    const char* names[2] = {"Width", "Height"};
    const int values[2] = {sizeW_, sizeH_};
    for (int row = 0; row < 2; ++row) {
        const kit::FRect rc = F(l.row[row]);
        kit::propRow(r, anim::id("pxsize.row", static_cast<uint32_t>(row) + 1), rc, {hot(l.row[row]), false, row == sizeFocus_, false});
        kit::textMid(r, names[row], rc.x + 6, rc.y, rc.h, kTxt, row == sizeFocus_ ? K.textBright : K.text, kit::Align::Left, kit::Weight::Bold);
        const kit::FRect mi = F(l.minus[row]), pl = F(l.plus[row]);
        kit::iconButton(r, anim::id("pxsize.minus", static_cast<uint32_t>(row) + 1), mi, kit::Icon::Minus, {hot(l.minus[row]), hot(l.minus[row]) && held, false, false});
        kit::textMid(r, std::to_string(values[row]) + " px", (mi.r() + pl.x) / 2, rc.y, rc.h, kTxt, K.text, kit::Align::Center, kit::Weight::Bold);
        kit::iconButton(r, anim::id("pxsize.plus", static_cast<uint32_t>(row) + 1), pl, kit::Icon::Plus, {hot(l.plus[row]), hot(l.plus[row]) && held, false, false});
    }
    kit::button(r, anim::id("pxsize.cancel"), F(l.cancel), "Cancel", false, {hot(l.cancel), hot(l.cancel) && held, false, false}, kit::Icon::Close, kTxt);
    kit::button(r, anim::id("pxsize.create"), F(l.create), "Create", true, {hot(l.create), hot(l.create) && held, false, false}, kit::Icon::Check, kTxt);
    // Keys, kept inside the window: shortened with "..." if the window is narrow.
    const float hx = l.win.x + 8.0f, hw = static_cast<float>(l.cancel.x - l.win.x - 12);
    kit::textMid(r, kit::fit(Prompt::fmt("{MOVE}: row / size   {OK} create"), kTiny, hw), hx, static_cast<float>(l.cancel.y), static_cast<float>(l.cancel.h), kTiny, K.textDim, kit::Align::Left);
}

void PixelArtEditor::draw(SDL_Renderer* r, const UiSkin& skin) const {
    // One modern painter for every pixel-art picture in the game (Anthony: "all the editors should be the same for painting
    // pixel art ... modernized and nice and easy to see"): the editor's Pixel art, the enemy template picture and the
    // avatar all draw here. Kit look over the same rects the clicks use (so input is unchanged), offset by the origin.
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    kit::loadFonts(r);
    kit::setPixelFont(&skin);
    SDL_Rect area;  // laid out in the menu area (clicks are too): kit::beginScaled drops that viewport
    SDL_RenderGetViewport(r, &area);
    kit::beginScaled(r, static_cast<float>(screenLayout().uiScale));
    SDL_RenderSetViewport(r, &area);
    if (sizing_) {
        drawSizing(r, skin);
        kit::end(r);
        return;
    }
    const kit::Look& K = kit::look();
    const int ox = originX_, oy = originY_;
    auto O = [&](UiRect u) { u.x += ox; u.y += oy; return u; };
    auto F = [&](const UiRect& u) { return kit::FRect{static_cast<float>(u.x + ox), static_cast<float>(u.y + oy), static_cast<float>(u.w), static_cast<float>(u.h)}; };
    auto hot = [&](const UiRect& u) { return u.contains(sizeHoverX_, sizeHoverY_); };
    const bool held = (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_LMASK) != 0;
    constexpr float kTxt = 5.5f, kTiny = 5.0f;
    auto argbOf = [](pixelart::Colour c) {
        return kit::argb((static_cast<uint32_t>(pixelart::channel(c, 0)) << 16) | (static_cast<uint32_t>(pixelart::channel(c, 1)) << 8) |
                         static_cast<uint32_t>(pixelart::channel(c, 2)));
    };

    // Window + header strip (Pencil icon, the picture's name).
    const kit::FRect win = F({2, 2, g_layoutW - 4, 236});
    kit::scrim(r, 0.35f);
    kit::window(r, win);
    kit::headerStrip(r, {win.x, win.y, win.w, 16});
    kit::icon(r, kit::Icon::Pencil, win.x + 9, win.y + 8, 8, K.accent, true);
    kit::textMid(r, id_.empty() ? std::string("Pixel art") : "Pixel art: " + id_, win.x + 17, win.y, 16, 7, K.text, kit::Align::Left, kit::Weight::Bold);
    char size[32];
    std::snprintf(size, sizeof size, "%d x %d px", bmp_.w, bmp_.h);
    // Pixel mode (3DS): the tools are icons only, so the header names the current tool.
    const bool pixelUi = kit::canvas().pixel;
    kit::textMid(r, std::string(kToolNames[static_cast<int>(tool_)]) + "   " + size, win.r() - 6, win.y, 16, kTiny,
                 pixelUi ? K.text : K.textDim, kit::Align::Right);

    // Canvas: a dark well, the picture (a check shows through transparent pixels only), the cursor in the accent.
    const UiRect cr = O(canvasRect());
    const UiRect pr = O(pictureRect());
    const int z = zoom();
    kit::roundFill(r, F(canvasRect()), kit::rCard, K.bg);
    for (int y = 0; y < bmp_.h; ++y)
        for (int x = 0; x < bmp_.w; ++x) drawCell(r, {pr.x + x * z, pr.y + y * z, z, z}, bmp_.get(x, y), x, y);
    // No grid lines between the pixels (Anthony, 2026-12-01: they made it look like an LCD): the picture shows as solid
    // pixels; the accent cursor box shows where you paint.
    kit::roundFrame(r, {static_cast<float>(pr.x), static_cast<float>(pr.y), static_cast<float>(pr.w), static_cast<float>(pr.h)}, 0, 0.5f, K.rim, 0.5f);
    if (!focusRgba_)
        kit::roundFrame(r, {static_cast<float>(pr.x + cursorX_ * z), static_cast<float>(pr.y + cursorY_ * z), static_cast<float>(z), static_cast<float>(z)},
                        0, 1.0f, K.accent, 0.5f);
    (void)cr;

    // Tools: icon buttons with their names; the active tool is accent-filled.
    static constexpr kit::Icon kToolIcons[kToolCount] = {kit::Icon::Pencil, kit::Icon::Eraser, kit::Icon::Bucket, kit::Icon::Eyedropper, kit::Icon::PathLine, kit::Icon::Bounds};
    for (int i = 0; i < kToolCount; ++i) {
        const UiRect t = toolRect(i);
        kit::button(r, anim::id("px.tool", static_cast<uint32_t>(i) + 1), F(t), "", tool_ == static_cast<Tool>(i),
                    {hot(t), hot(t) && held, false, false}, kToolIcons[i], kTiny);
    }
    // Palette: rounded swatches; the current colour gets the focus ring.
    for (int i = 0; i < pixelart::kPaletteSize; ++i) {
        const UiRect s = swatchRect(i);
        const kit::FRect fs = F(s);
        kit::roundFill(r, fs, kit::rSmall, argbOf(pixelart::kPalette[i]));
        kit::roundFrame(r, fs, kit::rSmall, 0.5f, K.border);
        if (pixelart::kPalette[i] == colour_) kit::roundFrame(r, fs, kit::rSmall, 1.0f, K.textBright);  // the current colour: a white frame
        else if (hot(s)) kit::roundFrame(r, fs, kit::rSmall, 0.75f, K.textSoft);
    }
    // The current colour and its hex code.
    const UiRect preview{colX(), 78, 40, 20};
    drawCell(r, O(preview), colour_, 0, 0);
    kit::roundFrame(r, F(preview), 0, 0.5f, K.rim, 0.5f);
    char hex[16];
    std::snprintf(hex, sizeof hex, "#%08X", static_cast<unsigned>(colour_));
    kit::textMid(r, hex, static_cast<float>(colX() + 46 + ox), static_cast<float>(78 + oy), 20, kTxt, K.text, kit::Align::Left, kit::Weight::Bold);

    // R G B A sliders: a track, the channel's colour fill, the value; the keyboard-focused one gets the ring.
    static constexpr uint32_t kBarRgb[4] = {0xE04848, 0x48D048, 0x5080FF, 0xE0E0E0};
    for (int ch = 0; ch < 4; ++ch) {
        const UiRect b = barRect(ch);
        const kit::FRect fb = F(b);
        const int v = pixelart::channel(colour_, ch);
        const bool f = ch == rgbaFocus_ && focusRgba_;
        kit::textMid(r, std::string(1, kBarNames[ch]), static_cast<float>(colX() + ox), fb.y - 2, fb.h + 4, kTxt, f ? K.accent : K.text, kit::Align::Left, kit::Weight::Bold);
        kit::roundFill(r, fb, fb.h / 2, K.bg);
        if (v > 0) kit::roundFill(r, {fb.x, fb.y, std::max(fb.h, fb.w * v / 255.0f), fb.h}, fb.h / 2, kit::argb(kBarRgb[ch]));
        kit::roundFrame(r, fb, fb.h / 2, 0.5f, K.border);
        if (f) kit::focusRing(r, fb, fb.h / 2);
        kit::textMid(r, std::to_string(v), static_cast<float>(colX() + 114 + ox), fb.y - 2, fb.h + 4, kTxt, K.text, kit::Align::Left);
    }

    // Commands.
#ifdef _WIN32
    for (bool save : {false, true}) {
        const auto b = imageButton(save);
        kit::button(r, anim::id(save ? "px.export" : "px.import"), F(b), save ? "Export" : "Import",
                    false, {hot(b), hot(b) && held, false, false}, kit::Icon::None, kTiny);
    }
#endif
    struct Cmd { Btn b; const char* label; kit::Icon icon; bool primary; bool on; };
    const Cmd cmds[] = {{Btn::Undo, "Undo", kit::Icon::Undo, false, canUndo()},     {Btn::Redo, "Redo", kit::Icon::Redo, false, canRedo()},
                        {Btn::FlipH, "Flip H", kit::Icon::ArrowsH, false, true},     {Btn::FlipV, "Flip V", kit::Icon::ArrowsV, false, true},
                        {Btn::Rotate, "Rotate", kit::Icon::None, false, true},
                        {Btn::Clear, "Clear", kit::Icon::Trash, false, true},        {Btn::Save, "Save", kit::Icon::Check, true, true},
                        {Btn::Cancel, "Cancel", kit::Icon::Close, false, true}};
    for (const Cmd& c : cmds) {
        const UiRect b = buttonRect(c.b);
        kit::button(r, anim::id("px.cmd", static_cast<uint32_t>(c.b) + 1), F(b), c.label, c.primary, {hot(b), hot(b) && held, false, !c.on},
                    c.icon, kTiny);
    }
    // Keys, kept inside the window.
    kit::textMid(r, kit::fit(focusRgba_ ? "Up / Down channel    Left / Right value    Tab canvas"
                                        : PadPrompts::active ? Prompt::move() + " + " + Prompt::label(Prompt::Confirm) + " paint   " + Prompt::label(Prompt::Alt) + " tool   " +
                                              Prompt::label(Prompt::Alt2) + " colour   " + Prompt::tabs() + " palette   " + Prompt::label(Prompt::Back) +
                                              " undo   " + Prompt::label(Prompt::Menu) + " save"
                                        : std::string("Space paint   R rotate   Tab colour   Enter save"), kTiny, win.w - 16),
                 win.cx(), win.b() - 14, 12, kTiny, K.textDim, kit::Align::Center);
    kit::end(r);
}

}  // namespace mvr
