#include "game/states/PlayModeScreens.h"
#include <algorithm>
#include "game/ui/Hud.h"

namespace mvr {

namespace {
constexpr int kW = Hud::kScreenW, kH = Hud::kScreenH;
constexpr unsigned kHint = 0xFFB0B0B0;  // as MenuScreens.cpp
constexpr unsigned kGold = 0xFFFFD800;
constexpr int kPitch = 11;              // ListView row pitch

// Hover focuses (only when the pointer really moved), a click activates the button under it.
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

// --- StagePackScreen ---

void StagePackScreen::open(const std::vector<StagePackInfo>& packs, int focus) {
    list_.rows.clear();
    info_.clear();
    for (const StagePackInfo& p : packs) {
        list_.rows.push_back(p.name);
        std::string line = p.group;
        if (!p.creator.empty()) line += "  by " + p.creator;
        line += "  (" + std::to_string(p.stages.size()) + (p.stages.size() == 1 ? " stage)" : " stages)");
        info_.push_back(line);
    }
    list_.visible = 13;
    list_.setFocus(focus);
    clicked_ = false;
    sound_.clear();
}

UiRect StagePackScreen::listArea() const { return {50, 38, kW - 100, list_.visible * kPitch}; }

void StagePackScreen::pointer(int x, int y, bool click) {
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

void StagePackScreen::wheel(int dy) {
    if (dy == 0 || list_.rows.empty()) return;
    list_.setFocus(list_.focus() - dy);
    hoverSound_ = MenuSound::Move;
}

StagePackScreen::Action StagePackScreen::update(const UiInput& in) {
    const bool clicked = clicked_;
    clicked_ = false;
    const std::string hover = hoverSound_;  // a hover / wheel cue from this frame's events, played once
    hoverSound_.clear();
    sound_.clear();
    if (in.cancel) return Action::Back;
    if ((in.confirm || clicked) && !list_.rows.empty()) {
        sound_ = MenuSound::Confirm;
        return Action::Play;
    }
    sound_ = list_.update(in) ? std::string(MenuSound::Move) : hover;
    return Action::None;
}

void StagePackScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    const UiRect win{40, 16, kW - 80, 208};
    drawWindow(r, skin, win, "Select Stage Pack");
    if (list_.rows.empty()) {
        skin.text(r, "No stage packs found", kW / 2, 100, kHint, BitmapFont::Align::Center);
        return;
    }
    const UiRect a = listArea();
    list_.draw(r, skin, {a.x - 2, a.y, a.w, 0}, kPitch);
    const int f = list_.focus();
    if (f >= 0 && f < static_cast<int>(info_.size()))
        skin.text(r, info_[f], kW / 2, win.y + win.h - 26, kGold, BitmapFont::Align::Center);
    skin.text(r, std::to_string(f + 1) + " / " + std::to_string(list_.rows.size()), win.x + win.w - 12, win.y + win.h - 14, kHint,
              BitmapFont::Align::Right);
    skin.text(r, "Play the pack from its first stage", win.x + 12, win.y + win.h - 14, kHint);
}

// --- ChallengeScreen ---

void ChallengeScreen::open(const ChallengeRecords* records) {
    records_ = records;
    menu_ = UiMenu{};
    menu_.wrap = true;
    for (int i = 0; i < 4; ++i) menu_.add("");
    relabel();
    menu_.layout(kW / 2 - 60, 40, 150, 12, 6);
    menu_.setFocus(kStart);
    clicked_ = -1;
    sound_.clear();
}

void ChallengeScreen::relabel() {
    if (menu_.items.size() < 4) return;
    menu_.items[kDifficulty].label = std::string("< ") + challengeDifficultyName(diff_) + " >";
    menu_.items[kLifeMode].label = std::string("< ") + challengeLifeModeName(mode_) + " >";
    menu_.items[kStart].label = "Start";
    menu_.items[kBack].label = "Back";
}

void ChallengeScreen::change(int row, int dir) {
    if (row == kDifficulty) diff_ = static_cast<ChallengeDifficulty>((int(diff_) + dir + kChallengeDifficulties) % kChallengeDifficulties);
    else if (row == kLifeMode) mode_ = mode_ == ChallengeLifeMode::Lives ? ChallengeLifeMode::OneLife : ChallengeLifeMode::Lives;
    else return;
    relabel();
    sound_ = MenuSound::Move;
}

void ChallengeScreen::pointer(int x, int y, bool click) {
    const int hit = menuPointer(menu_, x, y, click, lastX_, lastY_, hoverSound_);
    if (hit >= 0) clicked_ = hit;
}

ChallengeScreen::Action ChallengeScreen::update(const UiInput& in) {
    const int clicked = clicked_;
    clicked_ = -1;
    const std::string hover = hoverSound_;  // played once
    hoverSound_.clear();
    sound_.clear();
    if (clicked >= 0) {
        if (clicked == kDifficulty || clicked == kLifeMode) { change(clicked, 1); return Action::None; }
        sound_ = MenuSound::Confirm;
        return clicked == kStart ? Action::Start : Action::Back;
    }
    sound_ = hover;
    const int f = menu_.focus();
    if ((in.left || in.right) && (f == kDifficulty || f == kLifeMode)) {
        change(f, in.left ? -1 : 1);
        return Action::None;
    }
    if (in.left || in.right) return Action::None;
    const UiMenu::Event e = menu_.update(in);
    if (e == UiMenu::Event::Cancelled) return Action::Back;
    cue(e);
    if (e != UiMenu::Event::Activated) return Action::None;
    if (f == kDifficulty || f == kLifeMode) { change(f, 1); return Action::None; }
    return f == kStart ? Action::Start : Action::Back;
}

void ChallengeScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    const UiRect win{40, 16, kW - 80, 208};
    drawWindow(r, skin, win, "Challenge");
    skin.text(r, "Difficulty", menu_.items[kDifficulty].rect.x - 6, menu_.items[kDifficulty].rect.y + 2, kHint, BitmapFont::Align::Right);
    skin.text(r, "Mode", menu_.items[kLifeMode].rect.x - 6, menu_.items[kLifeMode].rect.y + 2, kHint, BitmapFont::Align::Right);
    menu_.draw(r, skin);
    const ChallengeRules rules = challengeRules(diff_, mode_);
    std::string rl = (rules.startLives == 0 ? std::string("One try") : "Lives " + std::to_string(rules.startLives)) + "   Skips " + std::to_string(rules.skips);
    if (rules.timePercent != 100) rl += "   Time " + std::to_string(rules.timePercent) + "%";
    if (!rules.keepPower) rl += "   No power-up carry";
    skin.text(r, rl, kW / 2, 112, kGold, BitmapFont::Align::Center);
    skin.text(r, "Clear as many planets as you can", kW / 2, 124, kHint, BitmapFont::Align::Center);
    skin.text(r, "[LeaderBoard]", kW / 2, 142, UiColor::Text, BitmapFont::Align::Center);
    for (int d = 0; d < kChallengeDifficulties; ++d) {
        const auto diff = static_cast<ChallengeDifficulty>(d);
        const ChallengeRecord rec = records_ ? records_->best(diff, mode_) : ChallengeRecord{};
        std::string line = std::string(challengeDifficultyName(diff)) + "  ";
        line += rec.date.empty() ? "-" : std::to_string(rec.cleared) + " cleared  " + rec.date;
        skin.text(r, line, kW / 2, 156 + d * 11, diff == diff_ ? kGold : kHint, BitmapFont::Align::Center);
    }
    skin.text(r, "Local only", win.x + win.w - 12, win.y + win.h - 14, kHint, BitmapFont::Align::Right);
}

// --- ChallengePlanetScreen ---

void ChallengePlanetScreen::open(const ChallengeRun& run, std::string title, std::string creator) {
    title_ = std::move(title);
    creator_ = std::move(creator);
    cleared_ = run.clearedCount();
    skips_ = run.skipsLeft();
    planet_ = run.planet();
    warning_ = false;
    build();
}

void ChallengePlanetScreen::build() {
    menu_ = UiMenu{};
    if (warning_) {
        head_ = "Warning!";
        menu_.add("No, I'll continue challenge.");
        menu_.add("Yes, I'll quit.");
        menu_.layout(kW / 2 - 100, 128, 200, 12, 6);
    } else {
        head_ = "Planet " + std::to_string(planet_);
        menu_.add("Go!");
        menu_.add("I feel bad. Let's just pass this planet. (" + std::to_string(skips_) + ")", -1, skips_ > 0);
        menu_.add("Quit");
        menu_.layout(kW / 2 - 160, 128, 320, 12, 6);
    }
    menu_.setFocus(0);
    clicked_ = -1;
    sound_.clear();
}

void ChallengePlanetScreen::pointer(int x, int y, bool click) {
    const int hit = menuPointer(menu_, x, y, click, lastX_, lastY_, hoverSound_);
    if (hit >= 0) clicked_ = hit;
}

ChallengePlanetScreen::Action ChallengePlanetScreen::update(const UiInput& in) {
    int pick = clicked_;
    clicked_ = -1;
    const std::string hover = hoverSound_;  // played once
    hoverSound_.clear();
    sound_.clear();
    if (pick < 0) {
        sound_ = hover;
        const UiMenu::Event e = menu_.update(in);
        if (e == UiMenu::Event::Cancelled) {
            if (warning_) { warning_ = false; build(); return Action::None; }
            warning_ = true;  // Back asks before quitting, like Quit
            build();
            return Action::None;
        }
        cue(e);
        if (e != UiMenu::Event::Activated) return Action::None;
        pick = menu_.focus();
    } else {
        sound_ = MenuSound::Confirm;
    }
    if (warning_) {
        if (pick == 1) return Action::Quit;
        warning_ = false;
        build();
        return Action::None;
    }
    if (pick == 0) return Action::Go;
    if (pick == 1) return Action::Skip;
    warning_ = true;
    build();
    return Action::None;
}

void ChallengePlanetScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    const UiRect win{40, 16, kW - 80, 208};
    drawWindow(r, skin, win, head_);
    if (warning_) {
        skin.text(r, "Your progress will be lost if you quit, continue?", kW / 2, 92, UiColor::Text, BitmapFont::Align::Center);
    } else {
        skin.text(r, "Next:", kW / 2, 46, kHint, BitmapFont::Align::Center);
        skin.text(r, title_, kW / 2, 60, kGold, BitmapFont::Align::Center);
        if (!creator_.empty()) skin.text(r, "by " + creator_, kW / 2, 74, kHint, BitmapFont::Align::Center);
        skin.text(r, "Cleared " + std::to_string(cleared_), kW / 2, 98, UiColor::Text, BitmapFont::Align::Center);
    }
    menu_.draw(r, skin);
}

