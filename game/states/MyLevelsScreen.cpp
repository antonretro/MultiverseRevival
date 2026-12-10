#include "game/states/MyLevelsScreen.h"
#include "engine/assets/LevelFormat.h"
#include "engine/platform/GamePad.h"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include "game/levels/LevelThumbnails.h"

namespace mvr {

namespace fs = std::filesystem;

namespace {
// Card and popup geometry, in kit units (720p: 3 px per unit; 400x240: 1, the pixel font).
constexpr float kCardW = 78, kCardH = 74, kGap = 6, kThumbH = 44;
constexpr float kHeadH = 20, kFootH = 16, kPad = 8;
const char* const kBtnLabel[] = {"Edit", "Play", "Duplicate", "Rename", "Delete", "Close"};
const kit::Icon kBtnIcon[] = {kit::Icon::Pencil, kit::Icon::Play, kit::Icon::Squares, kit::Icon::TextSize, kit::Icon::Trash, kit::Icon::Close};
}  // namespace

void MyLevelsScreen::open(const std::string& myDir, const std::string& focusPath) {
    myDir_ = myDir;
    mode_ = Mode::Grid;
    status_.clear();
    chosen_.clear();
    pendingClick_ = pendingMove_ = false;
    ptrX_ = ptrY_ = -1;
    px_ = py_ = -1;
    wheel_ = 0;
    rim_.hide();
    chrome_.open();
    chrome_.setBack(true);  // the shared Back, top-left (design pass); a click on it is Back (the app's cancel)
    rescan(focusPath);
    sound_.clear();
}

void MyLevelsScreen::rescan(const std::string& focusPath) {
    levels_.clear();
    for (LevelInfo& lv : scanMyLevels(myDir_)) {  // newest first; only the player's own folder (not Downloaded)
        if (lv.source != LevelSource::Mine) continue;
        loadMeta(lv);
        levels_.push_back(std::move(lv));
    }
    focus_ = std::clamp(focus_, 0, cardCount() - 1);
    for (size_t i = 0; i < levels_.size(); ++i)
        if (!focusPath.empty() && fs::path(levels_[i].path) == fs::path(focusPath)) focus_ = static_cast<int>(i) + 1;
    follow();
}

std::string MyLevelsScreen::newLevelName() const {
    int n = 1;
    while (levelfile::stemTaken(myDir_, "New level " + std::to_string(n))) ++n;  // any kind, .mmr too (#122)
    return "New level " + std::to_string(n);
}

void MyLevelsScreen::follow() {
    const int row = focus_ / std::max(1, cols_);
    if (row < scrollRow_) scrollRow_ = row;
    if (row >= scrollRow_ + rows_) scrollRow_ = row - rows_ + 1;
    const int lastRow = (cardCount() - 1) / std::max(1, cols_);
    scrollRow_ = std::clamp(scrollRow_, 0, std::max(0, lastRow - rows_ + 1));
}

void MyLevelsScreen::openActions() {
    mode_ = Mode::Actions;
    btnFocus_ = kEdit;
    status_.clear();
}

void MyLevelsScreen::pointer(int x, int y, bool click) {
    if (mode_ == Mode::Delete) { confirm_.pointer(x, y, click); return; }
    const bool moved = ptrX_ >= 0 && (x != ptrX_ || y != ptrY_);
    ptrX_ = x;
    ptrY_ = y;
    pane::toKit(x, y, px_, py_);
    if (!moved && !click) return;
    if (mode_ == Mode::Grid && click && importRect_.contains(px_, py_)) { importRequested_ = true; return; }  // Import
    if (mode_ == Mode::Grid) {
        for (size_t i = 0; i < cardRects_.size(); ++i) {
            if (!cardRects_[i].contains(px_, py_)) continue;
            const int card = scrollRow_ * cols_ + static_cast<int>(i);
            if (card >= cardCount()) break;
            if (card != focus_) { focus_ = card; pendingMove_ = true; }
            if (click) pendingClick_ = true;
        }
        return;
    }
    // Actions / Rename popup: a button under the pointer; a click outside the popup closes it.
    if (click && !popupRect_.contains(px_, py_)) { mode_ = Mode::Grid; sound_ = MenuSound::Move; return; }
    if (mode_ == Mode::Rename) {
        if (click && renameOk_.contains(px_, py_)) key(SDLK_RETURN);
        return;
    }
    for (int b = 0; b < kBtnCount; ++b) {
        if (!btnRects_[b].contains(px_, py_)) continue;
        if (b != btnFocus_) { btnFocus_ = b; pendingMove_ = true; }
        if (click) pendingClick_ = true;
    }
}

void MyLevelsScreen::wheel(int dy) { wheel_ += dy; }

bool MyLevelsScreen::key(int k) {
    if (mode_ != Mode::Rename) return false;
    if (k == SDLK_BACKSPACE) {
        if (!renameText_.empty()) {  // a whole UTF-8 character
            while (!renameText_.empty() && (static_cast<unsigned char>(renameText_.back()) & 0xC0) == 0x80) renameText_.pop_back();
            if (!renameText_.empty()) renameText_.pop_back();  // a whole UTF-8 character: continuation bytes, then the lead
        }
        return true;
    }
    if (k == SDLK_ESCAPE) { SDL_StopTextInput(); mode_ = Mode::Actions; return true; }
    if (k == SDLK_RETURN || k == SDLK_KP_ENTER) {
        SDL_StopTextInput();
        const std::string path = levels_[static_cast<size_t>(focus_ - 1)].path;
        const FileResult r = renameLevel(path, renameText_);
        if (!r.ok) { status_ = r.error; mode_ = Mode::Actions; return true; }
        rescan(r.path);
        mode_ = Mode::Actions;
        status_ = "Renamed";
        sound_ = MenuSound::Confirm;
        return true;
    }
    return true;  // every other key is swallowed while typing (letters arrive as text)
}

bool MyLevelsScreen::text(const std::string& utf8) {
    if (mode_ != Mode::Rename) return false;
    if (renameText_.size() + utf8.size() <= 64) renameText_ += utf8;
    return true;
}

MyLevelsScreen::Action MyLevelsScreen::runButton(int b) {
    sound_ = MenuSound::Confirm;
    const LevelInfo& lv = levels_[static_cast<size_t>(focus_ - 1)];
    switch (b) {
        case kEdit: chosen_ = lv.path; return Action::Edit;
        case kPlay: chosen_ = lv.path; return Action::Play;
        case kDuplicate: {
            const FileResult r = duplicateLevel(lv.path);
            if (!r.ok) { status_ = r.error; return Action::None; }
            rescan(r.path);
            status_ = "Duplicated: " + fs::path(r.path).stem().string();
            return Action::None;
        }
        case kRename:
            mode_ = Mode::Rename;
            renameText_ = lv.name;
            SDL_StartTextInput();  // the system keyboard on touch screens / consoles
            return Action::None;
        case kDelete:
            mode_ = Mode::Delete;
            confirm_.open("Delete \"" + lv.name + "\"?", "No, keep it", "Yes, delete");
            return Action::None;
        default: mode_ = Mode::Grid; return Action::None;
    }
}

MyLevelsScreen::Action MyLevelsScreen::update(const UiInput& input) {
    UiInput in = input;
    if (pendingClick_) in.confirm = true;
    const bool moved = pendingMove_;
    pendingClick_ = pendingMove_ = false;
    sound_.clear();
    if (moved) sound_ = MenuSound::Move;
    const int n = cardCount();

    if (mode_ == Mode::Delete) {
        const ConfirmDialog::Action a = confirm_.update(in);
        sound_ = confirm_.sound();
        if (a == ConfirmDialog::Action::None) return Action::None;
        if (a == ConfirmDialog::Action::Yes) {
            const std::string path = levels_[static_cast<size_t>(focus_ - 1)].path;
            const FileResult r = deleteLevel(path, (fs::path(myDir_) / ".trash").string());
            mode_ = Mode::Grid;
            if (!r.ok) { status_ = r.error; return Action::None; }
            status_ = "Deleted (kept in MyLevels/.trash)";
            rescan({});
            return Action::None;
        }
        mode_ = Mode::Actions;  // No: back to the card's buttons
        return Action::None;
    }
    if (mode_ == Mode::Rename) return Action::None;  // keys and text arrive through key() / text()

    if (mode_ == Mode::Actions) {
        if (in.cancel) { mode_ = Mode::Grid; sound_ = MenuSound::Move; return Action::None; }
        // Three rows: Edit Play / Duplicate Rename Delete / Close. Left / Right step, Up / Down change row.
        const int before = btnFocus_;
        if (in.left) btnFocus_ = (btnFocus_ + kBtnCount - 1) % kBtnCount;
        else if (in.right) btnFocus_ = (btnFocus_ + 1) % kBtnCount;
        else if (in.down) btnFocus_ = btnFocus_ <= kPlay ? kDuplicate + btnFocus_ : kBack;
        else if (in.up) btnFocus_ = btnFocus_ == kBack ? kRename : btnFocus_ >= kDuplicate ? std::min<int>(kPlay, btnFocus_ - kDuplicate) : btnFocus_;
        if (btnFocus_ != before) sound_ = MenuSound::Move;
        if (in.confirm) return runButton(btnFocus_);
        return Action::None;
    }

    // Grid.
    if (in.cancel) { sound_ = MenuSound::Confirm; return Action::Back; }
    if (importRequested_) {  // Import from an older version: the caller picks the folder and copies
        importRequested_ = false;
        sound_ = MenuSound::Confirm;
        return Action::Import;
    }
    const int before = focus_;
    const int c = std::max(1, cols_);
    if (in.left) focus_ = std::max(0, focus_ - 1);
    if (in.right) focus_ = std::min(n - 1, focus_ + 1);
    if (in.up && focus_ - c >= 0) focus_ -= c;
    if (in.down) focus_ = std::min(n - 1, focus_ + c);
    if (wheel_ != 0) {  // the wheel scrolls a row at a time (the focus follows)
        focus_ = std::clamp(focus_ + (wheel_ > 0 ? -c : c), 0, n - 1);
        wheel_ = 0;
    }
    if (focus_ != before) { sound_ = MenuSound::Move; follow(); }
    if (in.confirm) {
        sound_ = MenuSound::Confirm;
        if (focus_ == 0) return Action::NewLevel;
        openActions();
    }
    return Action::None;
}

void MyLevelsScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    if (thumbs_) thumbs_->beginFrame();
    const kit::Canvas cv = chrome_.start(r, skin);
    const kit::Look& L = kit::look();
    const float W = std::min(cv.w - 16, 420.0f), H = cv.h - 16;
    {
        const bool hov = mode_ == Mode::Grid && kit::backRect(cv.pixel).contains(px_, py_);
        chrome_.backState({hov, hov && pane::mouseHeld(), false, false});
    }
    const pane::Frame f = chrome_.shell(r, W, H, kHeadH, kFootH, 0.55f);
    chrome_.title(r, f, kit::Icon::Folder, "My Levels");
    {  // header right: the level count, then the Import button (an older version's levels; key I / pad Y)
        const std::string count = std::to_string(levels_.size()) + (levels_.size() == 1 ? " level" : " levels");
        const float bw = kit::textW("Import", pane::kSmall, kit::Weight::Bold) + 40.0f / 3 + 8, bh = kHeadH - 6;
        importRect_ = {f.head.r() - 6 - bw, f.head.cy() - bh / 2, bw, bh};
        const bool hov = mode_ == Mode::Grid && importRect_.contains(px_, py_);
        kit::button(r, anim::id("myl.import"), importRect_, "Import", false, {hov, hov && pane::mouseHeld(), false, false}, kit::Icon::Import, pane::kSmall);
        kit::textMid(r, count, importRect_.x - 8, f.head.y, f.head.h, pane::kSmall, L.textDim, kit::Align::Right, kit::Weight::Bold);
    }

