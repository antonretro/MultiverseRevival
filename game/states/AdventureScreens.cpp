#include "game/states/AdventureScreens.h"
#include <SDL.h>
#include <algorithm>
#include "game/levels/LevelLibrary.h"
#include "game/ui/Hud.h"

namespace mvr {

namespace {
constexpr int kW = Hud::kScreenW, kH = Hud::kScreenH;
constexpr unsigned kHint = 0xFFB0B0B0;  // as MenuScreens.cpp
constexpr unsigned kGold = 0xFFFFD800;
constexpr unsigned kDim = 0xFF707070;
constexpr int kPitch = 11;  // ListView row pitch
// Slot boxes (ours, placed by eye).
constexpr int kSlotX = 24, kSlotY = 30, kSlotW = kW - 48, kSlotH = 52, kSlotGap = 4;
constexpr int kBtnW = 78, kBtnH = 12;

int menuPointer(UiMenu& menu, int x, int y, bool click, int& lastX, int& lastY, std::string& sound) {
    const bool moved = x != lastX || y != lastY;
    lastX = x;
    lastY = y;
    const int hit = menu.hit(x, y);
    if (hit < 0) return -1;
    if ((moved || click) && hit != menu.focus()) {
        menu.setFocus(hit);
        sound = MenuSound::Move;
    }
    return click ? hit : -1;
}
}  // namespace

std::vector<std::string> wrapText(const std::string& text, size_t maxChars) {
    std::vector<std::string> lines;
    std::string line, word;
    auto flushWord = [&] {
        if (word.empty()) return;
        if (!line.empty() && line.size() + 1 + word.size() > maxChars) {
            lines.push_back(line);
            line.clear();
        }
        line += (line.empty() ? "" : " ") + word;
        word.clear();
    };
    for (char c : text) {
        if (c == '\n') { flushWord(); lines.push_back(line); line.clear(); continue; }
        if (c == ' ') { flushWord(); continue; }
        word += c;
    }
    flushWord();
    if (!line.empty()) lines.push_back(line);
    return lines;
}

void drawAvatarAt(SDL_Renderer* r, const pixelart::Bitmap& b, int x, int y, int scale) {
    bool painted = false;
    for (int py = 0; py < b.h; ++py)
        for (int px = 0; px < b.w; ++px) {
            const pixelart::Colour c = b.get(px, py);
            if (pixelart::channel(c, 3) == 0) continue;
            painted = true;
            SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
            SDL_SetRenderDrawColor(r, static_cast<Uint8>(pixelart::channel(c, 0)), static_cast<Uint8>(pixelart::channel(c, 1)),
                                   static_cast<Uint8>(pixelart::channel(c, 2)), 0xFF);
            SDL_Rect cell{x + px * scale, y + py * scale, scale, scale};
            SDL_RenderFillRect(r, &cell);
        }
    if (!painted) {
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(r, 0xFF, 0xFF, 0xFF, 0x60);
        SDL_Rect box{x, y, 16 * scale, 16 * scale};
        SDL_RenderDrawRect(r, &box);
    }
}

void drawTipBox(SDL_Renderer* r, const UiSkin& skin, const std::string& title, const std::string& text, const std::string& hint,
                int y) {
    const std::vector<std::string> lines = wrapText(text, 38);
    const int h = 26 + static_cast<int>(lines.size()) * 11 + (hint.empty() ? 0 : 11);
    const UiRect box{kW / 2 - 156, y, 312, h};
    skin.panel(r, box, PanelStyle::Navy);
    skin.frame(r, UiIcon::Info, box.x + 6, box.y + 4);  // the "i" icon (UIElement frame 178)
    skin.text(r, title, box.x + 34, box.y + 9, kGold);
    for (size_t i = 0; i < lines.size(); ++i) skin.text(r, lines[i], box.x + 34, box.y + 22 + static_cast<int>(i) * 11);
    if (!hint.empty()) skin.text(r, hint, box.x + box.w - 10, box.y + box.h - 13, kHint, BitmapFont::Align::Right);
}

// --- AdventureSlotScreen ---

void AdventureSlotScreen::open(const adventure::SaveStore& store, const adventure::Path& path, int focusSlot) {
    store_ = &store;
    path_ = &path;
    menu_ = UiMenu{};
    menu_.wrap = true;
    for (int s = 0; s < adventure::kSlots; ++s) {
        const bool used = store.slot(s).used;
        menu_.add(used ? "Continue" : "New game");
        menu_.add("Worlds", -1, used);
        menu_.add("Delete", -1, used);
        const int y = kSlotY + s * (kSlotH + kSlotGap);
        for (int c = 0; c < kColumns; ++c)
            menu_.items[static_cast<size_t>(s * kColumns + c)].rect = {kSlotX + kSlotW - kBtnW - 8, y + 6 + c * 15, kBtnW, kBtnH};
    }
    menu_.add("Back");
    menu_.items.back().rect = {kW / 2 - 40, kSlotY + adventure::kSlots * (kSlotH + kSlotGap) + 4, 80, kBtnH};
    menu_.setFocus(std::clamp(focusSlot, 0, adventure::kSlots - 1) * kColumns);
    clicked_ = -1;
    sound_.clear();
}

int AdventureSlotScreen::slot() const {
    const int f = menu_.focus();
    return f < adventure::kSlots * kColumns ? f / kColumns : -1;
}

AdventureSlotScreen::Action AdventureSlotScreen::actionOf(int item) const {
    if (item >= adventure::kSlots * kColumns) return Action::Back;
    const int s = item / kColumns, c = item % kColumns;
    if (c == kWorlds) return Action::Worlds;
    if (c == kDelete) return Action::Delete;
    return store_ && store_->slot(s).used ? Action::Continue : Action::NewGame;
}

void AdventureSlotScreen::pointer(int x, int y, bool click) {
    const int hit = menuPointer(menu_, x, y, click, lastX_, lastY_, sound_);
    if (hit >= 0) clicked_ = hit;
}

AdventureSlotScreen::Action AdventureSlotScreen::update(const UiInput& in) {
    const int clicked = clicked_;
    clicked_ = -1;
    const std::string hover = sound_;
    sound_.clear();
    if (clicked >= 0) {
        sound_ = MenuSound::Confirm;
        return actionOf(clicked);
    }
    sound_ = hover;
    if (in.left || in.right) {  // left / right: the same column of the slot above / below (ours)
        const int f = menu_.focus();
        const int s = f < adventure::kSlots * kColumns ? f / kColumns : adventure::kSlots;
        const int ns = (s + (in.right ? 1 : -1) + adventure::kSlots + 1) % (adventure::kSlots + 1);
        menu_.setFocus(ns == adventure::kSlots ? adventure::kSlots * kColumns : ns * kColumns);
        sound_ = MenuSound::Move;
        return Action::None;
    }
    const UiMenu::Event e = menu_.update(in);
    if (e == UiMenu::Event::Cancelled) return Action::Back;
    cue(e);
    return e == UiMenu::Event::Activated ? actionOf(menu_.focus()) : Action::None;
}

void AdventureSlotScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    drawWindow(r, skin, {16, 6, kW - 32, 228}, "Classic Adventure");
    if (!store_ || !path_) return;
    for (int s = 0; s < adventure::kSlots; ++s) {
        const adventure::Slot& sl = store_->slot(s);
        const int y = kSlotY + s * (kSlotH + kSlotGap);
        const bool focused = slot() == s;
        skin.panel(r, {kSlotX, y, kSlotW, kSlotH}, focused ? PanelStyle::Navy : PanelStyle::Fill, focused ? 0xFFFFFFFF : 0xE0000000);
        skin.text(r, std::to_string(s + 1), kSlotX + 6, y + 4, focused ? kGold : kHint);
        if (!sl.used) {
            skin.text(r, "Empty", kSlotX + 54, y + 12, kHint);
            skin.text(r, "Start a new adventure at 1-1", kSlotX + 54, y + 26, kDim);
        } else {
            drawAvatarAt(r, sl.avatar, kSlotX + 16, y + 10, 2);
            const int tx = kSlotX + 54;
            skin.text(r, sl.name, tx, y + 4, kGold);
            skin.text(r, sl.progressText(*path_), tx, y + 15);
            skin.text(r, "Lives " + std::to_string(sl.lives) + "  Coins " + std::to_string(sl.coins) + "  Score " + std::to_string(sl.score), tx,
                      y + 26);
            std::string power = sl.form != 0 ? "Power-up" : sl.big ? "Super" : "Small";
            skin.text(r, "Time " + adventure::formatPlayTime(sl.playSeconds) + "  " + power + "  " +
                             (sl.lastPlayed > 0 ? formatDate(sl.lastPlayed) : std::string()), tx, y + 37, kHint);
        }
    }
    menu_.draw(r, skin);
}

