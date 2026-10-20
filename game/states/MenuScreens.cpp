#include "game/states/MenuScreens.h"
#include <algorithm>
#include <SDL.h>
#include <SDL_image.h>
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

TitleScreen::TitleScreen() {
    menu_.add("NEW GAME");
    menu_.add("CONTINUE", -1, false);   // "CONTINUE (%s)": needs profiles / saves
    menu_.add("STAGE SELECT");
    menu_.add("Stage Pack", -1, false); // "Select Stage Pack": not built yet
    menu_.add("Challenge", -1, false);  // Challenge mode: not built yet
    menu_.add("Editor");                // the in-app editor (game/editor/Editor)
    menu_.add("OPTIONS");
    menu_.add("See credits");
    menu_.add("Close game");
    menu_.layout(kW / 2 - 70, kMenuTop, 140, kRowPitch, 0);
}

TitleScreen::~TitleScreen() {
    if (logoTex_) SDL_DestroyTexture(logoTex_);
}

void TitleScreen::load(const std::string& spriteDir, const std::string& logoDir) {
    const std::string& dir = logoDir.empty() ? spriteDir : logoDir;
    etc_ = tryLoad(dir, "Etc");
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
    blink_ = 0;
    menu_.setFocus(kNewGame);
    sound_.clear();
}

void TitleScreen::showMenu() {
    pressStart_ = false;
    sound_.clear();
}

void TitleScreen::setEnabled(Item item, bool on) {
    menu_.items[item].enabled = on;
    menu_.setFocus(menu_.focus());
}

TitleScreen::Action TitleScreen::update(const UiInput& in) {
    sound_.clear();
    if (pressStart_) {
        ++blink_;
        if (in.any || in.confirm) {
            pressStart_ = false;
            menu_.setFocus(kNewGame);
            sound_ = MenuSound::Confirm;
        }
        return Action::None;
    }
    const UiMenu::Event e = menu_.update(in);
    if (e == UiMenu::Event::Cancelled) {
        // Back on the menu returns to the press-start page (ours).
        reset();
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
    if (logoTex_ && imageLogo_) {
        int w = 0, h = 0;
        SDL_QueryTexture(logoTex_, nullptr, nullptr, &w, &h);
        SDL_Rect dst{kW / 2 - w / 2, kLogoBottom - h, w, h};
        SDL_RenderCopy(r, logoTex_, nullptr, &dst);
    } else if (logoTex_) {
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
    if (pressStart_) {
        // Slow blink: 40 frames on, 20 off. Placed by eye.
        if (blink_ % 60 < 40)
            fixed_.draw(r, skin.textures(), "PRESS ANY KEY TO START", kW / 2, kPressStartY, 0xFFFFFFFF,
                        BitmapFont::Align::Center, true);
    } else {
        const UiRect b = menu_.bounds();
        skin.panel(r, {b.x - 8, b.y - 5, b.w + 16, b.h + 10}, PanelStyle::Rounded, UiColor::Panel);
        drawTextList(r, skin, menu_);
    }
    // GameStateTitle::vfunction5 draws "Made by neoarc. Original Game by %c1985 NINTENDO." (%c = 9,
    // the (c) glyph) in the fixed font at (16, H - 20). The remake keeps only the Nintendo
    // credit, centred on the same line: this version is not neoarc's work.
    fixed_.draw(r, skin.textures(), "Original Game by \x09" "1985 NINTENDO.", kW / 2, kH - 20, 0xFFFFFFFF,
                BitmapFont::Align::Center);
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
    menu_.add("Full screen");
    menu_.add("Skip stage intro");
    menu_.add("Controls");
    menu_.add("Back");
    menu_.layout(kW / 2 - 96, 58, 192, 12, 6);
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
    case kFullscreen: return config.fullscreen ? "On" : "Off";
    case kSkipIntro: return config.skipStageIntro ? "On" : "Off";
    default: return {};
    }
}

OptionsScreen::Action OptionsScreen::update(const UiInput& in) {
    sound_.clear();
    const int item = menu_.focus();
    const bool valueRow = item <= kSkipIntro;
    if (valueRow && (in.left || in.right || (in.confirm && (item == kFullscreen || item == kSkipIntro)))) {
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
        case kFullscreen: config.fullscreen = !config.fullscreen; break;
        case kSkipIntro: config.skipStageIntro = !config.skipStageIntro; break;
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
    for (int i = kBGM; i <= kSkipIntro; ++i) shown.items[i].label.clear();
    shown.draw(r, skin);
    for (int i = kBGM; i <= kSkipIntro; ++i) {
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
    waiting_ = false;
    if (keycode == SDLK_ESCAPE) return Action::None;
    config.bind(menu_.focus(), keycode);
    sound_ = MenuSound::Confirm;
    return Action::Changed;
}

ControlsScreen::Action ControlsScreen::update(const UiInput& in) {
    sound_.clear();
    if (waiting_) return Action::None;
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
        config.keys = GameConfig::defaultKeys();
        return Action::Changed;
    }
    return Action::Back;
}

void ControlsScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    const UiRect win = windowAround(menu_, 28, 18, 30);
    drawWindow(r, skin, win, "CONTROLS");
    UiMenu shown = menu_;
    for (int a = 0; a < GameConfig::kActionCount; ++a) shown.items[a].label.clear();
    shown.draw(r, skin);
    for (int a = 0; a < GameConfig::kActionCount; ++a) {
        const UiRect& rc = menu_.items[a].rect;
        const bool focused = menu_.focus() == a;
        const unsigned col = focused ? UiColor::TextFocus : UiColor::Text;
        const int ty = rc.y + (rc.h - BitmapFont::kCell) / 2;
        skin.text(r, menu_.items[a].label, rc.x + 8, ty, col);
        const std::string key = focused && waiting_ ? "press a key..." : SDL_GetKeyName(config.keys[a]);
        skin.text(r, key, rc.x + rc.w - 8, ty, col, BitmapFont::Align::Right);
    }
    skin.text(r, waiting_ ? "Esc cancels" : "Confirm, then press a key", kW / 2, win.y + win.h - 20, kHint,
              BitmapFont::Align::Center);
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
