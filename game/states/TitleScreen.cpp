// The title screen on the D1 UI kit (D2, 1.0). Layout, behaviour and what is ours: see game/states/MenuScreens.h.
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include "engine/platform/Screen.h"
#include "engine/platform/GamePad.h"
#include "engine/platform/Vfs.h"
#include "game/profile/Profile.h"
#include "game/states/MenuScreens.h"
#include "game/ui/TitleLogos.h"

namespace mvr {

using kit::FRect;

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr float kDesignW = 416;  // the original screen the logo's anchors are measured on

float easeOutCubic(float t) { const float u = t - 1.0f; return u * u * u + 1.0f; }

SpriteSheet tryLoadSheet(const std::string& dir, const std::string& name) {
    try {
        return loadSprite(dir, name);
    } catch (...) {
        return {};
    }
}

constexpr TitleScreen::Item kModes[] = {TitleScreen::kNewGame, TitleScreen::kStageSelect, TitleScreen::kStagePack,
                                        TitleScreen::kChallenge, TitleScreen::kEditor};

bool gAdventure = false;  // TitleScreen::setAdventureAvailable

const char* modeName(int item) {
    switch (item) {
    case TitleScreen::kNewGame: return "MULTIPLAYER";
    case TitleScreen::kStageSelect: return "LEVELS";
    case TitleScreen::kStagePack: return "STAGE PACK";
    case TitleScreen::kChallenge: return "CHALLENGE";
    case TitleScreen::kEditor: return "EDITOR";
    default: return "";
    }
}

// One icon per top-bar button. The kit has no picture / note / envelope / chat / shop / people / power glyphs yet, so these
// are the nearest ones it does have (ours, temporary): D16 (Phosphor, kit::Icon) swaps this one table for Picture,
// MusicNote, Envelope, ChatCircle, Storefront, Question, Users and Power.
kit::Icon topIcon(int top) {
    switch (top) {
    case TitleScreen::kTopPacks: return kit::Icon::Import;
    case TitleScreen::kTopGallery: return kit::Icon::Gallery;
    case TitleScreen::kTopMusic: return kit::Icon::Music;
    case TitleScreen::kTopMail: return kit::Icon::Mail;
    case TitleScreen::kTopMessages: return kit::Icon::Messages;
    case TitleScreen::kTopShop: return kit::Icon::Shop;
    case TitleScreen::kTopHelp: return kit::Icon::Help;
    case TitleScreen::kTopOptions: return kit::Icon::Gear;
    case TitleScreen::kTopFriends: return kit::Icon::Friends;
    case TitleScreen::kTopExit: return kit::Icon::Exit;
    default: return kit::Icon::None;
    }
}

}  // namespace

// ---------------------------------------------------------------- setup

// The five modes are the picture tiles; CONTINUE stays a disabled stub (needs saves). OPTIONS / CREDITS / CLOSE GAME are
// reached from the top bar and the footer (Help, Credits link, Exit), their items stay for the callers' enum.
TitleScreen::TitleScreen() {
    menu_.add(modeName(kNewGame));     // Classic Adventure (1.0 Beta 4, ours; was NEW GAME); Beta 7: MULTIPLAYER, coming soon
    menu_.add("CONTINUE", -1, false);  // "CONTINUE (%s)": needs profiles / saves
    menu_.add("LEVELS");               // was "STAGE SELECT": opens the LEVELS hub (game/states/LevelsHub.h)
    menu_.add("STAGE PACK");           // "Select Stage Pack" (game/states/PlayModeScreens.h)
    menu_.add("CHALLENGE");            // Challenge mode (game/levels/PlayModes.h)
    menu_.add("EDITOR");               // the in-app editor (game/editor/Editor)
    menu_.add("OPTIONS");
    menu_.add("CREDITS");              // Title.ui button text "Credits", tooltip "See credits"
    menu_.add("CLOSE GAME");
    layout(kDesignW, 240);
}

TitleScreen::~TitleScreen() {
    if (logoTex_) SDL_DestroyTexture(logoTex_);
    if (cardsTex_) SDL_DestroyTexture(cardsTex_);
    if (editorTex_) SDL_DestroyTexture(editorTex_);
    if (coreTex_) SDL_DestroyTexture(coreTex_);
    if (coreEditorTex_) SDL_DestroyTexture(coreEditorTex_);
    if (flagsTex_) SDL_DestroyTexture(flagsTex_);
}

void TitleScreen::setAdventureAvailable(bool on) { gAdventure = on; }
bool TitleScreen::adventureAvailable() { return gAdventure; }

const char* TitleScreen::hint(int item) {
    switch (item) {  // ours
    case kNewGame: return "Local co-op or split-screen race";
    case kContinue: return "Carry on with a saved game";
    case kStageSelect: return "Your levels, game levels, online";
    case kStagePack: return gAdventure ? "Stage packs and Classic Adventure saves" : "Play a pack of stages";
    case kChallenge: return "Clear stages under special rules";
    case kEditor: return "Build and test your stages";
    case kOptions: return "Sound, window and controls";
    case kCredits: return "Who made the game";
    case kQuit: return "Back to the desktop";
    default: return "";
    }
}

const char* TitleScreen::topName(int top) {
    switch (top) {  // ours; the 8 icons are the ones of docs/ui_design_system.md 11.1
    case kTopProfile: return "Profile";
    case kTopPacks: return "Packs";
    case kTopGallery: return "Screenshots";
    case kTopMusic: return "Music";
    case kTopMail: return "Mail";
    case kTopMessages: return "Messages";
    case kTopShop: return "Shop";
    case kTopHelp: return "Help";
    case kTopOptions: return "Options";
    case kTopFriends: return "Friends";
    case kTopExit: return "Exit";
    default: return "";
    }
}

bool TitleScreen::topWorks(int top) { return top == kTopProfile || top == kTopPacks || top == kTopGallery || top == kTopShop || top == kTopMusic || top == kTopMail || top == kTopMessages || top == kTopFriends || top == kTopHelp || top == kTopOptions || top == kTopExit; }

bool TitleScreen::isMode(int item) const {
    return item == kNewGame || item == kStageSelect || item == kStagePack || item == kChallenge || item == kEditor;
}

// MenuCards.png is a 2x2 atlas of original 100x64 illustrations. No dependency on a style's Etc sheet.
int TitleScreen::sheetFrame(int item) const {
    if (cardsPng_.empty()) return -1;
    switch (item) {
    case kNewGame: return 0;
    case kStageSelect: return 1;
    case kStagePack: return 2;
    case kChallenge: return 3;
    default: return -1;
    }
}

void TitleScreen::preload(SDL_Renderer* r) const {
    if (!cardsTex_ && !cardsPng_.empty()) cardsTex_ = vfs::loadTexture(r, cardsPng_);
    if (!editorTex_ && !editorPng_.empty()) editorTex_ = vfs::loadTexture(r, editorPng_);
}

void TitleScreen::load(const std::string& spriteDir, const std::string& logoDir) {
    const std::string& dir = logoDir.empty() ? spriteDir : logoDir;
    etc_ = tryLoadSheet(dir, "Etc");
    imageLogo_ = false;
    flags_ = tryLoadSheet(spriteDir, "WorldFlag");
    flagsPng_ = spriteDir + "/" + (flags_.image.empty() ? std::string("WorldFlag") : flags_.image) + ".png";
    if (flagsTex_) SDL_DestroyTexture(flagsTex_);
    flagsTex_ = nullptr;
    logoPng_ = dir + "/" + (etc_.image.empty() ? std::string("Etc") : etc_.image) + ".png";
    if (logoTex_) SDL_DestroyTexture(logoTex_);
    logoTex_ = nullptr;
}

bool TitleScreen::loadEditorCard(const std::string& pngPath) {
    if (!vfs::exists(pngPath)) return false;
    const auto atlas = pngPath.substr(0, pngPath.find_last_of("/\\") + 1) + "MenuCards.png";
    cardsPng_ = vfs::exists(atlas) ? atlas : "";
    if (cardsTex_) SDL_DestroyTexture(cardsTex_);
    cardsTex_ = nullptr;
    editorPng_ = pngPath;
    if (editorTex_) SDL_DestroyTexture(editorTex_);
    editorTex_ = nullptr;
    return true;
}

void TitleScreen::setCoreCards(SDL_Renderer* renderer, bool mounted, const std::string& root) {
    const auto editor = root + "ThemePacks/MarioCore/EditorCard.png";
    auto clear = [&] {
        if (coreTex_) SDL_DestroyTexture(coreTex_);
        if (coreEditorTex_) SDL_DestroyTexture(coreEditorTex_);
        coreTex_ = coreEditorTex_ = nullptr;
        for (auto& frame : coreFrames_) frame = {};
    };
    if (!mounted) {
        clear();
        return;
    }
    if (!coreTex_) {
        for (const char* version : {"Demo 2.1", "v7.8", "Classic 2019"}) {
            const std::string dir = root + "Data/" + version + "/Resources/Sprite";
            if (!vfs::exists(dir + "/Etc.sprite") || !vfs::exists(dir + "/Etc.png")) continue;
            const auto sheet = tryLoadSheet(dir, "Etc");
            if (sheet.frames.empty()) continue;
            SDL_Texture* tex = vfs::loadTexture(renderer, dir + "/Etc.png");
            if (!tex) continue;
            int w = 0, h = 0;
            SDL_QueryTexture(tex, nullptr, nullptr, &w, &h);
            // The original sheets reuse the same rectangles but have different frame numbers.
            for (const auto& f : sheet.frames) {
                if (f.w != kCardW || f.h != kCardH || f.x > w - kCardW || f.y > h - kCardH) continue;
                const int mode = f.x == 33 && f.y == 159 ? kNewGame :
                                 f.x == 134 && f.y == 94 ? kStageSelect :
                                 f.x == 33 && f.y == 94 ? kStagePack :
                                 f.x == 234 && f.y == 340 ? kChallenge : -1;
                if (mode < 0) continue;
                coreFrames_[mode] = {f.x, f.y, kCardW, kCardH};
            }
            if (coreFrames_[kNewGame].w && coreFrames_[kStageSelect].w &&
                coreFrames_[kStagePack].w && coreFrames_[kChallenge].w) {
                coreTex_ = tex;
                break;
            }
            for (auto& frame : coreFrames_) frame = {};
            SDL_DestroyTexture(tex);
        }
    }
    if (!coreEditorTex_ && vfs::exists(editor)) {
        if (auto* tex = vfs::loadTexture(renderer, editor)) {
            int w = 0, h = 0;
            SDL_QueryTexture(tex, nullptr, nullptr, &w, &h);
            if (w == kCardW && h == kCardH) {
                coreEditorTex_ = tex;
                coreFrames_[kEditor] = {0, 0, w, h};
            } else SDL_DestroyTexture(tex);
        }
    }
    if (!coreTex_) clear();  // Core 1.1 uses the bundled editor card alongside the four sheet frames.
}

