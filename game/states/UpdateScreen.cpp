#include "game/states/UpdateScreen.h"
#include <algorithm>
#include "game/ui/Hud.h"

namespace mvr {

namespace {
constexpr int kW = Hud::kScreenW, kH = Hud::kScreenH;
constexpr unsigned kGrey = 0xFFB0B0B0;
constexpr unsigned kYellow = UiColor::TextFocus;
}  // namespace

void UpdateScreen::open(const update::Info& info, const std::string& link, bool canOpenLink) {
    info_ = info;
    link_ = link;
    canOpen_ = canOpenLink && !link.empty();
    menu_ = UiMenu{};
    if (canOpen_) menu_.add("Open download page");
    menu_.add(canOpen_ ? "Later" : "Back");
    menu_.add("Turn off update checks");
    menu_.layout(kW / 2 - 70, kH - 66, 140, 12, 2);
    menu_.setFocus(0);
    ptrX_ = ptrY_ = -1;
    pendingMove_ = pendingClick_ = false;
    sound_.clear();
}

void UpdateScreen::pointer(int x, int y, bool click) {
    const bool moved = ptrX_ >= 0 && (x != ptrX_ || y != ptrY_);
    ptrX_ = x;
    ptrY_ = y;
    if (!moved && !click) return;
    const int i = menu_.hit(x, y);
    if (i < 0) return;
    if (i != menu_.focus()) { menu_.setFocus(i); pendingMove_ = true; }
    if (click) pendingClick_ = true;
}

UpdateScreen::Action UpdateScreen::update(const UiInput& input) {
    UiInput in = input;
    if (pendingClick_) in.confirm = true;
    const bool moved = pendingMove_;
    pendingClick_ = pendingMove_ = false;
    sound_.clear();
    if (moved) sound_ = MenuSound::Move;
    const int item = menu_.focus();
    const UiMenu::Event e = menu_.update(in);
    if (e == UiMenu::Event::Cancelled) return Action::Back;
    cue(e);
    if (e != UiMenu::Event::Activated) return Action::None;
    if (canOpen_ && item == 0) return Action::OpenLink;
    return item == menu_.items.size() - 1 ? Action::TurnOff : Action::Back;
}

void UpdateScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    const UiRect win{32, 14, kW - 64, kH - 28};
    drawWindow(r, skin, win, "UPDATE AVAILABLE");
    int y = win.y + 14;
    const int x = win.x + 12, w = win.w - 24;
    skin.text(r, info_.version, x, y, kYellow);
    y += 10;
    std::string sub = info_.title;
    if (!info_.date.empty()) sub += (sub.empty() ? "" : "  ") + std::string("(") + info_.date + ")";
    if (!sub.empty()) { skin.text(r, sub, x, y, kGrey); y += 10; }
    y += 4;
    skin.text(r, "What's new", x, y, UiColor::Text);
    y += 10;
    const size_t maxChars = static_cast<size_t>(std::max(10, w / 8));  // the bitmap font is 8 px wide
    int shown = 0;
    for (const std::string& line : info_.changes) {
        if (y > menu_.bounds().y - 22) { skin.text(r, "...", x, y, kGrey); break; }
        skin.text(r, line.size() > maxChars ? line.substr(0, maxChars - 1) + "." : line, x, y, UiColor::Text);
        y += 9;
        ++shown;
    }
    if (shown == 0) skin.text(r, "See the download page for details.", x, y, kGrey);
    if (!canOpen_ && !link_.empty()) {
        const UiRect b = menu_.bounds();
        skin.text(r, link_.size() > maxChars ? link_.substr(0, maxChars) : link_, x, b.y - 12, kYellow);
    }
    menu_.draw(r, skin);
}

}  // namespace mvr
