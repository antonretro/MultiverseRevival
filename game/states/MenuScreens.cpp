#include "game/states/MenuScreens.h"
#include <algorithm>
#include <cmath>
#include <SDL.h>
#include <SDL_image.h>
#include "engine/platform/GamePad.h"
#include "engine/render/TextureCache.h"
#include "game/ui/Hud.h"

namespace mvr {

namespace {

constexpr int kW = Hud::kScreenW, kH = Hud::kScreenH;
constexpr int kMenuW = 136;   // button width on the pause menu; placed by eye
constexpr unsigned kHeading = UiColor::TextFocus;  // section headings in lists; placed by eye
constexpr unsigned kHint = 0xFFB0B0B0;             // hint lines under menus; placed by eye

// Draws one frame of any sheet at its anchor, like UiSkin::frame does for UIElement.
void drawSprite(SDL_Renderer* r, TextureCache& tex, const SpriteSheet& sheet, int index, int x, int y) {
    if (index < 0 || index >= static_cast<int>(sheet.frames.size())) return;
    SDL_Texture* t = tex.get(sheet.image);
    if (!t) return;
    const SpriteFrame& f = sheet.frames[index];
    SDL_Rect src{f.x, f.y, f.w, f.h};
    SDL_Rect dst{x - static_cast<int>(f.ox), y - static_cast<int>(f.oy), f.w, f.h};
    SDL_RenderCopy(r, t, &src, &dst);
}

SpriteSheet tryLoad(const std::string& dir, const std::string& name) {
    try {
        return loadSprite(dir, name);
    } catch (...) {
        return {};
    }
}

// Button width for a label before a font is at hand: FontPP capitals are 7 px + 1, plus padding.
int guessWidth(const std::string& label) { return static_cast<int>(label.size()) * 7 + 16; }

void fillBlack(SDL_Renderer* r) {
    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
    SDL_Rect all{0, 0, kW, kH};
    SDL_RenderFillRect(r, &all);
}

// A compact text list (no per-row boxes): label centred, focused row yellow with a '>' cursor,
// disabled rows grey. Used where a list is too long for the boxed UIButton look. Placed by eye.
void drawTextList(SDL_Renderer* r, const UiSkin& skin, const UiMenu& m) {
    for (size_t i = 0; i < m.items.size(); ++i) {
        const UiButton& b = m.items[i];
        const bool focused = static_cast<int>(i) == m.focus();
        const unsigned col = !b.enabled ? UiColor::TextDisabled : focused ? UiColor::TextFocus : UiColor::Text;
        const int ty = b.rect.y + (b.rect.h - BitmapFont::kCell) / 2;
        skin.text(r, b.label, b.rect.x + b.rect.w / 2, ty, col, BitmapFont::Align::Center);
        if (focused) {
            const int half = skin.font().textWidth(b.label) / 2;
            skin.text(r, ">", b.rect.x + b.rect.w / 2 - half - 10, ty, UiColor::TextFocus);
        }
    }
}

// A window sized around a menu's rows, with room for a hint line under them.
UiRect windowAround(const UiMenu& m, int padX, int padTop, int padBottom) {
    const UiRect b = m.bounds();
    return {b.x - padX, b.y - padTop, b.w + 2 * padX, b.h + padTop + padBottom};
}

}  // namespace

void MenuScreenBase::cue(UiMenu::Event e) {
    if (e == UiMenu::Event::Moved) sound_ = MenuSound::Move;
    else if (e == UiMenu::Event::Activated) sound_ = MenuSound::Confirm;
}

// --- TitleScreen ---

namespace {
constexpr int kPanelPadTop = 7;   // panel edge to the first row; placed by eye
constexpr int kHintH = 24;        // separator + hint line + bottom padding; placed by eye
constexpr unsigned kFocusBarAlpha = 0x38;  // focus bar fill, white (ours)
constexpr double kPi = 3.14159265358979323846;

double easeOutCubic(double t) { const double u = t - 1.0; return u * u * u + 1.0; }
}  // namespace

TitleScreen::TitleScreen() {
    menu_.add("NEW GAME");
    menu_.add("CONTINUE", -1, false);   // "CONTINUE (%s)": needs profiles / saves
    menu_.add("LEVELS");               // was "STAGE SELECT": opens the LEVELS hub (game/states/LevelsHub.h)
    menu_.add("Stage Pack", -1, false); // "Select Stage Pack": not built yet
    menu_.add("Challenge", -1, false);  // Challenge mode: not built yet
    menu_.add("Editor");                // the in-app editor (game/editor/Editor)
    menu_.add("OPTIONS");
    menu_.add("See credits");
    menu_.add("Close game");
    relayout();
}

TitleScreen::~TitleScreen() {
    if (logoTex_) SDL_DestroyTexture(logoTex_);
}

const char* TitleScreen::hint(int item) {
    switch (item) {  // ours
    case kNewGame: return "Start from the first stage";
    case kContinue: return "Carry on with a saved game";
    case kStageSelect: return "Your levels, game levels, online";
    case kStagePack: return "Play a pack of stages";
    case kChallenge: return "Clear stages under special rules";
    case kEditor: return "Build and test your stages";
    case kOptions: return "Sound, window and controls";
    case kCredits: return "Who made the game";
    case kQuit: return "Back to the desktop";
    default: return "";
    }
}

// Only enabled items get a row (ours): the disabled stubs stay in the list for focus order and
// tests, but are not shown.
void TitleScreen::relayout() {
    const int w = kPanelW - 16;
    int row = 0;
    for (UiButton& b : menu_.items) {
        if (b.enabled) b.rect = {kW / 2 - w / 2, kPanelTop + kPanelPadTop + row++ * kRowPitch, w, kRowPitch};
        else b.rect = {kW / 2, -kH, 0, 0};
    }
}

UiRect TitleScreen::panelRect() const {
    int rows = 0;
    for (const UiButton& b : menu_.items) rows += b.enabled ? 1 : 0;
    return {kW / 2 - kPanelW / 2, kPanelTop, kPanelW, kPanelPadTop + rows * kRowPitch + kHintH};
}

void TitleScreen::load(const std::string& spriteDir, const std::string& logoDir) {
    const std::string& dir = logoDir.empty() ? spriteDir : logoDir;
    etc_ = tryLoad(dir, "Etc");
    hud_ = tryLoad(spriteDir, "Hud");
    imageLogo_ = false;
    logoPng_ = dir + "/" + (etc_.image.empty() ? std::string("Etc") : etc_.image) + ".png";
    if (logoTex_) SDL_DestroyTexture(logoTex_);
    logoTex_ = nullptr;
}

bool TitleScreen::loadImageLogo(const std::string& pngPath) {
    if (SDL_RWops* f = SDL_RWFromFile(pngPath.c_str(), "rb")) SDL_RWclose(f);
    else return false;
    logoPng_ = pngPath;
    imageLogo_ = true;
    if (logoTex_) SDL_DestroyTexture(logoTex_);
    logoTex_ = nullptr;
    return true;
}

bool TitleScreen::releaseLogo() const {
    return !imageLogo_ && etc_.frames.size() >= 3 && etc_.frames[0].oy == 0 && etc_.frames[1].oy == 0;
}

void TitleScreen::reset() {
    pressStart_ = true;
    frame_ = 0;
    leave_ = kLeaveFrames;
    slide_ = kMenuSlideFrames;
    focusY_ = -1;
    menu_.setFocus(kNewGame);
    sound_.clear();
}

void TitleScreen::showMenu() {
    pressStart_ = false;
    leave_ = kLeaveFrames;
    slide_ = kMenuSlideFrames;
    focusY_ = -1;
    frame_ = std::max(frame_, kLogoDropFrames + kLogoBounceFrames);
    sound_.clear();
}

void TitleScreen::setEnabled(Item item, bool on) {
    menu_.items[item].enabled = on;
    menu_.setFocus(menu_.focus());
    relayout();
}

int TitleScreen::logoOffsetY() const {
    if (frame_ < kLogoDropFrames) {  // falls in from above the screen, speeding up
        const double t = static_cast<double>(frame_) / kLogoDropFrames;
        return -static_cast<int>(std::lround((kLogoBottom + 16) * (1.0 - t * t)));
    }
    const int f = frame_ - kLogoDropFrames;
    if (f < kLogoBounceFrames)  // one small hop
        return -static_cast<int>(std::lround(6.0 * std::sin(kPi * f / kLogoBounceFrames)));
    return static_cast<int>(std::lround(std::sin(2.0 * kPi * (f - kLogoBounceFrames) / 150.0)));  // 1 px idle bob
}

TitleScreen::Action TitleScreen::update(const UiInput& in) {
    sound_.clear();
    if (frame_ < (1 << 30)) ++frame_;
    if (leave_ < kLeaveFrames) ++leave_;
    else if (slide_ < kMenuSlideFrames) ++slide_;
    if (pressStart_) {
        if (in.any || in.confirm) {
            pressStart_ = false;
            leave_ = slide_ = 0;
            focusY_ = -1;
            frame_ = std::max(frame_, kLogoDropFrames + kLogoBounceFrames);  // a press skips the logo drop
            menu_.setFocus(kNewGame);
            sound_ = MenuSound::Confirm;
        }
        return Action::None;
    }
    const UiMenu::Event e = menu_.update(in);
    // The focus bar glides to the focused row (ours).
    const double target = menu_.items[menu_.focus()].rect.y;
    if (focusY_ < 0 || slide_ < kMenuSlideFrames) focusY_ = target;
    else {
        focusY_ += (target - focusY_) * 0.45;
        if (std::fabs(target - focusY_) < 0.5) focusY_ = target;
    }
    if (e == UiMenu::Event::Cancelled) {
        // Back on the menu returns to the press-start page (ours), without replaying the logo drop.
        reset();
        frame_ = kLogoDropFrames + kLogoBounceFrames;
        return Action::None;
    }
    cue(e);
    if (e != UiMenu::Event::Activated) return Action::None;
    switch (menu_.focus()) {
    case kNewGame: return Action::NewGame;
    case kContinue: return Action::Continue;
    case kStageSelect: return Action::StageSelect;
    case kStagePack: return Action::StagePack;
    case kChallenge: return Action::Challenge;
    case kEditor: return Action::Editor;
    case kOptions: return Action::Options;
    case kCredits: return Action::Credits;
    case kQuit: return Action::Quit;
    default: return Action::None;
    }
}

void TitleScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    if (!logoTex_ && (imageLogo_ || !etc_.frames.empty())) logoTex_ = IMG_LoadTexture(r, logoPng_.c_str());
    const int dy = logoOffsetY();
    const int settled = kLogoDropFrames + kLogoBounceFrames;

