// Editor costume picker for the Mystery shroom (game/player/Costume.h). Ours: the original MapEditor has no costume
// property; a set costume is stored the original's way, as item type 2801 + N (the game reads it: Demo FUN_0058d390 /
// 2019 Stage.c:2370 keep the type, the collect code gives costume type - 2801; confirmed), "Random" as 2800.
//
// Open: C with the Mystery shroom armed or the mouse on a block holding one, or click the armed Mystery shroom
// button again. A grid of every costume sheet in the data folders with a picture made at run time from the sheet's
// frame 0 (kept in memory only, a few new ones per frame), "Random" first. The mirrored copies (table index < 0:
// 6, 146, 150, 152) are left out (ours). Keys: arrows / PageUp / PageDown / Home / End, Enter picks, Esc cancels;
// mouse: click picks, wheel scrolls.
#include <SDL.h>
#include "engine/platform/Vfs.h"
#include <SDL_image.h>
#include <algorithm>
#include "engine/platform/Window.h"
#include "game/editor/Editor.h"
#include "game/editor/EditorLook.h"
#include "game/player/Costume.h"

namespace mvr {

namespace {
constexpr int T = 16;
constexpr int W = Window::kVirtualWidth, H = Window::kVirtualHeight;
const UiRect kPickRect{8, 4, W - 16, H - 8};
constexpr int kCell = 36, kCols = 10, kRows = 5, kGridTop = 18, kThumbsPerFrame = 6;
int gridX() { return kPickRect.x + (kPickRect.w - kCols * kCell) / 2; }
int gridY() { return kPickRect.y + kGridTop; }
void fillRect(SDL_Renderer* r, SDL_Rect rc, uint8_t cr, uint8_t cg, uint8_t cb, uint8_t a) {
    SDL_SetRenderDrawColor(r, cr, cg, cb, a);
    SDL_RenderFillRect(r, &rc);
}
void outline(SDL_Renderer* r, SDL_Rect rc, uint8_t cr, uint8_t cg, uint8_t cb, uint8_t a = 255) {
    SDL_SetRenderDrawColor(r, cr, cg, cb, a);
    SDL_RenderDrawRect(r, &rc);
}
}  // namespace

const PaletteEntry* editorEntry(int type) {
    if (const PaletteEntry* e = paletteEntry(type)) return e;
    const int n = costume::specificCostume(type);
    if (n < 0) return nullptr;
    static std::vector<PaletteEntry> made;
    static const PaletteEntry* mystery = paletteEntry(costume::kMysteryType);
    if (made.empty())
        for (int k = 0; k <= costume::kLastType - costume::kFirstSpecific; ++k)
            made.push_back({costume::kFirstSpecific + k, costume::name(k), mystery ? mystery->icon : 47});
    return &made[static_cast<size_t>(n)];
}

void Editor::openCostumePicker(int cellIndex) {
    if (costumeIds_.empty()) {
        costumeIds_.push_back(-1);  // Random
        for (int id : costume::available(viewer_.dataDirs())) {
            const auto& t = costume::table();
            if (id < static_cast<int>(t.size()) && t[static_cast<size_t>(id)].index < 0) continue;
            costumeIds_.push_back(id);
        }
        for (int id : costume::oursAvailable()) costumeIds_.push_back(id);  // ours: Paintra, Yumetaro
    }
    costumeCell_ = cellIndex;
    const int type = cellIndex >= 0 ? viewer_.itemAt(cellIndex % std::max(1, viewer_.level().widthTiles),
                                                     cellIndex / std::max(1, viewer_.level().widthTiles))
                                    : current_.type;
    const int now = costume::specificCostume(type);
    auto it = std::find(costumeIds_.begin(), costumeIds_.end(), now);
    costumeFocus_ = it == costumeIds_.end() ? 0 : static_cast<int>(it - costumeIds_.begin());
    costumeScroll_ = std::max(0, costumeFocus_ / kCols - kRows / 2);
    mode_ = Mode::Costume;
}

void Editor::applyCostume(int id) {
    const int type = costume::itemTypeFor(id);
    if (costumeCell_ >= 0) {
        const int w = std::max(1, viewer_.level().widthTiles);
        pushUndo();
        viewer_.setItemAt(costumeCell_ % w, costumeCell_ / w, type);
        dirty_ = true;
    } else if (const PaletteEntry* e = editorEntry(type)) {
        current_ = *e;
        tool_ = Tool::Draw;
    }
    toast(std::string("Mystery shroom: ") + (id < 0 ? "Random" : costume::name(id)));
    mode_ = Mode::Edit;
}

void Editor::handleCostumeEvent(const SDL_Event& e) {
    const int n = static_cast<int>(costumeIds_.size());
    const int maxScroll = std::max(0, (n + kCols - 1) / kCols - kRows);
    auto follow = [&] {
        costumeFocus_ = std::clamp(costumeFocus_, 0, std::max(0, n - 1));
        const int row = costumeFocus_ / kCols;
        if (row < costumeScroll_) costumeScroll_ = row;
        if (row >= costumeScroll_ + kRows) costumeScroll_ = row - kRows + 1;
        costumeScroll_ = std::clamp(costumeScroll_, 0, maxScroll);
    };
    if (e.type == SDL_MOUSEWHEEL) { costumeScroll_ = std::clamp(costumeScroll_ - e.wheel.y, 0, maxScroll); return; }
    if (e.type == SDL_MOUSEBUTTONDOWN) {
        if (!kPickRect.contains(e.button.x, e.button.y)) { mode_ = Mode::Edit; return; }
        const int cx = e.button.x - gridX(), cy = e.button.y - gridY();
        if (cx < 0 || cy < 0 || cx >= kCols * kCell || cy >= kRows * kCell) return;
        const int i = (costumeScroll_ + cy / kCell) * kCols + cx / kCell;
        if (i < n) applyCostume(costumeIds_[static_cast<size_t>(i)]);
        return;
    }
    if (e.type != SDL_KEYDOWN) return;
    switch (e.key.keysym.sym) {
        case SDLK_ESCAPE: case SDLK_x: mode_ = Mode::Edit; return;
        case SDLK_LEFT: --costumeFocus_; break;
        case SDLK_RIGHT: ++costumeFocus_; break;
        case SDLK_UP: costumeFocus_ -= kCols; break;
        case SDLK_DOWN: costumeFocus_ += kCols; break;
        case SDLK_PAGEUP: costumeFocus_ -= kCols * kRows; break;
        case SDLK_PAGEDOWN: costumeFocus_ += kCols * kRows; break;
        case SDLK_HOME: costumeFocus_ = 0; break;
        case SDLK_END: costumeFocus_ = n - 1; break;
        case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_z:
            if (costumeFocus_ >= 0 && costumeFocus_ < n) applyCostume(costumeIds_[static_cast<size_t>(costumeFocus_)]);
            return;
        default: return;
    }
    follow();
}

// Frame 0 of the costume's sheet, cut out once and kept as a texture (memory only).
SDL_Texture* Editor::costumeThumb(int id, bool make) {
    if (auto it = costumeThumbs_.find(id); it != costumeThumbs_.end()) return it->second.tex;
    if (!make) return nullptr;
    CostumeThumb th;
    costume::Sheet sheet;
    if (costume::load(viewer_.dataDirs(), id, sheet) && !sheet.sheet.frames.empty())
        if (SDL_Surface* png = vfs::loadSurface(sheet.sheet.image + ".png")) {
            const SpriteFrame& f = sheet.sheet.frames[0];
            if (SDL_Surface* cut = SDL_CreateRGBSurfaceWithFormat(0, std::max(1, f.w), std::max(1, f.h), 32, SDL_PIXELFORMAT_ARGB8888)) {
                SDL_Rect src{f.x, f.y, f.w, f.h};
                SDL_SetSurfaceBlendMode(png, SDL_BLENDMODE_NONE);
                SDL_BlitSurface(png, &src, cut, nullptr);
                th.tex = SDL_CreateTextureFromSurface(r_, cut);
                if (th.tex) SDL_SetTextureBlendMode(th.tex, SDL_BLENDMODE_BLEND);
                th.w = f.w;
                th.h = f.h;
                SDL_FreeSurface(cut);
            }
            SDL_FreeSurface(png);
        }
    costumeThumbs_[id] = th;
    return th.tex;
}

void Editor::drawCostumePicker() {
    const UiRect rc = kPickRect;
    const int n = static_cast<int>(costumeIds_.size());
    edlook::window(r_, skin_, rc, "Mystery shroom costume (" + std::to_string(n - 1) + ")");
    int made = 0;
    for (int row = 0; row < kRows; ++row)
        for (int col = 0; col < kCols; ++col) {
            const int i = (costumeScroll_ + row) * kCols + col;
            if (i >= n) break;
            const int id = costumeIds_[static_cast<size_t>(i)];
            const SDL_Rect cell{gridX() + col * kCell, gridY() + row * kCell, kCell - 2, kCell - 2};
            const bool focus = i == costumeFocus_;
            edlook::fill(r_, {cell.x, cell.y, cell.w, cell.h}, focus ? edlook::cur().hover : edlook::cur().bg, 0xD0);
            edlook::frame(r_, {cell.x, cell.y, cell.w, cell.h}, focus ? edlook::cur().focus : edlook::cur().border);
            if (id < 0) {
                skin_.text(r_, "?", cell.x + cell.w / 2, cell.y + 8, edlook::text(), BitmapFont::Align::Center);
                skin_.text(r_, "Rnd", cell.x + cell.w / 2, cell.y + 20, edlook::textDim(), BitmapFont::Align::Center, false);
                continue;
            }
            const bool cached = costumeThumbs_.count(id) > 0;
            SDL_Texture* tex = costumeThumb(id, !cached && made < kThumbsPerFrame);
            if (!cached && costumeThumbs_.count(id)) ++made;
            if (!tex) {
                skin_.text(r_, std::to_string(id), cell.x + cell.w / 2, cell.y + 12, edlook::textDim(), BitmapFont::Align::Center, false);
                continue;
            }
            const CostumeThumb& th = costumeThumbs_[id];
            const float s = std::min(1.0f, std::min(32.0f / std::max(1, th.w), 32.0f / std::max(1, th.h)));
            const int dw = std::max(1, static_cast<int>(th.w * s)), dh = std::max(1, static_cast<int>(th.h * s));
            const SDL_Rect dst{cell.x + (cell.w - dw) / 2, cell.y + cell.h - 1 - dh, dw, dh};  // feet on the cell floor
            SDL_RenderCopy(r_, tex, nullptr, &dst);
        }
    // Scroll position and the focused costume's name.
    const int rowsTotal = (n + kCols - 1) / kCols;
    if (rowsTotal > kRows) skin_.scrollbar(r_, {gridX() + kCols * kCell + 2, gridY(), 10, kRows * kCell}, costumeScroll_, kRows, rowsTotal);
    if (costumeFocus_ >= 0 && costumeFocus_ < n) {
        const int id = costumeIds_[static_cast<size_t>(costumeFocus_)];
        char num[16];
        std::snprintf(num, sizeof num, "#%03d  ", id);
        const std::string label = id < 0 ? std::string("Random (Mystery shroom)") : std::string(num) + costume::name(id);
        skin_.text(r_, label, rc.x + 10, gridY() + kRows * kCell + 4, edlook::text(), BitmapFont::Align::Left, false);
    }
    skin_.text(r_, "Enter = pick   Esc = cancel", rc.x + rc.w - 10, gridY() + kRows * kCell + 4, edlook::textDim(),
               BitmapFont::Align::Right, false);
}

void Editor::freeCostumeThumbs() {
    for (auto& [id, th] : costumeThumbs_) if (th.tex) SDL_DestroyTexture(th.tex);
    costumeThumbs_.clear();
}

}  // namespace mvr