bool TitleScreen::loadImageLogo(const std::string& pngPath) {
    if (!vfs::exists(pngPath)) return false;
    if (imageLogo_ && logoPng_ == pngPath) return true;  // already showing it (Options > Logo re-applies on every change)
    logoPng_ = pngPath;
    logoScale_ = titlelogo::pictureScale(pngPath);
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
    menu_.setFocus(kStageSelect);  // N-7: start on a playable mode
    zone_ = Zone::Row;
    top_ = lastTop_ = kTopGallery;
    sound_.clear();
    rim_.hide();
}

void TitleScreen::showMenu() {
    pressStart_ = false;
    ptrX_ = ptrY_ = -1;
    leave_ = kLeaveFrames;
    slide_ = kMenuSlideFrames + 8;
    frame_ = std::max(frame_, kLogoDropFrames + kLogoBounceFrames);
    zone_ = Zone::Row;
    sound_.clear();
}

void TitleScreen::setEnabled(Item item, bool on) {
    menu_.items[item].enabled = on;
    menu_.setFocus(menu_.focus());
}

bool TitleScreen::hitNotice(int x, int y) const {
    if (notice_.empty()) return false;
    return noticeRect_.contains(static_cast<float>(x) * kitPerUi_, static_cast<float>(y) * kitPerUi_);
}

bool TitleScreen::hitGraphicsButton(int x, int y) const {
    if (!graphicsNotice_) return false;
    return graphicsBtn_.contains(static_cast<float>(x) * kitPerUi_, static_cast<float>(y) * kitPerUi_);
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

// ---------------------------------------------------------------- layout

// Hit rects in kit units (u) for a canvas w x h u. Vertical plan on 240 u: top bar 8..26, logo, the tile row at 52 % of the
// height, name + hint + dots under it, footer lines in the last 24 u. (Ours; the proportions follow site/mockups/title.html.)
// Do the mode names fit a card this wide? Small screens (the pixel canvas) only show names when the longest one fits at the
// readable minimum with 5 u to spare (Beta 6.5 row 168); elsewhere a name shrinks to fit. Layout and drawing share this.
static bool cardNamesFit(float cardW) {
    if (!kit::canvas().pixel) return true;
    const float room = cardW - 4.0f - 2.0f;
    for (const TitleScreen::Item m : kModes)
        if (kit::textW(modeName(m), 0.1f, kit::Weight::Heavy) > room - 5.0f) return false;
    return true;
}

// The name band under a card's picture (Anthony, Beta 6.5: no text on top of the pictures): about a quarter of the picture's
// height, as the strip over it was.
static float cardBandH(float picH) { return std::round((picH + 4.0f) * 0.26f); }

void TitleScreen::layout(float w, float h) const {
    const bool pix = kit::canvas().pixel;
    const float m = pix ? 6.0f : 10.0f;                // screen margin
    const float icon = pix ? 12.0f : 16.0f;            // top-bar icon button
    const float gap = pix ? 3.0f : 4.0f;
    const float chipH = pix ? 14.0f : 18.0f;
    // top bar
    float x = w - m;
    for (int t = kTopExit; t >= kTopPacks; --t) {
        x -= icon;
        topRects_[t] = {x, m + (chipH - icon) / 2, icon, icon};
        x -= gap;
    }
    const float nameSize = pix ? 5.0f : 6.2f;
    const float chipW = chipH + 2 + std::min(pix ? 84.0f : 60.0f, kit::textW(profileName_.empty() ? "Player" : profileName_, nameSize, kit::Weight::Bold)) +
                        (profileFlag_ >= 0 ? 16.0f : 4.0f) + 5;
    topRects_[kTopProfile] = {m, m, chipW, chipH};
    // the tile row
    int n = 0;
    for (Item it : kModes)
        if (menu_.items[it].enabled) ++n;
    n = std::max(n, 1);
    const float rowGap = pix ? 5.0f : 8.0f;
    float tw = std::clamp((w - 2 * m - (n - 1) * rowGap) / n, 40.0f, 76.0f);
    {   // Pixel-nice cards (Anthony: "make them like pixel nice"): the picture shows each of its pixels as a whole number of
        // screen pixels, so the tile's picture area is kCardW x m device pixels wide (m = 1, 2, 3 ...), never an odd fraction.
        const float cs = kit::canvas().scale;
        if (cs >= 1.5f) {  // (the small 1:1 canvases of the 3DS draw the picture scaled down to fit, as before)
            // The nearest whole number (1.8 -> 2, never a shrink to 1 that halves the cards); stepped down only if the row
            // would no longer fit between the margins.
            float mm = std::max(1.0f, std::round((tw - 4) * cs / kCardW));
            while (mm > 1.0f && n * (kCardW * mm / cs + 4) + (n - 1) * rowGap > w - 2 * m) mm -= 1.0f;
            // Even 1x too wide for this canvas (a 4:3 / narrow window): keep the old fitted width instead.
            if (n * (kCardW * mm / cs + 4) + (n - 1) * rowGap <= w - 2 * m) tw = kCardW * mm / cs + 4;
        }
    }
    const float picH = std::round((tw - 4) * kCardH / kCardW);
    const float th = picH + 4 + (cardNamesFit(tw) ? cardBandH(picH) : 0.0f);  // + the name band under the picture
    const float pitch = tw + rowGap;
    const float rowW = tw + pitch * (n - 1);
    const float y = std::round(h * (pix ? 0.47f : 0.52f));
    const float x0 = (w - rowW) / 2 + (shiftInit_ ? rowShift_.value : 0.0f);
    int k = 0;
    for (int i = 0; i < kItemCount; ++i) rects_[i] = {};
    for (Item it : kModes)
        if (menu_.items[it].enabled) rects_[it] = {std::round(x0 + pitch * k++), y, tw, th};
    if (home_ == Home::Original && !pressStart_) {
        // Demo 2.1's home screen on its 416 x 240 page: 100 x 64 pictures, 36 between the columns and 26 between the rows
        // (measured on a devlog screenshot). The name under each picture and the Editor button below the grid are ours.
        const float cs = kit::canvas().scale, nameH = pix ? 10.0f : 9.0f, editH = 11.0f;
        const float top = m + chipH + 5, bottom = h - 15 - 2 - editH - 3, room = bottom - top;
        float pw = std::min({100.0f, (w - 2 * m - 12) / 2, (room - 2 * nameH - 4) / 2 * kCardW / kCardH});
        if (const float px = std::floor(pw * cs / kCardW + 0.001f); cs >= 1.5f && px >= 1) pw = kCardW * px / cs;  // whole pixels
        const float ph = pw * kCardH / kCardW;
        const float gx = std::min(36.0f, w - 2 * m - 2 * pw), gy = std::clamp(room - 2 * ph - nameH, nameH + 1, 26.0f);
        const float left = std::round((w - 2 * pw - gx) / 2), y0 = std::round(top + std::max(0.0f, (room - 2 * ph - gy - nameH) / 2));
        int order[5];
        const int count = modeOrder(order);
        int slot = 0;
        for (int i = 0; i < count; ++i) {
            if (order[i] == kEditor) rects_[kEditor] = {std::round((w - pw) / 2), bottom + 3, pw, editH};
            else {
                rects_[order[i]] = {left + static_cast<float>(slot % 2) * (pw + gx), y0 + static_cast<float>(slot / 2) * (ph + gy), pw, ph};
                ++slot;
            }
        }
    }
    if (home_ == Home::List && !pressStart_) {
        const float width = std::min(w - 2 * m, 151.0f);
        const float height = std::min(21.0f, std::floor(h * .38f / n));
        float top = std::round(h * .42f);
        for (Item it : kModes) {
            if (!menu_.items[it].enabled) continue;
            rects_[it] = {std::round((w - width) / 2), top, width, height};
            top += height;
        }
    }
    // the Credits link, centred at the bottom
    const float cw = kit::textW("Credits", pix ? 4.4f : 4.6f, kit::Weight::Bold) + 12;
    footRect_ = {(w - cw) / 2, h - 15, cw, 11};
}

// ---------------------------------------------------------------- input

void TitleScreen::pointer(int x, int y, bool click) {
    if (pressStart_) {
        if (click) pendingAny_ = true;
        return;
    }
    const ScreenLayout& sl = screenLayout();
    const float scale = kit::scaleFor(sl.outH);
    kitPerUi_ = static_cast<float>(sl.uiScale) / scale;
    layout(static_cast<float>(sl.outW) / scale, static_cast<float>(sl.outH) / scale);
    // Hover follows the mouse only once it moves after the menu opens (ours): a mouse resting on a tile at start would
    // otherwise take the focus from ADVENTURE. A click always counts.
    const bool moved = ptrX_ >= 0 && (x != ptrX_ || y != ptrY_);
    ptrX_ = x;
    ptrY_ = y;
    // After a key / pad move the focus stays where the keys put it until the mouse really moves (a few pixels): a resting
    // mouse that jitters over a tile must not undo Up to the icon row. A click always counts.
    if (kbX_ >= 0) {
        if (std::abs(x - kbX_) >= 4 || std::abs(y - kbY_) >= 4) kbX_ = kbY_ = -1;
        else if (!click) { hoverX_ = static_cast<float>(x) * kitPerUi_; hoverY_ = static_cast<float>(y) * kitPerUi_; return; }
    }
    hoverX_ = static_cast<float>(x) * kitPerUi_;
    hoverY_ = static_cast<float>(y) * kitPerUi_;
    if (tour_ >= 0) {  // the menu tour takes the clicks: Next / Skip (a click anywhere else is Next too)
        if (click) (tourSkipRect_.contains(hoverX_, hoverY_) ? tourSkip_ : tourNext_) = true;
        return;
    }
    if (!moved && !click) return;
    Zone z = zone_;
    int mode = -1, tp = -1;
    for (Item it : kModes)
        if (menu_.items[it].enabled && rects_[it].contains(hoverX_, hoverY_)) mode = it;
    for (int t = 0; t < kTopCount; ++t)
        if (topRects_[t].contains(hoverX_, hoverY_)) tp = t;
    const bool foot = footRect_.contains(hoverX_, hoverY_);
    if (tp >= 0) z = Zone::Top;
    else if (mode >= 0) z = Zone::Row;
    else if (foot) z = Zone::Foot;
    else return;
    const bool changed = z != zone_ || (z == Zone::Top && tp != top_) || (z == Zone::Row && mode != menu_.focus());
    zone_ = z;
    if (z == Zone::Top) top_ = lastTop_ = tp;
    if (z == Zone::Row) menu_.setFocus(mode);
    if (changed) pendingMove_ = true;
    if (click) pendingClick_ = true;
}

int TitleScreen::modeOrder(int (&out)[5]) const {
    // Demo 2.1's grid, read left to right, top to bottom (its pictures; devlog screenshot), then ours: the Editor.
    static constexpr Item kGrid[] = {kStagePack, kNewGame, kStageSelect, kChallenge, kEditor};
    int n = 0;
    for (Item it : home_ == Home::Original ? kGrid : kModes)
        if (menu_.items[it].enabled) out[n++] = it;
    return n;
}

void TitleScreen::step(int dir) {
    int order[5];
    const int n = modeOrder(order);
    if (n == 0) return;
    int idx = 0;
    for (int i = 0; i < n; ++i)
        if (order[i] == menu_.focus()) idx = i;
    menu_.setFocus(order[(idx + dir + n) % n]);
}

void TitleScreen::wheel(int dir) {
    if (pressStart_ || dir == 0) return;
    zone_ = Zone::Row;
    step(dir > 0 ? 1 : -1);
    pendingMove_ = true;
}

TitleScreen::Action TitleScreen::activate() {
    if (zone_ == Zone::Foot) return Action::Credits;
    if (zone_ == Zone::Top) {
        switch (top_) {
        case kTopProfile: return Action::Profile;
        case kTopMusic: return Action::Music;
        case kTopPacks: return Action::Packs;
        case kTopGallery: return Action::Gallery;
        case kTopShop: return Action::Shop;
        case kTopMail: return Action::Mail;
        case kTopMessages: return Action::Messages;
        case kTopFriends: return Action::Friends;
        case kTopHelp: return Action::Help;      // the ? opens Help (its own screen)
        case kTopOptions: return Action::Options;  // the gear opens Options
        case kTopExit: return Action::Quit;
        default: {  // the online icons: a toast, a "no" tone
            toasts_.push(std::string(topName(top_)) + " comes with the online service, which is not available yet");
            const char* deny = kit::soundName(UiSfx::Deny);
            sound_ = deny && *deny ? deny : MenuSound::Move;
            return Action::None;
        }
        }
    }
    switch (menu_.focus()) {
    case kNewGame: return Action::NewGame;
    case kContinue: return Action::Continue;
    case kStageSelect: return Action::StageSelect;
    case kStagePack: return Action::StagePack;
    case kChallenge: return Action::Challenge;
    case kEditor: return Action::Editor;
    default: return Action::None;
    }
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
            menu_.setFocus(kStageSelect);
            zone_ = Zone::Row;
            ptrX_ = ptrY_ = -1;
            sound_ = MenuSound::Confirm;
        }
        return Action::None;
    }
    if (tour_ >= 0) {  // the menu tour: Left / Right move between Skip and Next, confirm presses the focused one,
                       // a click presses the one clicked, Back ends it (TV box test, N-6: D-pad could never reach Skip)
        // Keyboard arrows page through the tour. Remotes and gamepads move between
        // the visible buttons. Up and Down switch focus on all input devices.
        const bool last = tour_ + 1 >= tourSteps();
        // The welcome and final cards offer a direct path to Packs. Back always exits.
        const bool directional = PadPrompts::tvBox || PadPrompts::active;
        if ((directional && (in.left || in.right)) || in.up || in.down) {
            const bool want = directional && (in.left || in.right) ? in.left : !tourOnSkip_;
            if (want != tourOnSkip_) { tourOnSkip_ = want; sound_ = MenuSound::Move; }
            return Action::None;
        }
        if (!directional && in.left) {
            if (tour_ > 0) { --tour_; tourOnSkip_ = false; sound_ = MenuSound::Move; }
            return Action::None;
        }
        const bool next = tourNext_ || (in.confirm && !tourOnSkip_) || (!directional && in.right);
        const bool secondary = tourSkip_ || (in.confirm && tourOnSkip_);
        const bool skip = secondary || in.cancel;
        tourNext_ = tourSkip_ = false;
        if (skip || (next && tour_ + 1 >= tourSteps())) {
            const bool openPacks = (tour_ == 0 || last) && secondary && !in.cancel;
            tour_ = -1;
            sound_ = MenuSound::Confirm;
            return openPacks ? Action::Packs : Action::TourDone;
        }
        if (next) { ++tour_; sound_ = MenuSound::Move; }
        return Action::None;
    }
    // Navigation (ours; Demo 2.1's UIContainer steps previous / next with MenuTok, confirmed): left / right along the
    // zone's row, Up from the tiles goes to the top bar (it remembers the last icon), Down from them to the Credits link.
    const Zone z0 = zone_;
    const int f0 = menu_.focus(), t0 = top_;
    if (in.cancel) {
        if (zone_ != Zone::Row) {
            zone_ = Zone::Row;
            sound_ = MenuSound::Move;
        } else {
            // Back on the tiles returns to the press-start page (ours), without replaying the logo drop.
            reset();
            frame_ = kLogoDropFrames + kLogoBounceFrames;
        }
        return Action::None;
    }
    if (zone_ == Zone::Row) {
        if (home_ == Home::Original && (in.left || in.right || in.up || in.down)) {
            // The 2 x 2 grid, the Editor button under it: Left / Right change the column, Up / Down the row.
            int order[5];
            const int n = modeOrder(order);
            const int grid = n > 0 && order[n - 1] == kEditor ? n - 1 : n;
            int at = 0;
            for (int i = 0; i < n; ++i)
                if (order[i] == menu_.focus()) at = i;
            int to = at;
            if (in.left || in.right) {
                if (at < grid && (at ^ 1) < grid) to = at ^ 1;
            } else if (in.up) {
                if (at >= grid && grid > 0) to = (grid - 1) / 2 * 2;
                else if (at >= 2) to = at - 2;
                else { zone_ = Zone::Top; top_ = lastTop_; }
            } else {
                if (at + 2 < grid) to = at + 2;
                else if (at / 2 < (grid - 1) / 2) to = grid - 1;  // a short last row (a mode is hidden)
                else if (at < grid && grid < n) to = grid;
                else zone_ = Zone::Foot;
            }
            if (n > 0) menu_.setFocus(order[to]);
        }
        else if (in.left) step(-1);
        else if (in.right) step(1);
        else if (home_ == Home::List && (in.up || in.down)) {
            // Step to the toolbar and credits at the ends, skipping hidden modes.
            int previous = -1, next = -1;
            bool passed = false;
            for (Item it : kModes) {
                if (!menu_.items[it].enabled) continue;
                if (it == menu_.focus()) passed = true;
                else if (!passed) previous = it;
                else if (next < 0) next = it;
            }
            if (in.up && previous < 0) { zone_ = Zone::Top; top_ = lastTop_; }
            else if (in.down && next < 0) zone_ = Zone::Foot;
            else step(in.up ? -1 : 1);
        }
        else if (in.up) { zone_ = Zone::Top; top_ = lastTop_; }
        else if (in.down) zone_ = Zone::Foot;
    } else if (zone_ == Zone::Top) {
        if (in.left) top_ = std::max(0, top_ - 1);
        else if (in.right) top_ = std::min(static_cast<int>(kTopCount) - 1, top_ + 1);
        else if (in.down) zone_ = Zone::Row;
        lastTop_ = top_;
    } else {
        if (in.up) zone_ = Zone::Row;
    }
    const bool shifted = zone_ != z0 || menu_.focus() != f0 || top_ != t0 || moved;
    if ((zone_ != z0 || menu_.focus() != f0 || top_ != t0) && !moved) { kbX_ = ptrX_; kbY_ = ptrY_; }  // a key moved the focus: see pointer()
    if (in.confirm && !shifted) {
        const Action a = activate();
        if (a != Action::None) sound_ = MenuSound::Confirm;
        return a;
    }
    if (in.confirm) {  // a click that also moved the focus (touch): activate the new focus too
        const Action a = activate();
        sound_ = a != Action::None ? MenuSound::Confirm : sound_;
        if (sound_.empty()) sound_ = MenuSound::Move;
        return a;
    }
    // Moving between the mode tiles plays only the coin the focused tile pops (draw(), design pass); the tick stays for
    // the top bar, the Credits link and moving between zones (coordinator, 2026-12-01).
    const bool tileToTile = zone_ == Zone::Row && z0 == Zone::Row && menu_.focus() != f0;
    if (shifted && !tileToTile) sound_ = MenuSound::Move;
    return Action::None;
}