    // Logo pieces (src on the logo texture, dst on screen).
    struct Piece { SDL_Rect src, dst; };
    std::vector<Piece> pieces;
    if (logoTex_ && imageLogo_) {
        int w = 0, h = 0;
        SDL_QueryTexture(logoTex_, nullptr, nullptr, &w, &h);
        pieces.push_back({{0, 0, w, h}, {kW / 2 - w / 2, kLogoBottom - h + dy, w, h}});
    } else if (logoTex_) {
        auto piece = [&](int i, int x, int y) {
            const SpriteFrame& f = etc_.frames[i];
            pieces.push_back({{f.x, f.y, f.w, f.h},
                              {x - static_cast<int>(f.ox), y - static_cast<int>(f.oy) + dy, f.w, f.h}});
        };
        if (releaseLogo()) {
            for (int i = 0; i < 3; ++i) piece(i, kW / 2, kLogoY[i]);  // GameStateTitle::vfunction5
        } else {
            piece(0, kW / 2, kLogoBottom);
        }
    }
    if (pieces.empty()) {
        skin.text(r, "MARIO MULTIVERSE", kW / 2, kLogoBottom - 24 + dy, UiColor::Text, BitmapFont::Align::Center);
    } else {
        for (const Piece& p : pieces) SDL_RenderCopy(r, logoTex_, &p.src, &p.dst);
        // Shine (ours): a slanted light band sweeps across the logo every few seconds, drawn as the
        // logo itself added on top, one 1 px row strip at a time, so only the logo's pixels light up.
        const int phase = frame_ - settled;
        if (phase >= 0 && phase % kShinePeriod < kShineFrames) {
            int left = kW, right = 0, top = kH;
            for (const Piece& p : pieces) {
                left = std::min(left, p.dst.x);
                right = std::max(right, p.dst.x + p.dst.w);
                top = std::min(top, p.dst.y);
            }
            constexpr int kBand = 10;
            const int travel = right - left + 2 * kBand + 60;
            const int bandX = left - kBand + travel * (phase % kShinePeriod) / kShineFrames;
            SDL_SetTextureBlendMode(logoTex_, SDL_BLENDMODE_ADD);
            SDL_SetTextureColorMod(logoTex_, 0x60, 0x60, 0x60);
            for (const Piece& p : pieces)
                for (int y = 0; y < p.dst.h; ++y) {
                    const int x0 = std::max(p.dst.x, bandX - (p.dst.y + y - top) / 2);
                    const int x1 = std::min(p.dst.x + p.dst.w, bandX - (p.dst.y + y - top) / 2 + kBand);
                    if (x1 <= x0) continue;
                    SDL_Rect src{p.src.x + (x0 - p.dst.x), p.src.y + y, x1 - x0, 1};
                    SDL_Rect dst{x0, p.dst.y + y, x1 - x0, 1};
                    SDL_RenderCopy(r, logoTex_, &src, &dst);
                }
            SDL_SetTextureColorMod(logoTex_, 0xFF, 0xFF, 0xFF);
            SDL_SetTextureBlendMode(logoTex_, SDL_BLENDMODE_BLEND);
        }
    }