// --- RunSummaryScreen ---

void RunSummaryScreen::open(std::string title, std::vector<std::string> lines) {
    title_ = std::move(title);
    lines_ = std::move(lines);
    frame_ = 0;
    clicked_ = false;
    sound_.clear();
}

RunSummaryScreen::Action RunSummaryScreen::update(const UiInput& in) {
    sound_.clear();
    ++frame_;
    const bool click = clicked_;
    clicked_ = false;
    if (frame_ < 30) return Action::None;  // ours: a short hold so a held jump key does not skip it
    if (in.confirm || in.cancel || click) {
        sound_ = MenuSound::Confirm;
        return Action::Done;
    }
    return Action::None;
}

void RunSummaryScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    skin.dim(r, kW, kH);
    const int h = 44 + static_cast<int>(lines_.size()) * 12;
    const UiRect win{60, kH / 2 - h / 2, kW - 120, h};
    skin.panel(r, win, PanelStyle::Navy);
    skin.text(r, title_, kW / 2, win.y + 10, kGold, BitmapFont::Align::Center);
    for (size_t i = 0; i < lines_.size(); ++i)
        skin.text(r, lines_[i], kW / 2, win.y + 28 + static_cast<int>(i) * 12, UiColor::Text, BitmapFont::Align::Center);
    if (frame_ >= 30 && (frame_ / 30) % 2 == 0)
        skin.text(r, "Press any key", kW / 2, win.y + win.h - 14, kHint, BitmapFont::Align::Center);
}

}  // namespace mvr