// ---------------------------------------------------------------- drawing

namespace {

void copyF(SDL_Renderer* r, SDL_Texture* t, const SDL_Rect& src, FRect d) {
    const SDL_FRect dst{d.x, d.y, d.w, d.h};
    SDL_RenderCopyF(r, t, &src, &dst);
}

// A rect moved onto whole screen pixels (cs = screen pixels per unit): its edges are rounded, never straddling a pixel.
FRect snapRect(FRect d, float cs) {
    const float x0 = std::round(d.x * cs), y0 = std::round(d.y * cs);
    const float x1 = std::round(d.r() * cs), y1 = std::round(d.b() * cs);
    return {x0 / cs, y0 / cs, (x1 - x0) / cs, (y1 - y0) / cs};
}

// UI art (mode pictures, flags, an HD logo) is drawn at fractional scales: smooth, never nearest-neighbour blocks (Anthony:
// "make sure it's not pixelized when it shouldn't be"). Only pixel sprites follow Options > Pixel grid (Retro = crisp).
void smoothArt(SDL_Texture* t, bool smooth) {
    if (t) SDL_SetTextureScaleMode(t, smooth ? SDL_ScaleModeLinear : SDL_ScaleModeNearest);
}

}  // namespace

// Each mode's area colour (design pass, sheet b): Adventure red, Levels pipe green, Stage pack sky blue, Challenge star
// purple, Editor ?-block gold. Its name strip is filled with it and the focus glow takes it.
static kit::Argb tileColour(int item) {
    switch (item) {
        case TitleScreen::kNewGame: case TitleScreen::kContinue: return kit::argb(kit::areaRgb(kit::Area::Adventure));
        case TitleScreen::kStageSelect: return kit::argb(kit::areaRgb(kit::Area::Levels));
        case TitleScreen::kStagePack: return kit::argb(kit::areaRgb(kit::Area::StagePack));
        case TitleScreen::kChallenge: return kit::argb(kit::areaRgb(kit::Area::Challenge));
        case TitleScreen::kEditor: return kit::argb(kit::areaRgb(kit::Area::Editor));
        default: return kit::look().accent;
    }
}