    if (pressStart_ || leave_ < kLeaveFrames) {
        unsigned argb = 0xFFFFFFFF;
        if (pressStart_) {
            if (frame_ < kLogoDropFrames) return;  // appears once the logo has landed
            // Soft pulse (ours): alpha between 0x60 and 0xFF, 1.5 s per breath.
            const double k = 0.5 + 0.5 * std::cos(2.0 * kPi * (frame_ - kLogoDropFrames) / 90.0);
            argb = (static_cast<unsigned>(0x60 + (0xFF - 0x60) * k) << 24) | 0xFFFFFFu;
        } else if ((leave_ / 2) % 2) {
            return;  // quick flicker after the press
        }
        fixed_.draw(r, skin.textures(), "PRESS ANY KEY TO START", kW / 2, kPressStartY, argb,
                    BitmapFont::Align::Center, true);
        return;
    }

    // Menu panel, sliding up into place (ours).
    const double slide = easeOutCubic(static_cast<double>(slide_) / kMenuSlideFrames);
    const int off = static_cast<int>(std::lround((1.0 - slide) * 28));
    UiRect panel = panelRect();
    panel.y += off;
    for (size_t i = 0; i < menu_.items.size(); ++i)  // wide enough for every hint, so it never changes size
        if (menu_.items[i].enabled) panel.w = std::max(panel.w, skin.font().textWidth(hint(static_cast<int>(i))) + 24);
    panel.x = kW / 2 - panel.w / 2;
    skin.panel(r, panel, PanelStyle::Navy);
    const UiButton& fb = menu_.items[menu_.focus()];
    if (fb.enabled) {
        const int by = static_cast<int>(std::lround(focusY_ < 0 ? fb.rect.y : focusY_)) + off;
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(r, 0xFF, 0xFF, 0xFF, kFocusBarAlpha);
        SDL_Rect bar{panel.x + 5, by, panel.w - 10, kRowPitch};
        SDL_RenderFillRect(r, &bar);
        // Cursor: the HUD's Mario head, nudging right every 16 frames (ours). '>' without a Hud sheet.
        const int nudge = (frame_ / 16) % 2;
        if (hud_.frames.size() > 25) drawSprite(r, skin.textures(), hud_, 25, bar.x + 9 + nudge, by + kRowPitch - 1);
        else skin.text(r, ">", bar.x + 4 + nudge, by + (kRowPitch - BitmapFont::kCell) / 2, UiColor::TextFocus);
    }
    for (size_t i = 0; i < menu_.items.size(); ++i) {
        const UiButton& b = menu_.items[i];
        if (!b.enabled) continue;
        const bool focused = static_cast<int>(i) == menu_.focus();
        skin.text(r, b.label, kW / 2, b.rect.y + off + (kRowPitch - BitmapFont::kCell) / 2 + 1,
                  focused ? UiColor::TextFocus : UiColor::Text, BitmapFont::Align::Center);
    }
    const int sepY = panel.y + panel.h - kHintH + 2;
    SDL_SetRenderDrawColor(r, 0xFF, 0xFF, 0xFF, 0x40);
    SDL_Rect sep{panel.x + 8, sepY, panel.w - 16, 1};
    SDL_RenderFillRect(r, &sep);
    skin.text(r, hint(menu_.focus()), kW / 2, sepY + 5, kHint, BitmapFont::Align::Center);
}

