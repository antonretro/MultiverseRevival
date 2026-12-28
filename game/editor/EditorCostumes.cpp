// Editor costume picker for the Mystery shroom (game/player/Costume.h). Ours: the original MapEditor has no costume
// property; a set costume is stored the original's way, as item type 2801 + N (the game reads it: Demo FUN_0058d390 /
// 2019 Stage.c:2370 keep the type, the collect code gives costume type - 2801; confirmed), "Random" as 2800.
//
// Open: C with the Mystery shroom armed or the mouse on a block holding one, or click the armed Mystery shroom
// button again. A grid of every costume sheet in the data folders with a picture made at run time from the sheet's
// frame 0 (kept in memory only, a few new ones per frame), "Random" first. The mirrored copies (table index < 0:
// 6, 146, 150, 152) are left out (ours). Keys: arrows / PageUp / PageDown / Home / End, Enter picks, Esc cancels;
// mouse: click picks, wheel scrolls.
// Modern layout (D7 C4b): the kit picker. Two tabs: "Pick one" (click a card: that costume, or Random) and "Random
// pool" (click ticks costumes; a Random Mystery shroom in this stage then picks only from them, at every collect or once
// per play: level JSON "CostumePool" / "CostumePoolOnce", ours, read by LevelViewer via costume::pickWithPool). Search
// by name or number (Ctrl+F), a large picture of the focused costume, keyboard / pad focus.
#include <SDL.h>
#include "engine/platform/Vfs.h"
#include "engine/platform/GamePad.h"
#include <SDL_image.h>
#include <algorithm>
#include <cctype>
#include <set>
#include "engine/audio/Audio.h"
#include "engine/platform/Screen.h"
#include "engine/platform/Window.h"
#include "game/editor/Editor.h"
#include "game/editor/EditorLook.h"
#include "game/player/Costume.h"
#include "game/profile/Shop.h"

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

const PaletteEntry* editorEntryOf(const nlohmann::json& o) {
    if (!o.is_object()) return nullptr;
    const int type = o.value("Type", 0);
    if (type == 6003) {
        const int bt = o.value("BridgeType", 0);
        if (bt == 9 || bt == 10) return editorEntry(kFallingLiftType);
    }
    if (type == rail::kType) return editorEntry(rail::tileOf(o));  // a curve, circle or stop shows as its own tile
    return editorEntry(type);
}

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
    const int now = cellIndex >= 0 ? viewer_.itemCostumeAt(cellIndex % std::max(1, viewer_.level().widthTiles),
                                                           cellIndex / std::max(1, viewer_.level().widthTiles))
                    : armedCostume_ >= 0 ? armedCostume_ : costume::specificCostume(current_.type);
    auto it = std::find(costumeIds_.begin(), costumeIds_.end(), now);
    costumeFocus_ = it == costumeIds_.end() ? 0 : static_cast<int>(it - costumeIds_.begin());
    costumeScroll_ = std::max(0, costumeFocus_ / kCols - kRows / 2);
    costumeQuery_.clear();
    costumePoolTab_ = false;
    costumeUndoPushed_ = false;
    if (modern()) costumeScroll_ = 0;  // the kit grid has its own column count: drawCostumeKit scrolls the focus in
    mode_ = Mode::Costume;
}

void Editor::applyCostume(int id) {
    if (id >= 0 && !shop::costumeUnlocked(id)) {  // ours must be bought first (Shop icon on the title)
        toast(std::string(costume::name(id)) + " is locked: get it in the Shop (" + std::to_string(shop::costumePrice(id)) + " coins)");
        return;
    }
    const int type = costume::itemTypeFor(id);
    if (costumeCell_ >= 0) {
        const int w = std::max(1, viewer_.level().widthTiles);
        pushUndo();
        viewer_.setItemAt(costumeCell_ % w, costumeCell_ / w, type, id);  // ours: a Random shroom + "MVRCostume"
        dirty_ = true;
    } else if (const PaletteEntry* e = editorEntry(type)) {
        current_ = *e;
        armedCostume_ = costume::isOurs(id) ? id : -1;  // placing it stores the number on the item (Editor::placeAt)
        if (armedCostume_ >= 0) current_.name = costume::name(id);  // also marks the armed entry as this costume (any other pick drops it)
        tool_ = Tool::Draw;
    }
    const size_t pooled = costumePool().size();
    toast(std::string("Mystery shroom: ") + (id < 0 ? pooled ? "Random from " + std::to_string(pooled) + " costumes" : std::string("Random")
                                                    : std::string(costume::name(id))));
    setCostumeSearch(false);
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
    skin_.text(r_, Prompt::fmt("{OK} = pick   {BACK} = cancel"), rc.x + rc.w - 10, gridY() + kRows * kCell + 4, edlook::textDim(),
               BitmapFont::Align::Right, false);
}