// A mode tile: framed picture (the game's own art), name strip along the bottom. `lit` 0..1 = how selected it is.
void TitleScreen::drawTile(SDL_Renderer* r, int item, FRect rc, float lit) const {
    const kit::Look& L = kit::look();
    kit::card(r, rc, lit, tileColour(item));  // the shared card look (engine/ui/Kit.h)
    // Anthony (Beta 6.5): "the icons [should] not have the text on top of them anymore": the name strip is its own band at
    // the bottom of the card, UNDER the picture, not drawn over it. When no name is shown (small screens whose longest name
    // does not fit, below) the picture keeps the whole card.
    // layout() made the card that much taller, so the picture keeps its whole-pixel size.
    const bool pixCanvas = kit::canvas().pixel;
    const bool namesShown = cardNamesFit(rc.w);
    const float picH = std::round((rc.w - 4) * kCardH / kCardW);
    const float stripH = namesShown ? std::max(0.0f, rc.h - 4 - picH) : 0.0f;
    FRect art = rc.inset(2);
    art.h -= stripH;
    drawPicture(r, item, art, lit);
    if (namesShown) drawTileName(r, item, rc, art, stripH, lit);
}

void TitleScreen::drawPicture(SDL_Renderer* r, int item, FRect art, float lit) const {
    const Uint8 mod = static_cast<Uint8>(0xA8 + static_cast<int>(0x57 * lit));
    const Uint8 alpha = static_cast<Uint8>(255.0f * kit::opacity());
    const int fi = sheetFrame(item);
    if (item == kEditor && !editorPng_.empty() && !editorTex_) editorTex_ = vfs::loadTexture(r, editorPng_);
    // The card pictures are pixel art: nearest-neighbour, drawn at a whole number of screen pixels per picture pixel and on a
    // whole screen pixel (Anthony: "why are they blurry? make them like pixel nice"). The tile row is laid out for it (layout()).
    // Only at whole-pixel magnification: on the small canvases (under 1.5 px per unit, the 3DS) or when the picture is drawn
    // smaller than 1:1 (UI 50 %), nearest would drop pixels, so those stay smooth (linear), as before.
    const float cs = std::max(0.01f, kit::canvas().scale);
    auto pixelFit = [&](SDL_Texture* tex, int sw, int sh) {
        const bool pixelOk = cs >= 1.5f && sw > 0 && sh > 0 && sw <= art.w * cs;
        smoothArt(tex, !pixelOk);
        if (!pixelOk) {  // smooth, scaled to fit the picture area with its aspect kept (it used to fill the whole card)
            if (sw <= 0 || sh <= 0) return snapRect(art, cs);
            const float k = std::min(art.w / sw, art.h / sh);
            return snapRect(FRect{art.cx() - sw * k / 2, art.cy() - sh * k / 2, sw * k, sh * k}, cs);
        }
        // Whole m that fits the width AND the height (the picture area is shorter now that the name has its own band).
        const float m = std::max(1.0f, std::floor(std::min(art.w * cs / sw, art.h * cs / sh) + 0.15f));  // 0.15: the lift / bounce wobble of the tile must not flip m
        const float dw = sw * m / cs, dh = sh * m / cs;
        if (dw > art.w * 1.04f || dh > art.h * 1.04f) {  // no whole m fits: the picture scaled to fit, aspect kept, smooth
            smoothArt(tex, true);
            const float k = std::min(art.w / sw, art.h / sh);
            return snapRect(FRect{art.cx() - sw * k / 2, art.cy() - sh * k / 2, sw * k, sh * k}, cs);
        }
        return snapRect(FRect{art.cx() - dw / 2, art.cy() - dh / 2, dw, dh}, cs);
    };
    if (fi >= 0 && !cardsTex_) cardsTex_ = vfs::loadTexture(r, cardsPng_);
    SDL_Texture* core = item == kEditor ? coreEditorTex_ : coreTex_;
    if (core && item >= 0 && item < kItemCount && coreFrames_[item].w) {
        SDL_SetTextureColorMod(core, mod, mod, mod);
        SDL_SetTextureAlphaMod(core, alpha);
        copyF(r, core, coreFrames_[item], pixelFit(core, kCardW, kCardH));
    } else if (item == kEditor && editorTex_) {
        SDL_SetTextureColorMod(editorTex_, mod, mod, mod);
        SDL_SetTextureAlphaMod(editorTex_, alpha);
        int tw = 0, th = 0;
        SDL_QueryTexture(editorTex_, nullptr, nullptr, &tw, &th);
        copyF(r, editorTex_, SDL_Rect{0, 0, tw, th}, pixelFit(editorTex_, tw, th));
    } else if (fi >= 0 && cardsTex_) {
        const SDL_Rect src{(fi % 2) * kCardW, (fi / 2) * kCardH, kCardW, kCardH};
        SDL_SetTextureColorMod(cardsTex_, mod, mod, mod);
        SDL_SetTextureAlphaMod(cardsTex_, alpha);
        copyF(r, cardsTex_, src, pixelFit(cardsTex_, kCardW, kCardH));
    } else {
        // Ours: the Editor tile when there is no EditorCard.png (also the fallback when the Etc sheet has no picture):
        // a night-sky gradient, ground tiles and the mode's own icon.
        const float dim = 0.65f + 0.35f * lit;
        kit::roundGradient(r, art, 1.0f, kit::mix(kit::argb(0x000000), kit::argb(0x1C2458), dim),
                           kit::mix(kit::argb(0x000000), kit::argb(0x4C3C88), dim));
        const float gy = art.b() - art.h * 0.22f;
        for (float gx = art.x; gx < art.r(); gx += art.h * 0.22f) {
            const float cwid = std::min(art.h * 0.22f - 0.4f, art.r() - gx);
            kit::fill(r, {gx, gy, cwid, art.b() - gy}, kit::mix(kit::argb(0x000000), kit::argb(0xB06020), dim));
            kit::fill(r, {gx, gy, cwid, 1.0f}, kit::mix(kit::argb(0x000000), kit::argb(0xE09840), dim));
        }
        // Each mode's own icon over the ground (TV box test, N-11: with no packs every card showed the same "?" block)
        const kit::Icon ic = item == kNewGame ? kit::Icon::Friends : item == kStageSelect ? kit::Icon::Grid
                             : item == kStagePack ? kit::Icon::Folder : item == kChallenge ? kit::Icon::Trophy
                             : item == kEditor ? kit::Icon::Pencil : kit::Icon::Play;
        const float q = art.h * 0.34f;
        kit::icon(r, ic, art.cx(), art.y + (gy - art.y) / 2, q, kit::mix(kit::argb(0x000000), kit::argb(0xFFFFFF), dim), true);
    }
}

// Options > Main menu > Original (GH-77): the bare pictures over the stage, as in Demo 2.1. Ours: the focused one's white
// frame, a small name under each picture (a phone has no hover to tell them apart) and the Editor button.
void TitleScreen::drawOriginal(SDL_Renderer* r, float slide) const {
    const kit::Look& L = kit::look();
    const bool pix = kit::canvas().pixel;
    kit::Opacity opacity(slide);
    for (Item it : kModes) {
        if (!menu_.items[it].enabled) continue;
        const FRect rc = rects_[it];
        const bool selected = zone_ == Zone::Row && menu_.focus() == it;
        const float size = pix ? 4.4f : 5.0f;
        const kit::Argb ink = selected ? kit::argb(0xFFE070) : kit::argb(0xFFFFFF);
        if (it == kEditor) {
            kit::fill(r, rc.inset(-1), selected ? kit::argb(0xFFFFFF) : kit::argb(0x000000));
            kit::fill(r, rc, selected ? L.hover : kit::argb(0x103878));
            kit::textMid(r, modeName(it), rc.cx(), rc.y, rc.h, size, ink, kit::Align::Center, kit::Weight::Heavy);
            continue;
        }
        if (selected) kit::fill(r, rc.inset(-1.5f), kit::argb(0xFFFFFF));
        drawPicture(r, it, rc, 1.0f);
        const float w = kit::textW(modeName(it), size, kit::Weight::Heavy) + 8, h = pix ? 8.0f : 7.5f;
        const FRect name{rc.cx() - w / 2, rc.b() + 2, w, h};
        kit::captionBand(r, name);
        kit::textMid(r, modeName(it), name.cx(), name.y, name.h, size, ink, kit::Align::Center, kit::Weight::Heavy);
    }
}

void TitleScreen::drawTileName(SDL_Renderer* r, int item, FRect rc, FRect art, float stripH, float lit) const {
    // The name strip: solid in the mode's area colour, a darker 1 u lip under it, white heavy name (design pass).
    const kit::Argb col = tileColour(item);
    const FRect strip{art.x, art.b(), art.w, stripH};  // under the picture, not over it
    // (the strip is drawn last, below, with its label)
    const bool pix = kit::canvas().pixel;
    // The name fits its tile: smaller tiles shrink the text instead of running into the next one. The pixel font (3DS touch
    // screen, 320 px) cannot get smaller, so a name that does not fit is left off: the tile is its picture, and the caption
    // under the row names the focused mode.
    float size = pix ? 4.4f : 4.8f;
    const char* label = modeName(item);
    const float w = kit::textW(label, size, kit::Weight::Heavy), room = art.w - 2.0f;
    if (!pix && w > room && w > 0) size *= room / w;
    // Small screens (Beta 6.5 row 168): text never goes under the readable minimum (kit::glyphSize), so when the longest name
    // does not fit its card even at that size, NO card shows a name (not some, not cut-down ones like "CHALL"): the cards are
    // their pictures and the caption under the row names the focused mode in full.
    // Small screens use the plain heavy font for every card (what is measured is what is drawn: the header font there can be
    // the skin's bitmap letters, which ran past the card at 400x240, "ADVENTURE" losing its A), or no names when the longest
    // does not fit with kEdge to spare for the shadow and the strip's rounded corners.
    enum class NameFont { Header, Plain, None };
    NameFont how = NameFont::Header;
    if (pix) {
        constexpr float kEdge = 5.0f;
        how = NameFont::Plain;
        for (const TitleScreen::Item m : kModes)
            if (kit::textW(modeName(m), 0.1f, kit::Weight::Heavy) > room - kEdge) how = NameFont::None;  // 0.1: the smallest it draws
        if (how == NameFont::None) return;
    }
    // The card title in the header font (Mario V3), thin outline, soft shadow, in its own band under the picture. It no longer
    // slides out of the highlighted card (that was to show the picture under it; nothing is under it now): lit is capped under
    // cardNameStrip's 0.9 slide threshold, and the clip is the whole card (the band is outside the picture rect).
    kit::cardNameStrip(r, rc, strip, std::min(lit, 0.89f), col, anim::id("title.strip", static_cast<uint32_t>(item)), [&](float dy, float alpha) {
        kit::Opacity op(alpha);
        if (how == NameFont::Plain) {  // small screens: white heavy letters with a soft shadow, at the readable minimum
            kit::textMid(r, label, rc.cx() + 0.5f, strip.y + dy + 0.5f, stripH, 0.1f, kit::argb(0x000000, 0xA0), kit::Align::Center, kit::Weight::Heavy);
            kit::textMid(r, label, rc.cx(), strip.y + dy, stripH, 0.1f, kit::argb(0xFFFFFF), kit::Align::Center, kit::Weight::Heavy);
            return;
        }
        kit::headline(r, label, rc.cx(), strip.y + dy + (stripH - 1) / 2, std::min(stripH * 0.7f, size * 1.5f), room, kit::HeadlineColours::Classic);
    }, 25);  // the title row's cards: the strip stays 25 ticks (Anthony), then slides
}