void TitleScreen::drawFooter(SDL_Renderer* r, const UiSkin& skin, int w, int h) const {
    // GameStateTitle::vfunction5 draws "Made by neoarc. Original Game by %c1985 NINTENDO." (%c = 9,
    // the (c) glyph) in the fixed font at (16, H - 20). The remake splits it (ours): the Revival
    // build bottom-left, neoarc's credit and the original Nintendo line bottom-right.
    constexpr unsigned kFooter = 0xFFC8C8C8;
    // A dark band under the footer so it reads over any stage (ours): fades in over 8 px, then 0x90 black.
    constexpr int kBand = 30, kRamp = 8;
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    for (int y = 0; y < kBand; ++y) {
        const int a = y < kRamp ? 0x90 * (y + 1) / (kRamp + 1) : 0x90;
        SDL_SetRenderDrawColor(r, 0, 0, 0, static_cast<Uint8>(a));
        SDL_Rect row{0, h - kBand + y, w, 1};
        SDL_RenderFillRect(r, &row);
    }
    if (!version_.empty()) skin.text(r, version_, 6, h - 12, kFooter);
    skin.text(r, "Original game by neoarc", w - 6, h - 23, kFooter, BitmapFont::Align::Right);
    fixed_.draw(r, skin.textures(), "Original Game by \x09" "1985 NINTENDO.", w - 6, h - 12, kFooter,
                BitmapFont::Align::Right, true);
    // The press flash (ours): a short white flash over the whole canvas.
    if (!pressStart_ && leave_ < kLeaveFrames) {
        const int a = 0x70 * (kLeaveFrames - leave_) / kLeaveFrames;
        if (a > 0) {
            SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(r, 0xFF, 0xFF, 0xFF, static_cast<Uint8>(a));
            SDL_Rect all{0, 0, w, h};
            SDL_RenderFillRect(r, &all);
        }
    }
}

// --- ListView ---

void ListView::setFocus(int i) {
    focus_ = rows.empty() ? 0 : std::clamp(i, 0, static_cast<int>(rows.size()) - 1);
    clampView();
}

void ListView::clampView() {
    const int n = static_cast<int>(rows.size());
    if (selectable) {
        if (focus_ < first_) first_ = focus_;
        if (focus_ >= first_ + visible) first_ = focus_ - visible + 1;
    }
    first_ = std::clamp(first_, 0, std::max(0, n - visible));
}

bool ListView::update(const UiInput& in) {
    const int n = static_cast<int>(rows.size());
    if (n == 0) return false;
    const int f0 = focus_, v0 = first_;
    int step = in.up ? -1 : in.down ? 1 : in.left ? -visible : in.right ? visible : 0;
    if (step == 0) return false;
    if (selectable) {
        // Single steps wrap round; page jumps stop at the ends.
        if (step == 1 || step == -1) focus_ = (focus_ + step + n) % n;
        else focus_ = std::clamp(focus_ + step, 0, n - 1);
    } else {
        first_ += step;
    }
    clampView();
    return focus_ != f0 || first_ != v0;
}

