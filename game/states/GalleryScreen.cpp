#include "game/states/GalleryScreen.h"
#include "engine/render/RenderTarget.h"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include "engine/platform/GamePad.h"
#include "engine/platform/Screen.h"
#include "engine/platform/Vfs.h"

namespace mvr {

namespace {
using kit::FRect;
using kit::Icon;
constexpr float kM = 12, kGap = 6, kSmall = 13.0f / 3, kBody = 14.0f / 3, kCardGap = 5, kMinCardW = 80;
constexpr int kThumbW = 192, kThumbH = 120;  // the cached picture of a card (any screenshot, fitted inside)

// A screenshot loaded, then drawn into a small target texture so the full picture is not kept. Falls back to the picture itself
// when the renderer has no render targets.
SDL_Texture* makeThumb(SDL_Renderer* r, const std::string& path) {
    SDL_Texture* full = vfs::loadTexture(r, path);
    if (!full) return nullptr;
    int w = 0, h = 0;
    SDL_QueryTexture(full, nullptr, nullptr, &w, &h);
    SDL_Texture* t = (w > 0 && h > 0) ? SDL_CreateTexture(r, mvr::kRenderTargetFormat, SDL_TEXTUREACCESS_TARGET, kThumbW, kThumbH) : nullptr;
    if (!t) return full;
    SDL_Texture* prev = SDL_GetRenderTarget(r);
    float sx = 1, sy = 1;
    SDL_Rect vp{}, clip{};
    SDL_RenderGetScale(r, &sx, &sy);
    SDL_RenderGetViewport(r, &vp);
    const bool hadClip = SDL_RenderIsClipEnabled(r) == SDL_TRUE;
    if (hadClip) SDL_RenderGetClipRect(r, &clip);
    SDL_SetRenderTarget(r, t);
    SDL_RenderSetClipRect(r, nullptr);
    SDL_RenderSetViewport(r, nullptr);
    SDL_RenderSetScale(r, 1, 1);
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 0);
    SDL_RenderClear(r);
    const float sc = std::min(static_cast<float>(kThumbW) / w, static_cast<float>(kThumbH) / h);
    const SDL_FRect dst{(kThumbW - w * sc) / 2, (kThumbH - h * sc) / 2, w * sc, h * sc};
    SDL_RenderCopyF(r, full, nullptr, &dst);
    SDL_SetRenderTarget(r, prev);
    SDL_RenderSetViewport(r, vp.w > 0 ? &vp : nullptr);
    SDL_RenderSetScale(r, sx, sy);
    if (hadClip) SDL_RenderSetClipRect(r, &clip);
    SDL_DestroyTexture(full);
    return t;
}
}  // namespace

bool GalleryScreen::canOpenFolder() {
#if defined(__3DS__) || defined(__ANDROID__) || defined(__SWITCH__) || defined(__WIIU__) || defined(__wii__)
    return false;
#else
    return true;
#endif
}

void GalleryScreen::open(const std::string& shotsDir) {
    freeThumbs();
    dir_ = shotsDir;
    shots_ = gallery::scanShots(shotsDir);  // the folder only: nothing else is read until a card is drawn
    thumbs_.assign(shots_.size(), nullptr);
    thumbTried_.assign(shots_.size(), 0);
    active_ = true;
    pendingBack_ = viewing_ = confirm_ = false;
    pendingClick_ = -1;
    pendingBtn_ = -2;
    sel_ = 0;
    btn_ = kBtnNone;
    scroll_ = 0;
    anim::cue(UiSfx::Pop);
}

void GalleryScreen::freeThumbs() {
    for (SDL_Texture*& t : thumbs_)
        if (t) { SDL_DestroyTexture(t); t = nullptr; }
    if (full_) { SDL_DestroyTexture(full_); full_ = nullptr; }
    fullPath_.clear();
}

void GalleryScreen::close() {
    active_ = false;
    viewing_ = confirm_ = false;
    freeThumbs();
}

int GalleryScreen::thumbsLoaded() const {
    int n = 0;
    for (const SDL_Texture* t : thumbs_) n += t ? 1 : 0;
    return n;
}