// The profile chip: pill, circle avatar (its icon colour behind, the painted face in front), name, flag, a dim second line.
void TitleScreen::drawChip(SDL_Renderer* r, FRect rc, float lit, float alpha) const {
    const kit::Look& L = kit::look();
    kit::Opacity op(alpha);
    const bool pix = kit::canvas().pixel;
    kit::shadow(r, rc, rc.h / 2, 2);
    kit::roundFill(r, rc, rc.h / 2, kit::mix(kit::withAlpha(L.window, 0.80f), L.hover, lit * 0.8f));
    kit::roundFrame(r, rc, rc.h / 2, 0.6f, L.rim);
    const float d = rc.h - 4;
    const float cx = rc.x + 2 + d / 2, cy = rc.cy();
    const uint32_t bg = profile::avatarBgArgb(profileBg_);
    kit::circle(r, cx, cy, d / 2, bg ? kit::argb(bg & 0xFFFFFF) : L.panelAlt);
    bool painted = false;
    for (int i = 0; i < profileAvatar_.w * profileAvatar_.h && !painted; ++i)
        painted = pixelart::channel(profileAvatar_.get(i % profileAvatar_.w, i / profileAvatar_.w), 3) != 0;
    if (painted && profileAvatar_.w > 0) {
        // The 16 x 16 face sits in the square inscribed in the circle, one rect per painted pixel.
        const float side = d * 0.74f, cell = side / static_cast<float>(profileAvatar_.w);
        const float ox = cx - side / 2, oy = cy - side / 2;
        for (int py = 0; py < profileAvatar_.h; ++py)
            for (int px = 0; px < profileAvatar_.w; ++px) {
                const pixelart::Colour c = profileAvatar_.get(px, py);
                if (pixelart::channel(c, 3) == 0) continue;
                const uint32_t rgb = (static_cast<uint32_t>(pixelart::channel(c, 0)) << 16) | (static_cast<uint32_t>(pixelart::channel(c, 1)) << 8) |
                                     static_cast<uint32_t>(pixelart::channel(c, 2));
                kit::fill(r, {ox + px * cell, oy + py * cell, cell + 0.02f, cell + 0.02f}, kit::argb(rgb));
            }
    }
    kit::ring(r, cx, cy, d / 2, 0.6f, kit::withAlpha(L.textBright, 0.85f));
    const float tx = rc.x + 2 + d + 3;
    const float size = pix ? 5.0f : 6.2f;
    const std::string nm = kit::fit(profileName_.empty() ? "Player" : profileName_, size, pix ? 84.0f : 60.0f, kit::Weight::Bold);
    if (pix) {
        kit::textMid(r, nm, tx, rc.y, rc.h, size, L.text, kit::Align::Left, kit::Weight::Bold);
    } else {
        kit::text(r, nm, tx, rc.y + 2.2f, size, L.text, kit::Align::Left, kit::Weight::Bold);
        kit::text(r, "Local player", tx, rc.y + 2.2f + kit::lineH(size) - 0.6f, 3.9f, L.textDim);
    }
    if (profileFlag_ >= 0 && profileFlag_ < static_cast<int>(flags_.frames.size())) {
        if (!flagsTex_) flagsTex_ = vfs::loadTexture(r, flagsPng_);
        if (flagsTex_) {
            smoothArt(flagsTex_, true);
            const SpriteFrame& f = flags_.frames[static_cast<size_t>(profileFlag_)];
            const float fh = pix ? 6.0f : 7.5f, fw = fh * static_cast<float>(f.w) / static_cast<float>(std::max(1, f.h));
            const FRect fr{rc.r() - 4 - fw, rc.cy() - fh / 2, fw, fh};
            SDL_SetTextureAlphaMod(flagsTex_, static_cast<Uint8>(255.0f * kit::opacity()));
            copyF(r, flagsTex_, SDL_Rect{f.x, f.y, f.w, f.h}, fr);
            kit::roundFrame(r, fr, 0.4f, 0.4f, kit::withAlpha(L.shadow, 0.6f));
        }
    }
}

// The logo, mapped from its 416 x 240 anchors into [top, bottom] on a canvas cw wide (never scaled up).
void TitleScreen::drawLogo(SDL_Renderer* r, float cw, float top, float bottom, float dy) const {
    if (!logoTex_ && (imageLogo_ || !etc_.frames.empty())) {
        logoTex_ = vfs::loadTexture(r, logoPng_);
    }
    // Everything on the title is smooth (Anthony: "pixelated, add smoothing"): the logo too, pixel sprite or HD image, at any
    // size. Options > Pixel grid is a world / in-level setting and does not touch the title's UI art.
    // Anthony (2026-12-09): "the logo ... why are they blurry? make them like pixel nice": the logo is pixel art too, so it is
    // drawn nearest-neighbour at a whole number of screen pixels per logo pixel, on whole screen pixels (see s below).
    // On the small canvases (under 1.5 px per unit: the 3DS, UI 50 %) the logo is drawn smaller than 1:1 and stays smooth.
    const float cs = std::max(0.01f, kit::canvas().scale);
    const bool smoothLogo = cs < 1.5f;
    smoothArt(logoTex_, smoothLogo);
    // x, y: design anchors (top-left); w, h: design size; k: picture pixels per design unit (our logos are stored at 4x so
    // they stay sharp under the linear filter at every UI scale, game/ui/TitleLogos.h).
    struct Piece { SDL_Rect src; float x, y; int w, h; int k = 1; };
    std::vector<Piece> pieces;
    if (logoTex_ && imageLogo_) {
        int w = 0, h = 0;
        SDL_QueryTexture(logoTex_, nullptr, nullptr, &w, &h);
        const int k = std::max(1, logoScale_);
        const int dw = w / k, dh = h / k;
        pieces.push_back({{0, 0, dw * k, dh * k}, kDesignW / 2 - dw / 2.0f, static_cast<float>(kLogoBottom - dh), dw, dh, k});
    } else if (logoTex_) {
        auto piece = [&](int i, int x, int y) {
            const SpriteFrame& f = etc_.frames[static_cast<size_t>(i)];
            pieces.push_back({{f.x, f.y, f.w, f.h}, static_cast<float>(x - static_cast<int>(f.ox)), static_cast<float>(y - static_cast<int>(f.oy)), f.w, f.h});
        };
        if (releaseLogo()) {
            for (int i = 0; i < 3; ++i) piece(i, static_cast<int>(kDesignW) / 2, kLogoY[i]);  // GameStateTitle::vfunction5
        } else {
            piece(0, static_cast<int>(kDesignW) / 2, kLogoBottom);
        }
    }
    const kit::Look& L = kit::look();
    if (pieces.empty()) {
        kit::text(r, "MARIO MULTIVERSE", cw / 2, (top + bottom) / 2 - 8 + dy, 14, L.textBright, kit::Align::Center, kit::Weight::Heavy);
        logoBottom_ = (top + bottom) / 2 + 8 + dy;
        return;
    }
    float bx0 = 1e9f, bx1 = -1e9f, by0 = 1e9f, by1 = -1e9f;
    for (const Piece& p : pieces) {
        bx0 = std::min(bx0, p.x);
        bx1 = std::max(bx1, p.x + p.w);
        by0 = std::min(by0, p.y);
        by1 = std::max(by1, p.y + p.h);
    }
    // Whole-pixel steps keep the pixel art crisp: the largest of 1x, 3/4 and 1/2 that fits the space.
    const float availH = bottom - top;
    float s = 1.0f;
    if (smoothLogo) {
        s = std::min(1.0f, availH / std::max(1.0f, by1 - by0));  // smooth: any size that fits, no stepping
    } else if (cs >= 1.5f) {
        // Whole screen pixels per logo pixel: the largest whole number that fits (never above 1 u per logo pixel).
        // N-22 (TV box test: "the cards cover the logo" at 1080p): never over the space. The old "up to 12 % over rather
        // than a big shrink" pushed the logo's bottom into the mode cards (raised when focused) at large UI sizes. When not
        // even 1 screen pixel per logo pixel fits, it shrinks smoothly instead of overflowing.
        const float fit = std::min(1.0f, availH / std::max(1.0f, by1 - by0));
        const float whole = std::floor(fit * cs + 0.001f);
        s = whole >= 1.0f ? whole / cs : fit;
    } else {
        for (float c : {1.0f, 0.75f, 0.5f}) {
            s = c;
            if ((by1 - by0) * c <= availH) break;
        }
    }
    const float ox = cw / 2 - (bx0 + bx1) / 2 * s, oy = top + std::max(0.0f, (availH - (by1 - by0) * s) / 2) - by0 * s + dy;
    auto place = [&](float x, float y, float w, float h) { return snapRect(FRect{ox + x * s, oy + y * s, w * s, h * s}, cs); };
    logoBottom_ = oy + by1 * s;
    // (The wide dark shade behind the logo is gone: Anthony does not want anything darkening the stage behind it. Only the small
    // contact shadow below stays.)
    // A drop shadow in the logo's own shape so it reads over any stage (Anthony: the old soft rectangle under the whole logo
    // darkened the blank corners around the letters too): the logo drawn in black, faint, a little lower, three times
    // spread a pixel apart for a soft edge. Only the letters' pixels cast it.
    const Uint8 a = static_cast<Uint8>(255.0f * kit::opacity());
    SDL_SetTextureColorMod(logoTex_, 0, 0, 0);
    SDL_SetTextureAlphaMod(logoTex_, static_cast<Uint8>(a * 0.22f));
    for (const auto& off : {std::pair<float, float>{0.0f, 3.0f}, {-1.0f, 2.0f}, {1.0f, 2.0f}})
        for (const Piece& p : pieces)
            copyF(r, logoTex_, p.src, place(p.x + off.first, p.y + off.second, static_cast<float>(p.w), static_cast<float>(p.h)));
    SDL_SetTextureColorMod(logoTex_, 0xFF, 0xFF, 0xFF);
    SDL_SetTextureAlphaMod(logoTex_, a);
    for (const Piece& p : pieces) copyF(r, logoTex_, p.src, place(p.x, p.y, static_cast<float>(p.w), static_cast<float>(p.h)));
    // Shine (ours): a slanted light band sweeps across the logo every few seconds, drawn as the logo itself added on top,
    // one row strip at a time, so only the logo's pixels light up.
    const int settled = kLogoDropFrames + kLogoBounceFrames;
    const int phase = frame_ - settled;
    if (phase >= 0 && phase % kShinePeriod < kShineFrames && !anim::reduceMotion()) {
        constexpr float kBand = 10;
        const float travel = bx1 - bx0 + 2 * kBand + 60;
        const float bandX = bx0 - kBand + travel * static_cast<float>(phase % kShinePeriod) / kShineFrames;
        SDL_SetTextureBlendMode(logoTex_, SDL_BLENDMODE_ADD);
        SDL_SetTextureColorMod(logoTex_, 0x60, 0x60, 0x60);
        for (const Piece& p : pieces)
            for (int y = 0; y < p.h; ++y) {
                const float skew = (p.y + y - by0) / 2;
                const float x0 = std::max(p.x, bandX - skew), x1 = std::min(p.x + p.w, bandX - skew + kBand);
                if (x1 <= x0) continue;
                const SDL_Rect src{p.src.x + static_cast<int>(x0 - p.x) * p.k, p.src.y + y * p.k, static_cast<int>(x1 - x0) * p.k, p.k};
                copyF(r, logoTex_, src, place(x0, p.y + y, x1 - x0, 1.0f + 0.02f));
            }
        SDL_SetTextureColorMod(logoTex_, 0xFF, 0xFF, 0xFF);
        SDL_SetTextureBlendMode(logoTex_, SDL_BLENDMODE_BLEND);
    }
    SDL_SetTextureAlphaMod(logoTex_, 0xFF);
}

void TitleScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    kit::loadFonts(r);
    kit::setPixelFont(&skin);
    const kit::Canvas cv = kit::begin(r);
    const kit::Look& L = kit::look();
    const float W = cv.w, H = cv.h;
    const bool pix = cv.pixel;
    kitPerUi_ = static_cast<float>(screenLayout().uiScale) / cv.scale;
    // The row drifts a little against the focus so it feels like it slides (the tiles all fit, so it never scrolls).
    {
        int idx = 0, n = 0;
        for (Item it : kModes) {
            if (!menu_.items[it].enabled) continue;
            if (it == menu_.focus()) idx = n;
            ++n;
        }
        const float target = -(static_cast<float>(idx) - static_cast<float>(n - 1) / 2) * 2.0f;
        if (!shiftInit_) { rowShift_.snap(0); shiftInit_ = true; }
        rowShift_.s = anim::kGentle;
        rowShift_.set(zone_ == Zone::Row ? target : target * 0.5f);
        rowShift_.step(anim::lastDt());
    }
    layout(W, H);

    // --- backdrop: a light scrim and a soft vignette over the attract stage
    kit::scrim(r, 0.12f);
    kit::roundGradient(r, {0, 0, W, 46}, 0, kit::withAlpha(L.shadow, 0.55f), kit::withAlpha(L.shadow, 0.0f));
    kit::roundGradient(r, {0, H - 40, W, 40}, 0, kit::withAlpha(L.shadow, 0.0f), kit::withAlpha(L.shadow, 0.88f));

    const float slideT = pressStart_ ? 0.0f : (leave_ < kLeaveFrames ? 0.0f : std::clamp(static_cast<float>(slide_) / kMenuSlideFrames, 0.0f, 1.0f));
    const float rowTop = rects_[kNewGame].h > 0 ? rects_[kNewGame].y : std::round(H * (pix ? 0.47f : 0.52f));

    // --- logo (above the row)
    const float barBottom = topRects_[kTopProfile].b();
    if (pressStart_ || home_ != Home::Original)  // the original's home screen has no logo
        drawLogo(r, W, barBottom + 6, rowTop - 14, static_cast<float>(logoOffsetY()) * 0.85f);

    // --- top bar
    FRect focusRc{};
    bool haveFocus = false;
    {
        const float a = pressStart_ && frame_ < kLogoDropFrames ? 0.0f : 1.0f;
        const float barFade = anim::fade(anim::id("title.bar"), a, anim::tPanel);
        const bool chipHover = !pressStart_ && hoverX_ >= 0 && topRects_[kTopProfile].contains(hoverX_, hoverY_);
        const bool chipFocus = zone_ == Zone::Top && top_ == kTopProfile && !pressStart_;
        drawChip(r, topRects_[kTopProfile], anim::fade(anim::id("title.chip"), chipHover || chipFocus ? 1.0f : 0.0f), barFade);
        kit::Opacity op(barFade);
        for (int t = kTopPacks; t < kTopCount; ++t) {
            const bool hov = !pressStart_ && hoverX_ >= 0 && topRects_[t].contains(hoverX_, hoverY_);
            // A flat key: soft shadow and a gradient face, no lip or outline under it (Anthony); the glyph dims when the
            // feature is not available. Focus is the brackets + glow below, never a line.
            const float h = anim::fade(anim::id("title.icon", static_cast<uint32_t>(t)), hov ? 1.0f : 0.0f, anim::tHover);
            const FRect ib = topRects_[t].moved(0, anim::reduceMotion() ? 0.0f : -1.5f * h);
            kit::shadow(r, ib, kit::pressR(ib), h > 0.5f ? 2 : 1);  // icon buttons are circles (design pass)
            kit::roundGradient(r, ib, kit::pressR(ib), kit::mix(L.buttonTop, L.hoverTop, h), kit::mix(L.button, L.hover, h));
            kit::icon(r, topIcon(t), ib.cx(), ib.cy(), ib.w * 0.66f,
                       topWorks(t) ? kit::mix(L.icon, L.textBright, h) : kit::withAlpha(L.iconOff, 0.7f));
            if (t == kTopMail && unreadMail_ > 0) {  // unread mail: a dot on the corner
                kit::circle(r, ib.r() - 2.2f, ib.y + 2.2f, 2.9f, kit::withAlpha(L.panel, 0.9f));
                kit::circle(r, ib.r() - 2.2f, ib.y + 2.2f, 2.1f, L.danger);
            }
        }
        if (!pressStart_ && zone_ == Zone::Top) { focusRc = topRects_[top_]; haveFocus = true; }
    }

    if (pressStart_ || leave_ < kLeaveFrames) {
        // "PRESS ANY KEY TO START": a soft pulse (ours), then a quick flicker after the press.
        float alpha = 1.0f;
        if (pressStart_) {
            if (frame_ >= kLogoDropFrames) alpha = 0.38f + 0.62f * (0.5f + 0.5f * std::cos(2.0 * kPi * (frame_ - kLogoDropFrames) / 90.0));
            else alpha = 0.0f;
        } else if ((leave_ / 2) % 2) {
            alpha = 0.0f;
        }
        // The menu header look (Anthony: "the same look as the stage pack / level / adventure, that kind of font with that
        // style"): a band like those headers (area colour, slow darker diagonal stripes, the 2 u dark rule under it) with the
        // header title in it (kit::displayText: the Display font the player picked, white, dark outline + soft shadow). The
        // band is steady once the logo has dropped, so the prompt reads over the moving stage in light and dark themes; the
        // words keep the soft pulse, and the whole thing flickers after the press.
        const float bandIn = pressStart_ ? (frame_ >= kLogoDropFrames ? 1.0f : 0.0f) : (((leave_ / 2) % 2) ? 0.0f : 1.0f);
        if (bandIn > 0.01f) {
            const char* press = PadPrompts::active ? "PRESS ANY BUTTON TO START" : "PRESS ANY KEY TO START";  // original string; pad wording ours
            const float size = pix ? 7.0f : kit::kHeaderTitle * 0.8f;
            const float bandH = std::round(size * (pix ? 1.9f : 1.75f));
            const float tw = kit::textW(press, size, pix ? kit::Weight::Bold : kit::Weight::Display);
            const float bandW = std::min(W - 8.0f, std::round(tw + bandH * 1.6f));
            // Below the logo, never over it (TV box test, N-9: the band covered REVIVAL on a 1080p TV): 62 % down, or lower
            // when the logo reaches that far, kept on screen.
            const float bandY = std::min(H - bandH - 6.0f, std::max(H * 0.62f - bandH / 2, logoBottom_ + 4.0f));
            const FRect band{std::round((W - bandW) / 2), std::round(bandY), bandW, bandH};
            kit::Opacity op(bandIn);
            // Anthony: "rounded corners on all 4, no dark bar, just the colour with the lines, then the text": a pill (all four
            // corners rounded), no shadow, no dark rule under it.
            kit::shadow(r, band, band.h / 2, 2);  // Beta 6 (Anthony): a drop shadow under the pill, the kit's own (elevation 2)
            kit::stripedHeader(r, band, L.accent, band.h / 2, band.h / 2);
            kit::Opacity words(std::max(0.45f, alpha));
            kit::displayText(r, press, band.cx(), band.y, band.h, size, kit::Align::Center, kit::argb(0xFFFFFF));
        }
    } else if (home_ == Home::Original) {
        drawOriginal(r, slideT);
    } else if (home_ == Home::List) {
        kit::Opacity opacity(slideT);
        float bottom = rowTop;
        for (Item it : kModes) {
            if (!menu_.items[it].enabled) continue;
            const FRect box = rects_[it];
            bottom = box.b();
            const bool selected = zone_ == Zone::Row && menu_.focus() == it;
            const auto ink = kit::argb(selected ? 0x321B13 : 0xFFF5DC);
            kit::fill(r, {box.x - 2,box.y - 1,box.w + 4,box.h + 2}, kit::argb(0x23172B));
            kit::fill(r, box, kit::argb(selected ? 0xFFB932 : 0x342947));
            kit::fill(r, {box.x,box.y,box.w,1}, kit::argb(selected ? 0xFFF399 : 0x625277));
            if (selected) {
                for (int j = 0; j < 4; ++j)
                    kit::fill(r, {box.x + 9 + j, box.y + box.h / 2 - 4 + j, 1, 8.f - 2*j}, ink);
            }
            kit::displayText(r, modeName(it), box.cx(), box.y, box.h, pix ? 6.f : 7.4f, kit::Align::Center, ink);
        }
        const auto text = hint(menu_.focus());
        const float width = std::min(W - 8, kit::textW(text, 5.f, kit::Weight::Bold) + 15);
        kit::captionBand(r, {(W-width)/2, bottom+4, width, 12});
        kit::textMid(r, text, W/2, bottom+4, 12, 5.f, L.textBright, kit::Align::Center, kit::Weight::Bold);
    } else {
        // --- the tile row: rises in one after another, the focused one lifts and glows
        if (zone_ != Zone::Row) coinItem_ = -1;  // back on the row: the same tile pops its coin again (review)
        int order = 0;
        for (Item it : kModes) {
            if (!menu_.items[it].enabled) continue;
            const float local = static_cast<float>(slide_) - static_cast<float>(order) * 3;
            ++order;
            const float s = easeOutCubic(std::clamp(local / kMenuSlideFrames, 0.0f, 1.0f));
            const bool sel = it == menu_.focus();
            const bool lit = sel && zone_ == Zone::Row;
            const float sc = anim::ease(anim::id("title.tile", static_cast<uint32_t>(it)), lit ? 1.03f : 1.0f, anim::kBouncy);  // the slight lift (was 1.08: it reached the neighbours)
            const float op = anim::fade(anim::id("title.tileop", static_cast<uint32_t>(it)), sel ? 1.0f : 0.78f);
            // Focus hops the tile like a hit ?-block: a bouncy spring overshoots up, then settles (design pass, sheet b).
            const float lift = anim::ease(anim::id("title.lift", static_cast<uint32_t>(it)), lit ? -3.0f : 0.0f, anim::kBouncy);
            const FRect base = rects_[it].moved(0, (1.0f - s) * 60 + lift);
            const FRect rc = base.scaled(sc);
            kit::Opacity o(s * op);
            drawTile(r, it, rc, lit ? 1.0f : sel ? 0.6f : 0.0f);
            if (lit) {
                focusRc = rc;
                haveFocus = true;
                // ... and a coin pops out of its top with the coin sound, once per new focus.
                if (coinItem_ != it) {
                    coinItem_ = it;
                    coinAt_ = anim::now();
                    if (slide_ >= kMenuSlideFrames) anim::cue(UiSfx::Like);
                }
                const float ct = (anim::now() - coinAt_) / 0.45f;
                if (ct < 1 && !anim::reduceMotion()) {
                    kit::Opacity co(1 - ct * ct);
                    const float cy = rc.y - 2 - 14 * std::sin(std::min(ct, 1.0f) * 1.9f);
                    const float cw = 3.2f * std::fabs(std::cos(ct * 9.0f)) + 0.8f;  // spins
                    kit::roundFill(r, {rc.cx() - cw, cy - 4, cw * 2, 8}, cw, kit::argb(0x7A4B00));
                    kit::roundFill(r, {rc.cx() - cw + 0.5f, cy - 3.5f, cw * 2 - 1, 7}, cw - 0.5f, kit::argb(0xF8C21C));
                }
            }
        }
        // The focused mode's name and one-line hint, fading between modes, on a soft dark pill so it reads over the busy stage;
        // then the page dots (the focused one wide, in the mode's area colour).
        const float capY = rowTop + rects_[menu_.focus()].h + (pix ? 9.0f : 11.0f);
        const float headH = pix ? 9.5f : 12.5f, hintSize = pix ? 4.6f : 5.2f, hintY = capY + (pix ? 10.5f : 14.0f);
        for (Item it : kModes) {
            if (!menu_.items[it].enabled) continue;
            const bool focusIt = it == menu_.focus();
            const float f = anim::fade(anim::id("title.cap", static_cast<uint32_t>(it)), focusIt ? 1.0f : 0.0f, anim::tPanel);
            // The two captions never overlap (they used to cross-fade on top of each other: "ADVENTURE" under "LEVELS"): the
            // old one fades out over the first half of the change, the new one fades in over the second (f + f' = 1), and both
            // glide DOWN with an ease-out: the new one settles into place from just above, the old one leaves downwards.
            const float vis = anim::kDecel.at(std::clamp((f - 0.5f) * 2.0f, 0.0f, 1.0f));
            if (vis < 0.02f) continue;
            const float glide = anim::reduceMotion() ? 0.0f : (1.0f - vis) * 3.0f * (focusIt ? -1.0f : 1.0f);
            kit::Opacity o(vis * std::clamp(static_cast<float>(slide_ - 10) / 10.0f, 0.0f, 1.0f));
            const char* nm = modeName(it);
            const float tw = std::max(kit::textW(nm, headH * 0.9f, kit::Weight::Heavy) * 1.2f, kit::textW(hint(it), hintSize, kit::Weight::Bold));
            const float bw = std::min(W - 8.0f, tw + 18.0f), bh = hintY + hintSize * 1.5f - (capY - 3.0f);
            kit::captionBand(r, {W / 2 - bw / 2, capY - 3.0f + glide, bw, bh});
            // The mode name: the menu header look (smooth Display weight, dark outline, soft shadow), crisp at any window size.
            kit::headline(r, nm, W / 2, capY + headH * 0.45f + glide, headH, W - 24, kit::HeadlineColours::Classic);  // the game's own letters
            // One clean line on the caption band: the band gives the contrast (an offset duplicate read as a doubled shadow; Anthony).
            kit::textMid(r, hint(it), W / 2, hintY - 1.0f + glide, hintSize * 1.5f, hintSize, L.textBright, kit::Align::Center, kit::Weight::Bold);
        }
        {
            std::vector<float> ws;
            int n = 0, active = 0;
            for (Item it : kModes) {
                if (!menu_.items[it].enabled) continue;
                if (it == menu_.focus()) active = n;
                ws.push_back(anim::ease(anim::id("title.dot", static_cast<uint32_t>(it)), it == menu_.focus() ? 9.0f : 3.0f, anim::kSnappy));
                ++n;
            }
            kit::pageDots(r, W / 2, capY + (pix ? 19.0f : 24.0f), n, active, tileColour(menu_.focus()), ws.data());
        }
    }

    // --- footer: build + update notice + workshop hint on the left, credits on the right, the Credits link in the middle
    {
        const float fs = pix ? 4.2f : 4.6f;
        constexpr kit::Argb kFoot = 0xFFE4E4E8;
        const kit::Argb ink = kit::withAlpha(kFoot, 0.82f);
        auto line = [&](const std::string& s, float x, float y, kit::Align al, kit::Argb c) {
            kit::text(r, s, x + 0.3f, y + 0.5f, fs, kit::argb(0x000000, 0x90), al);
            kit::text(r, s, x, y, fs, c, al);
        };
        // Small screens draw this text at the readable minimum (9 px, kit::glyphSize): lines 9 u apart, and the left lines stop
        // short of the Credits pill in the middle (Beta 6.5 row 168: they overlapped at 320x240).
        const float step = pix ? 9.0f : 6.0f;
        const float leftW = pix ? W / 2 - 34.0f : std::min(W * 0.5f, W - 12.0f);
        float y = H - 8.5f;
        if (!version_.empty()) {
            std::string v = version_;
            if (pix) v = v.substr(0, v.find(" (build"));  // the small screens have no room for the build hash
            line(kit::fit(v, fs, leftW), 6, y, kit::Align::Left, ink);
            y -= step;
        }
        if (!stageName_.empty()) {  // #90: the title's attract stage, "<name> by <author>", just above the build text, ellipsised
            line(kit::fit(stageName_, fs, leftW), 6, y, kit::Align::Left, ink);
            y -= step;
        }
        if (!notice_.empty()) {
            const std::string shown = notice_ + "  (" + Prompt::label(Prompt::Alt2, "U") + ")";
            line(shown, 6, y, kit::Align::Left, L.warn);
            noticeRect_ = {0, y - 1, kit::textW(shown, fs) + 12, 7.5f};
            y -= step;
        } else {
            noticeRect_ = {};
        }
        if (graphicsNotice_) {  // Ours-only: the built-in Stickman style is what you see; the button explains how to add the graphics
            const std::string msg = pix ? "No graphics pack: built-in style" : "Graphics pack not installed: playing the built-in Stickman style";
            const std::string btn = "How to add the graphics";
            const float h = 7.0f, pad = 3.0f, w1 = kit::textW(msg, fs) + pad * 2, w2 = kit::textW(btn, fs) + pad * 2;
            const kit::FRect pill{(W - (w1 + w2 + 3.0f)) / 2, 22.0f, w1 + w2 + 3.0f, h};   // top centre, under the top bar
            kit::roundFill(r, pill, h / 2, kit::argb(0x202030, 0xFF));
            kit::roundFrame(r, pill, h / 2, 0.5f, L.rim);
            kit::text(r, msg, pill.x + pad + 1.5f, pill.y + 1.6f, fs, kFoot, kit::Align::Left);
            graphicsBtn_ = {pill.x + w1 + 1.5f, pill.y + 0.75f, w2, h - 1.5f};
            const bool hov = hoverX_ >= 0 && graphicsBtn_.contains(hoverX_, hoverY_);
            kit::roundFill(r, graphicsBtn_, graphicsBtn_.h / 2, kit::argb(hov ? 0x5A98E8 : 0x3A78C8, 0xFF));
            kit::text(r, btn, graphicsBtn_.x + pad, graphicsBtn_.y + 0.9f, fs, kFoot, kit::Align::Left);
        } else {
            graphicsBtn_ = {};
        }
        // No key hints in the footer (Anthony, 2026-12-01): Stats is the player card; the workshop is a dev tool (dev builds only).
        // The Nintendo line comes only from an installed pack (Mario Core's notice; Anthony: "Mario Core gets the thing"), never
        // in the base game. neoarc's credit always shows.
        const std::string credit = pix ? "Made by neoarc" : "Original game by neoarc  -  Revival by AntonRetro";
        if (packNotice_.empty()) {
            line(credit, W - 6, H - 8.5f, kit::Align::Right, ink);
        } else {
            line(credit, W - 6, H - 8.5f - step, kit::Align::Right, ink);
            const float maxW = W / 2 - 40.0f;  // stops short of the Credits pill
            std::string t = packNotice_;
            if (kit::textW(t, fs) > maxW) {  // its first sentence (review: ja / zh end one with "。", not ". ")
                const size_t dot = t.find(". "), ideo = t.find("\xE3\x80\x82");
                if (ideo != std::string::npos && ideo + 3 < t.size() && (dot == std::string::npos || ideo < dot)) t = t.substr(0, ideo + 3);
                else if (dot != std::string::npos) t = t.substr(0, dot + 1);
            }
            line(kit::fit(t, fs, maxW), W - 6, H - 8.5f, kit::Align::Right, ink);
        }
        if (!pressStart_ && leave_ >= kLeaveFrames) {
            const bool hov = hoverX_ >= 0 && footRect_.contains(hoverX_, hoverY_);
            const bool foc = zone_ == Zone::Foot;
            kit::roundFill(r, footRect_, footRect_.h / 2, kit::withAlpha(foc || hov ? L.hover : L.window, foc || hov ? 0.95f : 0.6f));
            kit::roundFrame(r, footRect_, footRect_.h / 2, 0.5f, L.rim);
            kit::textMid(r, "Credits", footRect_.cx(), footRect_.y, footRect_.h, pix ? 4.4f : 4.6f, foc || hov ? L.textBright : L.textSoft,
                         kit::Align::Center, kit::Weight::Bold);
            if (foc) { focusRc = footRect_; haveFocus = true; }
        }
    }

    // --- tooltips for the top bar (focus or hover), the gliding focus rim, toasts
    if (!pressStart_ && leave_ >= kLeaveFrames) {
        for (int t = 0; t < kTopCount; ++t) {
            const bool hov = hoverX_ >= 0 && topRects_[t].contains(hoverX_, hoverY_);
            const bool show = (zone_ == Zone::Top && top_ == t) || hov;
            std::string tip;
            if (t == kTopProfile) tip = profileName_.empty() ? "Check your stats" : "Check your stats - " + profileName_;
            else if (t == kTopHelp) tip = "Help: controls, how to play, the editor";
            else if (t == kTopOptions) tip = "Options: window, sound, controls, accessibility";
            else if (t == kTopPacks) tip = "Packs: install styles, costumes, music and stages";
            else if (t == kTopGallery) tip = PadPrompts::active ? "Screenshots: the pictures you took" : "Screenshots: the pictures F12 took";
            else if (t == kTopShop) tip = "Shop: spend your coins on extras";
            else if (t == kTopMusic) tip = "Music: listen to every track";
            else if (t == kTopMail) tip = unreadMail_ > 0 ? "Mail - " + std::to_string(unreadMail_) + " unread" : "Mail";
            else if (t == kTopMessages || t == kTopFriends) tip = std::string(topName(t)) + " (needs the online service)";
            else if (topWorks(t)) tip = "Exit: close the game";
            else tip = std::string(topName(t)) + " (coming soon)";
            kit::tooltip(r, anim::id("title.tip", static_cast<uint32_t>(t)), topRects_[t], tip, false, show);
        }
    }
    if (haveFocus && !pressStart_ && leave_ >= kLeaveFrames) {
        rim_.to(focusRc.inset(-0.5f), !rim_.shown());
        // One grey wash in the focused control's shape: the chip and the icons are round, the tiles are cards (no
        // brackets, no glow; Anthony).
        // The mode tiles show focus by themselves (they brighten, lift 1.03 and pop a coin): no wash over their art.
        if (zone_ != Zone::Row) rim_.draw(r, kit::pressR(focusRc), false);
    } else {
        rim_.hide();
    }
    toasts_.update(anim::lastDt());
    toasts_.draw(r, W - 8, H - 28);

    // The press flash (ours): a short white flash over the whole canvas.
    if (!pressStart_ && leave_ < kLeaveFrames) {
        const float a = 0.44f * static_cast<float>(kLeaveFrames - leave_) / kLeaveFrames;
        if (a > 0) kit::fill(r, {0, 0, W, H}, kit::argb(0xFFFFFF, static_cast<uint8_t>(a * 255)));
    }
    (void)slideT;
    if (tour_ >= 0 && !pressStart_) drawTour(r);
    kit::end(r);
}

