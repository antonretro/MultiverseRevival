// Editor Theme menu (Ctrl+T, Home > Theme) and the style-switch sweep. Both are ours: the original MapEditor changes
// style and theme in its property grid (docs/editor.md) and no style-change effect is known (MarioMapEditor.exe is not
// decompiled; the Demo's EffectSceneCircle / EffectSceneFade are scene transitions).
//
// Menu: styles on the left (each with its first theme's picture), the style's themes on the right as cards with a
// picture of a small sample stage drawn in that theme (LevelViewer::renderPreview). Pictures are made lazily, one per
// frame, and kept as PNG in ThemePreviews/<Style>/<Theme>.png next to the exe (renders of original art: never in git);
// ThemePreviews/<Style>/hash.txt holds the sizes and dates of the style's files, and a mismatch makes them again.
// Keys: arrows / Tab move between the lists, Enter (pad A) uses the theme, Esc (pad B) cancels; mouse: click.
#include <SDL.h>
#include "engine/platform/Vfs.h"
#include <SDL_image.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include "engine/audio/Audio.h"
#include "engine/platform/Screen.h"
#include "engine/render/RenderTarget.h"
#include "game/editor/Editor.h"
#include "game/editor/EditorLook.h"

namespace mvr {

namespace fs = std::filesystem;
using nlohmann::json;

const char* editorCommandLabel(const std::string& id);  // Editor.cpp

namespace {
int uiW() { return screenLayout().uiW; }
int uiH() { return screenLayout().uiH; }
void fillRect(SDL_Renderer* r, SDL_Rect rc, uint8_t cr, uint8_t cg, uint8_t cb, uint8_t a) {
    SDL_SetRenderDrawColor(r, cr, cg, cb, a);
    SDL_RenderFillRect(r, &rc);
}
void outline(SDL_Renderer* r, SDL_Rect rc, uint8_t cr, uint8_t cg, uint8_t cb, uint8_t a = 255) {
    SDL_SetRenderDrawColor(r, cr, cg, cb, a);
    SDL_RenderDrawRect(r, &rc);
}
constexpr int kPrevW = 208, kPrevH = 120;  // stored picture: the 416x240 sample at half size
constexpr int kCardW = 84, kCardH = 60, kCardGap = 4, kStyleRow = 15, kStyleW = 118;
constexpr int kFxTicks = 30;  // the sweep: 0.5 s at 60 Hz (ours, under the 0.6 s limit)

struct ThemeLayout {
    UiRect win, styles, grid;
    int cols = 1, rows = 1;
};
ThemeLayout themeLayout() {
    ThemeLayout l;
    l.win = {6, 6, uiW() - 12, uiH() - 12};
    l.styles = {l.win.x + 6, l.win.y + 18, kStyleW, l.win.h - 34};
    l.grid = {l.styles.x + kStyleW + 8, l.win.y + 18, l.win.w - kStyleW - 20, l.win.h - 34};
    l.cols = std::max(1, (l.grid.w + kCardGap) / (kCardW + kCardGap));
    l.rows = std::max(1, (l.grid.h + kCardGap) / (kCardH + kCardGap));
    return l;
}
std::string key(const std::string& style, const std::string& theme) { return style + "|" + theme; }
}  // namespace

std::string Editor::commandText(const std::string& id) const {
    if (id == "theme") {
        const std::string style = viewer_.styleName().empty() ? "SMB" : viewer_.styleName();
        std::string t = "Theme: " + style + " / " + viewer_.themeName();
        if (t.size() > 34) t = t.substr(0, 33) + "~";
        return t;
    }
    return editorCommandLabel(id);  // the fixed labels (Editor.cpp's tables)
}

// ---------------------------------------------------------------- menu

void Editor::openThemeMenu() {
    if (mode_ == Mode::Playtest) return;
    themeStyles_ = viewer_.styleNames();
    if (themeStyles_.empty()) { toast("No game styles found"); return; }
    const std::string cur = viewer_.styleName().empty() ? "SMB" : viewer_.styleName();
    auto it = std::find(themeStyles_.begin(), themeStyles_.end(), cur);
    themeStyle_ = it == themeStyles_.end() ? 0 : static_cast<int>(it - themeStyles_.begin());
    themeCard_ = themeScroll_ = 0;
    styleScroll_ = std::max(0, themeStyle_ - 3);
    themeGrid_ = true;
    cacheValid_.clear();
    previewQueue_.clear();
    previewQueued_.clear();
    styleThemes_.clear();  // the data may have changed since last time
    // The open stage's own style: its themes are known without a preview stage.
    styleThemes_[cur] = viewer_.themeNames();
    const auto& themes = styleThemes_[cur];
    auto t = std::find(themes.begin(), themes.end(), viewer_.themeName());
    themeCard_ = t == themes.end() ? 0 : static_cast<int>(t - themes.begin());
    mode_ = Mode::Theme;
    playSE(MenuSound::Confirm);
}

void Editor::closeThemeMenu() {
    if (viewer_.previewing()) viewer_.endPreview();
    previewQueue_.clear();
    previewQueued_.clear();
    mode_ = Mode::Edit;
    viewer_.setCamera(camX_, camY_);
}

void Editor::applyTheme(const std::string& style, const std::string& theme) {
    closeThemeMenu();
    json& raw = viewer_.levelData();
    const std::string curStyle = raw.value("GameTheme", std::string("SMB"));
    if (curStyle == style && viewer_.themeName() == theme) { toast("Theme: " + style + " / " + theme); return; }
    pushUndo();
    raw["GameTheme"] = style;
    raw["Theme"] = theme;
    startSwitchFx();
    settingsChanged("GameTheme");  // applySettings: style, theme, sprites (and the palette icons, paletteSheet)
    toast("Theme: " + style + " / " + theme);
}

// A cheap fingerprint of a style's files: names, sizes and dates of its ThemeSettings and Sprite folder, per data folder.
std::string Editor::styleHash(const std::string& style) const {
    if (auto it = styleHashes_.find(style); it != styleHashes_.end()) return it->second;  // the folder walk is slow
    std::ostringstream h;
    std::error_code ec;
    std::vector<fs::path> dirs;
    for (const std::string& root : viewer_.dataDirs())
        dirs.push_back(style == "SMB" && !vfs::exists(fs::path(root) / "Resources" / "GameThemes" / style)
                           ? fs::path(root) / "Resources" / "Sprite"
                           : fs::path(root) / "Resources" / "GameThemes" / style);
    if (StyleCatalog::packFor(style)) dirs = StyleCatalog::styleFolders(viewer_.dataDirs(), style);
    for (const fs::path& dir : dirs) {
        if (!vfs::exists(dir)) continue;
        uint64_t sum = 0, count = 0;
        for (const auto& e : vfs::listRecursive(dir)) {  // names and sizes (packed files have no dates)
            sum = sum * 31 + std::hash<std::string>{}(e.path().filename().string()) + static_cast<uint64_t>(e.file_size());
            ++count;
        }
        h << dir.string() << ':' << count << ':' << sum << '\n';
    }
    h << "sample v1\n";  // bump when the sample stage changes
    return h.str();
}

SDL_Texture* Editor::previewFor(const std::string& style, const std::string& theme) {
    const std::string k = key(style, theme);
    if (auto it = previews_.find(k); it != previews_.end()) return it->second;
    if (previewFailed_.count(k)) return nullptr;
    if (!previewQueued_.count(k)) {
        previewQueued_.insert(k);
        previewQueue_.push_back({style, theme});
    }
    previewSeen_.insert(k);  // drawn this frame: tickThemeMenu makes these first
    return nullptr;
}

void Editor::makePreview(const std::string& style, const std::string& theme) {
    const std::string k = key(style, theme);
    if (previews_.count(k)) return;
    const fs::path dir = fs::path(saveDir_).parent_path() / "ThemePreviews" / style;
    const fs::path png = dir / (theme + ".png");
    std::error_code ec;
    if (!cacheValid_.count(style)) {
        std::ifstream f(dir / "hash.txt", std::ios::binary);
        std::string stored((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        cacheValid_[style] = !stored.empty() && stored == styleHash(style);
    }
    SDL_Surface* small = nullptr;
    if (cacheValid_[style] && vfs::exists(png)) small = vfs::loadSurface(png);
    if (!small) {
        if (!previewTarget_) previewTarget_ = SDL_CreateTexture(r_, kRenderTargetFormat, SDL_TEXTUREACCESS_TARGET,
                                                                ScreenLayout::kWorldW, ScreenLayout::kWorldH);
        if (!viewer_.renderPreview(style, theme, previewTarget_)) { previewFailed_.insert(k); return; }
        SDL_Surface* full = SDL_CreateRGBSurfaceWithFormat(0, ScreenLayout::kWorldW, ScreenLayout::kWorldH, 32, SDL_PIXELFORMAT_ARGB8888);
        SDL_Texture* old = SDL_GetRenderTarget(r_);
        SDL_SetRenderTarget(r_, previewTarget_);
        SDL_RenderReadPixels(r_, nullptr, SDL_PIXELFORMAT_ARGB8888, full->pixels, full->pitch);
        SDL_SetRenderTarget(r_, old);
        small = SDL_CreateRGBSurfaceWithFormat(0, kPrevW, kPrevH, 32, SDL_PIXELFORMAT_ARGB8888);
        SDL_BlitScaled(full, nullptr, small, nullptr);
        SDL_FreeSurface(full);
        fs::create_directories(dir, ec);
        if (!cacheValid_[style]) {  // first picture of this style since the data changed: write the new fingerprint
            std::ofstream(dir / "hash.txt", std::ios::binary) << styleHash(style);
            cacheValid_[style] = true;
        }
        IMG_SavePNG(small, png.string().c_str());
    }
    previews_[k] = SDL_CreateTextureFromSurface(r_, small);
    SDL_FreeSurface(small);
}

// One step of work per frame while the menu is open: the focused style's theme list, then missing pictures (cards
// first, then the style icons), then other styles' theme lists.
void Editor::tickThemeMenu() {
    if (themeStyles_.empty()) return;
    const std::string& cur = themeStyles_[static_cast<size_t>(themeStyle_)];
    if (!styleThemes_.count(cur)) {
        styleThemes_[cur] = viewer_.previewThemes(cur);
        return;
    }
    // Pictures on a time budget: cards on screen (the focused style's) first, then other seen ones (style icons), then the
    // rest of the queue. A cached picture takes well under a millisecond; a fresh render a few.
    const Uint64 start = SDL_GetPerformanceCounter();
    const double freq = static_cast<double>(SDL_GetPerformanceFrequency());
    bool made = false;
    while (!previewQueue_.empty()) {
        size_t pick = previewQueue_.size();
        for (int pass = 0; pass < 3 && pick == previewQueue_.size(); ++pass)
            for (size_t i = 0; i < previewQueue_.size(); ++i) {
                const auto& q = previewQueue_[i];
                const bool seen = previewSeen_.count(key(q.first, q.second)) > 0;
                if (pass == 0 ? (seen && q.first == cur) : pass == 1 ? seen : true) { pick = i; break; }
            }
        auto [style, theme] = previewQueue_[pick];
        previewQueue_.erase(previewQueue_.begin() + static_cast<std::ptrdiff_t>(pick));
        makePreview(style, theme);
        made = true;
        if ((SDL_GetPerformanceCounter() - start) / freq * 1000.0 >= 8.0) break;
    }
    previewSeen_.clear();
    if (made) return;
    for (const std::string& s : themeStyles_)
        if (!styleThemes_.count(s)) {
            styleThemes_[s] = viewer_.previewThemes(s);
            return;
        }
}

void Editor::handleThemeEvent(const SDL_Event& e) {
    const ThemeLayout l = themeLayout();
    const int nStyles = static_cast<int>(themeStyles_.size());
    const std::string style = nStyles ? themeStyles_[static_cast<size_t>(themeStyle_)] : std::string();
    const std::vector<std::string> empty;
    const auto found = styleThemes_.find(style);
    const std::vector<std::string>& themes = found == styleThemes_.end() ? empty : found->second;
    const int nThemes = static_cast<int>(themes.size());
    auto pickStyle = [&](int i) {
        if (i == themeStyle_ || nStyles == 0) return;
        themeStyle_ = std::clamp(i, 0, nStyles - 1);
        themeCard_ = themeScroll_ = 0;
        if (themeStyle_ < styleScroll_) styleScroll_ = themeStyle_;
        const int visible = l.styles.h / kStyleRow;
        if (themeStyle_ >= styleScroll_ + visible) styleScroll_ = themeStyle_ - visible + 1;
        playSE(MenuSound::Move);
    };
    auto keepCardVisible = [&] {
        const int row = themeCard_ / l.cols;
        if (row < themeScroll_) themeScroll_ = row;
        if (row >= themeScroll_ + l.rows) themeScroll_ = row - l.rows + 1;
    };
    if (e.type == SDL_MOUSEWHEEL) {
        int mx, my;
        SDL_GetMouseState(&mx, &my);
        if (themeGrid_) themeScroll_ = std::clamp(themeScroll_ - e.wheel.y, 0, std::max(0, (nThemes + l.cols - 1) / l.cols - l.rows));
        else styleScroll_ = std::clamp(styleScroll_ - e.wheel.y * 2, 0, std::max(0, nStyles - l.styles.h / kStyleRow));
        return;
    }
    if (e.type == SDL_MOUSEBUTTONDOWN) {
        const int x = e.button.x, y = e.button.y;
        if (!l.win.contains(x, y)) { closeThemeMenu(); return; }
        if (l.styles.contains(x, y)) {
            themeGrid_ = false;
            pickStyle(styleScroll_ + (y - l.styles.y) / kStyleRow);
            return;
        }
        if (l.grid.contains(x, y)) {
            const int c = (x - l.grid.x) / (kCardW + kCardGap), r = (y - l.grid.y) / (kCardH + kCardGap);
            const int i = (themeScroll_ + r) * l.cols + c;
            if (c < l.cols && i < nThemes) {
                themeGrid_ = true;
                themeCard_ = i;
                applyTheme(style, themes[static_cast<size_t>(i)]);
            }
        }
        return;
    }
    if (e.type == SDL_MOUSEMOTION) {
        const int x = e.motion.x, y = e.motion.y;
        if (l.grid.contains(x, y)) {
            const int c = (x - l.grid.x) / (kCardW + kCardGap), r = (y - l.grid.y) / (kCardH + kCardGap);
            const int i = (themeScroll_ + r) * l.cols + c;
            if (c < l.cols && i < nThemes) { themeGrid_ = true; themeCard_ = i; }
        }
        return;
    }
    if (e.type != SDL_KEYDOWN) return;
    switch (e.key.keysym.sym) {
        case SDLK_ESCAPE: case SDLK_x: closeThemeMenu(); return;
        case SDLK_TAB: themeGrid_ = !themeGrid_; return;
        case SDLK_UP:
            if (!themeGrid_) pickStyle(themeStyle_ - 1);
            else if (themeCard_ >= l.cols) themeCard_ -= l.cols;
            break;
        case SDLK_DOWN:
            if (!themeGrid_) pickStyle(themeStyle_ + 1);
            else if (themeCard_ + l.cols < nThemes) themeCard_ += l.cols;
            break;
        case SDLK_LEFT:
            if (themeGrid_ && themeCard_ % l.cols == 0) themeGrid_ = false;
            else if (themeGrid_) --themeCard_;
            break;
        case SDLK_RIGHT:
            if (!themeGrid_) themeGrid_ = true;
            else if (themeCard_ + 1 < nThemes) ++themeCard_;
            break;
        case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_z: case SDLK_SPACE:
            if (!themeGrid_) { themeGrid_ = true; return; }
            if (themeCard_ < nThemes) applyTheme(style, themes[static_cast<size_t>(themeCard_)]);
            return;
        default: return;
    }
    themeCard_ = std::clamp(themeCard_, 0, std::max(0, nThemes - 1));
    keepCardVisible();
    playSE(MenuSound::Move);
}

void Editor::drawThemeMenu() {
    const ThemeLayout l = themeLayout();
    edlook::window(r_, skin_, l.win, "Theme");
    const int shimmer = static_cast<int>(ticks_ % 40);
    auto loading = [&](SDL_Rect rc) {  // a soft light band moving across a card that has no picture yet
        edlook::fill(r_, {rc.x, rc.y, rc.w, rc.h}, edlook::cur().bg);
        const int bx = rc.x - rc.w / 3 + (rc.w + rc.w / 3) * shimmer / 40;
        SDL_Rect band{std::max(rc.x, bx), rc.y, std::min(rc.w / 3, rc.x + rc.w - std::max(rc.x, bx)), rc.h};
        if (band.w > 0) edlook::fill(r_, {band.x, band.y, band.w, band.h}, edlook::cur().hover);
    };
    // Styles
    const int visible = l.styles.h / kStyleRow;
    for (int i = 0; i < visible && styleScroll_ + i < static_cast<int>(themeStyles_.size()); ++i) {
        const int si = styleScroll_ + i;
        const std::string& s = themeStyles_[static_cast<size_t>(si)];
        const int y = l.styles.y + i * kStyleRow;
        const bool f = si == themeStyle_;
        if (f) edlook::fill(r_, {l.styles.x, y, l.styles.w, kStyleRow - 1}, themeGrid_ ? edlook::cur().hover : edlook::cur().accent);
        const SDL_Rect icon{l.styles.x + 2, y + 1, 22, 12};
        auto t = styleThemes_.find(s);
        SDL_Texture* tex = t != styleThemes_.end() && !t->second.empty() ? previewFor(s, t->second.front()) : nullptr;
        if (tex) SDL_RenderCopy(r_, tex, nullptr, &icon);
        else loading(icon);
        skin_.text(r_, s, l.styles.x + 28, y + 3, f && !themeGrid_ ? edlook::accentText() : f ? edlook::focus() : edlook::text(), BitmapFont::Align::Left, false);
    }
    skin_.scrollbar(r_, {l.styles.x + l.styles.w - 10, l.styles.y, 10, visible * kStyleRow}, styleScroll_, visible,
                    static_cast<int>(themeStyles_.size()));
    // Themes of the focused style
    if (themeStyles_.empty()) return;
    const std::string& style = themeStyles_[static_cast<size_t>(themeStyle_)];
    auto found = styleThemes_.find(style);
    if (found == styleThemes_.end()) {
        skin_.text(r_, "Loading " + style + "...", l.grid.x + 4, l.grid.y + 4, edlook::textDim(), BitmapFont::Align::Left, false);
    } else {
        const auto& themes = found->second;
        for (int r = 0; r < l.rows; ++r)
            for (int c = 0; c < l.cols; ++c) {
                const int i = (themeScroll_ + r) * l.cols + c;
                if (i >= static_cast<int>(themes.size())) break;
                const SDL_Rect card{l.grid.x + c * (kCardW + kCardGap), l.grid.y + r * (kCardH + kCardGap), kCardW, kCardH};
                const bool f = themeGrid_ && i == themeCard_;
                const bool current = style == (viewer_.styleName().empty() ? "SMB" : viewer_.styleName()) && themes[static_cast<size_t>(i)] == viewer_.themeName();
                edlook::fill(r_, {card.x, card.y, card.w, card.h}, f ? edlook::cur().hover : edlook::cur().panelAlt);
                const SDL_Rect pic{card.x + 2, card.y + 2, kCardW - 4, (kCardW - 4) * kPrevH / kPrevW};
                if (SDL_Texture* tex = previewFor(style, themes[static_cast<size_t>(i)])) SDL_RenderCopy(r_, tex, nullptr, &pic);
                else loading(pic);
                if (current) edlook::frame(r_, {pic.x, pic.y, pic.w, pic.h}, edlook::cur().selection);
                if (f) edlook::frame(r_, {card.x, card.y, card.w, card.h}, edlook::cur().focus);
                std::string name = themes[static_cast<size_t>(i)];
                if (name.size() > 13) name = name.substr(0, 12) + "~";
                skin_.text(r_, name, card.x + kCardW / 2, pic.y + pic.h + 2, f ? edlook::focus() : edlook::text(),
                           BitmapFont::Align::Center, false);
            }
        const int rows = (static_cast<int>(themes.size()) + l.cols - 1) / l.cols;
        if (rows > l.rows)
            skin_.scrollbar(r_, {l.grid.x + l.grid.w - 10, l.grid.y, 10, l.rows * (kCardH + kCardGap)}, themeScroll_, l.rows, rows);
    }
    skin_.text(r_, "Arrows / mouse: pick   Enter: use it   Esc: cancel   (Ctrl+T)", l.win.x + l.win.w / 2,
               l.win.y + l.win.h - 12, edlook::textDim(), BitmapFont::Align::Center, false);
}

// ---------------------------------------------------------------- style switch sweep (ours)

// Keeps a copy of the world as drawn, so a style change can wipe from the old look to the new one.
void Editor::captureFrame() {
    SDL_Texture* target = SDL_GetRenderTarget(r_);
    if (!target) return;  // no world target (tests): no effect
    int w = 0, h = 0, lw = 0, lh = 0;
    SDL_QueryTexture(target, nullptr, nullptr, &w, &h);
    if (lastFrame_) SDL_QueryTexture(lastFrame_, nullptr, nullptr, &lw, &lh);
    if (!lastFrame_ || lw != w || lh != h) {
        if (lastFrame_) SDL_DestroyTexture(lastFrame_);
        lastFrame_ = SDL_CreateTexture(r_, kRenderTargetFormat, SDL_TEXTUREACCESS_TARGET, w, h);
        if (!lastFrame_) return;
    }
    float sx = 1, sy = 1;
    SDL_RenderGetScale(r_, &sx, &sy);
    SDL_SetRenderTarget(r_, lastFrame_);
    SDL_RenderSetScale(r_, 1, 1);
    SDL_RenderCopy(r_, target, nullptr, nullptr);
    SDL_SetRenderTarget(r_, target);
    SDL_RenderSetScale(r_, sx, sy);
}

void Editor::startSwitchFx() {
    if (reduceMotion_ || !lastFrame_) return;
    std::swap(fxFrame_, lastFrame_);  // the old look; lastFrame_ is refilled after the sweep
    fxTicks_ = kFxTicks;
    playSE(MenuSound::Confirm);
}

// Left to right, the old picture gives way column by column (eased), with a bright line and a few sparkles on the
// wave front.
void Editor::drawSwitchFx() {
    if (!fxFrame_) return;
    const int ww = screenLayout().worldW, wh = screenLayout().worldH;
    const double t = 1.0 - static_cast<double>(fxTicks_) / kFxTicks;
    const double eased = t * t * (3 - 2 * t);
    const int front = static_cast<int>(eased * (ww + 8));
    int tw = 0, th = 0;
    SDL_QueryTexture(fxFrame_, nullptr, nullptr, &tw, &th);
    if (front < ww && tw > 0) {
        const double k = static_cast<double>(tw) / ww;
        SDL_Rect src{static_cast<int>(front * k), 0, tw - static_cast<int>(front * k), th};
        SDL_Rect dst{front, 0, ww - front, wh};
        SDL_RenderCopy(r_, fxFrame_, &src, &dst);
    }
    SDL_SetRenderDrawBlendMode(r_, SDL_BLENDMODE_BLEND);
    fillRect(r_, {front - 2, 0, 3, wh}, 0xFF, 0xFF, 0xFF, 0xC0);
    fillRect(r_, {front - 6, 0, 4, wh}, 0xFF, 0xF0, 0xA0, 0x50);
    for (int i = 0; i < 10; ++i) {  // sparkles: fixed rows, flickering with the frame
        const int y = (i * 53 + static_cast<int>(ticks_) * 7) % std::max(1, wh);
        if ((i + ticks_ / 2) % 3 == 0) continue;
        fillRect(r_, {front - 1 + (i % 3) - 1, y, 2, 2}, 0xFF, 0xFF, 0xFF, 0xFF);
    }
}

}  // namespace mvr