void GalleryScreen::select(int index) {
    if (shots_.empty()) return;
    index = std::clamp(index, 0, static_cast<int>(shots_.size()) - 1);
    if (index != sel_) anim::cue(UiSfx::Move);
    sel_ = index;
    const float rowH = cardH_ + kCardGap;
    const float top = (sel_ / std::max(1, cols_)) * rowH, bottom = top + cardH_;
    if (top < scroll_) scroll_ = top;
    else if (bottom > scroll_ + viewH_) scroll_ = bottom - viewH_;
    scroll_ = std::max(0.0f, scroll_);
}

void GalleryScreen::askDelete() {
    if (!active_ || shots_.empty() || confirm_) return;
    confirm_ = true;
    confirmYes_ = false;  // the answer starts on No
    anim::cue(UiSfx::Pop);
}

void GalleryScreen::deleteSelected() {
    if (shots_.empty()) return;
    std::error_code ec;
    std::filesystem::remove(std::filesystem::u8path(shots_[static_cast<size_t>(sel_)].path), ec);
    if (ec) return;
    if (thumbs_[static_cast<size_t>(sel_)]) SDL_DestroyTexture(thumbs_[static_cast<size_t>(sel_)]);
    shots_.erase(shots_.begin() + sel_);
    thumbs_.erase(thumbs_.begin() + sel_);
    thumbTried_.erase(thumbTried_.begin() + sel_);
    if (full_) { SDL_DestroyTexture(full_); full_ = nullptr; }
    fullPath_.clear();
    if (shots_.empty()) viewing_ = false;
    sel_ = std::clamp(sel_, 0, std::max(0, static_cast<int>(shots_.size()) - 1));
    anim::cue(UiSfx::Back);
}

void GalleryScreen::openFolder() const {
    if (!canOpenFolder()) return;
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::u8path(dir_), ec);
    std::string abs = std::filesystem::absolute(std::filesystem::u8path(dir_), ec).generic_string();
    for (size_t p; (p = abs.find(' ')) != std::string::npos;) abs.replace(p, 1, "%20");
    SDL_OpenURL(("file:///" + abs).c_str());
}

GalleryScreen::Action GalleryScreen::update(const UiInput& in) {
    if (!active_) return Action::None;
    if (pendingBack_) {
        pendingBack_ = false;
        anim::cue(UiSfx::Back);
        if (viewing_) { viewing_ = false; return Action::None; }
        return Action::Back;
    }
    if (pendingClick_ >= 0) { sel_ = pendingClick_; viewing_ = true; pendingClick_ = -1; btn_ = kBtnNone; anim::cue(UiSfx::Pop); }
    if (pendingBtn_ != -2) {
        const int b = pendingBtn_;
        pendingBtn_ = -2;
        if (b == kBtnDelete) askDelete();
        else if (b == kBtnFolder) openFolder();
    }
    if (confirm_) {  // Delete this screenshot?  starts on No
        if (in.left || in.right || in.up || in.down) { confirmYes_ = !confirmYes_; anim::cue(UiSfx::Move); }
        if (in.cancel) { confirm_ = false; anim::cue(UiSfx::Back); }
        else if (in.confirm) { confirm_ = false; if (confirmYes_) deleteSelected(); else anim::cue(UiSfx::Back); }
        return Action::None;
    }
    if (in.cancel) {
        anim::cue(UiSfx::Back);
        if (viewing_) { viewing_ = false; btn_ = kBtnNone; return Action::None; }
        return Action::Back;
    }
    if (viewing_) {
        if (in.prevTab) select(sel_ - 1);
        if (in.nextTab) select(sel_ + 1);
        if (btn_ == kBtnNone) {
            if (in.left) select(sel_ - 1);
            if (in.right) select(sel_ + 1);
            if (in.down) btn_ = kBtnDelete;
        } else {
            if (in.left) btn_ = std::max<int>(kBtnDelete, btn_ - 1);
            if (in.right && canOpenFolder()) btn_ = std::min<int>(kBtnFolder, btn_ + 1);
            if (in.up) btn_ = kBtnNone;
            if (in.confirm) { if (btn_ == kBtnDelete) askDelete(); else openFolder(); }
        }
        return Action::None;
    }
    if (shots_.empty()) { if (in.nextTab) openFolder(); return Action::None; }
    const int c = std::max(1, cols_), n = static_cast<int>(shots_.size());
    if (in.left) select(sel_ - 1);
    if (in.right) select(sel_ + 1);
    if (in.up && sel_ - c >= 0) select(sel_ - c);
    if (in.down && sel_ + c < n) select(sel_ + c);
    if (in.nextTab) openFolder();
    if (in.confirm) { viewing_ = true; btn_ = kBtnNone; anim::cue(UiSfx::Pop); }
    return Action::None;
}

