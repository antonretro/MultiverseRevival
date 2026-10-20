#include "game/states/MenuScreens.h"
#include <algorithm>
#include <SDL.h>
#include <SDL_image.h>
#include "engine/render/TextureCache.h"
#include "game/ui/Hud.h"

namespace mvr {

namespace {

constexpr int kW = Hud::kScreenW, kH = Hud::kScreenH;
constexpr int kMenuW = 96;  // button width on the title and pause menus; placed by eye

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

// Translucent box behind a menu, 8 px around the buttons' own 4 px boxes. Placed by eye.
void menuBackdrop(SDL_Renderer* r, const UiSkin& skin, const UiMenu& m) {
    UiRect b = m.bounds();
    skin.panel(r, {b.x - 12, b.y - 10, b.w + 24, b.h + 20}, PanelStyle::Rounded, UiColor::Panel);
}

}  // namespace

void MenuScreenBase::cue(UiMenu::Event e) {
    if (e == UiMenu::Event::Moved) sound_ = MenuSound::Move;
    else if (e == UiMenu::Event::Activated) sound_ = MenuSound::Confirm;
}

// --- TitleScreen ---

TitleScreen::TitleScreen() {
    menu_.add("Play");
    menu_.add("Editor", -1, /*enabled=*/false);  // the editor is not built yet
    menu_.add("Options");
    menu_.add("Quit");
    menu_.layout(kW / 2 - kMenuW / 2, kMenuTop, kMenuW, 12, 8);
}

TitleScreen::~TitleScreen() {
    if (logoTex_) SDL_DestroyTexture(logoTex_);
}

void TitleScreen::load(const std::string& spriteDir, const std::string& logoDir) {
    const std::string& dir = logoDir.empty() ? spriteDir : logoDir;
    etc_ = tryLoad(dir, "Etc");
    logoPng_ = dir + "/" + (etc_.image.empty() ? std::string("Etc") : etc_.image) + ".png";
    if (logoTex_) SDL_DestroyTexture(logoTex_);
    logoTex_ = nullptr;
}

bool TitleScreen::releaseLogo() const {
    return etc_.frames.size() >= 3 && etc_.frames[0].oy == 0 && etc_.frames[1].oy == 0;
}

void TitleScreen::setEditorEnabled(bool on) {
    menu_.items[kEditor].enabled = on;
    menu_.setFocus(menu_.focus());
}

TitleScreen::Action TitleScreen::update(const UiInput& in) {
    sound_.clear();
    const UiMenu::Event e = menu_.update(in);
    if (e == UiMenu::Event::Cancelled) {
        // Back on the title jumps to Quit; a second Back does not quit by itself.
        if (menu_.focus() != kQuit) {
            menu_.setFocus(kQuit);
            sound_ = MenuSound::Move;
        }
        return Action::None;
    }
    cue(e);
    if (e != UiMenu::Event::Activated) return Action::None;
    switch (menu_.focus()) {
    case kPlay: return Action::Play;
    case kEditor: return Action::Editor;
    case kOptions: return Action::Options;
    case kQuit: return Action::Quit;
    default: return Action::None;
    }
}

void TitleScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    if (!logoTex_ && !etc_.frames.empty()) logoTex_ = IMG_LoadTexture(r, logoPng_.c_str());
    if (logoTex_) {
        auto blit = [&](int i, int x, int y) {
            const SpriteFrame& f = etc_.frames[i];
            SDL_Rect src{f.x, f.y, f.w, f.h};
            SDL_Rect dst{x - static_cast<int>(f.ox), y - static_cast<int>(f.oy), f.w, f.h};
            SDL_RenderCopy(r, logoTex_, &src, &dst);
        };
        if (releaseLogo()) {
            for (int i = 0; i < 3; ++i) blit(i, kW / 2, kLogoY[i]);  // GameStateTitle::vfunction5
        } else {
            blit(0, kW / 2, kLogoBottom);
        }
    } else {
        skin.text(r, "MARIO MULTIVERSE", kW / 2, kLogoBottom - 24, UiColor::Text, BitmapFont::Align::Center);
    }
    menuBackdrop(r, skin, menu_);
    menu_.draw(r, skin);
    // GameStateTitle::vfunction5 draws "Made by neoarc. Original Game by %c1985 NINTENDO." (%c = 9,
    // the (c) glyph) in the fixed font at (16, H - 20). The remake keeps only the Nintendo
    // credit, centred on the same line: this version is not neoarc's work.
    fixed_.draw(r, skin.textures(), "Original Game by \x09" "1985 NINTENDO.", kW / 2, kH - 20, 0xFFFFFFFF,
                BitmapFont::Align::Center);
}