void ListView::draw(SDL_Renderer* r, const UiSkin& skin, UiRect area, int pitch) const {
    const int n = static_cast<int>(rows.size());
    for (int i = first_; i < std::min(n, first_ + visible); ++i) {
        const int y = area.y + (i - first_) * pitch;
        const bool focused = selectable && i == focus_;
        unsigned col = i < static_cast<int>(colours.size()) && colours[i] ? colours[i] : UiColor::Text;
        if (focused) col = UiColor::TextFocus;
        if (selectable) {
            skin.text(r, rows[i], area.x + 12, y, col);
            if (focused) skin.text(r, ">", area.x + 2, y, UiColor::TextFocus);
        } else {
            skin.text(r, rows[i], area.x + (area.w - 10) / 2, y, col, BitmapFont::Align::Center);
        }
    }
    if (n > visible) skin.scrollbar(r, {area.x + area.w - 10, area.y - 2, 10, visible * pitch}, first_, visible, n);
}

// --- StageSelectScreen ---

void StageSelectScreen::open(std::vector<std::string> levels, int current) {
    list_.rows = std::move(levels);
    list_.visible = 14;
    list_.setFocus(current);
    sound_.clear();
}

StageSelectScreen::Action StageSelectScreen::update(const UiInput& in) {
    sound_.clear();
    if (in.cancel) return Action::Back;
    if (in.confirm && !list_.rows.empty()) {
        sound_ = MenuSound::Confirm;
        return Action::Play;
    }
    if (list_.update(in)) sound_ = MenuSound::Move;
    return Action::None;
}

void StageSelectScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    const UiRect win{40, 24, kW - 80, 196};
    drawWindow(r, skin, win, "STAGE SELECT");
    list_.draw(r, skin, {win.x + 10, win.y + 14, win.w - 20, 0});
    const std::string pos = std::to_string(list_.focus() + 1) + " / " + std::to_string(list_.rows.size());
    skin.text(r, pos, win.x + win.w - 12, win.y + win.h - 14, kHint, BitmapFont::Align::Right);
    skin.text(r, "Left/Right: page", win.x + 12, win.y + win.h - 14, kHint);
}

// --- ConfirmDialog ---

void ConfirmDialog::open(std::string question, std::string no, std::string yes) {
    question_ = std::move(question);
    menu_ = UiMenu{};
    menu_.columns = 2;
    menu_.add(std::move(no));
    menu_.add(std::move(yes));
    const int w = std::max(guessWidth(menu_.items[0].label), guessWidth(menu_.items[1].label));
    menu_.layout(kW / 2 - w - 6, 128, w, 12, 12);
    menu_.setFocus(0);
    sound_.clear();
}

ConfirmDialog::Action ConfirmDialog::update(const UiInput& in) {
    sound_.clear();
    const UiMenu::Event e = menu_.update(in);
    if (e == UiMenu::Event::Cancelled) return Action::No;
    cue(e);
    if (e != UiMenu::Event::Activated) return Action::None;
    return menu_.focus() == 1 ? Action::Yes : Action::No;
}

void ConfirmDialog::draw(SDL_Renderer* r, const UiSkin& skin) const {
    skin.dim(r, kW, kH);  // UIPopup dim, confirmed colour
    const UiRect b = menu_.bounds();
    const int w = std::max(b.w + 32, skin.font().textWidth(question_) + 32);
    const UiRect win{kW / 2 - w / 2, 96, w, 56};
    skin.panel(r, win, PanelStyle::Navy);
    skin.text(r, question_, kW / 2, win.y + 12, UiColor::Text, BitmapFont::Align::Center);
    menu_.draw(r, skin);
}

// --- PauseMenu ---

PauseMenu::PauseMenu() {
    menu_.add("Continue");
    menu_.add("Restart Stage");
    menu_.add("Give up 1 life");
    menu_.add("Sound settings");
    menu_.add("Go to Title");
    menu_.layout(kW / 2 - kMenuW / 2, 74, kMenuW, 12, 8);
}

void PauseMenu::open() {
    menu_.setFocus(kContinue);
    dim_ = 0;
    sound_ = MenuSound::Pause;
}

PauseMenu::Action PauseMenu::update(const UiInput& in) {
    sound_.clear();
    if (dim_ < kDimTarget) dim_ += std::max(1, (kDimTarget - dim_) / 3);  // GameStatePause::vfunction4
    const UiMenu::Event e = menu_.update(in);
    if (e == UiMenu::Event::Cancelled) return Action::Continue;  // Esc resumes, no sound (original)
    cue(e);
    if (e != UiMenu::Event::Activated) return Action::None;
    switch (menu_.focus()) {
    case kContinue: return Action::Continue;
    case kRestart: return Action::Restart;
    case kGiveUp: return Action::GiveUp;
    case kSoundSettings: return Action::SoundSettings;
    case kGoToTitle: return Action::GoToTitle;
    default: return Action::None;
    }
}