// --- WorldSelectScreen ---

void WorldSelectScreen::open(const adventure::Slot& slot, const adventure::Path& path) {
    slot_ = &slot;
    path_ = &path;
    unlocked_ = std::max(1, adventure::unlockedWorlds(slot, path));
    list_ = ListView{};
    list_.visible = 12;
    list_.rows.clear();
    list_.colours.clear();
    int focus = 0;
    for (size_t w = 0; w < path.worlds.size(); ++w) {
        const adventure::World& wd = path.worlds[w];
        const bool open = static_cast<int>(w) < unlocked_;
        int done = 0;
        for (int c : wd.courses) done += slot.hasCleared(path.courses[static_cast<size_t>(c)].stem) ? 1 : 0;
        std::string row = wd.name + "   " + std::to_string(done) + " / " + std::to_string(wd.courses.size());
        if (!open) row = wd.name + "   (locked)";
        list_.rows.push_back(row);
        list_.colours.push_back(open ? 0u : kDim);
        if (open) focus = static_cast<int>(w);
    }
    list_.setFocus(focus);
    clicked_ = false;
    sound_.clear();
}

UiRect WorldSelectScreen::listArea() const { return {60, 40, 140, list_.visible * kPitch}; }

int WorldSelectScreen::course() const {
    if (!path_ || path_->worlds.empty()) return 0;
    const adventure::World& w = path_->worlds[static_cast<size_t>(std::clamp(list_.focus(), 0, static_cast<int>(path_->worlds.size()) - 1))];
    const int at = slot_ ? path_->indexOf(slot_->course) : -1;
    for (int c : w.courses)
        if (c == at) return c;
    return w.courses.empty() ? 0 : w.courses.front();
}