// --- PauseMenu ---

PauseMenu::PauseMenu() {
    menu_.add("Continue");
    menu_.add("Retry");
    menu_.add("Exit level");
    menu_.layout(kW / 2 - kMenuW / 2, 104, kMenuW, 12, 8);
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
    case kRetry: return Action::Retry;
    case kExitLevel: return Action::ExitLevel;
    default: return Action::None;
    }
}

void PauseMenu::draw(SDL_Renderer* r, const UiSkin& skin) const {
    skin.dim(r, kW, kH, static_cast<unsigned>(std::min(255, dim_ * 3)) << 24);
    const UiRect b = menu_.bounds();
    drawWindow(r, skin, {b.x - 16, b.y - 18, b.w + 32, b.h + 32}, "PAUSE");
    menu_.draw(r, skin);
}

// --- OptionsScreen ---

OptionsScreen::OptionsScreen() {
    menu_.add("Music");
    menu_.add("Sound");
    menu_.add("Back");
    menu_.layout(kW / 2 - 84, 92, 168, 12, 10);
}

void OptionsScreen::open() {
    menu_.setFocus(kMusic);
    sound_.clear();
}

OptionsScreen::Action OptionsScreen::update(const UiInput& in) {
    sound_.clear();
    const int item = menu_.focus();
    if ((in.left || in.right) && (item == kMusic || item == kSound)) {
        int& v = item == kMusic ? musicVolume : soundVolume;
        const int before = v;
        v = std::clamp(v + (in.right ? kStep : -kStep), 0, 100);
        if (v == before) return Action::None;
        sound_ = MenuSound::Move;
        return Action::Changed;
    }
    const UiMenu::Event e = menu_.update(in);
    if (e == UiMenu::Event::Cancelled) return Action::Back;
    cue(e);
    if (e == UiMenu::Event::Activated && item == kBack) return Action::Back;
    return Action::None;
}

void OptionsScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    const UiRect b = menu_.bounds();
    drawWindow(r, skin, {b.x - 16, b.y - 18, b.w + 32, b.h + 32}, "OPTIONS");
    // Buttons first (their boxes and labels), then the values on the right of each slider row.
    UiMenu shown = menu_;
    for (int i : {kMusic, kSound}) shown.items[i].label.clear();
    shown.draw(r, skin);
    for (int i : {kMusic, kSound}) {
        const UiRect& rc = menu_.items[i].rect;
        const bool focused = menu_.focus() == i;
        const unsigned col = focused ? UiColor::TextFocus : UiColor::Text;
        const int ty = rc.y + (rc.h - BitmapFont::kCell) / 2;
        const int v = i == kMusic ? musicVolume : soundVolume;
        skin.text(r, menu_.items[i].label, rc.x + 8, ty, col);
        skin.text(r, std::string(focused ? "< " : "") + std::to_string(v) + (focused ? " >" : ""),
                  rc.x + rc.w - 8, ty, col, BitmapFont::Align::Right);
    }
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
    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
    SDL_Rect all{0, 0, kW, kH};
    SDL_RenderFillRect(r, &all);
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
    // Hud::drawBanner centres on cy; the banners are 12 px tall, so cy = bottom - 6.
    hud.drawBanner(r, skin.textures(), kind_ == Kind::GameOver ? Hud::Banner::GameOver : Hud::Banner::TimeUp,
                   kW / 2, kBottomY - 6);
}

}  // namespace mvr