void PauseMenu::draw(SDL_Renderer* r, const UiSkin& skin) const {
    skin.dim(r, kW, kH, static_cast<unsigned>(std::min(255, dim_ * 3)) << 24);
    const UiRect win = windowAround(menu_, 36, 18, 34);
    drawWindow(r, skin, win, "PAUSE");
    menu_.draw(r, skin);
    // Demo 2.1 hint strings under two of the items.
    const char* hint = menu_.focus() == kRestart ? "- You'll lose all progress"
                       : menu_.focus() == kGiveUp ? "- Continue from CheckPoint"
                                                  : "";
    skin.text(r, hint, kW / 2, win.y + win.h - 20, kHint, BitmapFont::Align::Center);
}

// --- OptionsScreen ---

OptionsScreen::OptionsScreen() {
    menu_.add("BGM:");
    menu_.add("S.E:");
    menu_.add("Window size");
    menu_.add("UI size");
    menu_.add("View");
    menu_.add("Full screen");
    menu_.add("Skip stage intro");
    menu_.add("HD textures");
    menu_.add("Reduce motion");
    menu_.add("Controls");
    menu_.add("Back");
    menu_.layout(kW / 2 - 96, 44, 192, 12, 3);
}

void OptionsScreen::open() {
    menu_.setFocus(kBGM);
    sound_.clear();
}

std::string OptionsScreen::valueText(int item) const {
    switch (item) {
    case kBGM: return std::to_string(config.volumeBGM);
    case kSE: return std::to_string(config.volumeSE);
    case kZoom: return std::to_string(config.zoom) + "x";
    case kUiSize: return config.uiSize == 1 ? "Large" : config.uiSize == 2 ? "Small" : "Normal";
    case kView: return config.viewMode == 1 ? "Fill window" : config.viewMode == 2 ? "Large" : "Original";
    case kFullscreen: return config.fullscreen ? "On" : "Off";
    case kSkipIntro: return config.skipStageIntro ? "On" : "Off";
    case kHdTextures: return config.hdTextures ? "On" : "Off";
    case kReduceMotion: return config.reduceMotion ? "On" : "Off";
    default: return {};
    }
}

OptionsScreen::Action OptionsScreen::update(const UiInput& in) {
    sound_.clear();
    const int item = menu_.focus();
    const bool valueRow = item <= kReduceMotion;
    if (valueRow && (in.left || in.right || (in.confirm && (item == kFullscreen || item == kSkipIntro || item == kHdTextures || item == kReduceMotion)))) {
        const int dir = in.left ? -1 : 1;
        GameConfig before = config;
        switch (item) {
        case kBGM: config.volumeBGM = std::clamp(config.volumeBGM + dir * kStep, 0, 100); break;
        case kSE: config.volumeSE = std::clamp(config.volumeSE + dir * kStep, 0, 100); break;
        case kZoom: config.zoom = std::clamp(config.zoom + dir, 1, GameConfig::kMaxZoom); break;
        case kUiSize: {  // Small < Normal < Large
            static constexpr int order[] = {2, 0, 1};
            int at = config.uiSize == 2 ? 0 : config.uiSize == 0 ? 1 : 2;
            config.uiSize = order[std::clamp(at + dir, 0, 2)];
            break;
        }
        case kView: config.viewMode = std::clamp(config.viewMode + dir, 0, 2); break;  // Original < Fill < Large
        case kFullscreen: config.fullscreen = !config.fullscreen; break;
        case kSkipIntro: config.skipStageIntro = !config.skipStageIntro; break;
        case kHdTextures: config.hdTextures = !config.hdTextures; break;
        case kReduceMotion: config.reduceMotion = !config.reduceMotion; break;
        default: break;
        }
        if (config.toJson() == before.toJson()) return Action::None;
        sound_ = MenuSound::Move;
        return Action::Changed;
    }
    const UiMenu::Event e = menu_.update(in);
    if (e == UiMenu::Event::Cancelled) return Action::Back;
    cue(e);
    if (e == UiMenu::Event::Activated && item == kControls) return Action::Controls;
    if (e == UiMenu::Event::Activated && item == kBack) return Action::Back;
    return Action::None;
}

void OptionsScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    const UiRect win = windowAround(menu_, 16, 18, 30);
    drawWindow(r, skin, win, "OPTIONS");
    // Buttons first (boxes, plain labels for Controls / Back), then label + value on value rows.
    UiMenu shown = menu_;
    for (int i = kBGM; i <= kReduceMotion; ++i) shown.items[i].label.clear();
    shown.draw(r, skin);
    for (int i = kBGM; i <= kReduceMotion; ++i) {
        const UiRect& rc = menu_.items[i].rect;
        const bool focused = menu_.focus() == i;
        const unsigned col = focused ? UiColor::TextFocus : UiColor::Text;
        const int ty = rc.y + (rc.h - BitmapFont::kCell) / 2;
        skin.text(r, menu_.items[i].label, rc.x + 8, ty, col);
        skin.text(r, focused ? "< " + valueText(i) + " >" : valueText(i), rc.x + rc.w - 8, ty, col,
                  BitmapFont::Align::Right);
    }
    const char* hint = menu_.focus() == kBGM ? "Change volume of BGM"
                       : menu_.focus() == kSE ? "Change volume of Sound-effect"
                       : menu_.focus() == kZoom ? "Window = 416x240 times this"
                       : menu_.focus() == kUiSize ? "Size of menus, HUD and editor"
                       : menu_.focus() == kView ? (config.viewMode == 1   ? "240 tall, as wide as the window"
                                                   : config.viewMode == 2 ? "See more of the level"
                                                                          : "416x240, like the original")
                       : menu_.focus() == kHdTextures ? "Sharper @2x pictures where a style has them"
                       : menu_.focus() == kReduceMotion ? "No sweep when the editor changes style"
                                                : "";
    skin.text(r, hint, kW / 2, win.y + win.h - 20, kHint, BitmapFont::Align::Center);
}