void GalleryScreen::wheel(int dy) {
    if (viewing_ || confirm_) return;
    scroll_ = std::max(0.0f, scroll_ - dy * (cardH_ + kCardGap));
}

void GalleryScreen::pointer(int uiX, int uiY, bool click) {
    const float k = static_cast<float>(screenLayout().uiScale) / kit::scaleFor(screenLayout().outH);
    px_ = uiX * k;
    py_ = uiY * k;
    if (!click) return;
    if (confirm_) {
        if (yes_.contains(px_, py_)) { confirm_ = false; deleteSelected(); }
        else if (no_.contains(px_, py_)) { confirm_ = false; anim::cue(UiSfx::Back); }
        return;
    }
    if (back_.contains(px_, py_)) { pendingBack_ = true; return; }
    if (viewing_) {
        if (delete_.contains(px_, py_)) pendingBtn_ = kBtnDelete;
        else if (folder_.contains(px_, py_)) pendingBtn_ = kBtnFolder;
        else if (prev_.contains(px_, py_)) select(sel_ - 1);
        else if (next_.contains(px_, py_)) select(sel_ + 1);
        return;
    }
    if (folder_.contains(px_, py_)) { pendingBtn_ = kBtnFolder; return; }
    for (size_t i = 0; i < cardRects_.size(); ++i)
        if (cardRects_[i].contains(px_, py_)) { pendingClick_ = cardIdx_[i]; return; }
}

// The thumbnail of a card; loads at most one per frame and each picture once.
SDL_Texture* GalleryScreen::thumb(SDL_Renderer* r, int index, bool allowLoad) {
    const size_t i = static_cast<size_t>(index);
    if (thumbs_[i] || thumbTried_[i] || !allowLoad || loadedThisFrame_) return thumbs_[i];
    loadedThisFrame_ = true;
    thumbTried_[i] = 1;
    thumbs_[i] = makeThumb(r, shots_[i].path);
    return thumbs_[i];
}

