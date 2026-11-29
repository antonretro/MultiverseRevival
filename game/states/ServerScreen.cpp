#include "game/states/ServerScreen.h"
#include <SDL.h>
#include <algorithm>
#include "game/ui/Hud.h"

namespace mvr {

namespace {
constexpr int kW = Hud::kScreenW, kH = Hud::kScreenH;
constexpr unsigned kGrey = 0xFFB0B0B0;
constexpr unsigned kYellow = UiColor::TextFocus;
constexpr unsigned kRed = 0xFFFF6050;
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
    menu_.layout(kW / 2 - 100, 34, 200, 11, 2);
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
    pendingMove_ = pendingClick_ = false;
    sound_.clear();
}

void ServerScreen::setCurrent(const std::string& url) {
    current_ = url;
    const int focus = menu_.focus();
    rebuild();
    menu_.setFocus(std::min(focus, static_cast<int>(menu_.items.size()) - 1));
}

void ServerScreen::pointer(int x, int y, bool click) {
    if (editing_) return;
    const bool moved = ptrX_ >= 0 && (x != ptrX_ || y != ptrY_);
    ptrX_ = x;
    ptrY_ = y;
    if (!moved && !click) return;
    const int i = menu_.hit(x, y);
    if (i < 0) return;
    if (i != menu_.focus()) { menu_.setFocus(i); pendingMove_ = true; }
    if (click) pendingClick_ = true;
}

ServerScreen::Action ServerScreen::update(const UiInput& input) {
    sound_.clear();
    if (editing_) { pendingClick_ = pendingMove_ = false; return Action::None; }  // the keyboard owns the screen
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
    const UiRect win{40, 14, kW - 80, kH - 28};
    drawWindow(r, skin, win, "SERVER");
    skin.text(r, "Where levels are shared. * = in use", kW / 2, win.y + 13, kGrey, BitmapFont::Align::Center);
    menu_.draw(r, skin);
    const int below = menu_.bounds().y + menu_.bounds().h + 6;
    const size_t maxChars = static_cast<size_t>((win.w - 24) / 8);
    auto clip = [&](const std::string& t) { return t.size() > maxChars ? t.substr(0, maxChars - 1) + "." : t; };
    if (editing_) {
        const UiRect box{win.x + 10, below, win.w - 20, 14};
        SDL_SetRenderDrawColor(r, 0, 0, 0, 0xFF);
        SDL_Rect rc{box.x, box.y, box.w, box.h};
        SDL_RenderFillRect(r, &rc);
        std::string shown = draft_;
        const size_t fit = static_cast<size_t>((box.w - 12) / 8) - 1;
        if (shown.size() > fit) shown = "..." + shown.substr(shown.size() - (fit - 3));
        skin.text(r, shown + ((SDL_GetTicks() / 400) % 2 ? "_" : " "), box.x + 4, box.y + 3, UiColor::Text);
        skin.text(r, "Paste or type the address. Enter = use it, Esc = cancel", kW / 2, box.y + 18, kGrey, BitmapFont::Align::Center);
    } else {
        skin.text(r, clip("Now: " + current_), win.x + 10, below, serverIsSecure(current_) ? UiColor::Text : kYellow);
        if (!serverIsSecure(current_) && !current_.empty()) skin.text(r, "http is not encrypted", win.x + 10, below + 10, kYellow);
    }
    if (!status_.empty()) {
        const bool bad = status_.find("OK") != 0 && status_.find("Saved") != 0 && status_.find("Asking") != 0;
        // wrap the status over up to three lines
        int y = below + (editing_ ? 30 : 22);
        std::string rest = status_;
        for (int line = 0; line < 3 && !rest.empty(); ++line) {
            std::string part = rest.substr(0, maxChars);
            if (rest.size() > maxChars) {
                const size_t sp = part.rfind(' ');
                if (sp != std::string::npos && sp > maxChars / 2) part.resize(sp);
            }
            skin.text(r, part, win.x + 10, y, bad ? kRed : kYellow);
            y += 9;
            rest.erase(0, part.size());
            while (!rest.empty() && rest[0] == ' ') rest.erase(0, 1);
        }
    }
}

}  // namespace mvr