// --- ControlsScreen ---

ControlsScreen::ControlsScreen() {
    for (int a = 0; a < GameConfig::kActionCount; ++a) menu_.add(GameConfig::actionName(a));
    menu_.add("Reset to defaults");
    menu_.add("Back");
    menu_.layout(kW / 2 - 96, 40, 192, 12, 4);
}

void ControlsScreen::open() {
    menu_.setFocus(0);
    waiting_ = false;
    sound_.clear();
}

ControlsScreen::Action ControlsScreen::capture(int keycode) {
    sound_.clear();
    if (!waiting_) return Action::None;
    if (keycode == SDLK_ESCAPE) { waiting_ = false; return Action::None; }
    if (padTab_) return Action::None;  // still waiting for a pad button
    waiting_ = false;
    config.bind(menu_.focus(), keycode);
    sound_ = MenuSound::Confirm;
    return Action::Changed;
}

ControlsScreen::Action ControlsScreen::capturePad(int button) {
    sound_.clear();
    if (!waiting_) return Action::None;
    if (button == PadButton::Back) { waiting_ = false; return Action::None; }
    if (!padTab_) return Action::None;  // still waiting for a key
    waiting_ = false;
    config.bindPad(menu_.focus(), button);
    sound_ = MenuSound::Confirm;
    return Action::Changed;
}

ControlsScreen::Action ControlsScreen::update(const UiInput& in) {
    sound_.clear();
    if (waiting_) return Action::None;
    if (in.left || in.right) {  // switch tab
        padTab_ = !padTab_;
        sound_ = MenuSound::Move;
        return Action::None;
    }
    const UiMenu::Event e = menu_.update(in);
    if (e == UiMenu::Event::Cancelled) return Action::Back;
    cue(e);
    if (e != UiMenu::Event::Activated) return Action::None;
    const int item = menu_.focus();
    if (item < GameConfig::kActionCount) {
        waiting_ = true;
        return Action::None;
    }
    if (item == GameConfig::kActionCount) {
        if (padTab_) config.pad = GameConfig::defaultPad();
        else config.keys = GameConfig::defaultKeys();
        return Action::Changed;
    }
    return Action::Back;
}

std::string ControlsScreen::valueText(int a) const {
    if (!padTab_) return SDL_GetKeyName(config.keys[a]);
    std::string out;
    for (int b : config.pad[a]) {
        if (b < 0) continue;
        if (!out.empty()) out += " / ";
        out += padButtonLabel(b, PadPrompts::style);
    }
    if (a <= GameConfig::kDown && config.padAxis) out += out.empty() ? "Stick" : " + Stick";
    return out.empty() ? "-" : out;
}

void ControlsScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    const UiRect win = windowAround(menu_, 28, 18, 30);
    drawWindow(r, skin, win, padTab_ ? "CONTROLS  < GAMEPAD >" : "CONTROLS  < KEYBOARD >");
    UiMenu shown = menu_;
    for (int a = 0; a < GameConfig::kActionCount; ++a) shown.items[a].label.clear();
    shown.draw(r, skin);
    for (int a = 0; a < GameConfig::kActionCount; ++a) {
        const UiRect& rc = menu_.items[a].rect;
        const bool focused = menu_.focus() == a;
        const unsigned col = focused ? UiColor::TextFocus : UiColor::Text;
        const int ty = rc.y + (rc.h - BitmapFont::kCell) / 2;
        skin.text(r, menu_.items[a].label, rc.x + 8, ty, col);
        const std::string key = focused && waiting_ ? (padTab_ ? "press a button..." : "press a key...") : valueText(a);
        skin.text(r, key, rc.x + rc.w - 8, ty, col, BitmapFont::Align::Right);
    }
    std::string hint;
    if (waiting_) hint = padTab_ ? std::string(padButtonLabel(PadButton::Back, PadPrompts::style)) + " cancels" : "Esc cancels";
    else if (PadPrompts::active) hint = std::string(padButtonLabel(PadButton::A, PadPrompts::style)) + ": change   Left/Right: tab";
    else hint = padTab_ ? "Confirm, then press a pad button" : "Confirm, then press a key";
    skin.text(r, hint, kW / 2, win.y + win.h - 20, kHint, BitmapFont::Align::Center);
}