// ---------------------------------------------------------------- the kit picker (modern layout)

using nlohmann::json;

namespace {
struct CostumeLayout {
    UiRect win, grid, pane, tabPick, tabPool, search, close;
    UiRect each, once, tickAll, clear, useRandom;  // pane controls (Random pool tab)
    int cols = 1, rows = 1, cellW = 44, cellH = 50;
    UiRect card(int c, int r) const { return {grid.x + c * (cellW + 3), grid.y + r * (cellH + 3), cellW, cellH}; }
    int hit(int x, int y) const {
        if (!grid.contains(x, y)) return -1;
        const int c = (x - grid.x) / (cellW + 3), r = (y - grid.y) / (cellH + 3);
        if (c >= cols || r >= rows || !card(c, r).contains(x, y)) return -1;
        return r * cols + c;
    }
};
CostumeLayout costumeLayout() {
    CostumeLayout l;
    const int uw = screenLayout().uiW, uh = screenLayout().uiH;
    l.win = {8, 8, uw - 16, uh - 16};
    l.close = {l.win.x + l.win.w - 17, l.win.y + 5, 12, 12};
    l.tabPick = {l.win.x + 120, l.win.y + 5, 42, 12};
    l.tabPool = {l.tabPick.x + l.tabPick.w, l.win.y + 5, 48, 12};
    const int sw = std::clamp(l.win.w / 4, 70, 130);
    l.search = {l.close.x - 8 - sw, l.win.y + 4, sw, 14};
    const int top = l.win.y + 24, h = l.win.h - 24 - 22;
    const int paneW = std::clamp(l.win.w / 4, 96, 150);
    l.pane = {l.win.x + l.win.w - paneW - 8, top, paneW, h};
    l.grid = {l.win.x + 8, top, l.pane.x - 12 - (l.win.x + 8) - 8, h};
    l.cols = std::max(1, (l.grid.w + 3) / (l.cellW + 3));
    l.cellW = (l.grid.w - (l.cols - 1) * 3) / l.cols;
    l.rows = std::max(1, (l.grid.h + 3) / (l.cellH + 3));
    l.cellH = (l.grid.h - (l.rows - 1) * 3) / l.rows;  // the cards fill the height (no empty band under them)
    // pane controls (pool tab), from the pane's top down
    const int px = l.pane.x + 4, pw = l.pane.w - 8;
    l.each = {px, top + 58, pw / 2, 12};
    l.once = {px + pw / 2, top + 58, pw - pw / 2, 12};
    l.tickAll = {px, top + 76, pw / 2 - 2, 13};
    l.clear = {px + pw / 2 + 2, top + 76, pw - pw / 2 - 2, 13};
    l.useRandom = {px, top + 95, pw, 15};
    return l;
}
std::string lowerC(std::string v) {
    for (char& ch : v) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return v;
}
kit::FRect FC(UiRect r) { return {static_cast<float>(r.x), static_cast<float>(r.y), static_cast<float>(r.w), static_cast<float>(r.h)}; }
}  // namespace

std::vector<int> Editor::costumeShown() const {
    std::vector<int> out;
    const std::string q = lowerC(costumeQuery_);
    for (int id : costumeIds_) {
        if (id < 0) {
            if (!costumePoolTab_ && q.empty()) out.push_back(id);  // Random: the Pick tab, no search
            continue;
        }
        if (!q.empty()) {
            char num[8];
            std::snprintf(num, sizeof num, "%03d", id);
            if (lowerC(costume::name(id)).find(q) == std::string::npos && std::string(num).find(q) == std::string::npos) continue;
        }
        out.push_back(id);
    }
    return out;
}

