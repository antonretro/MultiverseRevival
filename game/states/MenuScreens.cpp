#include "engine/audio/MusicLibrary.h"
#include "game/states/MenuScreens.h"
#include "engine/platform/Vfs.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <SDL.h>
#include <SDL_image.h>
#include "engine/platform/GamePad.h"
#include "engine/render/TextureCache.h"
#include "game/player/Character.h"
#include "game/levels/LevelLibrary.h"
#include "game/profile/Profile.h"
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

// A 16 x 16 avatar at (x, y), one rectangle per painted pixel (ours; no texture needed).
void drawAvatar(SDL_Renderer* r, const pixelart::Bitmap& b, int x, int y, int scale = 1) {
    for (int py = 0; py < b.h; ++py)
        for (int px = 0; px < b.w; ++px) {
            const pixelart::Colour c = b.get(px, py);
            if (pixelart::channel(c, 3) == 0) continue;
            SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
            SDL_SetRenderDrawColor(r, static_cast<Uint8>(pixelart::channel(c, 0)), static_cast<Uint8>(pixelart::channel(c, 1)),
                                   static_cast<Uint8>(pixelart::channel(c, 2)), 0xFF);
            SDL_Rect cell{x + px * scale, y + py * scale, scale, scale};
            SDL_RenderFillRect(r, &cell);
        }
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
// Settings lists (ours, 1.0 Beta 4 fix): value rows sit on ONE continuous dark panel with the selected row softly lit, and
// button rows get plates exactly one row tall. UiMenu::draw pads every box 4 px on all sides; on lists with an 11 px pitch
// those translucent boxes overlapped and the overlaps showed as black stripes between the rows.
void drawSettingsRows(SDL_Renderer* r, const UiSkin& skin, const UiMenu& m, const std::vector<bool>& valueRow) {
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    auto fill = [&](unsigned argb, int x, int y, int w, int h) {
        SDL_SetRenderDrawColor(r, (argb >> 16) & 0xFF, (argb >> 8) & 0xFF, argb & 0xFF, argb >> 24);
        const SDL_Rect rc{x, y, w, h};
        SDL_RenderFillRect(r, &rc);
    };
    // Runs of consecutive value rows: one panel each.
    for (size_t i = 0; i < m.items.size();) {
        if (i >= valueRow.size() || !valueRow[i]) { ++i; continue; }
        size_t j = i;
        while (j + 1 < m.items.size() && j + 1 < valueRow.size() && valueRow[j + 1]) ++j;
        const UiRect& a = m.items[i].rect;
        const UiRect& z = m.items[j].rect;
        fill(UiColor::ButtonBox, a.x - 4, a.y - 3, a.w + 8, z.y + z.h + 3 - (a.y - 3));
        i = j + 1;
    }
    for (size_t i = 0; i < m.items.size(); ++i) {
        const UiButton& b = m.items[i];
        const bool focused = m.focus() == static_cast<int>(i);
        const bool value = i < valueRow.size() && valueRow[i];
        if (value) {
            if (focused) fill(0x40FFD800, b.rect.x - 2, b.rect.y, b.rect.w + 4, b.rect.h);
            continue;
        }
        // A button: a plate exactly its row tall (no overlap with the row below), label centred, '>' when focused.
        fill(UiColor::ButtonBox, b.rect.x - 2, b.rect.y - 1, b.rect.w + 4, b.rect.h + 1);
        if (focused) {
            SDL_SetRenderDrawColor(r, 0xFF, 0xD8, 0x00, 0xC0);
            const SDL_Rect rim{b.rect.x - 2, b.rect.y - 1, b.rect.w + 4, b.rect.h + 1};
            SDL_RenderDrawRect(r, &rim);
        }
        const unsigned col = !b.enabled ? UiColor::TextDisabled : focused ? UiColor::TextFocus : UiColor::Text;
        const int ty = b.rect.y + (b.rect.h - BitmapFont::kCell) / 2;
        skin.text(r, b.label, b.rect.x + b.rect.w / 2, ty, col, BitmapFont::Align::Center);
        if (focused) skin.text(r, ">", b.rect.x + 1, ty, UiColor::TextFocus);
    }
}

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
constexpr double kPi = 3.14159265358979323846;

double easeOutCubic(double t) { const double u = t - 1.0; return u * u * u + 1.0; }
}  // namespace

// Menu: the three picture cards of Title.ui (Stage Pack / Single Stage / Stage World, confirmed) are
// our play entries: NEW GAME (Stage World picture), LEVELS (Single Stage picture, the old STAGE
// SELECT), STAGE PACK and CHALLENGE (their own pictures). EDITOR is ours (a card
// drawn by code). OPTIONS / CREDITS / CLOSE GAME are small buttons in one row under the cards (ours; Title.ui
// has a lone "Credits" button top-right at (336, 6)). Every label is upper case like NEW GAME (ours).
TitleScreen::TitleScreen() {
    menu_.add("ADVENTURE");          // Classic Adventure (1.0 Beta 4, ours): was NEW GAME
    menu_.add("CONTINUE", -1, false);   // "CONTINUE (%s)": needs profiles / saves
    menu_.add("LEVELS");               // was "STAGE SELECT": opens the LEVELS hub (game/states/LevelsHub.h)
    menu_.add("STAGE PACK");            // "Select Stage Pack" (game/states/PlayModeScreens.h)
    menu_.add("CHALLENGE");             // Challenge mode (game/levels/PlayModes.h)
    menu_.add("EDITOR");                // the in-app editor (game/editor/Editor)
    menu_.add("OPTIONS");
    menu_.add("CREDITS");               // Title.ui button text "Credits", tooltip "See credits"
    menu_.add("CLOSE GAME");
    relayout();
}

TitleScreen::~TitleScreen() {
    if (logoTex_) SDL_DestroyTexture(logoTex_);
    if (cardsTex_) SDL_DestroyTexture(cardsTex_);
    if (editorTex_) SDL_DestroyTexture(editorTex_);
}