    // --- the grid ---
    const kit::FRect body{f.body.x + kPad, f.body.y + kPad, f.body.w - 2 * kPad, f.body.h - 2 * kPad};
    cols_ = std::max(1, static_cast<int>((body.w + kGap) / (kCardW + kGap)));
    rows_ = std::max(1, static_cast<int>((body.h + kGap) / (kCardH + kGap)));
    const float gridW = cols_ * kCardW + (cols_ - 1) * kGap;
    const float x0 = body.x + std::floor((body.w - gridW) / 2);
    cardRects_.clear();
    const int first = scrollRow_ * cols_;
    for (int k = 0; k < cols_ * rows_ && first + k < cardCount(); ++k) {
        const int card = first + k;
        const kit::FRect rc{x0 + (k % cols_) * (kCardW + kGap), body.y + (k / cols_) * (kCardH + kGap), kCardW, kCardH};
        cardRects_.push_back(rc);
        const bool hov = mode_ == Mode::Grid && rc.contains(px_, py_);
        kit::roundFill(r, rc, kit::rCard, hov ? L.hover : L.panel);
        kit::roundFrame(r, rc, kit::rCard, f.px, L.border);
        const kit::FRect th{rc.x + 3, rc.y + 3, rc.w - 6, kThumbH};
        if (card == 0) {  // "+ New level"
            kit::roundFill(r, th, kit::rSmall, kit::withAlpha(L.accent, 0.18f));
            kit::icon(r, kit::Icon::Plus, th.cx(), th.cy(), 18, L.accent, true);
            kit::textMid(r, "New level", rc.cx(), th.b() + 2, 12, pane::kBody, L.text, kit::Align::Center, kit::Weight::Bold);
            kit::textMid(r, "Start from a blank stage", rc.cx(), th.b() + 13, 9, pane::kSmall, L.textDim, kit::Align::Center);
            continue;
        }
        const LevelInfo& lv = levels_[static_cast<size_t>(card - 1)];
        kit::roundFill(r, th, kit::rSmall, L.bg);
        if (SDL_Texture* t = thumbs_ ? thumbs_->get(lv) : nullptr) {
            const SDL_FRect dst{th.x, th.y, th.w, th.h};
            SDL_RenderCopyF(r, t, nullptr, &dst);
        } else {
            const bool bad = lv.broken || (thumbs_ && thumbs_->failed(lv));
            kit::icon(r, bad ? kit::Icon::Warning : kit::Icon::Picture, th.cx(), th.cy(), 12, L.textDim);
        }
        const std::string title = lv.title.empty() ? lv.name : lv.title;
        kit::textMid(r, kit::fit(title, pane::kBody, rc.w - 6, kit::Weight::Bold), rc.x + 3, th.b() + 2, 12, pane::kBody, L.text,
                     kit::Align::Left, kit::Weight::Bold);
        const std::string meta = (lv.style.empty() ? std::string() : lv.style + "  ") + formatDate(lv.mtime);
        kit::textMid(r, kit::fit(meta, pane::kSmall, rc.w - 6), rc.x + 3, th.b() + 13, 9, pane::kSmall, L.textDim);
    }
    // The focus ring glides between cards (hidden while a popup is open).
    const int vis = focus_ - first;
    if (mode_ == Mode::Grid && vis >= 0 && vis < static_cast<int>(cardRects_.size())) {
        rim_.to(cardRects_[static_cast<size_t>(vis)], !rim_.shown());
        rim_.draw(r, kit::rCard, cv.pixel);
    }
    const int totalRows = (cardCount() + cols_ - 1) / cols_;
    pane::scrollbar(r, {body.r() + 2, body.y, 2, body.h}, static_cast<float>(scrollRow_), static_cast<float>(rows_),
                    static_cast<float>(totalRows), false);