void WorldSelectScreen::pointer(int x, int y, bool click) {
    const bool moved = x != lastX_ || y != lastY_;
    lastX_ = x;
    lastY_ = y;
    const UiRect a = listArea();
    if (!a.contains(x, y) || list_.rows.empty()) return;
    const int row = list_.first() + (y - a.y) / kPitch;
    if (row >= static_cast<int>(list_.rows.size())) return;
    if ((moved || click) && row != list_.focus()) {
        list_.setFocus(row);
        sound_ = MenuSound::Move;
    }
    if (click) clicked_ = true;
}

WorldSelectScreen::Action WorldSelectScreen::update(const UiInput& in) {
    const bool clicked = clicked_;
    clicked_ = false;
    const std::string hover = sound_;
    sound_.clear();
    if (in.cancel) return Action::Back;
    if ((in.confirm || clicked) && !list_.rows.empty()) {
        if (list_.focus() >= unlocked_) {
            sound_ = "Bump";  // a locked world (ours: the block bump sound)
            return Action::None;
        }
        sound_ = MenuSound::Confirm;
        return Action::Play;
    }
    sound_ = list_.update(in) ? std::string(MenuSound::Move) : hover;
    return Action::None;
}

void WorldSelectScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    const UiRect win{40, 16, kW - 80, 208};
    drawWindow(r, skin, win, "Select World");
    if (!path_ || !slot_) return;
    const UiRect a = listArea();
    list_.draw(r, skin, {a.x - 2, a.y, a.w, 0}, kPitch);
    // The focused world's courses on the right: cleared ones in gold, the next one marked.
    const int f = list_.focus();
    if (f < 0 || f >= static_cast<int>(path_->worlds.size())) return;
    const adventure::World& w = path_->worlds[static_cast<size_t>(f)];
    const int x = 222;
    skin.text(r, w.name, x, 42, kGold);
    int y = 56;
    for (int c : w.courses) {
        const adventure::Course& co = path_->courses[static_cast<size_t>(c)];
        const bool done = slot_->hasCleared(co.stem);
        const bool next = co.stem == slot_->course && !slot_->finished;
        skin.text(r, co.label + (done ? "   cleared" : next ? "   next" : ""), x + 6, y, done ? kGold : next ? UiColor::Text : kDim);
        y += 11;
        if (y > 180) break;
    }
    skin.text(r, f < unlocked_ ? "Play this world" : "Clear the world before it first", win.x + 12, win.y + win.h - 14, kHint);
}

