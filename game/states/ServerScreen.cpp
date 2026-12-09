#include "game/states/ServerScreen.h"
#include "engine/platform/GamePad.h"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include "game/ui/Hud.h"

namespace mvr {

namespace {
constexpr size_t kMaxDraft = 200;
}  // namespace

void ServerScreen::rebuild() {
    menu_ = UiMenu{};
    for (const KnownServer& s : servers_) menu_.add((s.url == current_ ? "* " : "  ") + s.name);
    // A custom address that is not in the list shows up as its own row so the current choice is always visible.
    const bool listed = std::any_of(servers_.begin(), servers_.end(), [&](const KnownServer& s) { return s.url == current_; });
    if (!listed && !current_.empty()) menu_.add("* " + serverHost(current_));
    menu_.add("Custom address...");
    menu_.add("Test connection");
    menu_.add("Back");
}

void ServerScreen::open(std::vector<KnownServer> servers, const std::string& current) {
    servers_ = std::move(servers);
    current_ = current;
    chosen_.clear();
    status_.clear();
    draft_.clear();
    editing_ = false;
    rebuild();
    menu_.setFocus(0);
    ptrX_ = ptrY_ = -1;
    pendingMove_ = pendingClick_ = pendingSubmit_ = pendingCancel_ = false;
    top_ = 0;
    rim_.hide();
    chrome_.open();
    hits_.valid = false;
    sound_.clear();
}

void ServerScreen::setCurrent(const std::string& url) {
    current_ = url;
    const int focus = menu_.focus();
    rebuild();
    menu_.setFocus(std::min(focus, static_cast<int>(menu_.items.size()) - 1));
}

void ServerScreen::pointer(int x, int y, bool click) {
    const bool moved = ptrX_ >= 0 && (x != ptrX_ || y != ptrY_);
    ptrX_ = x;
    ptrY_ = y;
    pane::toKit(x, y, px_, py_);
    if (!hits_.valid || (!moved && !click)) return;
    if (editing_) {  // the footer shows Cancel and Use while typing
        if (click && hits_.btn.size() == 2) {
            if (hits_.btn[0].contains(px_, py_)) pendingCancel_ = true;
            if (hits_.btn[1].contains(px_, py_)) pendingSubmit_ = true;
        }
        return;
    }
    const int n = static_cast<int>(menu_.items.size());
    int hit = -1;
    for (size_t i = 0; i < hits_.row.size(); ++i)
        if (hits_.row[i].contains(px_, py_)) hit = static_cast<int>(i) + static_cast<int>(top_);
    for (size_t i = 0; i < hits_.btn.size(); ++i)
        if (hits_.btn[i].contains(px_, py_)) hit = n - 3 + static_cast<int>(i);
    if (hit < 0) return;
    if (hit != menu_.focus()) { menu_.setFocus(hit); pendingMove_ = true; }
    if (click) pendingClick_ = true;
}

ServerScreen::Action ServerScreen::update(const UiInput& input) {
    sound_.clear();
    if (editing_) {  // the keyboard owns the screen; a pad's A / B (menu confirm / cancel) are Use / Cancel
        pendingClick_ = pendingMove_ = false;
        if (pendingSubmit_ || input.confirm) { pendingSubmit_ = false; return submitEdit(); }
        if (pendingCancel_ || input.cancel) { pendingCancel_ = false; cancelEdit(); }
        return Action::None;
    }
    pendingSubmit_ = pendingCancel_ = false;
    UiInput in = input;
    if (pendingClick_) in.confirm = true;
    const bool moved = pendingMove_;
    pendingClick_ = pendingMove_ = false;
    if (moved) sound_ = MenuSound::Move;
    const int item = menu_.focus();
    const UiMenu::Event e = menu_.update(in);
    if (e == UiMenu::Event::Cancelled) return Action::Back;
    cue(e);
    if (e != UiMenu::Event::Activated) return Action::None;
    const int n = static_cast<int>(menu_.items.size());
    if (item == n - 1) return Action::Back;
    if (item == n - 2) return Action::Test;
    if (item == n - 3) {  // Custom address...
        editing_ = true;
        draft_.clear();
        status_.clear();
        SDL_StartTextInput();
        return Action::None;
    }
    if (item < static_cast<int>(servers_.size())) {
        chosen_ = servers_[static_cast<size_t>(item)].url;
        return Action::Use;
    }
    return Action::None;  // the "current custom address" row: already in use
}
void ServerScreen::typeText(const std::string& utf8) {
    if (!editing_) return;
    for (unsigned char c : utf8)
        if (c > ' ' && c < 127 && draft_.size() < kMaxDraft) draft_ += static_cast<char>(c);
}

void ServerScreen::backspace() {
    if (editing_ && !draft_.empty()) draft_.pop_back();
}

ServerScreen::Action ServerScreen::submitEdit() {
    if (!editing_) return Action::None;
    std::string error;
    const std::string url = normalizeServerUrl(draft_, error);
    if (url.empty()) { status_ = error; return Action::None; }
    chosen_ = url;
    editing_ = false;
    SDL_StopTextInput();
    return Action::Use;
}

void ServerScreen::cancelEdit() {
    if (!editing_) return;
    editing_ = false;
    status_.clear();
    SDL_StopTextInput();
}

void ServerScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    const kit::Canvas cv = chrome_.start(r, skin);
    const kit::Look& L = kit::look();
    const bool pixel = cv.pixel;
    const float headH = pixel ? 20.0f : 64.0f / 3, bh = pane::buttonH(), gap = 4;
    const int n = static_cast<int>(menu_.items.size());
    const int serverRows = std::max(0, n - 3);
    const float rowH = pixel ? 18.0f : 17.0f;
    const int shownRows = std::max(1, std::min(serverRows, pixel ? 4 : 5));
    // footer buttons: Custom address / Test connection / Back, or Cancel / Use while typing
    std::vector<pane::Btn> btns;
    if (editing_) btns = {{"Cancel", kit::Icon::Close, false}, {"Use this address", kit::Icon::Check, true}};
    else btns = {{"Custom address...", kit::Icon::Plus, false}, {"Test connection", kit::Icon::Cloud, true}};  // Back: the shared one
    const float W = pixel ? cv.w - 16 : 320;
    const float footInner = pane::buttonsHeight(btns, W - 16, bh, gap);
    const float cardH = pixel ? 44.0f : 50.0f;
    const float descH = pixel ? 15.0f : 12;  // the pixel font is taller: the description no longer touches the first row
    const float H = std::min(cv.h - (pixel ? 8.0f : 24.0f), headH + 6 + descH + shownRows * rowH + 6 + cardH + 8 + footInner + 12);
    chrome_.setBack(true);  // the shared Back, top-left (design pass)
    const pane::Frame f = chrome_.shell(r, W, H, headH, footInner + 12);
    chrome_.title(r, f, kit::Icon::Cloud, "Server");

