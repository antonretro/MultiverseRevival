#include "game/states/AdventureScreens.h"
#include <SDL.h>
#include <algorithm>
#include "game/levels/LevelLibrary.h"
#include "game/ui/LevelText.h"
#include "game/ui/Hud.h"

namespace mvr {

namespace {
constexpr int kW = Hud::kScreenW, kH = Hud::kScreenH;
constexpr unsigned kHint = 0xFFB0B0B0;  // as MenuScreens.cpp
constexpr unsigned kGold = 0xFFFFD800;
constexpr unsigned kDim = 0xFF707070;
constexpr int kPitch = 11;  // ListView row pitch
// Clips drawing to a box for as long as it lives (text never runs out of its box), then puts the old clip back.
struct ClipTo {
    SDL_Renderer* r;
    SDL_Rect old{0, 0, 0, 0};
    ClipTo(SDL_Renderer* rr, UiRect b) : r(rr) {
        SDL_RenderGetClipRect(r, &old);
        const SDL_Rect c{b.x, b.y, b.w, b.h};
        SDL_RenderSetClipRect(r, &c);
    }
    ~ClipTo() { SDL_RenderSetClipRect(r, old.w > 0 ? &old : nullptr); }
};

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
    const int textW = 312 - 34 - 10;
    const std::vector<std::string> lines = wrapLevelText(skin.font(), text, textW);
    const int h = 26 + static_cast<int>(lines.size()) * 11 + (hint.empty() ? 0 : 11);
    const UiRect box{kW / 2 - 156, y, 312, h};
    skin.panel(r, box, PanelStyle::Navy);
    ClipTo clip(r, {box.x + 2, box.y + 2, box.w - 4, box.h - 4});
    skin.frame(r, UiIcon::Info, box.x + 6, box.y + 4);  // the "i" icon (UIElement frame 178)
    skin.text(r, fitText(skin.font(), title, textW), box.x + 34, box.y + 9, kGold);
    for (size_t i = 0; i < lines.size(); ++i) skin.text(r, lines[i], box.x + 34, box.y + 22 + static_cast<int>(i) * 11);
    if (!hint.empty()) skin.text(r, fitText(skin.font(), hint, box.w - 20), box.x + box.w - 10, box.y + box.h - 13, kHint, BitmapFont::Align::Right);
}

// --- AdventureSlotScreen ---
// Layout (ours, 1.0 Beta 4, redone): three file cards; the selected one is navy with a gold rim and shows its actions in a
// row at its bottom right; up / down picks a file, left / right an action. Empty files read "New game".

namespace {
constexpr int kCardX = 26, kCardY = 30, kCardW = kW - 52, kCardH = 54, kCardGap = 5;
constexpr int kActW = 62, kActH = 11, kActGap = 6;
UiRect cardRect(int s) { return {kCardX, kCardY + s * (kCardH + kCardGap), kCardW, kCardH}; }
void solid(SDL_Renderer* r, unsigned argb, int x, int y, int w, int h) {
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, (argb >> 16) & 0xFF, (argb >> 8) & 0xFF, argb & 0xFF, argb >> 24);
    const SDL_Rect rc{x, y, w, h};
    SDL_RenderFillRect(r, &rc);
}
// A card: fill, 1 px rim, corners cut by a pixel.
void card(SDL_Renderer* r, UiRect c, unsigned fill, unsigned rim) {
    solid(r, fill, c.x + 1, c.y + 1, c.w - 2, c.h - 2);
    solid(r, rim, c.x + 1, c.y, c.w - 2, 1);
    solid(r, rim, c.x + 1, c.y + c.h - 1, c.w - 2, 1);
    solid(r, rim, c.x, c.y + 1, 1, c.h - 2);
    solid(r, rim, c.x + c.w - 1, c.y + 1, 1, c.h - 2);
}
}  // namespace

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
        const UiRect c = cardRect(s);
        // Actions right-aligned in a row on the card's bottom edge.
        for (int k = 0; k < kColumns; ++k)
            menu_.items[static_cast<size_t>(s * kColumns + k)].rect = {c.x + c.w - 8 - (kColumns - k) * (kActW + kActGap) + kActGap,
                                                                       c.y + c.h - kActH - 6, kActW, kActH};
    }
    menu_.add("Back");
    menu_.items.back().rect = {kW / 2 - 36, cardRect(adventure::kSlots - 1).y + kCardH + 6, 72, kActH};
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
    const bool moved = x != lastX_ || y != lastY_;
    lastX_ = x;
    lastY_ = y;
    if (!moved && !click) return;
    // A visible action button (the selected card's, or Back) is hit first; elsewhere on a card selects that file.
    const int sel = slot();
    for (int i = 0; i < static_cast<int>(menu_.items.size()); ++i) {
        const bool visible = i >= adventure::kSlots * kColumns || i / kColumns == sel;
        if (!visible || !menu_.items[static_cast<size_t>(i)].enabled || !menu_.items[static_cast<size_t>(i)].rect.contains(x, y)) continue;
        if (i != menu_.focus()) { menu_.setFocus(i); hoverSound_ = MenuSound::Move; }
        if (click) clicked_ = i;
        return;
    }
    for (int s = 0; s < adventure::kSlots; ++s)
        if (cardRect(s).contains(x, y) && s != sel && (moved || click)) {
            menu_.setFocus(s * kColumns);
            hoverSound_ = MenuSound::Move;
            return;
        }
}