// --- ChangelogScreen ---

void ChangelogScreen::open(Mode mode, const std::string& version, const std::vector<changelog::Entry>& entries) {
    mode_ = mode;
    std::vector<std::string> lines;
    size_t intro = 0;  // the welcome's own lines before the version entries
    if (mode == Mode::Welcome) {
        title_ = "Welcome!";
        lines = {"Welcome to Multiverse Revival " + version + ".",
                 "",
                 "ADVENTURE  1-1 to 8-4, with save files",
                 "LEVELS  600+ levels, yours and online",
                 "EDITOR  build and share your levels",
                 "OPTIONS  controls, profile, What's new",
                 ""};
        intro = lines.size();
    } else {
        title_ = mode == Mode::WhatsNew ? "What's new in " + version : "What's new";
    }
    // One line per change here (a very wide width): draw() wraps them to the window with the real font.
    const auto rest = changelog::toLines(entries, 100000);
    lines.insert(lines.end(), rest.begin(), rest.end());
    if (lines.empty()) lines = {"No changelog found."};
    raw_ = lines;
    heading_.assign(lines.size(), false);
    for (size_t i = intro; i < lines.size(); ++i) heading_[i] = !lines[i].empty() && lines[i][0] != '-' && lines[i][0] != ' ';
    if (mode == Mode::Welcome && !lines.empty()) heading_[0] = true;
    wrapWidth_ = -1;
    first_ = 0;
    frame_ = 0;
    clicked_ = false;
    pendingWheel_ = 0;
    sound_.clear();
}

std::vector<std::string> ChangelogScreen::wrapToWidth(const BitmapFont& font, const std::string& line, int width) {
    // Word wrap by measured width. A "- " bullet's later lines get a 2-space hanging indent; a word wider than the whole
    // line is cut by characters.
    std::vector<std::string> out;
    const bool bullet = line.rfind("- ", 0) == 0;
    const std::string indent = bullet ? "  " : "";
    std::string cur;
    size_t at = 0;
    auto push = [&] {
        out.push_back(cur);
        cur = indent;
    };
    while (at < line.size()) {
        size_t sp = line.find(' ', at);
        if (sp == at) { ++at; if (cur.empty()) cur = " "; continue; }
        std::string word = line.substr(at, sp == std::string::npos ? std::string::npos : sp - at);
        at = sp == std::string::npos ? line.size() : sp + 1;
        const std::string trial = cur.empty() || cur == indent ? cur + word : cur + " " + word;
        if (font.textWidth(trial) <= width) { cur = trial; continue; }
        if (!(cur.empty() || cur == indent)) push();
        while (font.textWidth(cur + word) > width && word.size() > 1) {  // a word too long for a line
            size_t n = word.size();
            while (n > 1 && font.textWidth(cur + word.substr(0, n)) > width) --n;
            cur += word.substr(0, n);
            word = word.substr(n);
            push();
        }
        cur += word;
    }
    if (!cur.empty() || out.empty()) out.push_back(cur);
    return out;
}