const char* TitleScreen::hint(int item) {
    switch (item) {  // ours
    case kNewGame: return "Classic Adventure: 1-1 to 8-4, 3 save slots";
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

bool TitleScreen::isCard(int item) const {
    return item == kNewGame || item == kStageSelect || item == kStagePack || item == kChallenge || item == kEditor;
}

// Card pictures (100x64 on the Demo's / v7.8's Etc sheet), found by their sheet rectangle because
// the frame numbers differ per build (v5.22: 10, 11, 12; Demo 2.1 and v7.8: 9, 10, 11, 12).
// Stage Pack (33,94), Single Stage (134,94), Stage World (33,159): confirmed by Title.ui (v5.22).
// Challenge (234,340): a 4th picture on Demo 2.1 / v7.8 only (rocket, "CHALLENGE" plate); that it
// belongs to the Challenge entry is inferred from the picture.
int TitleScreen::cardFrame(int item) const {
    int x = -1, y = 0;
    switch (item) {
    case kNewGame: x = 33; y = 159; break;      // Stage World picture (ours: used for NEW GAME)
    case kStageSelect: x = 134; y = 94; break;  // Single Stage picture (ours: used for LEVELS)
    case kStagePack: x = 33; y = 94; break;
    case kChallenge: x = 234; y = 340; break;
    default: return -1;
    }
    for (size_t i = 0; i < cards_.frames.size(); ++i) {
        const SpriteFrame& f = cards_.frames[i];
        if (f.x == x && f.y == y && f.w == kCardW && f.h == kCardH) return static_cast<int>(i);
    }
    return -1;
}

// Only enabled items are placed (ours): the disabled stubs stay in the list for focus order and
// tests, but are not shown.
void TitleScreen::relayout() {
    std::vector<int> cards;
    for (int i = 0; i < kItemCount; ++i)
        if (isCard(i) && menu_.items[i].enabled) cards.push_back(i);
    for (UiButton& b : menu_.items) b.rect = {kW / 2, -kH, 0, 0};
    const int n = static_cast<int>(cards.size());
    // Up to three cards sit where Title.ui puts them (x = 40 / 150 / 260; fewer are centred); more squeeze together.
    // More than three: the cards shrink (same 100:64 shape) so all fit side by side without overlapping (ours).
    const int w = n <= 3 ? kCardW : std::min(kCardW, (kW - 16) / n - 8);
    const int h = (w * kCardH + kCardW / 2) / kCardW;
    const int pitch = n <= 3 ? kCardPitch : w + 8;
    const int x0 = n <= 3 ? 40 + (3 - n) * kCardPitch / 2 : (kW - (w + pitch * (n - 1))) / 2;
    // Shrunk cards sit 4 px above Title.ui's card top so the small row fits over the footer (ours).
    const int y = (n <= 3 ? kCardY + (kCardH - h) / 2 : kCardY - 4) - kMenuLift;
    for (int k = 0; k < n; ++k) menu_.items[cards[k]].rect = {x0 + k * pitch, y, w, h};
    // Small buttons: one centred row under the card labels (ours).
    std::vector<int> small;
    for (int i : {kOptions, kCredits, kQuit})
        if (menu_.items[i].enabled) small.push_back(i);
    constexpr int kGap = 10;
    const int ns = static_cast<int>(small.size());
    const int sx = (kW - (ns * kSmallW + (ns - 1) * kGap)) / 2;
    // Under the card labels and the description row (ours, 1.0 Beta 4), clear of the footer credits.
    const int sy = std::min(y + h + 31, kH - 46);
    for (int k = 0; k < ns; ++k) menu_.items[small[k]].rect = {sx + k * (kSmallW + kGap), sy, kSmallW, kSmallH};
}

void TitleScreen::pointer(int x, int y, bool click) {
    if (pressStart_) {
        if (click) pendingAny_ = true;
        return;
    }
    // Hover follows the mouse only once it moves after the menu opens (ours): a mouse resting on a button
    // at start would otherwise take the focus from NEW GAME. A click always counts.
    const bool moved = ptrX_ >= 0 && (x != ptrX_ || y != ptrY_);
    ptrX_ = x;
    ptrY_ = y;
    if (!moved && !click) return;
    const int i = menu_.hit(x, y);
    if (i < 0) return;
    if (i != menu_.focus()) { menu_.setFocus(i); pendingMove_ = true; if (isCard(i)) lastCard_ = i; }
    if (click) pendingClick_ = true;
}

void TitleScreen::load(const std::string& spriteDir, const std::string& logoDir) {
    const std::string& dir = logoDir.empty() ? spriteDir : logoDir;
    etc_ = tryLoad(dir, "Etc");
    hud_ = tryLoad(spriteDir, "Hud");
    imageLogo_ = false;
    cards_ = tryLoad(spriteDir, "Etc");  // card pictures always come from the game's own sheet
    cardsPng_ = spriteDir + "/" + (cards_.image.empty() ? std::string("Etc") : cards_.image) + ".png";
    if (cardsTex_) SDL_DestroyTexture(cardsTex_);
    cardsTex_ = nullptr;
    logoPng_ = dir + "/" + (etc_.image.empty() ? std::string("Etc") : etc_.image) + ".png";
    if (logoTex_) SDL_DestroyTexture(logoTex_);
    logoTex_ = nullptr;
}

bool TitleScreen::loadEditorCard(const std::string& pngPath) {
    if (!vfs::exists(pngPath)) return false;
    editorPng_ = pngPath;
    if (editorTex_) SDL_DestroyTexture(editorTex_);
    editorTex_ = nullptr;
    return true;
}

bool TitleScreen::loadImageLogo(const std::string& pngPath) {
    if (!vfs::exists(pngPath)) return false;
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
    slide_ = kMenuSlideFrames + 8;
    menu_.setFocus(kNewGame);
    lastCard_ = kNewGame;
    sound_.clear();
}

void TitleScreen::showMenu() {
    pressStart_ = false;
    ptrX_ = ptrY_ = -1;
    leave_ = kLeaveFrames;
    slide_ = kMenuSlideFrames + 8;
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

TitleScreen::Action TitleScreen::update(const UiInput& input) {
    UiInput in = input;
    if (pendingAny_) in.any = true;
    if (pendingClick_) in.confirm = true;
    const bool moved = pendingMove_;
    pendingAny_ = pendingClick_ = pendingMove_ = false;
    sound_.clear();
    if (frame_ < (1 << 30)) ++frame_;
    if (leave_ < kLeaveFrames) ++leave_;
    else if (slide_ < kMenuSlideFrames + 8) ++slide_;
    if (pressStart_) {
        if (in.any || in.confirm) {
            pressStart_ = false;
            leave_ = slide_ = 0;
            frame_ = std::max(frame_, kLogoDropFrames + kLogoBounceFrames);  // a press skips the logo drop
            menu_.setFocus(kNewGame);
            lastCard_ = kNewGame;
            ptrX_ = ptrY_ = -1;
            sound_ = MenuSound::Confirm;
        }
        return Action::None;
    }
    // Navigation (ours; Demo 2.1's UIContainer steps previous / next with MenuTok, confirmed): left / right
    // step along a row (cards, or the small buttons under them), up / down hop between the two rows.
    const int f0 = menu_.focus();
    auto stepIn = [&](bool cards, int d) {
        int i = menu_.focus();
        for (int k = 0; k < kItemCount; ++k) {
            i = (i + d + kItemCount) % kItemCount;
            if (menu_.items[i].enabled && isCard(i) == cards) { menu_.setFocus(i); return; }
        }
    };
    UiMenu::Event e = UiMenu::Event::None;
    if (in.cancel) e = UiMenu::Event::Cancelled;
    else if (in.confirm) e = menu_.items[f0].enabled ? UiMenu::Event::Activated : UiMenu::Event::None;
    else if (isCard(f0)) {
        if (in.left) stepIn(true, -1);
        else if (in.right) stepIn(true, 1);
        else if (in.up || in.down) {  // the small button nearest under the card
            const UiRect& c = menu_.items[f0].rect;
            int best = -1, bestD = 1 << 30;
            for (int i : {kOptions, kCredits, kQuit}) {
                if (!menu_.items[i].enabled) continue;
                const UiRect& b = menu_.items[i].rect;
                const int d = std::abs((b.x + b.w / 2) - (c.x + c.w / 2));
                if (d < bestD) { bestD = d; best = i; }
            }
            if (best >= 0) menu_.setFocus(best);
        }
    } else {
        if (in.left) stepIn(false, -1);
        else if (in.right) stepIn(false, 1);
        else if (in.up || in.down) menu_.setFocus(lastCard_);
    }
    if (menu_.focus() != f0 || moved) {
        if (e == UiMenu::Event::None) e = UiMenu::Event::Moved;
        if (isCard(menu_.focus())) lastCard_ = menu_.focus();
    }
    for (int i = 0; i < kItemCount; ++i) {  // focus glow eases in and out (ours)
        const double t = i == menu_.focus() ? 1.0 : 0.0;
        glow_[i] += (t - glow_[i]) * 0.3;
        if (std::fabs(t - glow_[i]) < 0.02) glow_[i] = t;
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

// Card picture + frame. Sheet pictures come from `cards_`; the Editor card (ours, no original art) is
// drawn by code in the same size and a similar style: a night-sky gradient, tiles and a grid cursor.
void TitleScreen::drawCard(SDL_Renderer* r, const UiSkin& skin, int item, int dx, int dy, double glow) const {
    const UiRect rc = menu_.items[item].rect;
    // Focused card grows by 6 px (ours); the rest sit slightly dimmed.
    const int grow = static_cast<int>(std::lround(6.0 * glow));
    SDL_Rect dst{rc.x + dx - grow / 2, rc.y + dy - grow / 2, rc.w + grow, rc.h + grow * rc.h / std::max(1, rc.w)};
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    // Title.ui ImageButton RenderBox = true: the 0xB0000000 button box, a little larger than the picture (inferred size).
    SDL_SetRenderDrawColor(r, 0, 0, 0, 0xB0);
    SDL_Rect box{dst.x - 3, dst.y - 3, dst.w + 6, dst.h + 6};
    SDL_RenderFillRect(r, &box);
    const int fi = cardFrame(item);
    if (item == kEditor && !editorPng_.empty() && !editorTex_) editorTex_ = vfs::loadTexture(r, editorPng_);
    if (item == kEditor && editorTex_) {  // EditorCard.png (ours), dimmed like the sheet pictures
        const Uint8 m = static_cast<Uint8>(0xA8 + static_cast<int>(0x57 * glow));
        SDL_SetTextureColorMod(editorTex_, m, m, m);
        SDL_RenderCopy(r, editorTex_, nullptr, &dst);
        SDL_SetTextureColorMod(editorTex_, 0xFF, 0xFF, 0xFF);
    } else if (fi >= 0) {
        if (!cardsTex_) cardsTex_ = vfs::loadTexture(r, cardsPng_);
        const SpriteFrame& f = cards_.frames[fi];
        SDL_Rect src{f.x, f.y, f.w, f.h};
        const Uint8 m = static_cast<Uint8>(0xA8 + static_cast<int>(0x57 * glow));
        if (cardsTex_) {
            SDL_SetTextureColorMod(cardsTex_, m, m, m);
            SDL_RenderCopy(r, cardsTex_, &src, &dst);
            SDL_SetTextureColorMod(cardsTex_, 0xFF, 0xFF, 0xFF);
        }
    } else {
        // Ours: Editor card (also the fallback when the Etc sheet has no picture).
        const int n = dst.h;
        for (int y = 0; y < n; ++y) {  // sky gradient, dark blue to purple
            SDL_SetRenderDrawColor(r, static_cast<Uint8>(0x18 + 0x30 * y / n), 0x1C, static_cast<Uint8>(0x58 + 0x30 * y / n), 0xFF);
            SDL_Rect row{dst.x, dst.y + y, dst.w, 1};
            SDL_RenderFillRect(r, &row);
        }
        const int gy = dst.y + dst.h - 14;
        for (int x = 0; x < dst.w; x += 14) {  // ground tiles
            SDL_SetRenderDrawColor(r, 0xB0, 0x60, 0x20, 0xFF);
            SDL_Rect t{dst.x + x, gy, std::min(13, dst.w - x), 13};
            SDL_RenderFillRect(r, &t);
            SDL_SetRenderDrawColor(r, 0xE0, 0x98, 0x40, 0xFF);
            SDL_Rect hi{dst.x + x, gy, std::min(13, dst.w - x), 2};
            SDL_RenderFillRect(r, &hi);
        }
        SDL_SetRenderDrawColor(r, 0xF8, 0xD0, 0x30, 0xFF);  // a "?" block and the grid cursor around it
        SDL_Rect q{dst.x + dst.w / 2 - 8, dst.y + (dst.h - 14) / 2 - 8, 16, 16};
        SDL_RenderFillRect(r, &q);
        skin.text(r, "?", q.x + 5, q.y + 4, 0xFF804000, BitmapFont::Align::Left, false);
        SDL_SetRenderDrawColor(r, 0xFF, 0xFF, 0xFF, 0xFF);
        SDL_Rect cur{q.x - 3, q.y - 3, 22, 22};
        SDL_RenderDrawRect(r, &cur);
        SDL_RenderDrawLine(r, dst.x + 4, gy - 3, dst.x + dst.w - 5, gy - 3);
    }
    // Rim: pulsing yellow when focused (ours).
    if (glow > 0.01) {
        const double k = 0.5 + 0.5 * std::cos(2.0 * kPi * frame_ / 40.0);
        SDL_SetRenderDrawColor(r, 0xFF, 0xD8, 0x00, static_cast<Uint8>(glow * (0x90 + 0x6F * k)));
        SDL_Rect o{dst.x - 1, dst.y - 1, dst.w + 2, dst.h + 2};
        SDL_RenderDrawRect(r, &o);
        SDL_Rect o2{dst.x - 2, dst.y - 2, dst.w + 4, dst.h + 4};
        SDL_RenderDrawRect(r, &o2);
    }
}

void TitleScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    if (!logoTex_ && (imageLogo_ || !etc_.frames.empty())) logoTex_ = vfs::loadTexture(r, logoPng_);
    const double slideProgress = pressStart_ ? 0.0 : (leave_ < kLeaveFrames ? 0.0 : easeOutCubic(std::clamp(static_cast<double>(slide_) / kMenuSlideFrames, 0.0, 1.0)));
    const int pressCenterDy = static_cast<int>(std::lround((1.0 - slideProgress) * 18.0));
    // Once the menu is up the whole block (logo, cards, description, buttons) sits kMenuLift px higher, clear of the busy
    // ground of the attract stage (ours, 1.0 Beta 4).
    const int dy = logoOffsetY() + pressCenterDy - static_cast<int>(std::lround(slideProgress * kMenuLift));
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
        fixed_.draw(r, skin.textures(), "PRESS ANY KEY TO START", kW / 2, kPressStartY + pressCenterDy, argb,
                    BitmapFont::Align::Center, BitmapFont::Style::Outline);
        return;
    }

    // Picture cards slide up into place one after another, the focused one hops and glows (ours).
    int order = 0;
    for (int i = 0; i < kItemCount; ++i) {
        if (!isCard(i) || !menu_.items[i].enabled) continue;
        const int local = slide_ - order * 3;
        ++order;
        const double s = easeOutCubic(std::clamp(static_cast<double>(local) / kMenuSlideFrames, 0.0, 1.0));
        const bool focused = i == menu_.focus();
        const int hop = focused && local >= kMenuSlideFrames
                            ? static_cast<int>(std::lround(2.0 * std::sin(kPi * ((frame_ / 2) % 20) / 20.0))) : 0;
        const int dy = static_cast<int>(std::lround((1.0 - s) * 90)) - hop;
        drawCard(r, skin, i, 0, dy, glow_[i]);
        const UiRect rc = menu_.items[i].rect;
        skin.text(r, menu_.items[i].label, rc.x + rc.w / 2, rc.y + rc.h + 7 + dy,
                  focused ? UiColor::TextFocus : UiColor::Text, BitmapFont::Align::Center, BitmapFont::Style::Outline);
    }
    // The focused card's one-line description in its own row between the card labels and the buttons, outlined over the level
    // (ours, 1.0 Beta 4), once the cards are in.
    if (const int f = menu_.focus(); isCard(f) && slide_ >= kMenuSlideFrames) {
        const UiRect& b = menu_.items[kOptions].rect;
        skin.text(r, hint(f), kW / 2, b.y - 13, 0xFFFFE890, BitmapFont::Align::Center, BitmapFont::Style::Outline);
    }
    // Small buttons: the UIButton box (0xB0000000), yellow label and a '>' cursor when focused.
    // They rise in after the cards (ours).
    for (int i : {kOptions, kCredits, kQuit}) {
        const UiButton& b = menu_.items[i];
        if (!b.enabled) continue;
        const double s = easeOutCubic(std::clamp(static_cast<double>(slide_ - order * 3) / kMenuSlideFrames, 0.0, 1.0));
        const int dy = static_cast<int>(std::lround((1.0 - s) * 60));
        const bool focused = i == menu_.focus();
        // Each button its own small framed plate like the picture cards' frames (ours, 1.0 Beta 4): dark navy, a 1 px
        // light rim (gold when focused), corners cut by a pixel.
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
        SDL_Rect bx{b.rect.x - 2, b.rect.y + dy - 2, b.rect.w + 4, b.rect.h + 4};
        SDL_SetRenderDrawColor(r, 0x18, 0x1C, 0x38, 0xE0);
        const SDL_Rect inner{bx.x + 1, bx.y + 1, bx.w - 2, bx.h - 2};
        SDL_RenderFillRect(r, &inner);
        if (focused) SDL_SetRenderDrawColor(r, 0xFF, 0xD8, 0x00, 0xFF);
        else SDL_SetRenderDrawColor(r, 0x70, 0x78, 0xB0, 0xFF);
        SDL_RenderDrawLine(r, bx.x + 1, bx.y, bx.x + bx.w - 2, bx.y);
        SDL_RenderDrawLine(r, bx.x + 1, bx.y + bx.h - 1, bx.x + bx.w - 2, bx.y + bx.h - 1);
        SDL_RenderDrawLine(r, bx.x, bx.y + 1, bx.x, bx.y + bx.h - 2);
        SDL_RenderDrawLine(r, bx.x + bx.w - 1, bx.y + 1, bx.x + bx.w - 1, bx.y + bx.h - 2);
        if (focused) {
            skin.text(r, ">", b.rect.x + 1 + (frame_ / 16) % 2, b.rect.y + dy + 2, UiColor::TextFocus);
        }
        skin.text(r, b.label, b.rect.x + b.rect.w / 2, b.rect.y + dy + 2, focused ? UiColor::TextFocus : UiColor::Text,
                  BitmapFont::Align::Center);
    }
}

void TitleScreen::drawProfile(SDL_Renderer* r, const UiSkin& skin, int w) const {
    // Top-right corner of the screen, 6 px margins (ours): the avatar in the corner, the name to its left. The title's
    // Options / Credits / Close buttons are in the menu row below the cards, so nothing else is up there.
    const int x = w - 6 - profile::kAvatarSide, y = 6;
    bool painted = false;
    for (int i = 0; i < profileAvatar_.w * profileAvatar_.h && !painted; ++i)
        painted = pixelart::channel(profileAvatar_.get(i % profileAvatar_.w, i / profileAvatar_.w), 3) != 0;
    if (const uint32_t c = profile::avatarBgArgb(profile::current().avatarBg)) {  // the icon colour (ours)
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
        SDL_SetRenderDrawColor(r, (c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF, 255);
        SDL_Rect bg{x, y, profile::kAvatarSide, profile::kAvatarSide};
        SDL_RenderFillRect(r, &bg);
    }
    if (painted) {
        drawAvatar(r, profileAvatar_, x, y);
    } else {  // an empty avatar: a dim outline so the spot still reads as a picture
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(r, 0xFF, 0xFF, 0xFF, 0x60);
        SDL_Rect box{x, y, profile::kAvatarSide, profile::kAvatarSide};
        SDL_RenderDrawRect(r, &box);
    }
    fixed_.draw(r, skin.textures(), profileName_, x - 4, y + 4, UiColor::Text, BitmapFont::Align::Right, BitmapFont::Style::Outline);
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
    if (!version_.empty()) skin.text(r, version_, 6, h - 12, kFooter, BitmapFont::Align::Left, BitmapFont::Style::Outline);
    if (!notice_.empty()) {  // "Update available: ..." (ours): yellow, one line above the version
        const int tw = static_cast<int>(notice_.size()) * 8;
        noticeRect_ = {0, h - 24, tw + 12, 12};
        skin.text(r, notice_, 6, h - 22, UiColor::TextFocus, BitmapFont::Align::Left, BitmapFont::Style::Outline);
    }
    skin.text(r, "Original game by neoarc", w - 6, h - 23, kFooter, BitmapFont::Align::Right, BitmapFont::Style::Outline);
    fixed_.draw(r, skin.textures(), "Original Game by \x09" "1985 NINTENDO.", w - 6, h - 12, kFooter,
                BitmapFont::Align::Right, BitmapFont::Style::Outline);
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
    ptrX_ = ptrY_ = -1;
    pendingWheel_ = 0;
    pendingMove_ = pendingClick_ = pendingCancel_ = false;
    sound_.clear();
}

void StageSelectScreen::pointer(int x, int y, bool click) {
    const bool moved = ptrX_ >= 0 && (x != ptrX_ || y != ptrY_);
    ptrX_ = x;
    ptrY_ = y;
    const UiRect win{40, 24, kW - 80, 196};
    if (click && !win.contains(x, y)) { pendingCancel_ = true; return; }
    if (!moved && !click) return;
    const int listX = win.x + 10, listY = win.y + 14, listW = win.w - 30, pitch = 11;
    if (x >= listX && x < listX + listW && y >= listY && y < listY + list_.visible * pitch) {
        const int row = list_.first() + (y - listY) / pitch;
        if (row >= 0 && row < static_cast<int>(list_.rows.size())) {
            if (row != list_.focus()) { list_.setFocus(row); pendingMove_ = true; }
            if (click) pendingClick_ = true;
        }
    }
}

void StageSelectScreen::wheel(int dy) {
    pendingWheel_ += dy;
}

StageSelectScreen::Action StageSelectScreen::update(const UiInput& input) {
    UiInput in = input;
    if (pendingCancel_) in.cancel = true;
    if (pendingClick_) in.confirm = true;
    if (pendingWheel_ > 0) in.up = true;
    else if (pendingWheel_ < 0) in.down = true;
    const bool moved = pendingMove_;
    pendingCancel_ = pendingClick_ = pendingMove_ = false;
    pendingWheel_ = 0;
    sound_.clear();
    if (moved) sound_ = MenuSound::Move;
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
    ptrX_ = ptrY_ = -1;
    pendingMove_ = pendingClick_ = false;
    sound_.clear();
}

void ConfirmDialog::pointer(int x, int y, bool click) {
    const bool moved = ptrX_ >= 0 && (x != ptrX_ || y != ptrY_);
    ptrX_ = x;
    ptrY_ = y;
    if (!moved && !click) return;
    const int i = menu_.hit(x, y);
    if (i < 0) return;
    if (i != menu_.focus()) { menu_.setFocus(i); pendingMove_ = true; }
    if (click) pendingClick_ = true;
}

ConfirmDialog::Action ConfirmDialog::update(const UiInput& input) {
    UiInput in = input;
    if (pendingClick_) in.confirm = true;
    const bool moved = pendingMove_;
    pendingClick_ = pendingMove_ = false;
    sound_.clear();
    if (moved) sound_ = MenuSound::Move;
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
    menu_.layout(kW / 2 - kMenuW / 2, 64, kMenuW, 12, 8);
}

void PauseMenu::open() {
    menu_.setFocus(kContinue);
    dim_ = 0;
    ptrX_ = ptrY_ = -1;
    pendingMove_ = pendingClick_ = false;
    sound_ = MenuSound::Pause;
}

void PauseMenu::pointer(int x, int y, bool click) {
    const bool moved = ptrX_ >= 0 && (x != ptrX_ || y != ptrY_);
    ptrX_ = x;
    ptrY_ = y;
    if (!moved && !click) return;
    const int i = menu_.hit(x, y);
    if (i < 0) return;
    if (i != menu_.focus()) { menu_.setFocus(i); pendingMove_ = true; }
    if (click) pendingClick_ = true;
}

PauseMenu::Action PauseMenu::update(const UiInput& input) {
    UiInput in = input;
    if (pendingClick_) in.confirm = true;
    const bool moved = pendingMove_;
    pendingClick_ = pendingMove_ = false;
    sound_.clear();
    if (moved) sound_ = MenuSound::Move;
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

namespace {
// Layout (ours): rows 10 px tall at an 11 px pitch, 272 px wide; the buttons under them in two 134 px columns (room for
// "Server: tap to test"); a lone button (Display's Back) is a full-width row. The window is centred on the 240 px
// screen for each page.
constexpr int kRowW = 272, kRowH = 10, kPitch = 11, kButtonW = 134, kPadTop = 18, kPadBottom = 30;
constexpr int kMainRows[] = {OptionsScreen::kBGM,       OptionsScreen::kSE,           OptionsScreen::kDisplay,
                             OptionsScreen::kSkipIntro, OptionsScreen::kReduceMotion, OptionsScreen::kCamera,
                             OptionsScreen::kCharacter, OptionsScreen::kUpdates,      OptionsScreen::kTextOutline,
                             OptionsScreen::kProfile,   OptionsScreen::kOnline,       OptionsScreen::kWhatsNew,
                             OptionsScreen::kTutorial,  OptionsScreen::kControls,     OptionsScreen::kBack};
constexpr int kDisplayRows[] = {OptionsScreen::kZoom,       OptionsScreen::kUiSize,     OptionsScreen::kView,
                                OptionsScreen::kFullscreen, OptionsScreen::kHdTextures, OptionsScreen::kPixelPerfect,
                                OptionsScreen::kFrameRate,  OptionsScreen::kVSync,      OptionsScreen::kDisplayBack};
}  // namespace

OptionsScreen::OptionsScreen() {
    labels_[kBGM] = "BGM:";
    labels_[kSE] = "S.E:";
#ifdef __3DS__
    labels_[kZoom] = "3D depth";  // the 3DS has no window: this row and Full screen are the 3D slider settings there (ours)
    labels_[kFullscreen] = "3D effect";
#else
    labels_[kZoom] = "Window size";
    labels_[kFullscreen] = "Full screen";
#endif
    labels_[kUiSize] = "UI size";
    labels_[kView] = "View";
    labels_[kSkipIntro] = "Skip stage intro";
    labels_[kHdTextures] = "HD textures";
    labels_[kReduceMotion] = "Reduce motion";
    labels_[kPixelPerfect] = "Pixel grid";
    labels_[kFrameRate] = "Frame rate";
    labels_[kVSync] = "VSync";
    labels_[kCamera] = "Camera";
    labels_[kCharacter] = "Character";
    labels_[kUpdates] = "Update check";
    labels_[kTextOutline] = "Text outline";
    labels_[kProfile] = "Profile";
    labels_[kOnline] = "Server: tap to test";
    labels_[kWhatsNew] = "What's new";
    labels_[kTutorial] = "Tutorial";
    labels_[kControls] = "Controls";
    labels_[kBack] = "Back";
    labels_[kDisplay] = "Display";
    labels_[kDisplayBack] = "Back";
    showPage(Page::Main, kBGM);
}

bool OptionsScreen::isValueRow(int item) { return item <= kTextOutline || item == kDisplay; }

// Builds the rows of one page: full-width rows first, then the buttons two to a row (one, centred, on Display).
void OptionsScreen::showPage(Page p, int focusItem) {
    page_ = p;
    if (p == Page::Main) rows_.assign(std::begin(kMainRows), std::end(kMainRows));
    else rows_.assign(std::begin(kDisplayRows), std::end(kDisplayRows));
    menu_ = UiMenu();
    int full = 0;
    for (int item : rows_) {
        menu_.add(labels_[static_cast<size_t>(item)]);
        if (isValueRow(item)) ++full;
    }
    const int buttons = static_cast<int>(rows_.size()) - full, buttonRows = (buttons + 1) / 2;
    const int height = (full + buttonRows) * kPitch - (kPitch - kRowH);
    const int top = (kH - (height + kPadTop + kPadBottom)) / 2 + kPadTop;
    const int x = kW / 2 - kRowW / 2;
    for (int i = 0; i < static_cast<int>(rows_.size()); ++i) {
        UiRect& rc = menu_.items[static_cast<size_t>(i)].rect;
        if (i < full) {
            rc = {x, top + i * kPitch, kRowW, kRowH};
            continue;
        }
        const int k = i - full;
        if (buttons == 1) rc = {x, top + full * kPitch, kRowW, kRowH};
        else rc = {x + (k % 2) * (kRowW - kButtonW), top + (full + k / 2) * kPitch, kButtonW, kRowH};
    }
    int at = 0;
    for (int i = 0; i < static_cast<int>(rows_.size()); ++i)
        if (rows_[static_cast<size_t>(i)] == focusItem) at = i;
    menu_.setFocus(at);
}

void OptionsScreen::setOnlineStatus(const std::string& rowText, const std::string& detail) {
    labels_[kOnline] = "Server: " + rowText;
    onlineDetail_ = detail;
    for (size_t i = 0; i < rows_.size(); ++i)
        if (rows_[i] == kOnline) menu_.items[i].label = labels_[kOnline];
}

void OptionsScreen::open() {
    showPage(Page::Main, kBGM);
    ptrX_ = ptrY_ = -1;
    pendingDir_ = 0;
    pendingMove_ = pendingClick_ = false;
    sound_.clear();
}

void OptionsScreen::pointer(int x, int y, bool click) {
    const bool moved = ptrX_ >= 0 && (x != ptrX_ || y != ptrY_);
    ptrX_ = x;
    ptrY_ = y;
    if (!moved && !click) return;
    const int i = menu_.hit(x, y);
    if (i < 0) return;
    if (i != menu_.focus()) { menu_.setFocus(i); pendingMove_ = true; }
    if (!click) return;
    const int item = rows_[static_cast<size_t>(i)];
    if (item <= kView || item == kFrameRate) {  // number-like rows: the left half steps down, the right half up
        const UiRect& rc = menu_.items[static_cast<size_t>(i)].rect;
        pendingDir_ = (x >= rc.x + rc.w / 2 && x < rc.x + rc.w - 36) ? -1 : 1;
    } else {
        pendingClick_ = true;
    }
}

void OptionsScreen::wheel(int dy) {
    if (focusItem() <= kCharacter && dy != 0) pendingDir_ = dy > 0 ? 1 : -1;
}

std::string OptionsScreen::valueText(int item) const {
    switch (item) {
    case kBGM: return std::to_string(config.volumeBGM);
    case kSE: return std::to_string(config.volumeSE);
#ifdef __3DS__
    case kZoom: return std::to_string(config.stereoDepth) + "/5";
    case kFullscreen: return config.stereo3d ? "On" : "Off";
#else
    case kZoom: return std::to_string(config.zoom) + "x";
    case kUiSize: return config.uiSize == 1 ? "Large" : config.uiSize == 2 ? "Small" : "Normal";
    case kView: return config.viewMode == 1 ? "Fill window" : config.viewMode == 2 ? "Large" : "Original";
    case kFullscreen: return config.fullscreen ? "On" : "Off";
#endif
    case kSkipIntro: return config.skipStageIntro ? "On" : "Off";
    case kHdTextures: return config.hdTextures ? "On" : "Off";
    case kReduceMotion: return config.reduceMotion ? "On" : "Off";
    case kPixelPerfect: return config.pixelPerfect ? "Retro" : "Smooth";
    case kFrameRate: return config.frameRate == GameConfig::Fps60 ? "60" : config.frameRate == GameConfig::FpsUnlimited ? "Unlimited" : "Monitor";
    case kCamera: return config.cameraMode == 0 ? "Original" : "Revival";
    case kCharacter: return config.character;
    case kUpdates: return config.checkUpdates ? "On" : "Off";
    case kTextOutline: return config.textOutline ? "On" : "Off";
    case kDisplay: return ">";
    case kVSync: return config.vsync ? "On" : "Off";
    default: return {};
    }
}

OptionsScreen::Action OptionsScreen::update(const UiInput& input) {
    UiInput in = input;
    if (pendingClick_) in.confirm = true;
    if (pendingDir_ < 0) in.left = true;
    else if (pendingDir_ > 0) in.right = true;
    const bool moved = pendingMove_;
    pendingClick_ = pendingMove_ = false;
    pendingDir_ = 0;
    sound_.clear();
    if (moved) sound_ = MenuSound::Move;
    const int item = focusItem();
    const bool valueRow = item <= kTextOutline;
    if (valueRow && (in.left || in.right || (in.confirm && (item == kFullscreen || item == kSkipIntro || item == kHdTextures ||
                                                            item == kReduceMotion || item == kPixelPerfect || item == kFrameRate || item == kVSync || item == kCamera ||
                                                            item == kCharacter || item == kUpdates || item == kTextOutline)))) {
        const int dir = in.left ? -1 : 1;
        GameConfig before = config;
        switch (item) {
        case kBGM: config.volumeBGM = std::clamp(config.volumeBGM + dir * kStep, 0, 100); break;
        case kSE: config.volumeSE = std::clamp(config.volumeSE + dir * kStep, 0, 100); break;
#ifdef __3DS__
        case kZoom: config.stereoDepth = std::clamp(config.stereoDepth + dir, 1, 5); break;
        case kFullscreen: config.stereo3d = !config.stereo3d; break;
#else
        case kZoom: config.zoom = std::clamp(config.zoom + dir, 1, GameConfig::kMaxZoom); break;
        case kUiSize: {  // Small < Normal < Large
            static constexpr int order[] = {2, 0, 1};
            int at = config.uiSize == 2 ? 0 : config.uiSize == 0 ? 1 : 2;
            config.uiSize = order[std::clamp(at + dir, 0, 2)];
            break;
        }
        case kView: config.viewMode = std::clamp(config.viewMode + dir, 0, 2); break;  // Original < Fill < Large
        case kFullscreen: config.fullscreen = !config.fullscreen; break;
#endif
        case kSkipIntro: config.skipStageIntro = !config.skipStageIntro; break;
        case kHdTextures: config.hdTextures = !config.hdTextures; break;
        case kReduceMotion: config.reduceMotion = !config.reduceMotion; break;
        case kPixelPerfect: config.pixelPerfect = !config.pixelPerfect; break;
        case kVSync: config.vsync = !config.vsync; break;
        case kFrameRate:  // 60 < Monitor < Unlimited; confirm steps round
            config.frameRate = in.confirm && !in.left && !in.right ? (config.frameRate + 1) % 3 : std::clamp(config.frameRate + dir, 0, 2);
            break;
        case kCamera: config.cameraMode = config.cameraMode == 0 ? 1 : 0; break;
        case kUpdates: config.checkUpdates = !config.checkUpdates; break;
        case kTextOutline: config.textOutline = !config.textOutline; break;
        case kCharacter: {  // Mario < Luigi < Toad < Peach (clamped, like the other rows)
            int at = 0;
            for (int i = 0; i < 4; ++i)
                if (config.character == character::kNames[static_cast<size_t>(i)]) at = i;
            config.character = character::kNames[static_cast<size_t>(std::clamp(at + dir, 0, 3))];
            break;
        }
        default: break;
        }
        if (config.toJson() == before.toJson()) return Action::None;
        sound_ = MenuSound::Move;
        return Action::Changed;
    }
    if (page_ == Page::Main && item >= kProfile && item <= kBack && (in.left || in.right)) {  // the two-column button rows: left / right swaps the column
        const int pos = menu_.focus(), first = pos - (item - kProfile);
        const int other = ((pos - first) % 2 == 0) ? pos + 1 : pos - 1;
        if (other >= first && other < static_cast<int>(rows_.size())) {
            menu_.setFocus(other);
            sound_ = MenuSound::Move;
        }
        return Action::None;
    }
    const UiMenu::Event e = menu_.update(in);
    if (e == UiMenu::Event::Cancelled && page_ == Page::Display) {  // back to the main list, on the Display row
        showPage(Page::Main, kDisplay);
        sound_ = MenuSound::Move;
        return Action::None;
    }
    if (e == UiMenu::Event::Cancelled) return Action::Back;
    cue(e);
    if (e == UiMenu::Event::Activated && item == kDisplay) {
        showPage(Page::Display, kZoom);
        return Action::None;
    }
    if (e == UiMenu::Event::Activated && item == kDisplayBack) {
        showPage(Page::Main, kDisplay);
        return Action::None;
    }
    if (e == UiMenu::Event::Activated && item == kProfile) return Action::Profile;
    if (e == UiMenu::Event::Activated && item == kOnline) return Action::TestOnline;
    if (e == UiMenu::Event::Activated && item == kWhatsNew) return Action::WhatsNew;
    if (e == UiMenu::Event::Activated && item == kTutorial) return Action::Tutorial;
    if (e == UiMenu::Event::Activated && item == kControls) return Action::Controls;
    if (e == UiMenu::Event::Activated && item == kBack) return Action::Back;
    return Action::None;
}

void OptionsScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    const UiRect win = windowAround(menu_, 16, kPadTop, kPadBottom);
    drawWindow(r, skin, win, page_ == Page::Display ? "DISPLAY" : "OPTIONS");
    // Buttons first (boxes, plain labels for Controls / Back), then label + value on value rows.
    std::vector<bool> valueRows(menu_.items.size(), false);
    for (size_t i = 0; i < rows_.size() && i < valueRows.size(); ++i) valueRows[i] = isValueRow(rows_[i]);
    drawSettingsRows(r, skin, menu_, valueRows);
    for (size_t i = 0; i < rows_.size(); ++i) {
        const int item = rows_[i];
        if (!isValueRow(item)) continue;
        const UiRect& rc = menu_.items[i].rect;
        const bool focused = menu_.focus() == static_cast<int>(i);
        const unsigned col = focused ? UiColor::TextFocus : UiColor::Text;
        const int ty = rc.y + (rc.h - BitmapFont::kCell) / 2;
        skin.text(r, menu_.items[i].label, rc.x + 8, ty, col);
        const std::string v = valueText(item);
        skin.text(r, focused && item != kDisplay ? "< " + v + " >" : v, rc.x + rc.w - 8, ty, col, BitmapFont::Align::Right);
    }
    const int f = focusItem();
    const char* hint = f == kDisplay ? "Window, view, pixel grid, frame rate"
                       : f == kDisplayBack ? "Back to Options"
                       : f == kBGM ? "Change volume of BGM"
                       : f == kSE ? "Change volume of Sound-effect"
#ifdef __3DS__
                       : f == kZoom ? "How deep the 3D slider goes"
                       : f == kFullscreen ? "Use the 3D slider (off = always 2D)"
#else
                       : f == kZoom ? "Window = 416x240 times this"
#endif
                       : f == kUiSize ? "Size of menus, HUD and editor"
                       : f == kView ? (config.viewMode == 1   ? "240 tall, as wide as the window"
                                                   : config.viewMode == 2 ? "See more of the level"
                                                                          : "416x240, like the original")
                       : f == kHdTextures ? "Sharper @2x pictures where a style has them"
                       : f == kReduceMotion ? "No sweep when the editor changes style"
                       : f == kPixelPerfect ? (config.pixelPerfect ? "Retro: everything on the game's pixels"
                                                                               : "Smooth: moves between pixels, fills the window")
                       : f == kFrameRate ? (config.frameRate == GameConfig::Fps60 ? "60 frames a second, like the original"
                                                : config.frameRate == GameConfig::FpsUnlimited
                                                    ? (config.vsync ? "VSync on: as fast as the monitor" : "As fast as the PC can draw")
                                                    : "Your monitor's rate (144 Hz...)")
                       : f == kVSync ? (config.vsync ? "On: no tearing, frames wait for the screen"
                                                     : "Off: Frame rate is the limit; may tear")
                       : f == kCamera ? (config.cameraMode == 0 ? "Demo 2.1's camera"
                                                                            : "Looks ahead, calm when jumping")
                       : f == kCharacter ? "Sprites and HUD head; a style can limit who plays"
                       : f == kUpdates ? "Look for a new version at startup (needs the online server)"
                       : f == kTextOutline ? "Black outline round text over the game"
                       : f == kProfile ? "Name, country flag and avatar, kept on this PC"
                       : f == kWhatsNew ? "Every version's changes"
                       : f == kTutorial ? "Play the tutorial level again"
                       : f == kOnline ? (onlineDetail_.empty() ? "Checks the online level server" : onlineDetail_.c_str())
                                                : "";
    skin.text(r, hint, kW / 2, win.y + win.h - 20, kHint, BitmapFont::Align::Center);
}

// --- ProfileScreen ---

ProfileScreen::ProfileScreen() {
    menu_.add("Name");
    menu_.add("Flag");
    menu_.add("Avatar");
    menu_.add("Icon colour");
    menu_.add("Back");
    menu_.layout(kW / 2 - 96, 44, 192, 18, 6);
}

void ProfileScreen::load(const std::string& spriteDir) { flags_ = tryLoad(spriteDir, "WorldFlag"); }

void ProfileScreen::open() {
    menu_.setFocus(kName);
    editing_ = false;
    ptrX_ = ptrY_ = -1;
    pendingDir_ = 0;
    pendingMove_ = pendingClick_ = false;
    sound_.clear();
}

void ProfileScreen::pointer(int x, int y, bool click) {
    const bool moved = ptrX_ >= 0 && (x != ptrX_ || y != ptrY_);
    ptrX_ = x;
    ptrY_ = y;
    if (!moved && !click) return;
    const int i = menu_.hit(x, y);
    if (i < 0) return;
    if (i != menu_.focus()) { menu_.setFocus(i); pendingMove_ = true; }
    if (!click) return;
    if (i == kFlag) {  // left half steps back, right half forward (like the Options value rows)
        const UiRect& rc = menu_.items[i].rect;
        pendingDir_ = x < rc.x + rc.w / 2 ? -1 : 1;
    } else {
        pendingClick_ = true;
    }
}

void ProfileScreen::wheel(int dy) {
    if (menu_.focus() == kFlag && dy != 0) pendingDir_ = dy > 0 ? 1 : -1;
}

ProfileScreen::Action ProfileScreen::typeKey(SDL_Keycode key, bool shift) {
    if (!editing_) return Action::None;
    if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_ESCAPE) {
        editing_ = false;
        return Action::None;
    }
    const std::string before = nameDraft_;
    if (key == SDLK_BACKSPACE) {
        if (!nameDraft_.empty()) nameDraft_.pop_back();
    } else if (nameDraft_.size() < profile::kMaxName &&
               ((key >= 'a' && key <= 'z') || (key >= '0' && key <= '9') || key == ' ')) {
        char c = static_cast<char>(key);
        if (shift && c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
        nameDraft_.push_back(c);
    }
    if (nameDraft_ == before) return Action::None;
    profile::Profile p = profile::current();
    p.name = nameDraft_;
    profile::setCurrent(p);
    return Action::Changed;
}

void ProfileScreen::setAvatar(const pixelart::Bitmap& avatar) {
    profile::Profile p = profile::current();
    p.avatar = avatar;
    profile::setCurrent(p);
}

ProfileScreen::Action ProfileScreen::update(const UiInput& input) {
    UiInput in = input;
    if (pendingClick_) in.confirm = true;
    if (pendingDir_ < 0) in.left = true;
    else if (pendingDir_ > 0) in.right = true;
    const bool moved = pendingMove_;
    pendingClick_ = pendingMove_ = false;
    pendingDir_ = 0;
    sound_.clear();
    if (moved) sound_ = MenuSound::Move;
    if (editing_) {  // while typing, keys go to typeKey(); a pad cancel ends the typing
        if (in.cancel) editing_ = false;
        return Action::None;
    }
    const int item = menu_.focus();
    if (item == kFlag && (in.left || in.right)) {
        profile::Profile p = profile::current();
        const int next = profile::clampFlag(p.flag + (in.left ? -1 : 1));  // None < 0 < 1 < ... < 44
        if (next == p.flag) return Action::None;
        p.flag = next;
        profile::setCurrent(p);
        sound_ = MenuSound::Move;
        return Action::Changed;
    }
    if (item == kAvatarBg && (in.left || in.right || in.confirm)) {  // the icon's background colour (ours)
        profile::Profile p = profile::current();
        const int n = static_cast<int>(profile::kAvatarBgs.size());
        p.avatarBg = (p.avatarBg + (in.left ? -1 : 1) + n) % n;
        profile::setCurrent(p);
        sound_ = MenuSound::Move;
        return Action::Changed;
    }
    if (item == kAvatar && (in.left || in.right) && !presets_.empty()) {  // ready-made avatars (ours)
        const int n = static_cast<int>(presets_.size());
        preset_ = preset_ < 0 ? (in.left ? n - 1 : 0) : (preset_ + (in.left ? -1 : 1) + n) % n;
        profile::Profile p = profile::current();
        p.avatar = presets_[static_cast<size_t>(preset_)].second;
        profile::setCurrent(p);
        sound_ = MenuSound::Move;
        return Action::Changed;
    }
    const UiMenu::Event e = menu_.update(in);
    if (e == UiMenu::Event::Cancelled) return Action::Back;
    cue(e);
    if (e == UiMenu::Event::Activated && item == kName) return Action::EditName;  // the name screen, on-screen keyboard too
    if (e == UiMenu::Event::Activated && item == kAvatar) return Action::PaintAvatar;
    if (e == UiMenu::Event::Activated && item == kBack) return Action::Back;
    return Action::None;
}

void ProfileScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    const UiRect win = windowAround(menu_, 16, 18, 34);
    drawWindow(r, skin, win, "PROFILE");
    const profile::Profile& p = profile::current();
    std::vector<bool> valueRows(menu_.items.size(), false);
    for (int i = kName; i <= kAvatarBg; ++i) valueRows[static_cast<size_t>(i)] = true;
    drawSettingsRows(r, skin, menu_, valueRows);
    for (int i = kName; i <= kAvatarBg; ++i) {
        const UiRect& rc = menu_.items[i].rect;
        const bool focused = menu_.focus() == i;
        const unsigned col = focused ? UiColor::TextFocus : UiColor::Text;
        const int ty = rc.y + (rc.h - BitmapFont::kCell) / 2;
        skin.text(r, menu_.items[i].label, rc.x + 8, ty, col);
        const int right = rc.x + rc.w - 8;
        if (i == kName) {
            const std::string shownName = editing_ ? nameDraft_ + "_" : p.name;
            skin.text(r, shownName, right, ty, col, BitmapFont::Align::Right);
        } else if (i == kFlag) {
            if (p.flag == profile::kNoFlag) {
                skin.text(r, "None", right, ty, col, BitmapFont::Align::Right);
            } else if (p.flag < static_cast<int>(flags_.frames.size())) {
                drawSprite(r, skin.textures(), flags_, p.flag, right - 16, rc.y + (rc.h - 11) / 2);
            } else {  // the sheet is not in this data folder: show the frame number
                skin.text(r, "#" + std::to_string(p.flag + 1), right, ty, col, BitmapFont::Align::Right);
            }
        } else if (i == kAvatarBg) {
            const uint32_t c = profile::avatarBgArgb(p.avatarBg);
            if (!c) {
                skin.text(r, focused ? "< None >" : "None", right, ty, col, BitmapFont::Align::Right);
            } else {
                SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
                SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
                SDL_Rect o{right - 30, rc.y + 2, 30, rc.h - 4};
                SDL_RenderFillRect(r, &o);
                SDL_SetRenderDrawColor(r, (c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF, 255);
                SDL_Rect sw{o.x + 1, o.y + 1, o.w - 2, o.h - 2};
                SDL_RenderFillRect(r, &sw);
                if (focused) {
                    skin.text(r, "<", o.x - 10, ty, col);
                    skin.text(r, ">", right + 3, ty, col);
                }
            }
        } else {
            bool painted = false;
            for (int k = 0; k < p.avatar.w * p.avatar.h && !painted; ++k) painted = pixelart::channel(p.avatar.get(k % p.avatar.w, k / p.avatar.w), 3) != 0;
            if (const uint32_t bgc = profile::avatarBgArgb(p.avatarBg)) {
                SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
                SDL_SetRenderDrawColor(r, (bgc >> 16) & 0xFF, (bgc >> 8) & 0xFF, bgc & 0xFF, 255);
                SDL_Rect bgr{right - profile::kAvatarSide, rc.y + (rc.h - profile::kAvatarSide) / 2, profile::kAvatarSide, profile::kAvatarSide};
                SDL_RenderFillRect(r, &bgr);
            }
            drawAvatar(r, painted || fallback_.w == 0 ? p.avatar : fallback_, right - profile::kAvatarSide, rc.y + (rc.h - profile::kAvatarSide) / 2);
            if (preset_ >= 0 && preset_ < static_cast<int>(presets_.size()) && menu_.focus() == kAvatar)
                skin.text(r, presets_[static_cast<size_t>(preset_)].first, right - profile::kAvatarSide - 6, rc.y + (rc.h - 8) / 2, 0xFFB0B0B0,
                          BitmapFont::Align::Right);
        }
    }
    const char* hint = editing_ ? "Type a name. Enter or Esc to finish"
                       : menu_.focus() == kName ? "Enter to type a name (16 letters or digits at most)"
                       : menu_.focus() == kFlag ? "Left / right: country flag; the first step is none"
                       : menu_.focus() == kAvatar ? "Enter: paint your own   Left / Right: ready-made"
                                                  : "Back to Options";
    skin.text(r, hint, kW / 2, win.y + win.h - 22, kHint, BitmapFont::Align::Center);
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
    ptrX_ = ptrY_ = -1;
    pendingMove_ = pendingClick_ = pendingTab_ = false;
    sound_.clear();
}

void ControlsScreen::pointer(int x, int y, bool click) {
    if (waiting_) return;
    const bool moved = ptrX_ >= 0 && (x != ptrX_ || y != ptrY_);
    ptrX_ = x;
    ptrY_ = y;
    if (click && y >= 14 && y < 38 && x >= kW / 2 - 96 && x <= kW / 2 + 96) {
        pendingTab_ = true;
        return;
    }
    if (!moved && !click) return;
    const int i = menu_.hit(x, y);
    if (i < 0) return;
    if (i != menu_.focus()) { menu_.setFocus(i); pendingMove_ = true; }
    if (click) pendingClick_ = true;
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

ControlsScreen::Action ControlsScreen::update(const UiInput& input) {
    UiInput in = input;
    if (pendingClick_) in.confirm = true;
    if (pendingTab_) in.right = true;
    const bool moved = pendingMove_;
    pendingClick_ = pendingMove_ = pendingTab_ = false;
    sound_.clear();
    if (moved) sound_ = MenuSound::Move;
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
        {"Mario Multiverse by neoarc.", false},
        {"Not affiliated with or endorsed by Nintendo.", false},
    };
    for (const Line& l : lines) {
        list_.rows.push_back(l.text);
        list_.colours.push_back(l.heading ? kHeading : 0u);
    }
    // Music library credits (ours): each Music/<Game>/credits.json (hack authors, song porters).
    const auto music = musiclib::creditsScreenLines();
    if (!music.empty()) { list_.rows.push_back(""); list_.colours.push_back(0u); }
    for (const auto& [text, heading] : music) {
        list_.rows.push_back(text);
        list_.colours.push_back(heading ? kHeading : 0u);
    }
    list_.selectable = false;
    list_.visible = 15;
}

void CreditsScreen::open() {
    list_.setFocus(0);
    while (list_.update({true}))  // back to the top
        ;
    ptrX_ = ptrY_ = -1;
    pendingWheel_ = 0;
    pendingMove_ = pendingClick_ = pendingCancel_ = false;
    sound_.clear();
}

void CreditsScreen::pointer(int, int, bool click) {
    if (click) pendingClick_ = true;
}

void CreditsScreen::wheel(int dy) {
    pendingWheel_ += dy;
}

CreditsScreen::Action CreditsScreen::update(const UiInput& input) {
    UiInput in = input;
    if (pendingClick_ || pendingCancel_) in.confirm = true;
    if (pendingWheel_ > 0) in.up = true;
    else if (pendingWheel_ < 0) in.down = true;
    pendingClick_ = pendingCancel_ = pendingMove_ = false;
    pendingWheel_ = 0;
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

std::vector<std::string> StageIntroCard::layoutName(const std::string& name) {
    std::string t = cleanForFont(name);
    if (t.empty()) t = "Untitled level";
    // A generated label ("World 8-13", "Level 0534") is shown the way the original shows it: in capitals.
    for (const char* prefix : {"World ", "Level "}) {
        const size_t n = std::char_traits<char>::length(prefix);
        if (t.compare(0, n, prefix) == 0 && t.size() > n && looksNumeric(t.substr(n))) {
            for (char& c : t) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            break;
        }
    }
    // Greedy word wrap; a word longer than a line is split.
    std::vector<std::string> lines;
    std::string cur;
    size_t pos = 0;
    while (pos < t.size()) {
        size_t end = t.find(' ', pos);
        if (end == std::string::npos) end = t.size();
        std::string word = t.substr(pos, end - pos);
        pos = end + 1;
        while (word.size() > static_cast<size_t>(kMaxChars)) {  // split a very long word
            if (!cur.empty()) { lines.push_back(cur); cur.clear(); }
            lines.push_back(word.substr(0, kMaxChars));
            word.erase(0, kMaxChars);
        }
        if (word.empty()) continue;
        if (!cur.empty() && cur.size() + 1 + word.size() > static_cast<size_t>(kMaxChars)) { lines.push_back(cur); cur.clear(); }
        cur += (cur.empty() ? "" : " ") + word;
    }
    if (!cur.empty()) lines.push_back(cur);
    if (lines.size() > static_cast<size_t>(kMaxLines)) {  // too long even wrapped: end the last line with "..."
        lines.resize(kMaxLines);
        std::string& last = lines.back();
        if (last.size() > static_cast<size_t>(kMaxChars - 3)) last.resize(kMaxChars - 3);
        while (!last.empty() && last.back() == ' ') last.pop_back();
        last += "...";
    }
    return lines;
}

void StageIntroCard::open(std::string worldName, int lives) {
    lines_ = layoutName(worldName);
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
    // The name block is centred on the original's WORLD line (y = 80) and each line by its own measured width, so a short name, a
    // wrapped long one and a label all sit in the middle; it never reaches the lives row (y = 111).
    const int n = static_cast<int>(lines_.size());
    const int lineStep = BitmapFont::kCell + 3;
    const int top = std::min(kWorldY + BitmapFont::kCell / 2 - (n * lineStep - 3) / 2, kLivesY - 6 - (n * lineStep - 3));
    for (int i = 0; i < n; ++i) {
        const int w = fixed_.textWidth(lines_[static_cast<size_t>(i)]);
        fixed_.draw(r, tex, lines_[static_cast<size_t>(i)], kW / 2 - w / 2, top + i * lineStep, 0xFFFFFFFF, BitmapFont::Align::Left);
    }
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