    // --- footer: what to do, or the last result ---
    const std::string foot = !status_.empty() ? status_
                             : focus_ == 0     ? Prompt::fmt("{OK}: new level    {Y:I}: import from an older version    {BACK}: title")
                                               : Prompt::fmt("{OK}: Edit / Play / Duplicate / Rename / Delete    {BACK}: title");
    kit::textMid(r, kit::fit(foot, pane::kSmall, f.foot.w - 16), f.foot.x + 8, f.foot.y, f.foot.h, pane::kSmall, L.textDim);

    chrome_.finish(r, f);

    // --- the card's popup (its own canvas, over the finished window) ---
    if (mode_ != Mode::Grid && mode_ != Mode::Delete && focus_ > 0 && focus_ - 1 < static_cast<int>(levels_.size())) {
        kit::begin(r);
        const LevelInfo& lv = levels_[static_cast<size_t>(focus_ - 1)];
        kit::scrim(r, 0.45f);
        const float pw = std::min(cv.w - 16, 220.0f), ph = 112;
        popupRect_ = {std::round((cv.w - pw) / 2), std::round((cv.h - ph) / 2), pw, ph};
        const kit::FRect& p = popupRect_;
        kit::window(r, p);
        const std::string title = lv.title.empty() ? lv.name : lv.title;
        kit::textMid(r, kit::fit(title, pane::kTitle, p.w - 16, kit::Weight::Heavy), p.x + 8, p.y + 4, 14, pane::kTitle, L.text,
                     kit::Align::Left, kit::Weight::Heavy);
        kit::textMid(r, kit::fit(fs::path(lv.path).filename().string() + "  " + formatDate(lv.mtime), pane::kSmall, p.w - 16), p.x + 8, p.y + 17, 9,
                     pane::kSmall, L.textDim);
        const float bx = p.x + 8, bw = p.w - 16;
        // Big Edit / Play.
        const float bigW = (bw - 6) / 2, bigH = 26, bigY = p.y + 30;
        btnRects_[kEdit] = {bx, bigY, bigW, bigH};
        btnRects_[kPlay] = {bx + bigW + 6, bigY, bigW, bigH};
        // Small Duplicate / Rename / Delete, Close.
        const float smallY = bigY + bigH + 6, smallH = 16, smallW = (bw - 8) / 3;
        for (int i = 0; i < 3; ++i) btnRects_[kDuplicate + i] = {bx + i * (smallW + 4), smallY, smallW, smallH};
        btnRects_[kBack] = {bx, smallY + smallH + 6, bw, 14};
        if (mode_ == Mode::Rename) {
            const kit::FRect field{bx, smallY, bw - 40, smallH};
            renameOk_ = {field.r() + 4, smallY, 36, smallH};
            kit::roundFill(r, field, kit::rSmall, L.bg);
            kit::roundFrame(r, field, kit::rSmall, f.px, L.accent);
            const bool caret = static_cast<int>(anim::now() * 2) % 2 == 0;
            kit::textMid(r, kit::fit(renameText_ + (caret ? "|" : " "), pane::kBody, field.w - 8), field.x + 4, field.y, field.h,
                         pane::kBody, L.text);
            kit::button(r, anim::id("myl.ok"), renameOk_, "OK", true, {renameOk_.contains(px_, py_), false, false, false}, kit::Icon::Check);
            kit::textMid(r, "Type a new name, " + Prompt::label(Prompt::Confirm) + " to save, " + Prompt::label(Prompt::Back) + " to cancel", p.cx(), smallY + smallH + 4, 12, pane::kSmall, L.textDim,
                         kit::Align::Center);
        } else {
            for (int b = 0; b < kBtnCount; ++b) {
                if (b == kBack) continue;
                const bool hov = btnRects_[b].contains(px_, py_);
                kit::button(r, anim::id("myl.b", static_cast<uint32_t>(b) + 1), btnRects_[b], kBtnLabel[b], b == btnFocus_,
                            {hov, hov && pane::mouseHeld(), false, false}, kBtnIcon[b], b <= kPlay ? pane::kTitle : pane::kSmall);
            }
            const bool hovBack = btnRects_[kBack].contains(px_, py_);
            kit::button(r, anim::id("myl.back"), btnRects_[kBack], kBtnLabel[kBack], kBack == btnFocus_,
                        {hovBack, hovBack && pane::mouseHeld(), false, false}, kBtnIcon[kBack], pane::kSmall);
        }
        kit::end(r);
    }
    if (mode_ == Mode::Delete) confirm_.draw(r, skin);
}

}  // namespace mvr