// --- CreditsScreen ---

CreditsScreen::CreditsScreen() {
    // Demo 2.1 credit strings. The names and headings are verbatim; which names sit under which
    // heading follows their order in the string pool (inferred).
    struct Line { const char* text; bool heading; };
    static const Line lines[] = {
        {"Mario Multiverse", true},
        {"* Project Name *", false},
        {"Super fanmade Mario Bros.", false},
        {"* Code Name *", false},
        {"MarioV3 - since 2016.06.17", false},
        {"", false},
        {"Development", true},
        {"Engine & Game", false},
        {"neoarc", false},
        {"Presented by neoarc", false},
        {"", false},
        {"Supporters", true},
        {"Mad Nyle", false},
        {"hyron", false},
        {"Johanna", false},
        {"GlitchyPSI", false},
        {"ProneSlone", false},
        {"Idiwit", false},
        {"BatteryShark", false},
        {"Toonn", false},
        {"Cloudz :3", false},
        {"Abacta", false},
        {"Hooked", false},
        {"DeepInside", false},
        {"", false},
        {"DEMO2 Testers", true},
        {"SharkyTheGamingShark aka. JDFRG", false},
        {"Paperou", false},
        {"Pikachu Gamer", false},
        {"OrangeBucketGamer_", false},
        {"C_cat", false},
        {"Arkium", false},
        {"Gaco=MarioStormZ=Cake=Toadlie=Ali", false},
        {"Someone who made 5.22/7.8 patcher", false},
        {"", false},
        {"Every current and past beta tester", false},
        {"has contributed to the game in some way,", false},
        {"big or small.", false},
        {"", false},
        {"Inspired By", true},
        {"Super Mario Bros. 1,2,3", false},
        {"Super Mario World", false},
        {"Super Mario Maker 1,2", false},
        {"", false},
        {"Original Game By", true},
        {"Nintendo", false},
        {"", false},
        {"Multiverse Revival", true},
        {"An unofficial remake that runs on", false},
        {"your own copy of the original game.", false},
        {"Not endorsed by Nintendo or neoarc.", false},
    };
    for (const Line& l : lines) {
        list_.rows.push_back(l.text);
        list_.colours.push_back(l.heading ? kHeading : 0u);
    }
    list_.selectable = false;
    list_.visible = 15;
}

void CreditsScreen::open() {
    list_.setFocus(0);
    while (list_.update({true}))  // back to the top
        ;
    sound_.clear();
}

CreditsScreen::Action CreditsScreen::update(const UiInput& in) {
    sound_.clear();
    if (in.cancel || in.confirm) return Action::Back;
    list_.update(in);
    return Action::None;
}

void CreditsScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    const UiRect win{48, 20, kW - 96, 200};
    drawWindow(r, skin, win, "CREDITS");
    list_.draw(r, skin, {win.x + 10, win.y + 14, win.w - 20, 0});
}

// --- StageIntroCard ---

void StageIntroCard::load(const std::string& spriteDir, const std::string& character) {
    character_ = tryLoad(spriteDir, character);
}

void StageIntroCard::open(std::string worldName, int lives) {
    world_ = std::move(worldName);
    lives_ = lives;
    frame_ = 0;
    sound_.clear();
}

StageIntroCard::Action StageIntroCard::update(const UiInput&) {
    if (frame_ < kHoldFrames) ++frame_;
    return frame_ >= kHoldFrames ? Action::Done : Action::None;
}

void StageIntroCard::draw(SDL_Renderer* r, const UiSkin& skin) const {
    fillBlack(r);
    TextureCache& tex = skin.textures();
    fixed_.draw(r, tex, "WORLD " + world_, kW / 2 - 40, kWorldY);
    drawSprite(r, tex, character_, 0, kW / 2 - 28, kLivesY + 8);  // feet on the text baseline
    fixed_.draw(r, tex, "*", kW / 2 - 8, kLivesY);
    fixed_.draw(r, tex, std::to_string(lives_), kW / 2 + 15, kLivesY);
}

// --- ResultBanner ---

void ResultBanner::open(Kind k) {
    kind_ = k;
    frame_ = 0;
    done_ = false;
    sound_.clear();
}

ResultBanner::Action ResultBanner::update(const UiInput& in) {
    if (done_) return Action::Done;
    // GameStateTimeUp / GameStateGameOver::vfunction4: a jump or confirm press skips to the end.
    if (in.confirm) frame_ = holdFrames();
    else ++frame_;
    if (frame_ >= holdFrames()) done_ = true;
    return done_ ? Action::Done : Action::None;
}

void ResultBanner::draw(SDL_Renderer* r, const UiSkin& skin, const Hud& hud) const {
    fillBlack(r);
    // Hud::drawBanner centres on cy; the banners are 12 px tall, so cy = bottom - 6.
    hud.drawBanner(r, skin.textures(), kind_ == Kind::GameOver ? Hud::Banner::GameOver : Hud::Banner::TimeUp,
                   kW / 2, kBottomY - 6);
}

}  // namespace mvr