// ---------------------------------------------------------------- the menu tour (Beta 7)

namespace {
struct TourStep {
    int mode = -1, top = -1;  // what it points at (a mode tile, a top-bar icon), both -1 = nothing (a centred card)
    const char* title;
    const char* text;
};
constexpr TourStep kTour[] = {
    {-1, -1, "Welcome to Multiverse Revival!", "Choose Get themes for optional styles or Next for a quick tour. Press Back to skip."},
    {TitleScreen::kStageSelect, -1, "Levels", "Play your own levels, the game's levels and levels from other players online."},
    {TitleScreen::kStagePack, -1, "Stage Pack", "Play stages one after another as a pack. Find a stage pack downloads more from the server."},
    {TitleScreen::kChallenge, -1, "Challenge", "Clear random stages under special rules."},
    {TitleScreen::kEditor, -1, "Editor", "Build your own levels, play-test them and share them online."},
    {TitleScreen::kNewGame, -1, "Multiplayer", "Play together on this device or use a private room with friends on supported builds."},
    {-1, TitleScreen::kTopShop, "Shop", "Spend the coins you collect on extras, like a name change. Costumes are free in Packs."},
    {-1, TitleScreen::kTopHelp, "Help", "Controls, how to play and the editor. You can watch this tour again from Help."},
    {-1, TitleScreen::kTopPacks, "Get themes", "In Styles, choose a style and select Install. Your first Mario style includes Mario Core for shared sounds, music and fonts. You can also play now and return to Packs later."},
};
}  // namespace