std::vector<int> Editor::costumePool() const { return costume::readPool(const_cast<LevelViewer&>(viewer_).levelData()); }

void Editor::setCostumePool(const std::vector<int>& pool, int once) {
    if (!costumeUndoPushed_) {  // one undo step for this opening's pool edits
        undoWhat_ = "Random pool";
        pushUndo();
        costumeUndoPushed_ = true;
    }
    json& raw = viewer_.levelData();
    std::set<int> sorted(pool.begin(), pool.end());
    if (once == 1) raw["CostumePoolOnce"] = true;
    else if (once == 0) raw.erase("CostumePoolOnce");
    if (sorted.empty()) {  // no pool: the stage keeps neither key (a level without one saves exactly as before)
        raw.erase("CostumePool");
        raw.erase("CostumePoolOnce");
    } else {
        raw["CostumePool"] = std::vector<int>(sorted.begin(), sorted.end());
    }
    dirty_ = true;
}

void Editor::setCostumeSearch(bool on) {
    if (on == costumeSearch_) return;
    costumeSearch_ = on;
    if (on) SDL_StartTextInput();
    else SDL_StopTextInput();
}

void Editor::handleCostumeKit(const SDL_Event& e) {
    const CostumeLayout l = costumeLayout();
    const std::vector<int> shown = costumeShown();
    const int n = static_cast<int>(shown.size());
    const int maxScroll = std::max(0, (n + l.cols - 1) / l.cols - l.rows);
    auto close = [&] { setCostumeSearch(false); mode_ = Mode::Edit; };
    auto refilter = [&] { costumeFocus_ = costumeScroll_ = 0; };
    auto follow = [&] {
        costumeFocus_ = std::clamp(costumeFocus_, 0, std::max(0, n - 1));
        const int row = costumeFocus_ / l.cols;
        if (row < costumeScroll_) costumeScroll_ = row;
        if (row >= costumeScroll_ + l.rows) costumeScroll_ = row - l.rows + 1;
        costumeScroll_ = std::clamp(costumeScroll_, 0, maxScroll);
    };
    auto toggle = [&](int id) {
        if (id < 0) return;
        std::vector<int> pool = costumePool();
        auto it = std::find(pool.begin(), pool.end(), id);
        if (it == pool.end()) pool.push_back(id);
        else pool.erase(it);
        setCostumePool(pool, -1);
        playSE(MenuSound::Move);
    };
    auto use = [&](int i) {
        if (i < 0 || i >= n) return;
        if (costumePoolTab_) toggle(shown[static_cast<size_t>(i)]);
        else applyCostume(shown[static_cast<size_t>(i)]);
    };
    auto setTab = [&](bool pool) {
        if (pool == costumePoolTab_) return;
        costumePoolTab_ = pool;
        refilter();
        playSE(MenuSound::Move);
    };
    if (e.type == SDL_TEXTINPUT && costumeSearch_) {
        if (costumeQuery_.size() < 30) costumeQuery_ += e.text.text;
        refilter();
        return;
    }
    if (e.type == SDL_MOUSEWHEEL) { costumeScroll_ = std::clamp(costumeScroll_ - e.wheel.y, 0, maxScroll); return; }
    if (e.type == SDL_MOUSEMOTION) {
        mouseX_ = e.motion.x;
        mouseY_ = e.motion.y;
        if (const int k = l.hit(e.motion.x, e.motion.y); k >= 0 && costumeScroll_ * l.cols + k < n) costumeFocus_ = costumeScroll_ * l.cols + k;
        return;
    }
    if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
        const int x = e.button.x, y = e.button.y;
        if (!l.win.contains(x, y) || l.close.contains(x, y)) { close(); return; }
        if (l.search.contains(x, y)) { setCostumeSearch(true); return; }
        setCostumeSearch(false);
        if (l.tabPick.contains(x, y)) { setTab(false); return; }
        if (l.tabPool.contains(x, y)) { setTab(true); return; }
        if (const int k = l.hit(x, y); k >= 0) {
            costumeFocus_ = costumeScroll_ * l.cols + k;
            use(costumeFocus_);
            return;
        }
        if (costumePoolTab_) {
            if (l.each.contains(x, y)) { setCostumePool(costumePool(), 0); return; }
            if (l.once.contains(x, y)) { setCostumePool(costumePool(), 1); return; }
            if (l.tickAll.contains(x, y)) {
                std::vector<int> pool = costumePool();
                for (int id : shown)
                    if (id >= 0 && std::find(pool.begin(), pool.end(), id) == pool.end()) pool.push_back(id);
                setCostumePool(pool, -1);
                return;
            }
            if (l.clear.contains(x, y)) { setCostumePool({}, -1); return; }
            if (l.useRandom.contains(x, y)) { applyCostume(-1); return; }
        }
        return;
    }
    if (e.type != SDL_KEYDOWN) return;
    const SDL_Keycode k = e.key.keysym.sym;
    if (k == SDLK_f && (SDL_GetModState() & KMOD_CTRL)) { setCostumeSearch(true); return; }
    if (costumeSearch_) {
        if (k == SDLK_BACKSPACE) {
            if (!costumeQuery_.empty()) {  // a whole UTF-8 character
                while (!costumeQuery_.empty() && (static_cast<unsigned char>(costumeQuery_.back()) & 0xC0) == 0x80) costumeQuery_.pop_back();
                if (!costumeQuery_.empty()) costumeQuery_.pop_back();  // a whole UTF-8 character: continuation bytes, then the lead
                refilter();
            }
            return;
        }
        if (k == SDLK_ESCAPE) {  // first Esc clears the search, the next stops typing
            if (!costumeQuery_.empty()) { costumeQuery_.clear(); refilter(); }
            else setCostumeSearch(false);
            return;
        }
        if (k == SDLK_RETURN || k == SDLK_KP_ENTER) { setCostumeSearch(false); return; }
        if (k >= 32 && k < 127) return;  // letters arrive as text
    }
    switch (k) {
        case SDLK_ESCAPE: case SDLK_x: close(); return;
        case SDLK_TAB: setTab(!costumePoolTab_); return;
        case SDLK_LEFT: --costumeFocus_; break;
        case SDLK_RIGHT: ++costumeFocus_; break;
        case SDLK_UP: costumeFocus_ -= l.cols; break;
        case SDLK_DOWN: costumeFocus_ += l.cols; break;
        case SDLK_PAGEUP: costumeFocus_ -= l.cols * l.rows; break;
        case SDLK_PAGEDOWN: costumeFocus_ += l.cols * l.rows; break;
        case SDLK_HOME: costumeFocus_ = 0; break;
        case SDLK_END: costumeFocus_ = n - 1; break;
        case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_z: case SDLK_SPACE: use(costumeFocus_); return;
        default: return;
    }
    follow();
}