void GalleryScreen::draw(SDL_Renderer* r, const UiSkin& skin) {
    kit::loadFonts(r);
    kit::setPixelFont(&skin);
    const kit::Canvas cv = kit::begin(r);
    const kit::Look& L = kit::look();
    loadedThisFrame_ = false;
    kit::fill(r, {0, 0, cv.w, cv.h}, kit::withAlpha(L.bg, 0.94f));

    const float hx = std::max(kM, kit::backRect().r() + 6);  // right of the shared Back (design pass)
    const FRect head{hx, 8, cv.w - hx - kM, 26};
    kit::panel(r, head);
    kit::icon(r, Icon::Gallery, head.x + 14, head.cy(), 14, L.accent, true);
    kit::textMid(r, "Screenshots", head.x + 28, head.y, head.h, 9.0f, L.text, kit::Align::Left, kit::Weight::Heavy);
    const std::string sub = std::to_string(shots_.size()) + (shots_.size() == 1 ? " screenshot" : " screenshots");
    kit::textMid(r, sub, head.r() - 8, head.y, head.h, kSmall, L.textDim, kit::Align::Right);

    const float footH = 24, top = head.b() + kGap, bottom = cv.h - footH - kGap;
    const FRect body{kM, top, cv.w - 2 * kM, bottom - top};
    kit::panel(r, body);
    cardRects_.clear();
    cardIdx_.clear();
    prev_ = next_ = delete_ = folder_ = yes_ = no_ = {};

    if (shots_.empty()) {
        kit::icon(r, Icon::Gallery, body.cx(), body.cy() - 14, 20, L.textDim);
        // N-8 (review): a pad / remote has no F12; the pause menu's Screenshot is its way.
        kit::textMid(r, kit::fit(PadPrompts::active ? "No screenshots yet. Pause the game and pick Screenshot to take one."
                                                    : "No screenshots yet. Press F12 in the game to take one.", kBody, body.w - 20), body.cx(), body.cy() + 2, 12, kBody, L.textDim,
                     kit::Align::Center);
    } else if (!viewing_) {
        const float avail = body.w - 12;
        cols_ = std::max(1, static_cast<int>((avail + kCardGap) / (kMinCardW + kCardGap)));
        const float cw = (avail - kCardGap * (cols_ - 1)) / cols_, ch = cw * kThumbH / kThumbW + 11;
        cardH_ = ch;
        viewH_ = body.h - 8;
        const int rows = (static_cast<int>(shots_.size()) + cols_ - 1) / cols_;
        const float maxScroll = std::max(0.0f, rows * (ch + kCardGap) - kCardGap - viewH_);
        scroll_ = std::clamp(scroll_, 0.0f, maxScroll);
        const float eased = std::clamp(anim::ease(anim::id("shots.scroll"), scroll_, anim::kSnappy), 0.0f, maxScroll);
        SDL_Rect old{};
        const bool had = SDL_RenderIsClipEnabled(r) == SDL_TRUE;
        if (had) SDL_RenderGetClipRect(r, &old);
        const SDL_Rect clip{static_cast<int>(std::floor(body.x)), static_cast<int>(std::floor(body.y + 4)), static_cast<int>(std::ceil(body.w)),
                            static_cast<int>(std::ceil(viewH_))};  // in UI units, like the render scale
        SDL_RenderSetClipRect(r, &clip);
        for (int i = 0; i < static_cast<int>(shots_.size()); ++i) {
            const int row = i / cols_, col = i % cols_;
            const FRect card{body.x + 6 + col * (cw + kCardGap), body.y + 4 + row * (ch + kCardGap) - eased, cw, ch};
            if (card.b() < body.y || card.y > body.b()) continue;
            const bool on = i == sel_;
            kit::roundFill(r, card, kit::rCard, on ? kit::withAlpha(L.accent, 0.9f) : card.contains(px_, py_) ? L.hover : kit::withAlpha(L.bg, 0.5f));
            const FRect pic{card.x + 2, card.y + 2, card.w - 4, card.h - 13};
            SDL_Texture* t = thumb(r, i, true);
            if (t) {
                const float sc = std::min(pic.w / kThumbW, pic.h / kThumbH);
                const SDL_FRect dst{pic.cx() - kThumbW * sc / 2, pic.cy() - kThumbH * sc / 2, kThumbW * sc, kThumbH * sc};
                SDL_RenderCopyF(r, t, nullptr, &dst);
            } else {
                kit::icon(r, Icon::Picture, pic.cx(), pic.cy(), 10, L.textDim);
            }
            kit::textMid(r, kit::fit(shots_[static_cast<size_t>(i)].file, 4.0f, card.w - 4), card.cx(), card.b() - 10, 9, 4.0f, on ? L.accentText : L.textDim,
                         kit::Align::Center);
            const float vy0 = std::max(card.y, body.y + 4), vy1 = std::min(card.b(), body.y + 4 + viewH_);
            if (vy1 > vy0) { cardRects_.push_back({card.x, vy0, card.w, vy1 - vy0}); cardIdx_.push_back(i); }
        }
        if (had) SDL_RenderSetClipRect(r, &old);
        else SDL_RenderSetClipRect(r, nullptr);
        if (maxScroll > 0) {
            const float th = std::max(10.0f, viewH_ * viewH_ / (viewH_ + maxScroll));
            kit::roundFill(r, {body.r() - 4, body.y + 4 + (viewH_ - th) * (eased / maxScroll), 1.5f, th}, 0.75f, kit::withAlpha(L.textDim, 0.6f));
        }
    } else {  // one picture, full size (fitted)
        const gallery::ShotEntry& s = shots_[static_cast<size_t>(sel_)];
        if (fullPath_ != s.path) {
            if (full_) { SDL_DestroyTexture(full_); full_ = nullptr; }
            fullPath_ = s.path;
            full_ = vfs::loadTexture(r, s.path);
            fullW_ = fullH_ = 0;
            if (full_) SDL_QueryTexture(full_, nullptr, nullptr, &fullW_, &fullH_);
        }
        const FRect pic{body.x + 22, body.y + 6, body.w - 44, body.h - 24};
        if (full_ && fullW_ > 0 && fullH_ > 0) {
            const float sc = std::min(pic.w / fullW_, pic.h / fullH_);
            const SDL_FRect dst{pic.cx() - fullW_ * sc / 2, pic.cy() - fullH_ * sc / 2, fullW_ * sc, fullH_ * sc};
            kit::shadow(r, {dst.x, dst.y, dst.w, dst.h}, kit::rCard, 2);
            SDL_RenderCopyF(r, full_, nullptr, &dst);
        } else {
            kit::textMid(r, "Could not open this picture.", pic.x, pic.cy() - 6, 12, kBody, L.warn);
        }
        kit::textMid(r, kit::fit(s.file + "   " + std::to_string(fullW_) + " x " + std::to_string(fullH_) + "   " + std::to_string(s.size / 1024) + " KB   (" +
                                     std::to_string(sel_ + 1) + " / " + std::to_string(shots_.size()) + ")", kSmall, body.w - 20),
                     body.cx(), body.b() - 14, 10, kSmall, L.textDim, kit::Align::Center);
        prev_ = {body.x, body.y, 20, body.h};
        next_ = {body.r() - 20, body.y, 20, body.h};
        if (sel_ > 0) kit::icon(r, Icon::Left, prev_.cx(), prev_.cy(), 12, prev_.contains(px_, py_) ? L.accent : L.textDim);
        if (sel_ + 1 < static_cast<int>(shots_.size())) kit::icon(r, Icon::Right, next_.cx(), next_.cy(), 12, next_.contains(px_, py_) ? L.accent : L.textDim);
    }

    // footer
    const FRect foot{0, cv.h - footH, cv.w, footH};
    kit::fill(r, foot, kit::withAlpha(L.panel, 0.92f));
    kit::fill(r, {0, foot.y, cv.w, 0.4f}, L.border);
    back_ = kit::backRect();  // the shared Back, top-left (design pass)
    kit::backButton(r, {back_.contains(px_, py_), false, false, false});
    float bx = kM;  // the footer buttons start at the left edge (Back sits top-left now; review)
    if (viewing_ && !shots_.empty()) {
        delete_ = {bx, foot.y + 3, 50, footH - 6};
        kit::button(r, anim::id("shots.del"), delete_, "Delete", false, {delete_.contains(px_, py_), false, btn_ == kBtnDelete && !confirm_, false}, Icon::Trash);
        bx = delete_.r() + kGap;
    }
    if (canOpenFolder()) {
        folder_ = {bx, foot.y + 3, 70, footH - 6};
        kit::button(r, anim::id("shots.folder"), folder_, "Open folder", false, {folder_.contains(px_, py_), false, btn_ == kBtnFolder && !confirm_, false}, Icon::Folder);
        bx = folder_.r() + kGap;
    }
    // N-8: pad / TV remote words when a pad is in use (the Delete button stays on screen for a remote)
    const std::string ok = Prompt::label(Prompt::Confirm), back = Prompt::label(Prompt::Back);
    const std::string hint = cv.pixel ? (viewing_ ? "Left / Right picture" : PadPrompts::active ? ok + ": view" : std::string("Enter: view"))
                             : PadPrompts::active ? (viewing_ ? "Left / Right: picture   " + back + ": back" : Prompt::move() + ": choose   " + ok + ": view   " + back + ": back")
                                                  : (viewing_ ? "Left / Right: picture   Delete: delete   Esc: back" : "Arrows: choose   Enter: view   Esc: back");
    if (bx + 60 < cv.w - kM)
        kit::textMid(r, kit::fit(hint, kSmall, cv.w - kM - bx - 4, kit::Weight::Bold), cv.w - kM, foot.y, footH, kSmall, L.textDim, kit::Align::Right,
                     kit::Weight::Bold);

    if (confirm_ && !shots_.empty()) {
        kit::fill(r, {0, 0, cv.w, cv.h}, kit::withAlpha(L.bg, 0.6f));
        const FRect box{cv.w / 2 - 80, cv.h / 2 - 32, 160, 64};
        kit::panel(r, box);
        kit::textMid(r, "Delete this screenshot?", box.cx(), box.y + 6, 14, 6.0f, L.text, kit::Align::Center, kit::Weight::Heavy);
        kit::textMid(r, kit::fit(shots_[static_cast<size_t>(sel_)].file, kSmall, box.w - 12), box.cx(), box.y + 20, 10, kSmall, L.textDim, kit::Align::Center);
        yes_ = {box.x + 16, box.b() - 24, 56, 16};
        no_ = {box.r() - 72, box.b() - 24, 56, 16};
        kit::button(r, anim::id("shots.yes"), yes_, "Delete", false, {yes_.contains(px_, py_), false, confirmYes_, false}, Icon::Trash);
        kit::button(r, anim::id("shots.no"), no_, "Keep", true, {no_.contains(px_, py_), false, !confirmYes_, false});
    }
    kit::end(r);
}

}  // namespace mvr