int TitleScreen::tourSteps() { return static_cast<int>(std::size(kTour)); }

void TitleScreen::startTour() {
    pressStart_ = false;
    leave_ = kLeaveFrames;
    tour_ = 0;
    tourNext_ = tourSkip_ = false;
    tourOnSkip_ = false;  // review: a new tour opens on Next, never on the Skip left from the last one
}

void TitleScreen::drawTour(SDL_Renderer* r) const {
    const kit::Canvas cv = kit::canvas();
    const kit::Look& L = kit::look();
    const float W = cv.w, H = cv.h;
    const TourStep& st = kTour[std::clamp(tour_, 0, tourSteps() - 1)];
    FRect target{};
    if (st.mode >= 0) target = rects_[st.mode];
    if (st.top >= 0) target = topRects_[st.top];
    const bool has = target.w > 0;
    // The spotlight: the screen dims except round the target, which gets an accent ring.
    const kit::Argb dim = kit::argb(0x000000, 150);
    if (has) {
        const FRect t = target.inset(-3);
        kit::fill(r, {0, 0, W, t.y}, dim);
        kit::fill(r, {0, t.b(), W, H - t.b()}, dim);
        kit::fill(r, {0, t.y, t.x, t.h}, dim);
        kit::fill(r, {t.r(), t.y, W - t.r(), t.h}, dim);
        kit::roundFrame(r, t, st.top >= 0 ? t.h / 2 : kit::rCard + 2, 1.2f, L.accent);
    } else {
        kit::fill(r, {0, 0, W, H}, dim);
    }
    // The caption card: under the target (above it when there is no room), else centred.
    const float cw = std::min(220.0f, W - 16), pad = 8;
    const float tsz = 7.0f, bsz = 14.0f / 3;
    std::vector<std::string> lines;
    {
        std::string line, word;
        const std::string s = st.text;
        for (size_t i = 0; i <= s.size(); ++i) {
            if (i == s.size() || s[i] == ' ') {
                const std::string trial = line.empty() ? word : line + " " + word;
                if (!line.empty() && kit::textW(trial, bsz) > cw - 2 * pad) { lines.push_back(line); line = word; }
                else line = trial;
                word.clear();
            } else {
                word.push_back(s[i]);
            }
        }
        if (!line.empty()) lines.push_back(line);
    }
    const float bh = 15, ch = pad + kit::lineH(tsz) + 3 + kit::lineH(bsz) * static_cast<float>(lines.size()) + 6 + bh + pad;
    float cx = has ? std::clamp(target.cx() - cw / 2, 8.0f, W - 8 - cw) : (W - cw) / 2;
    float cy = has ? target.b() + 8 : (H - ch) / 2;
    if (has && cy + ch > H - 6) cy = target.y - 8 - ch;
    cy = std::clamp(cy, 6.0f, H - 6 - ch);
    const FRect card{std::round(cx), std::round(cy), cw, ch};
    kit::window(r, card);
    float y = card.y + pad;
    kit::text(r, st.title, card.x + pad, y, tsz, L.text, kit::Align::Left, kit::Weight::Heavy);
    const std::string count = std::to_string(tour_ + 1) + " / " + std::to_string(tourSteps());
    kit::text(r, count, card.r() - pad, y + 1, 13.0f / 3, L.textDim, kit::Align::Right, kit::Weight::Bold);
    y += kit::lineH(tsz) + 3;
    for (const std::string& l : lines) {
        kit::text(r, l, card.x + pad, y, bsz, L.textSoft);
        y += kit::lineH(bsz);
    }
    const bool last = tour_ + 1 >= tourSteps();
    const char* nextLabel = last ? "Let's play!" : "Next";
    const char* secondaryLabel = (tour_ == 0 || last) ? "Get themes" : "Skip";
    const float nw = kit::textW(nextLabel, bsz, kit::Weight::Bold) + 24, sw = kit::textW(secondaryLabel, bsz, kit::Weight::Bold) + 16;
    tourNextRect_ = {card.r() - pad - nw, card.b() - pad - bh, nw, bh};
    tourSkipRect_ = FRect{tourNextRect_.x - 5 - sw, tourNextRect_.y, sw, bh};
    const bool overNext = tourNextRect_.contains(hoverX_, hoverY_), overSkip = tourSkipRect_.contains(hoverX_, hoverY_);
    kit::button(r, anim::id("tour.next"), tourNextRect_, nextLabel, !tourOnSkip_, {overNext, false, !tourOnSkip_, false}, kit::Icon::Right);
    kit::button(r, anim::id("tour.skip"), tourSkipRect_, secondaryLabel, tourOnSkip_, {overSkip, false, tourOnSkip_, false});
}

}  // namespace mvr
