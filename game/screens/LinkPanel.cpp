#include "game/screens/LinkPanel.h"

#include <algorithm>

#include "engine/ui/Anim.h"

namespace mvr {

void LinkPanel::open(const std::string& url) {
    url_ = url;
    code_ = qr::encode(url);  // no code for a link over 412 bytes: the text still shows
    ptrX_ = ptrY_ = -1;
    px_ = py_ = -1;
    pendingClick_ = false;
    rim_.hide();
    chrome_.open();
    active_ = true;
}

void LinkPanel::keyToUi(SDL_Keycode sym, int action, int kUp, int kDown, int kLeft, int kRight, UiInput& ui) {
    if (sym == SDLK_UP || action == kUp) ui.up = true;
    if (sym == SDLK_DOWN || action == kDown) ui.down = true;
    if (sym == SDLK_LEFT || action == kLeft) ui.left = true;
    if (sym == SDLK_RIGHT || action == kRight) ui.right = true;
    if (sym == SDLK_RETURN || sym == SDLK_z || sym == SDLK_SPACE || sym == SDLK_SELECT || sym == SDLK_KP_ENTER || sym == SDLK_MENU ||
        sym == SDLK_AUDIOPLAY)
        ui.confirm = true;
    if (sym == SDLK_ESCAPE || sym == SDLK_x || sym == SDLK_BACKSPACE || sym == SDLK_AC_BACK) ui.cancel = true;
}

void LinkPanel::pointer(int x, int y, bool click) {
    if (!active_) return;
    ptrX_ = x;
    ptrY_ = y;
    pane::toKit(x, y, px_, py_);
    if (click && closeR_.contains(px_, py_)) pendingClick_ = true;
}

void LinkPanel::update(const UiInput& in) {
    if (!active_) return;
    const bool click = pendingClick_;
    pendingClick_ = false;
    if (in.cancel || in.confirm || click) {  // Close is the only button: OK presses it
        active_ = false;
        anim::cue(UiSfx::Back);
    }
}

void LinkPanel::draw(SDL_Renderer* r, const UiSkin& skin) const {
    if (!active_) return;
    const kit::Canvas cv = chrome_.start(r, skin);
    const kit::Look& L = kit::look();
    const bool pixel = cv.pixel;
    const float pad = pixel ? 8.0f : 12.0f, bh = pane::buttonH(), gap = 6;
    const float tTitle = pixel ? pane::kBody : pane::kTitle, tBody = pane::kBody;
    const float W = std::min(cv.w - 16, 300.0f), innerW = W - 2 * pad;
    const auto sub = pane::wrap("Scan the code with your phone, or type the link:", tBody, innerW, 2, kit::Weight::Regular);
    const auto link = pane::wrap(url_, tBody, innerW, 4, kit::Weight::Bold);
    const float lh = kit::lineH(tBody) + 1.5f, titleH = kit::lineH(tTitle);
    // The code: whole modules with a 4-module white quiet zone, as large as the screen allows.
    const int mods = code_.ok() ? code_.size + 8 : 0;
    const float fixedH = pad + titleH + gap + lh * static_cast<float>(sub.size()) + gap + gap +
                         lh * static_cast<float>(link.size()) + gap + bh + pad;
    float qrSide = 0;
    if (mods > 0) qrSide = std::clamp(std::min(innerW, cv.h - 16 - fixedH), 0.0f, static_cast<float>(mods) * 3.0f);
    const float H = fixedH + qrSide;
    const pane::Frame f = chrome_.shell(r, W, H, 0, 0, 0.6f);

    const float x0 = f.win.x + pad;
    float y = f.win.y + pad;
    kit::text(r, "Open this link on your phone", x0, y, tTitle, L.text, kit::Align::Left, kit::Weight::Heavy);
    y += titleH + gap;
    for (const std::string& l : sub) {
        kit::text(r, l, x0, y + (lh - kit::lineH(tBody)) / 2, tBody, L.textDim, kit::Align::Left, kit::Weight::Regular);
        y += lh;
    }
    y += gap;
    if (qrSide > 0) {
        const float m = qrSide / static_cast<float>(mods);
        const kit::FRect box{f.win.cx() - qrSide / 2, y, qrSide, qrSide};
        kit::fill(r, box, 0xFFFFFFFF);  // white, quiet zone included: phones need the contrast in every UI theme
        SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
        for (int my = 0; my < code_.size; ++my)
            for (int mx = 0; mx < code_.size; ++mx)
                if (code_.at(mx, my))  // edges on whole pixels, shared by neighbours: no seams for the phone to misread
                    kit::fillRectPx(r, {box.x + (static_cast<float>(mx) + 4) * m, box.y + (static_cast<float>(my) + 4) * m, m, m});
        y += qrSide;
    }
    y += gap;
    for (const std::string& l : link) {
        kit::text(r, l, f.win.cx(), y + (lh - kit::lineH(tBody)) / 2, tBody, L.text, kit::Align::Center, kit::Weight::Bold);
        y += lh;
    }
    y += gap;
    const float bw = std::min(innerW, pane::buttonW({"Close", kit::Icon::Close, false}, bh));
    closeR_ = {f.win.r() - pad - bw, y, bw, bh};
    const bool hov = closeR_.contains(px_, py_);
    kit::button(r, anim::id("linkpanel.close"), closeR_, "Close", true, {hov, hov && pane::mouseHeld(), false, false}, kit::Icon::Close);
    rim_.to(closeR_, !rim_.shown());
    rim_.draw(r, kit::rSmall, pixel);
    chrome_.finish(r, f);
}

}  // namespace mvr