void Editor::drawCostumeKit() {
    kit::beginScaled(r_, static_cast<float>(screenLayout().uiScale));
    const CostumeLayout l = costumeLayout();
    const kit::Look& K = kit::look();
    constexpr float kTxt = 6.0f, kSmall = 5.5f, kTiny = 5.0f;
    const float mx = static_cast<float>(mouseX_), my = static_cast<float>(mouseY_);
    const std::vector<int> shown = costumeShown();
    const std::vector<int> poolV = costumePool();
    const std::set<int> pool(poolV.begin(), poolV.end());
    const int n = static_cast<int>(shown.size());
    {  // keep the focused card on the page (the column count follows the window)
        const int row = std::clamp(costumeFocus_, 0, std::max(0, n - 1)) / l.cols;
        if (row < costumeScroll_) costumeScroll_ = row;
        if (row >= costumeScroll_ + l.rows) costumeScroll_ = row - l.rows + 1;
    }
    kit::window(r_, FC(l.win));

    // --- header ---
    kit::icon(r_, kit::Icon::Char, l.win.x + 11.0f, l.win.y + 11.0f, 8, K.accent, true);
    kit::textMid(r_, "Mystery shroom costume", l.win.x + 19.0f, l.win.y + 4.0f, 14, 7, K.text, kit::Align::Left, kit::Weight::Bold);
    for (int t = 0; t < 2; ++t) {
        const UiRect rc = t == 0 ? l.tabPick : l.tabPool;
        const bool on = (t == 1) == costumePoolTab_, hot = rc.contains(mouseX_, mouseY_);
        kit::roundFill(r_, FC(rc), kit::rSmall, on ? K.accent : hot ? K.hover : K.button);
        kit::textMid(r_, t == 0 ? "Pick one" : "Random pool", rc.x + rc.w / 2.0f, static_cast<float>(rc.y), static_cast<float>(rc.h), kTiny,
                     on ? K.accentText : K.text, kit::Align::Center, kit::Weight::Bold);
    }
    kit::searchField(r_, 0xC057A001u, FC(l.search), costumeQuery_, PadPrompts::active ? "Name or number" : "Name or number (Ctrl+F)", costumeSearch_, l.search.contains(mouseX_, mouseY_));
    {
        const bool hot = l.close.contains(mouseX_, mouseY_);
        if (hot) kit::roundFill(r_, FC(l.close), kit::rSmall, K.hover);
        kit::icon(r_, kit::Icon::Close, l.close.x + 6.0f, l.close.y + 6.0f, 7, hot ? K.text : K.textDim);
    }
    kit::divider(r_, l.win.x + 1.0f, l.win.y + 21.0f, l.win.w - 2.0f);

    // --- cards: the sprite standing on the card floor, the name under it ---
    int made = 0;
    auto sprite = [&](int id, float cx, float floorY, float maxW, float maxH, bool allowMake) {
        const bool cached = costumeThumbs_.count(id) > 0;
        SDL_Texture* tex = costumeThumb(id, !cached && allowMake && made < kThumbsPerFrame);
        if (!cached && costumeThumbs_.count(id)) ++made;
        if (!tex) {  // not cut yet / no sheet: the number
            kit::textMid(r_, std::to_string(id), cx, floorY - maxH, maxH, kSmall, K.textDim, kit::Align::Center);
            return;
        }
        const CostumeThumb& th = costumeThumbs_[id];
        const float s = std::max(1.0f, std::floor(std::min(maxW / std::max(1, th.w), maxH / std::max(1, th.h))));  // whole pixels
        const float dw = th.w * s, dh = th.h * s;
        SDL_SetTextureScaleMode(tex, SDL_ScaleModeNearest);
        const SDL_FRect dst{std::floor(cx - dw / 2), floorY - dh, dw, dh};
        SDL_RenderCopyF(r_, tex, nullptr, &dst);
    };
    if (n == 0) {
        kit::textMid(r_, "No costume matches \"" + costumeQuery_ + "\"", l.grid.x + l.grid.w / 2.0f, static_cast<float>(l.grid.y), 40, kTxt,
                     K.textDim, kit::Align::Center);
    }
    for (int r = 0; r < l.rows; ++r)
        for (int col = 0; col < l.cols; ++col) {
            const int i = (costumeScroll_ + r) * l.cols + col;
            if (i >= n) break;
            const int id = shown[static_cast<size_t>(i)];
            const kit::FRect card = FC(l.card(col, r));
            const bool f = i == costumeFocus_, hot = card.contains(mx, my);
            const bool ticked = pool.count(id) > 0;
            kit::shadow(r_, card, kit::rCard, f || hot ? 2 : 1);
            kit::roundFill(r_, card, kit::rCard, f || hot ? K.hover : K.panelAlt);
            kit::roundFill(r_, {card.x + 2, card.y + 2, card.w - 4, card.h - 13}, kit::rSmall, kit::withAlpha(K.bg, 0.55f));
            if (id < 0) {
                kit::icon(r_, kit::Icon::Help, card.x + card.w / 2, card.y + (card.h - 11) / 2, 16, K.accent, true);
                kit::text(r_, pool.empty() ? "Random" : "Random (pool)", card.x + card.w / 2, card.y + card.h - 9.5f, kTiny, K.text,
                          kit::Align::Center, kit::Weight::Bold);
            } else {
                sprite(id, card.x + card.w / 2, card.y + card.h - 12, card.w - 6, card.h - 16, true);
                if (!shop::costumeUnlocked(id)) {  // ours, not bought yet: dimmed with a lock and the price
                    kit::roundFill(r_, card, kit::rCard, kit::withAlpha(K.bg, 0.6f));
                    kit::icon(r_, kit::Icon::Lock, card.x + card.w / 2, card.y + (card.h - 11) / 2, 14, K.textBright, true);
                    kit::text(r_, std::to_string(shop::costumePrice(id)), card.x + card.w / 2, card.y + card.h - 9.5f, kTiny, K.textBright,
                              kit::Align::Center, kit::Weight::Bold);
                } else
                kit::text(r_, kit::fit(costume::name(id), kTiny, card.w - 4), card.x + card.w / 2, card.y + card.h - 9.5f, kTiny,
                          f ? K.textBright : K.text, kit::Align::Center);
            }
            if (costumePoolTab_ && id >= 0) {  // the tick box
                const kit::FRect box{card.x + card.w - 10, card.y + 3, 7, 7};
                kit::roundFill(r_, box, 1.5f, ticked ? K.accent : K.button);
                kit::roundFrame(r_, box, 1.5f, 0.5f, ticked ? K.accent : K.border);
                if (ticked) kit::icon(r_, kit::Icon::Check, box.x + 3.5f, box.y + 3.5f, 6, K.accentText, true);
            } else if (!costumePoolTab_ && ticked) {
                kit::dot(r_, card.x + card.w - 5, card.y + 5);  // in the pool
            }
            if (f) kit::focusRing(r_, card, kit::rCard);
        }
    {  // scrollbar
        const int rowsTotal = (n + l.cols - 1) / l.cols;
        if (rowsTotal > l.rows) {
            const float x = l.grid.x + l.grid.w + 3.0f, h = static_cast<float>(l.rows * (l.cellH + 3) - 3);
            kit::roundFill(r_, {x + 1, static_cast<float>(l.grid.y), 2, h}, 1, K.border);
            const float th = std::max(10.0f, h * l.rows / rowsTotal), ty = l.grid.y + (h - th) * costumeScroll_ / std::max(1, rowsTotal - l.rows);
            kit::roundFill(r_, {x, ty, 4, th}, 2, K.textDim);
        }
    }

    // --- pane ---
    kit::divider(r_, l.pane.x - 6.0f, static_cast<float>(l.pane.y), 0, true, static_cast<float>(l.pane.h));
    const float px = l.pane.x + 4.0f, pw = l.pane.w - 8.0f;
    if (!costumePoolTab_) {
        if (costumeFocus_ >= 0 && costumeFocus_ < n) {
            const int id = shown[static_cast<size_t>(costumeFocus_)];
            const kit::FRect stage{px, static_cast<float>(l.pane.y), pw, std::min(pw, 80.0f)};
            kit::roundFill(r_, stage, kit::rCard, kit::withAlpha(K.bg, 0.6f));
            if (id < 0) kit::icon(r_, kit::Icon::Help, stage.x + stage.w / 2, stage.y + stage.h / 2, 30, K.accent, true);
            else sprite(id, stage.x + stage.w / 2, stage.y + stage.h - 4, stage.w - 8, stage.h - 8, true);
            float y = stage.y + stage.h + 6;
            char num[16];
            std::snprintf(num, sizeof num, "#%03d", id);
            kit::text(r_, kit::fit(id < 0 ? std::string("Random") : std::string(costume::name(id)), 8, pw, kit::Weight::Bold), px, y, 8, K.text,
                      kit::Align::Left, kit::Weight::Bold);
            y += 12;
            kit::text(r_, id < 0 ? (pool.empty() ? std::string("Any costume, at every collect") : std::to_string(pool.size()) + " in this stage's pool")
                                 : std::string(num),
                      px, y, kSmall, K.textDim);
            y += 11;
            if (id >= 0) {  // the costume's own little description (costume::description; Anthony: "each and every single costume")
                const kit::TitleFit d = kit::fitTitle(costume::description(id), pw, kTiny, kit::Weight::Regular, 3, 1.0f);
                for (const std::string& line : d.lines) {
                    kit::text(r_, line, px, y, d.size, K.text);
                    y += d.size + 3;
                }
                y += 3;
            }
            kit::text(r_, Prompt::pick("Click or Enter: use it", "{OK}: use it"), px, y, kTiny, K.textDim);
        }
    } else {
        kit::text(r_, "Random pool", px, static_cast<float>(l.pane.y), 8, K.text, kit::Align::Left, kit::Weight::Bold);
        kit::text(r_, std::to_string(pool.size()) + (pool.size() == 1 ? " costume ticked" : " costumes ticked"), px, l.pane.y + 12.0f, kSmall,
                  pool.empty() ? K.textDim : K.accent);
        kit::text(r_, kit::fit("Random shrooms in this stage", kTiny, pw), px, l.pane.y + 24.0f, kTiny, K.textDim);
        kit::text(r_, kit::fit("pick only from these.", kTiny, pw), px, l.pane.y + 31.0f, kTiny, K.textDim);
        kit::text(r_, "New costume", px, l.pane.y + 48.0f, kTiny, K.textDim);
        const bool once = costume::readPoolOnce(const_cast<LevelViewer&>(viewer_).levelData());
        for (int t = 0; t < 2; ++t) {
            const UiRect rc = t == 0 ? l.each : l.once;
            const bool on = (t == 1) == once, hot = rc.contains(mouseX_, mouseY_);
            kit::roundFill(r_, FC(rc), kit::rSmall, on ? K.accent : hot ? K.hover : K.button);
            kit::textMid(r_, t == 0 ? "Each collect" : "Once per play", rc.x + rc.w / 2.0f, static_cast<float>(rc.y), static_cast<float>(rc.h), kTiny,
                         on ? K.accentText : K.text, kit::Align::Center, kit::Weight::Bold);
        }
        auto btn = [&](uint32_t id, UiRect rc, const char* label, bool primary, kit::Icon ic) {
            kit::Interact st;
            st.hover = rc.contains(mouseX_, mouseY_);
            kit::button(r_, id, FC(rc), label, primary, st, ic, kTiny);
        };
        btn(0xC057A002u, l.tickAll, costumeQuery_.empty() ? "Tick all" : "Tick shown", false, kit::Icon::Check);
        btn(0xC057A003u, l.clear, "Clear", false, kit::Icon::Trash);
        btn(0xC057A004u, l.useRandom, "Use Random (pool)", true, kit::Icon::Help);
    }

    // --- key chips ---
    // Key chips, for the device in use (pad: Editor::padPopup maps LB / RB to Tab, X to Space).
    const bool padIn = PadPrompts::active;
    std::vector<std::string> chips;
    if (costumePoolTab_) chips = {Prompt::fmt("{MOVE}  move"), Prompt::pick("Tab  pick one", "{TABS}  pick one"), padIn ? "" : "Ctrl+F  search",
                                  Prompt::pick("Space  tick", "{X}  tick"), Prompt::fmt("{BACK}  close")};
    else chips = {Prompt::fmt("{MOVE}  pick"), Prompt::pick("Tab  pool", "{TABS}  pool"), padIn ? "" : "Ctrl+F  search",
                  Prompt::fmt("{OK}  use it"), Prompt::fmt("{BACK}  close")};
    chips.erase(std::remove(chips.begin(), chips.end(), std::string()), chips.end());
    float total = 0;
    for (const std::string& c : chips) total += kit::textW(c, 13.0f / 3) + 14;
    float x = l.win.x + (l.win.w - total) / 2;
    for (const std::string& c : chips) x += kit::chip(r_, x, l.win.y + l.win.h - 16.0f, c) + 4;
    kit::end(r_);
}

void Editor::freeCostumeThumbs() {
    for (auto& [id, th] : costumeThumbs_) if (th.tex) SDL_DestroyTexture(th.tex);
    costumeThumbs_.clear();
}

}  // namespace mvr