AdventureSlotScreen::Action AdventureSlotScreen::update(const UiInput& in) {
    const int clicked = clicked_;
    clicked_ = -1;
    // A hover / click cue from pointer() plays once (the last frame's sound_ is never carried over: it would repeat).
    const std::string hover = hoverSound_;
    hoverSound_.clear();
    sound_.clear();
    if (clicked >= 0) {
        sound_ = MenuSound::Confirm;
        return actionOf(clicked);
    }
    sound_ = hover;
    const int f = menu_.focus(), back = adventure::kSlots * kColumns;
    const int s = f < back ? f / kColumns : adventure::kSlots, col = f < back ? f % kColumns : 0;
    auto enabled = [&](int i) { return i >= 0 && i < static_cast<int>(menu_.items.size()) && menu_.items[static_cast<size_t>(i)].enabled; };
    if (in.up || in.down) {  // files (and Back) top to bottom, keeping the column when that action exists
        const int ns = (s + (in.down ? 1 : -1) + adventure::kSlots + 1) % (adventure::kSlots + 1);
        int to = ns == adventure::kSlots ? back : ns * kColumns + col;
        if (!enabled(to)) to = ns == adventure::kSlots ? back : ns * kColumns;
        menu_.setFocus(to);
        sound_ = MenuSound::Move;
        return Action::None;
    }
    if ((in.left || in.right) && f < back) {  // actions of this file
        int c = col;
        for (int k = 0; k < kColumns; ++k) {
            c = (c + (in.right ? 1 : -1) + kColumns) % kColumns;
            if (enabled(s * kColumns + c)) break;
        }
        if (s * kColumns + c != f) { menu_.setFocus(s * kColumns + c); sound_ = MenuSound::Move; }
        return Action::None;
    }
    if (in.cancel) return Action::Back;
    if (in.confirm) {
        sound_ = MenuSound::Confirm;
        return actionOf(f);
    }
    return Action::None;
}

void AdventureSlotScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    drawWindow(r, skin, {14, 8, kW - 28, 226}, "Classic Adventure");
    if (!store_ || !path_) return;
    const int sel = slot();
    const int worlds = std::max(1, static_cast<int>(path_->worlds.size()));
    for (int s = 0; s < adventure::kSlots; ++s) {
        const adventure::Slot& sl = store_->slot(s);
        const UiRect c = cardRect(s);
        const bool focused = sel == s;
        card(r, c, focused ? 0xF0183058u : 0xC0201810u, focused ? 0xFFFFD800u : 0xFF6A5030u);
        ClipTo clip(r, {c.x + 1, c.y + 1, c.w - 2, c.h - 2});
        const BitmapFont& font = skin.font();
        // File badge.
        card(r, {c.x + 6, c.y + 6, 15, 13}, focused ? 0xFFFFD800u : 0xFF6A5030u, focused ? 0xFFFFF0A0u : 0xFF8A7050u);
        skin.text(r, std::to_string(s + 1), c.x + 14, c.y + 8, focused ? 0xFF201000 : UiColor::Text, BitmapFont::Align::Center, false);
        if (!sl.used) {
            skin.text(r, "Empty file", c.x + 30, c.y + 9, focused ? UiColor::Text : kHint);
            skin.text(r, fitText(font, "Start a new adventure at World 1-1", c.w - 40), c.x + 30, c.y + 22, kHint);
        } else {
            // Picture: the avatar at 2x, or the name's first letter when none was painted.
            const UiRect pic{c.x + 28, c.y + 7, 34, 34};
            const uint32_t bgc = profile::avatarBgArgb(sl.avatarBg);
            card(r, pic, bgc ? bgc : 0xFF0C1428u, 0xFF485880u);
            bool painted = false;
            for (int i = 0; i < sl.avatar.w * sl.avatar.h && !painted; ++i)
                painted = pixelart::channel(sl.avatar.get(i % sl.avatar.w, i / sl.avatar.w), 3) != 0;
            if (painted) drawAvatarAt(r, sl.avatar, pic.x + 1, pic.y + 1, 2);
            else if (fallback_.w > 0) drawAvatarAt(r, fallback_, pic.x + 1, pic.y + 1, 2);
            else skin.text(r, sl.name.substr(0, 1), pic.x + pic.w / 2, pic.y + 13, kGold, BitmapFont::Align::Center);
            const int tx = c.x + 70;
            const int rightW = 76;  // time + date column on the right
            skin.text(r, fitText(font, sl.name, c.x + c.w - 8 - rightW - tx), tx, c.y + 4, kGold);
            skin.text(r, fitText(font, sl.finished ? std::string("All clear!") : sl.progressText(*path_), c.x + c.w - 8 - rightW - tx), tx, c.y + 15);
            skin.text(r, fitText(font, "Lives " + std::to_string(sl.lives) + "   Coins " + std::to_string(sl.coins) + "   Score " + std::to_string(sl.score),
                                 c.x + c.w - 8 - tx),
                      tx, c.y + 26, 0xFFD0D0E0);
            // World progress: one square per world, filled when every course in it is cleared, gold for the current one.
            const int at = std::max(0, path_->indexOf(sl.course));
            for (int w = 0; w < worlds && w < 8; ++w) {
                bool all = !path_->worlds[static_cast<size_t>(w)].courses.empty();
                bool here = false;
                for (int ci : path_->worlds[static_cast<size_t>(w)].courses) {
                    all = all && sl.hasCleared(path_->courses[static_cast<size_t>(ci)].stem);
                    here = here || ci == at;
                }
                const unsigned col = all ? 0xFF58D800u : (here && !sl.finished) ? 0xFFFFD800u : 0xFF384060u;
                card(r, {tx + w * 9, c.y + 40, 7, 7}, col, 0xFF000000u);
            }
            // Top right: time played and last played.
            skin.text(r, adventure::formatPlayTime(sl.playSeconds), c.x + c.w - 8, c.y + 6, kHint, BitmapFont::Align::Right);
            if (sl.lastPlayed > 0) skin.text(r, formatDate(sl.lastPlayed), c.x + c.w - 8, c.y + 17, kDim, BitmapFont::Align::Right);
        }
        if (!focused) continue;
        // The selected file's actions.
        for (int k = 0; k < kColumns; ++k) {
            const int i = s * kColumns + k;
            const UiButton& b = menu_.items[static_cast<size_t>(i)];
            if (!b.enabled) continue;
            const bool on = menu_.focus() == i;
            card(r, {b.rect.x - 2, b.rect.y - 2, b.rect.w + 4, b.rect.h + 4}, on ? 0xFFFFD800u : 0xFF0C1428u, on ? 0xFFFFF0A0u : 0xFF7078B0u);
            skin.text(r, fitText(font, b.label, b.rect.w - 2), b.rect.x + b.rect.w / 2, b.rect.y + 2, on ? 0xFF201000 : UiColor::Text,
                      BitmapFont::Align::Center, false);
        }
    }
    const UiButton& bk = menu_.items.back();
    const bool on = sel < 0;
    card(r, {bk.rect.x - 2, bk.rect.y - 2, bk.rect.w + 4, bk.rect.h + 4}, on ? 0xFFFFD800u : 0xFF3A2410u, on ? 0xFFFFF0A0u : 0xFF8A7050u);
    skin.text(r, bk.label, bk.rect.x + bk.rect.w / 2, bk.rect.y + 2, on ? 0xFF201000 : UiColor::Text, BitmapFont::Align::Center, false);
    skin.text(r, "Up / Down: file    Left / Right: action", kW / 2, 223, kHint, BitmapFont::Align::Center);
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
        hoverSound_ = MenuSound::Move;
    }
    if (click) clicked_ = true;
}

WorldSelectScreen::Action WorldSelectScreen::update(const UiInput& in) {
    const bool clicked = clicked_;
    clicked_ = false;
    // A hover / click cue from pointer() plays once (the last frame's sound_ is never carried over: it would repeat).
    const std::string hover = hoverSound_;
    hoverSound_.clear();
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
    ClipTo clip(r, {x - 2, 36, win.x + win.w - x - 6, 150});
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