void ChangelogScreen::rewrap(const BitmapFont& font, int width) const {
    if (width == wrapWidth_) return;
    wrapWidth_ = width;
    rows_.clear();
    rowHeading_.clear();
    for (size_t i = 0; i < raw_.size(); ++i)
        for (const std::string& l : wrapToWidth(font, raw_[i], width)) {
            rows_.push_back(l);
            rowHeading_.push_back(heading_[i]);
        }
    first_ = std::clamp(first_, 0, std::max(0, static_cast<int>(rows_.size()) - kVisible));
}

void ChangelogScreen::pointer(int, int, bool click) {
    if (click) clicked_ = true;
}

void ChangelogScreen::wheel(int dy) { pendingWheel_ += dy; }

ChangelogScreen::Action ChangelogScreen::update(const UiInput& in) {
    sound_.clear();
    ++frame_;
    const bool click = clicked_;
    clicked_ = false;
    const int maxFirst = std::max(0, static_cast<int>(rows_.size()) - kVisible);
    if (pendingWheel_ != 0) {
        first_ = std::clamp(first_ - pendingWheel_ * 3, 0, maxFirst);
        pendingWheel_ = 0;
    }
    if (frame_ < 20) return Action::None;  // a held key from the screen before does not close it
    if (in.confirm || in.cancel || click) {
        sound_ = MenuSound::Confirm;
        return Action::Done;
    }
    if (in.up) first_ = std::max(0, first_ - 1);
    if (in.down) first_ = std::min(maxFirst, first_ + 1);
    if (in.left) first_ = std::max(0, first_ - kVisible);
    if (in.right) first_ = std::min(maxFirst, first_ + kVisible);
    return Action::None;
}

UiRect ChangelogScreen::textArea() const { return {kWinX + 10, kWinY + 22, kW - 2 * kWinX - 20 - 12, kVisible * kPitch}; }

void ChangelogScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    const UiRect win{kWinX, kWinY, kW - 2 * kWinX, 220};
    drawWindow(r, skin, win, title_);
    const UiRect a = textArea();
    rewrap(skin.font(), a.w);
    // Clip to the text area so nothing can draw outside the window (the clip rect is in the current logical units).
    SDL_Rect oldClip;
    SDL_RenderGetClipRect(r, &oldClip);
    const SDL_Rect clip{a.x, a.y, a.w, a.h};
    SDL_RenderSetClipRect(r, &clip);
    for (int i = 0; i < kVisible && first_ + i < static_cast<int>(rows_.size()); ++i) {
        const size_t k = static_cast<size_t>(first_ + i);
        const int y = a.y + i * kPitch;
        if (rowHeading_[k]) skin.text(r, rows_[k], a.x + a.w / 2, y, kGold, BitmapFont::Align::Center);
        else skin.text(r, rows_[k], a.x, y, UiColor::Text);
    }
    SDL_RenderSetClipRect(r, oldClip.w > 0 ? &oldClip : nullptr);
    if (static_cast<int>(rows_.size()) > kVisible) skin.scrollbar(r, {a.x + a.w + 2, a.y, 10, a.h}, first_, kVisible, static_cast<int>(rows_.size()));
    skin.text(r, "Up / Down scroll   Enter or click: OK", kW / 2, win.y + win.h - 14, UiColor::Text, BitmapFont::Align::Center);
}

}  // namespace mvr