    Hits h;
    h.win = f.win;
    h.rowH = rowH;
    const float x0 = f.body.x + 8, w0 = f.body.w - 16;
    float y = f.body.y + 6;
    kit::textMid(r, kit::fit("Where levels are shared. The check marks the one in use.", pane::kSmall, w0), x0, y, descH, pane::kSmall, L.textDim, kit::Align::Left, kit::Weight::Bold);
    y += descH;
    // server rows (the first n - 3 menu items)
    top_ = std::clamp(top_, 0.0f, static_cast<float>(std::max(0, serverRows - shownRows)));
    if (!editing_ && menu_.focus() < serverRows) {
        const int fo = menu_.focus();
        if (fo < static_cast<int>(top_)) top_ = static_cast<float>(fo);
        if (fo >= static_cast<int>(top_) + shownRows) top_ = static_cast<float>(fo - shownRows + 1);
    }
    const int first = static_cast<int>(top_);
    for (int k = 0; k < shownRows && first + k < serverRows; ++k) {
        const int i = first + k;
        const kit::FRect rc{x0, y + k * rowH, w0, rowH};
        h.row.push_back(rc);
        const std::string& label = menu_.items[static_cast<size_t>(i)].label;
        const bool inUse = label.rfind("* ", 0) == 0;
        const std::string name = label.size() > 2 ? label.substr(2) : label;
        const bool foc = !editing_ && menu_.focus() == i, hov = hits_.valid && !editing_ && rc.contains(px_, py_);
        kit::propRow(r, anim::id("srv.row", static_cast<uint32_t>(i) + 1), rc.inset(0, 0.4f), {hov, false, false, false});
        if (inUse) kit::icon(r, kit::Icon::Check, rc.x + 9, rc.cy(), 8, L.accent, true);
        else kit::circle(r, rc.x + 9, rc.cy(), 1.3f, kit::withAlpha(L.textDim, 0.5f));
        const std::string host = i < static_cast<int>(servers_.size()) ? serverHost(servers_[static_cast<size_t>(i)].url) : std::string("custom address");
        const float hw = pixel ? 0.0f : std::min(110.0f, kit::textW(host, pane::kSmall) + 4);
        kit::textMid(r, kit::fit(name, pane::kBody, rc.w - 26 - hw - 8, kit::Weight::Bold), rc.x + 20, rc.y, rc.h, pane::kBody, foc ? L.textBright : L.text,
                     kit::Align::Left, kit::Weight::Bold);
        if (!pixel) kit::textMid(r, kit::fit(host, pane::kSmall, hw), rc.r() - 6, rc.y, rc.h, pane::kSmall, L.textDim, kit::Align::Right);
    }
    if (serverRows > shownRows) {
        const kit::FRect tr{x0 + w0 - 2, y + 2, 2, shownRows * rowH - 4};
        pane::scrollbar(r, tr, top_, static_cast<float>(shownRows), static_cast<float>(serverRows), false);
    }
    y += shownRows * rowH + 6;
    // the card: the address in use + security + test result, or the address box while typing
    const kit::FRect card{x0, y, w0, cardH};
    kit::panel(r, card);
    const kit::FRect ci = card.inset(8, 5);
    if (editing_) {
        const kit::FRect box{ci.x, ci.y, ci.w, 15};
        kit::roundFill(r, box, kit::rSmall, L.bg);
        kit::roundFrame(r, box, kit::rSmall, 1.0f, L.accent);
        std::string shown = draft_;
        const float maxW = box.w - 12;
        while (shown.size() > 3 && kit::textW(shown, pane::kBody) > maxW) shown.erase(0, 1);
        if (shown.size() < draft_.size()) shown = "..." + shown.substr(std::min<size_t>(3, shown.size()));
        const float tx = box.x + 6;
        kit::textMid(r, shown, tx, box.y, box.h, pane::kBody, L.text);
        if (static_cast<int>(anim::now() * 2.4f) % 2 == 0) kit::fill(r, {tx + kit::textW(shown, pane::kBody) + 0.5f, box.y + 3.5f, 0.9f, box.h - 7}, L.accent);
        if (draft_.empty()) kit::textMid(r, "https://your-server.example.com", tx, box.y, box.h, pane::kBody, L.textDim);
        kit::textMid(r, kit::fit(PadPrompts::active ? Prompt::label(Prompt::Confirm) + " = use it, " + Prompt::label(Prompt::Back) + " = cancel" : std::string("Paste or type the address. Enter = use it, Esc = cancel"), pane::kSmall, ci.w), ci.x, box.b() + 2, 11, pane::kSmall, L.textDim, kit::Align::Left, kit::Weight::Bold);
        if (!status_.empty()) kit::textMid(r, kit::fit(status_, pane::kSmall, ci.w), ci.x, box.b() + 12, 11, pane::kSmall, L.danger, kit::Align::Left, kit::Weight::Bold);
    } else {
        const bool secure = serverIsSecure(current_);
        const kit::Icon ic = secure || current_.empty() ? kit::Icon::Lock : kit::Icon::Warning;
        kit::icon(r, ic, ci.x + 5, ci.y + 5.5f, 9, secure || current_.empty() ? L.ok : L.warn, true);
        kit::textMid(r, kit::fit(current_.empty() ? std::string("No server set") : current_, pane::kBody, ci.w - 16, kit::Weight::Bold), ci.x + 14, ci.y, 11, pane::kBody,
                     L.text, kit::Align::Left, kit::Weight::Bold);
        float sy = ci.y + 12;
        if (!secure && !current_.empty()) {
            kit::textMid(r, "http is not encrypted", ci.x + 14, sy, 9, pane::kSmall, L.warn, kit::Align::Left, kit::Weight::Bold);
            sy += 9;
        }
        if (!status_.empty()) {
            const bool bad = status_.find("OK") != 0 && status_.find("Saved") != 0 && status_.find("Asking") != 0;
            const int maxLines = std::max(1, static_cast<int>((card.b() - 4 - sy) / kit::lineH(pane::kSmall)));
            for (const std::string& line : pane::wrap(status_, pane::kSmall, ci.w - 2, std::min(3, maxLines), kit::Weight::Bold)) {
                kit::text(r, line, ci.x, sy, pane::kSmall, bad ? L.danger : L.ok, kit::Align::Left, kit::Weight::Bold);
                sy += kit::lineH(pane::kSmall);
            }
        }
    }
    // footer
    const kit::FRect fa{f.foot.x + 8, f.foot.y + 6, f.foot.w - 16, footInner};
    auto rects = pane::layoutButtons(btns, fa, bh, gap, true);
    if (!editing_) rects.push_back(kit::backRect(f.compact));  // menu item n - 1 (Back) = the shared Back
    h.btn = rects;
    {
        const bool bhov = !editing_ && hits_.valid && rects.back().contains(px_, py_);
        chrome_.backState({bhov, bhov && pane::mouseHeld(), false, false});
    }
    for (size_t i = 0; i < btns.size(); ++i) {
        const bool hov = hits_.valid && rects[i].contains(px_, py_);
        kit::button(r, anim::id(editing_ ? "srv.e" : "srv.b", static_cast<uint32_t>(i) + 1), rects[i], btns[i].label, btns[i].primary, {hov, hov && pane::mouseHeld(), false, false},
                    btns[i].icon);
    }
    // the one focus rim
    if (!editing_) {
        kit::FRect target;
        float rad = kit::rCard;
        const int fo = menu_.focus();
        if (fo < serverRows) {
            const int k = fo - first;
            if (k >= 0 && k < static_cast<int>(h.row.size())) target = h.row[static_cast<size_t>(k)].inset(0.3f);
        } else if (fo - (n - 3) < static_cast<int>(rects.size())) {
            target = rects[static_cast<size_t>(fo - (n - 3))];
            rad = kit::pressR(target);  // pills (Modern) / boxes (Classic)
        }
        if (target.w > 0) { rim_.to(target, !rim_.shown()); rim_.draw(r, rad, pixel); }
        else rim_.hide();
    } else {
        rim_.hide();
    }
    h.valid = true;
    hits_ = h;
    chrome_.finish(r, f);
}

}  // namespace mvr