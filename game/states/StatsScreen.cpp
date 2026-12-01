#include "game/states/StatsScreen.h"
#include "engine/platform/GamePad.h"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <string>
#include "engine/platform/Screen.h"
#include "engine/platform/Vfs.h"
#include "engine/ui/BitmapFont.h"
#include "engine/render/TextureCache.h"
#include "engine/ui/UiKit.h"
#include "game/profile/Profile.h"
#include "game/profile/Stats.h"

namespace mvr {

namespace {
using kit::FRect;
using kit::Icon;
using stats::Counter;

constexpr int kCols = 5, kTall = 5;  // the first five cards are the tall row
constexpr float kM = 16, kGap = 6;
constexpr float kSmall = 13.0f / 3, kBody = 14.0f / 3;

// Card order (the mockup): doors, stomps, deaths, fireballs, coins / cleared, Yoshi, liked, comments, made.
constexpr Counter kOrder[10] = {stats::Doors,        stats::Stomps,    stats::Deaths,     stats::Fireballs,   stats::Coins,
                                stats::StagesCleared, stats::YoshiRides, stats::StagesLiked, stats::Comments, stats::StagesMade};

// Icons come from the kit's glyph set only (D16 swaps the set to Phosphor; no new drawings here).
Icon iconFor(Counter c) {
    switch (c) {
        case stats::Doors: return Icon::Door;
        case stats::Stomps: return Icon::Stomp;
        case stats::Deaths: return Icon::Skull;
        case stats::Fireballs: return Icon::Fire;
        case stats::Coins: return Icon::Coin;
        case stats::StagesCleared: return Icon::Goal;
        case stats::YoshiRides: return Icon::Egg;
        case stats::StagesLiked: return Icon::Heart;
        case stats::Comments: return Icon::Comment;
        case stats::StagesMade: return Icon::Build;
        default: return Icon::None;
    }
}

// What each number counts (ours): shown in the details view so the player knows where it comes from.
const char* describe(Counter c) {
    switch (c) {
        case stats::Doors: return "Every time you walk through a door and arrive on the other side, in any stage.";
        case stats::Stomps: return "Enemies you land on from above and defeat.";
        case stats::Deaths: return "Every life you lose: enemies, pits, lava and the clock.";
        case stats::Fireballs: return "Fireballs you shoot as Fire Mario.";
        case stats::Coins: return "Every coin you pick up, big coins included, counted one by one.";
        case stats::StagesCleared: return "Each time you touch the goal pole and finish a stage.";
        case stats::YoshiRides: return "Each time you hop onto a Yoshi.";
        case stats::StagesLiked: return "Stages you gave a Like in the Levels hub. A repeat Like does not count twice.";
        case stats::Comments: return "Comments you left on stages. Counted once the online comment box is in the game.";
        case stats::StagesMade: return "Stages you saved for the first time in the editor.";
        default: return "";
    }
}

std::string withCommas(uint64_t v) {
    std::string s = std::to_string(v), out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (i && (s.size() - i) % 3 == 0) out.push_back(',');
        out.push_back(s[i]);
    }
    return out;
}

SpriteSheet tryLoad(const std::string& dir, const std::string& name) {
    try {
        return loadSprite(dir, name);
    } catch (...) {
        return {};
    }
}

// The painted 16 x 16 icon inside a circle: a background disc, the pixels whose centre is inside the disc, a ring.
void circleAvatar(SDL_Renderer* r, const pixelart::Bitmap& b, uint32_t bg, float cx, float cy, float rad, kit::Argb ring) {
    const kit::Look& L = kit::look();
    kit::circle(r, cx, cy, rad + 1.6f, ring);
    kit::circle(r, cx, cy, rad + 0.6f, kit::argb(0xFFFFFF));
    kit::circle(r, cx, cy, rad, bg ? bg : L.panelAlt);
    if (b.w == 0) return;
    const float cell = rad * 2 / std::max(b.w, b.h) * 0.94f;
    const float ox = cx - cell * b.w / 2, oy = cy - cell * b.h / 2;
    for (int py = 0; py < b.h; ++py)
        for (int px = 0; px < b.w; ++px) {
            const pixelart::Colour c = b.get(px, py);
            if (pixelart::channel(c, 3) == 0) continue;
            const float mx = ox + (px + 0.5f) * cell - cx, my = oy + (py + 0.5f) * cell - cy;
            if (mx * mx + my * my > rad * rad) continue;
            const uint32_t rgb = (pixelart::channel(c, 0) << 16) | (pixelart::channel(c, 1) << 8) | pixelart::channel(c, 2);
            kit::fill(r, {ox + px * cell, oy + py * cell, cell + 0.02f, cell + 0.02f}, kit::argb(rgb));
        }
}

bool blank(const pixelart::Bitmap& b) {
    for (int y = 0; y < b.h; ++y)
        for (int x = 0; x < b.w; ++x)
            if (pixelart::channel(b.get(x, y), 3) != 0) return false;
    return true;
}
// Short card titles for the small screens (3DS bottom screen, phones): the full ones do not fit in a 57 u card.
const char* shortTitle(Counter c) {
    switch (c) {
        case stats::Doors: return "Doors";
        case stats::Stomps: return "Stomps";
        case stats::Deaths: return "Deaths";
        case stats::Fireballs: return "Fireballs";
        case stats::Coins: return "Coins";
        case stats::StagesCleared: return "Cleared";
        case stats::YoshiRides: return "Yoshi";
        case stats::StagesLiked: return "Liked";
        case stats::Comments: return "Comments";
        case stats::StagesMade: return "Made";
        default: return "";
    }
}

// Card art files (data/ours/Profile/), in card order. The five top ones are cut from neoarc's profile screen, the bottom
// five are his sketch cards: stages cleared = the running Mario sketch, Yoshi rides = the Yoshi sketch, stages liked = the
// thumbs-up, comments = the talking person, stages made = the sign (editor board).
const char* kArtFile[10] = {"stat_top_1_door",       "stat_top_2_stomp",    "stat_top_3_death",         "stat_top_4_fire",
                            "stat_top_5_coins",      "stat_bottom_1",       "stat_bottom_2",            "stat_bottom_3_thumbs_up",
                            "stat_bottom_4_speech", "stat_bottom_5"};
// neoarc's card: 338 x 450 art pixels, a 77 px number band over 373 px of picture (the bottom sketches are 338 x 188).
constexpr float kArtW = 338, kArtH = 373, kBandH = 77, kCardW = 338, kCardH = 450;
constexpr float kAspect = kCardW / kCardH;
constexpr float kMinCardW = 60;  // narrower than this and the grid becomes one swipeable row
}  // namespace

void StatsScreen::load(const std::string& spriteDir) {
    flags_ = tryLoad(spriteDir, "WorldFlag");
    items_ = tryLoad(spriteDir, "Item");
}

void StatsScreen::loadArt(SDL_Renderer* r) {
    if (artTried_) return;
    artTried_ = true;
    for (int i = 0; i < 10; ++i)
        for (const std::string& d : artDirs_) {
            const std::string p = d + "/Profile/" + kArtFile[i] + ".png";
            if (!vfs::exists(p)) continue;
            art_[i] = vfs::loadTexture(r, p);
            if (art_[i]) {
                if (SDL_Surface* s = vfs::loadSurface(p)) {  // the average colour, for the number band and the sketch cards' fill
                    SDL_Surface* c = SDL_ConvertSurfaceFormat(s, SDL_PIXELFORMAT_ARGB8888, 0);
                    if (c) {
                        const int rows = i < 5 ? std::max(1, c->h / 30) : c->h;
                        unsigned long long rr = 0, gg = 0, bb = 0, n = 0;
                        for (int y = 0; y < rows; ++y)
                            for (int x = 0; x < c->w; ++x) {
                                const uint32_t px = static_cast<const uint32_t*>(c->pixels)[y * (c->pitch / 4) + x];
                                rr += (px >> 16) & 0xFF; gg += (px >> 8) & 0xFF; bb += px & 0xFF; ++n;
                            }
                        if (n) artCol_[i] = 0xFF000000u | static_cast<uint32_t>(rr / n) << 16 | static_cast<uint32_t>(gg / n) << 8 | static_cast<uint32_t>(bb / n);
                        if (c->w > 0 && c->h > 0 && static_cast<float>(c->w) / static_cast<float>(c->h) > 0.85f) {
                            const int br = std::max(1, c->h / 25);
                            for (int sg = 0; sg < 8; ++sg) {
                                unsigned long long r2 = 0, g2 = 0, b2 = 0, n2 = 0;
                                for (int y = 0; y < br; ++y)
                                    for (int x = sg * c->w / 8; x < (sg + 1) * c->w / 8; ++x) {
                                        const uint32_t px = static_cast<const uint32_t*>(c->pixels)[y * (c->pitch / 4) + x];
                                        r2 += (px >> 16) & 0xFF; g2 += (px >> 8) & 0xFF; b2 += px & 0xFF; ++n2;
                                    }
                                if (n2) bandCol_[i][sg] = 0xFF000000u | static_cast<uint32_t>(r2 / n2) << 16 | static_cast<uint32_t>(g2 / n2) << 8 | static_cast<uint32_t>(b2 / n2);
                            }
                            bandArt_[i] = true;
                        }
                        SDL_FreeSurface(c);
                    }
                    SDL_FreeSurface(s);
                }
                SDL_SetTextureScaleMode(art_[i], SDL_ScaleModeLinear);  // the art is a downscaled screenshot: smooth it
                break;
            }
        }
}

void StatsScreen::open() {
    active_ = true;
    details_ = false;
    down_ = dragging_ = false;
    sel_ = 0;
    hover_ = -1;
    scroll_ = velX_ = 0;
    sx_.snap(0);
    openedAt_ = anim::now();
    rim_.hide();
    anim::cue(UiSfx::Pop);
}

void StatsScreen::close() {
    active_ = false;
    details_ = false;
}

void StatsScreen::move(int dx, int dy) {
    int n = sel_;
    if (rowMode_) n = std::clamp(sel_ + dx, 0, 9);
    else {
        int col = sel_ % kCols, row = sel_ / kCols;
        col = std::clamp(col + dx, 0, kCols - 1);
        row = std::clamp(row + dy, 0, 1);
        n = row * kCols + col;
    }
    if (n != sel_) {
        sel_ = n;
        anim::cue(UiSfx::Move);
    }
}

void StatsScreen::openDetails() {
    details_ = true;
    anim::cue(UiSfx::Ok);
}

bool StatsScreen::key(SDL_Keycode k) {
    if (details_) {
        switch (k) {
            case SDLK_ESCAPE: case SDLK_BACKSPACE: case SDLK_RETURN: case SDLK_SPACE: case SDLK_KP_ENTER:
                details_ = false;
                anim::cue(UiSfx::Back);
                break;
            case SDLK_LEFT: details_ = false; move(-1, 0); break;
            case SDLK_RIGHT: details_ = false; move(1, 0); break;
            default: break;
        }
        return false;
    }
    switch (k) {
        case SDLK_LEFT: move(-1, 0); break;
        case SDLK_RIGHT: move(1, 0); break;
        case SDLK_UP: move(0, -1); break;
        case SDLK_DOWN: move(0, 1); break;
        case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_SPACE: openDetails(); break;
        case SDLK_ESCAPE: case SDLK_BACKSPACE: case SDLK_F8:
            anim::cue(UiSfx::Back);
            close();
            return true;
        default: break;
    }
    return false;
}

void StatsScreen::wheel(int dy) {
    if (!rowMode_) return;
    move(-dy, 0);  // one card per notch, the row snaps
}

// Pointer / touch. A press on a card is a tap only when released without dragging; dragging scrolls the one-row layout
// (snapping to a card on release, a flick goes one card further); holding still for 0.45 s opens the details (D18).
void StatsScreen::pointer(int uiX, int uiY, bool down, bool up) {
    const float k = static_cast<float>(screenLayout().uiScale) / kit::scaleFor(screenLayout().outH);
    px_ = uiX * k;
    py_ = uiY * k;
    hover_ = -1;
    for (int i = 0; i < 10; ++i)
        if (cards_[i].w > 0 && cards_[i].contains(px_, py_)) hover_ = i;
    if (down) {
        down_ = true;
        dragging_ = longFired_ = false;
        downAt_ = anim::now();
        downX_ = lastPx_ = px_;
        scrollAtDown_ = scroll_;
        velX_ = 0;
        tapped_ = hover_;
        if (details_) {  // any press leaves the details
            details_ = false;
            tapped_ = -1;
            longFired_ = true;
            anim::cue(UiSfx::Back);
        }
        return;
    }
    if (down_ && !up) {  // moving with the button / finger held
        if (rowMode_ && (dragging_ || std::fabs(px_ - downX_) > 4)) {
            dragging_ = true;
            scroll_ = std::clamp(scrollAtDown_ - (px_ - downX_), 0.0f, maxScroll_);
            sx_.snap(scroll_);
            velX_ = -(px_ - lastPx_) / std::max(anim::lastDt(), 0.001f);
            lastPx_ = px_;
        }
        return;
    }
    if (!up) return;
    const bool wasDown = down_;
    down_ = false;
    if (wasDown && dragging_) {  // snap to the card nearest the middle; a flick goes one further
        dragging_ = false;
        int n = static_cast<int>(std::lround((scroll_ + cardStep_ * 0.0f) / std::max(cardStep_, 1.0f)));
        if (velX_ > 250) n = static_cast<int>(std::floor(scroll_ / cardStep_)) + 1;
        else if (velX_ < -250) n = static_cast<int>(std::ceil(scroll_ / cardStep_)) - 1;
        // `n` is the leftmost card; select the one at the middle of the view after the snap.
        sel_ = std::clamp(n + static_cast<int>(std::floor(viewCards_ / 2.0f)), 0, 9);
        anim::cue(UiSfx::Tick);
        return;
    }
    if (!wasDown || longFired_) return;
    if (back_.w > 0 && back_.contains(px_, py_)) {
        anim::cue(UiSfx::Back);
        close();
        return;
    }
    if (tapped_ >= 0 && tapped_ == hover_) {
        if (tapped_ == sel_) openDetails();
        else {
            sel_ = tapped_;
            anim::cue(UiSfx::Move);
        }
    }
}

void StatsScreen::drawHeader(SDL_Renderer* r, const UiSkin& skin, FRect head, bool big) {
    const kit::Look& L = kit::look();
    const profile::Profile& pr = profile::current();
    const bool pixel = kit::canvas().pixel;
    kit::panel(r, head);
    const pixelart::Bitmap& face = blank(pr.avatar) && fallback_.w > 0 ? fallback_ : pr.avatar;
    const float rad = big ? 38.0f : std::min(14.0f, head.h / 2 - 3);
    const float cx = head.x + rad + (big ? 14.0f : 8.0f);
    circleAvatar(r, face, profile::avatarBgArgb(pr.avatarBg), cx, head.cy(), rad, L.accent);
    const float tx = cx + rad + (big ? 14.0f : 8.0f);
    const float nameSize = big ? 15.0f : 8.0f;
    const float nameH = nameSize * 1.5f;
    const float top = big ? head.cy() - 26.0f : head.cy() - nameH / 2 - 4;
    const std::string nm = kit::fit(pr.name, nameSize, head.r() - tx - (big ? 10.0f : kit::canvas().w < 200 ? 6.0f : 70.0f), kit::Weight::Heavy);
    kit::textMid(r, nm, tx, top, nameH, nameSize, L.text, kit::Align::Left, kit::Weight::Heavy);
    const float fx = tx + kit::textW(nm, nameSize, kit::Weight::Heavy) + 5;
    const float fy = top + (nameH - 11) / 2;
    if (pr.flag >= 0 && pr.flag < static_cast<int>(flags_.frames.size())) {
        if (SDL_Texture* tex = skin.textures().get(flags_.image)) {
            const SpriteFrame& f = flags_.frames[static_cast<size_t>(pr.flag)];
            const SDL_Rect src{f.x, f.y, f.w, f.h};
            const SDL_FRect dst{fx, fy, static_cast<float>(f.w), static_cast<float>(f.h)};
            SDL_RenderCopyF(r, tex, &src, &dst);
            kit::roundFrame(r, {dst.x, dst.y, dst.w, dst.h}, 0.5f, 0.5f, kit::argb(0x000000, 90));
        }
    }
    const bool narrow = kit::canvas().w < 200 && !big;  // a phone held upright: two short lines, no flag / subtitle room
    if (!narrow) kit::textMid(r, "Local profile", tx, top + nameH, 9, kSmall, L.textDim);
    const std::string coins = withCommas(stats::get(stats::Coins));
    if (big) {
        const FRect box{tx, top + nameH + 16, std::min(head.r() - tx - 10, 96.0f), 20};
        kit::roundFill(r, box, kit::rCard, kit::withAlpha(L.bg, 0.6f));
        kit::roundFrame(r, box, kit::rCard, 0.4f, L.rim);
        kit::icon(r, Icon::Coin, box.x + 9, box.cy(), 8, L.accent);
        kit::textMid(r, coins, box.x + 17, box.y, box.h, 9, L.text, kit::Align::Left, kit::Weight::Heavy);
    } else {
        const float bw = std::max(46.0f, kit::textW(coins, 8, kit::Weight::Heavy) + (pixel ? 20.0f : 30.0f));
        const FRect box = narrow ? FRect{tx, head.cy() + 1, head.r() - tx - 5, head.h / 2 - 4} : FRect{head.r() - bw - 6, head.y + 4, bw, head.h - 8};
        kit::roundFill(r, box, kit::rCard, kit::withAlpha(L.bg, 0.6f));
        kit::roundFrame(r, box, kit::rCard, 0.4f, L.rim);
        kit::icon(r, Icon::Coin, box.x + 8, box.cy(), 7, L.accent);
        if (!pixel) kit::text(r, "COINS", box.x + 15, box.y + 1.5f, 3.4f, L.textDim, kit::Align::Left, kit::Weight::Bold);
        kit::textMid(r, coins, box.x + 15, pixel ? box.y : box.y + 5.0f, pixel ? box.h : 11.0f, 8, L.text, kit::Align::Left,
                     kit::Weight::Heavy);
    }
}

// One card: neoarc's shape (number band over the picture). `base` is the resting rect (kAspect wide : tall).
void StatsScreen::drawCard(SDL_Renderer* r, const UiSkin& skin, int i, FRect base, float t, bool interactive) {
    const kit::Look& L = kit::look();
    const Counter c = kOrder[i];
    if (interactive) cards_[i] = base;
    const float reduce = anim::reduceMotion() ? 1.0f : 0.0f;
    const float delay = anim::stagger(i, 0.04f, 10);
    const bool shown = !interactive || t >= 0.12f + delay || reduce > 0;
    const float pop = anim::ease(anim::id("stats.pop", static_cast<uint32_t>(i) + 1), shown ? 1.0f : 0.7f, anim::kBouncy);
    const float alpha = anim::fade(anim::id("stats.popa", static_cast<uint32_t>(i) + 1), shown ? 1.0f : 0.0f, 0.14f);
    if (alpha < 0.01f) return;
    const bool isSel = i == sel_;
    const float lift = anim::ease(anim::id("stats.lift", static_cast<uint32_t>(i) + 1), isSel && interactive ? -base.h * 0.025f : 0.0f, anim::kSnappy);
    const FRect cd = base.moved(0, lift).scaled(interactive ? pop : 1.0f);
    kit::Opacity op(alpha);

    const float p = reduce > 0 || !interactive ? 1.0f : std::clamp((t - 0.2f - delay) / 0.7f, 0.0f, 1.0f);
    const uint64_t value = static_cast<uint64_t>(std::llround(static_cast<double>(stats::get(c)) * anim::kOut.at(p)));

    kit::shadow(r, cd, kit::rCard, isSel ? 3 : 2);
    kit::roundFill(r, cd, kit::rCard, kit::argb(0x111114));
    const FRect face = cd.inset(0.6f);
    const float band = face.h * (kBandH / kCardH);
    const FRect artR{face.x, face.y + band, face.w, face.h - band};
    SDL_Texture* tex = art_[i];
    int tw = 0, th = 0;
    if (tex) SDL_QueryTexture(tex, nullptr, nullptr, &tw, &th);
    if (tex) {
        // The picture under the band; the band is its own top row stretched up, so the number sits on the art's colour.
        if (bandArt_[i]) {
            // A cut card (the picture starts below the number): the number bar is ONE smooth colour taken from the picture's top
            // rows, a little darker at the top, and the picture's top edge fades into it, so there is no seam and no stripes.
            unsigned rs = 0, gs = 0, bs = 0;
            for (int sg = 0; sg < 8; ++sg) { rs += (bandCol_[i][sg] >> 16) & 0xFF; gs += (bandCol_[i][sg] >> 8) & 0xFF; bs += bandCol_[i][sg] & 0xFF; }
            const kit::Argb col = 0xFF000000u | (rs / 8) << 16 | (gs / 8) << 8 | (bs / 8);
            kit::roundGradient(r, {face.x, face.y, face.w, band + 1.0f}, 0, kit::mix(col, kit::argb(0x000000), 0.38f), col);
            const SDL_FRect d1{artR.x, artR.y, artR.w, artR.h};
            SDL_RenderCopyF(r, tex, nullptr, &d1);
            // The picture's top edge dissolves into the bar (a gradient from the bar colour to clear), over a soft shadow line.
            const float fh = std::min(artR.h * 0.22f, 16.0f);
            kit::roundGradient(r, {artR.x, artR.y - 0.1f, artR.w, fh}, 0, (col & 0x00FFFFFFu) | 0xF2000000u, col & 0x00FFFFFFu);
        } else {
            // Art made at the card's own shape (338 x 450): the picture fills the whole card, the number goes straight onto it.
            SDL_Rect src{0, 0, tw, th};
            const float artAspect = static_cast<float>(tw) / static_cast<float>(th);
            if (artAspect > kAspect) {
                src.w = static_cast<int>(std::lround(th * kAspect));
                src.x = (tw - src.w) / 2;
            } else if (artAspect < kAspect) {
                src.h = static_cast<int>(std::lround(tw / kAspect));
                src.y = th - src.h;
            }
            const SDL_FRect d1{face.x, face.y, face.w, face.h};
            SDL_RenderCopyF(r, tex, &src, &d1);
        }
    } else if (tex) {
        // neoarc's sketch cards: the line drawing on a dark card, at its native shape, in the middle of the picture area.
        kit::roundFill(r, face, 0.6f, artCol_[i] ? artCol_[i] : kit::argb(0x28292C));
        const float h = artR.w * static_cast<float>(th) / static_cast<float>(tw);
        const SDL_FRect d{artR.x, artR.y + (artR.h - h) / 2, artR.w, h};
        SDL_RenderCopyF(r, tex, nullptr, &d);
    } else {
        // No art file (a pack without data/ours/Profile): the kit gradient and glyph.
        const kit::Argb tint = kit::mix(L.accent, kit::argb(0x000000), 0.4f);
        kit::roundGradient(r, face, 0.8f, kit::mix(tint, kit::argb(0xFFFFFF), 0.12f), kit::mix(tint, kit::argb(0x000000), 0.6f));
        kit::icon(r, iconFor(c), artR.cx(), artR.cy(), std::min(artR.w, artR.h) * 0.4f, kit::withAlpha(L.textBright, 0.9f));
    }
    // The number, big white pixel digits over the band like neoarc's (the game's own bitmap font, whole-number scale).
    if (alpha > 0.95f) {
        const std::string num = std::to_string(value);
        const int cell = BitmapFont::kCell;
        const float usableW = face.w - 6;
        const int k = std::clamp(static_cast<int>(usableW / (static_cast<float>(cell) * std::max<size_t>(num.size(), 4))), 1, 3);
        {  // a soft shadow behind the digits, so they read on any picture
            const float tw2 = static_cast<float>(num.size() * static_cast<size_t>(cell) * static_cast<size_t>(k)), th2 = static_cast<float>(cell * k);
            kit::soft(r, {face.r() - 3 - tw2 - 3, face.y + (band - th2) / 2 - 2, tw2 + 6, th2 + 4}, 2.5f, 5.0f, kit::argb(0x000000, 150));
        }
        float sx = 1, sy = 1;
        SDL_RenderGetScale(r, &sx, &sy);
        SDL_RenderSetScale(r, sx * k, sy * k);
        const int tx = static_cast<int>(std::lround((face.r() - 3) / k));
        const int ty = static_cast<int>(std::lround((face.y + (band - static_cast<float>(cell) * k) / 2) / k));
        skin.text(r, num, tx, ty, UiColor::Text, BitmapFont::Align::Right, BitmapFont::Style::Outline);
        SDL_RenderSetScale(r, sx, sy);
    }
    // Every card shows its name over the lower edge, so the stats read without hovering (the focused card lifts as before).
    const float lbl = anim::fade(anim::id("stats.lbl", static_cast<uint32_t>(i) + 1), 1.0f, 0.14f);
    if (lbl > 0.01f) {
        kit::Opacity lo(lbl);
        const float sh = std::max(11.0f, face.h * 0.1f);
        const FRect strip{face.x, face.b() - sh, face.w, sh};
        kit::roundGradient(r, strip, 0.6f, kit::argb(0x000000, 0), kit::argb(0x000000, 225));
        const char* title = face.w < 66 ? shortTitle(c) : stats::title(c);
        kit::textMid(r, kit::fit(title, kSmall, face.w - 6, kit::Weight::Bold), face.x + 3, strip.y + sh * 0.35f, sh * 0.65f, kSmall,
                     kit::argb(0xFFFFFF), kit::Align::Left, kit::Weight::Bold);
    }
    if (isSel && interactive) rim_.to(cd);
}

// The cards in `area`: two rows of five equal cards, centred, when they fit at a readable size; otherwise one horizontal
// row at the full height of the area that you swipe left / right (snap per card, edge fades, page dots).
void StatsScreen::drawCards(SDL_Renderer* r, const UiSkin& skin, FRect area, float t, bool forceRow) {
    const kit::Look& L = kit::look();
    const float gap = 6;
    const float cwW = (area.w - 4 * gap) / kCols, cwH = ((area.h - gap) / 2) * kAspect;
    const float cw = std::min(cwW, cwH);
    rowMode_ = forceRow || cw < kMinCardW;
    for (FRect& c : cards_) c = {};
    if (!rowMode_) {
        const float ch = cw / kAspect;
        const float gw = 5 * cw + 4 * gap, gh = 2 * ch + gap;
        const float x0 = area.x + (area.w - gw) / 2, y0 = area.y + (area.h - gh) / 2;
        for (int i = 0; i < 10; ++i) drawCard(r, skin, i, {x0 + (i % kCols) * (cw + gap), y0 + (i / kCols) * (ch + gap), cw, ch}, t, true);
        rim_.draw(r, kit::rCard + 1, false);
        return;
    }
    // One row: the cards keep their full size (the height of the area less the dots), the row moves.
    const float dotsH = 9;
    // The cards keep their shape: as tall as the area allows, but never wider than the view (a phone upright is ~111 u wide).
    const float ch = std::max(40.0f, std::min(area.h - dotsH - 4, (area.w - 10) / kAspect)), rw = ch * kAspect;
    cardStep_ = rw + gap;
    viewCards_ = area.w / cardStep_;
    const float content = 10 * rw + 9 * gap;
    maxScroll_ = std::max(0.0f, content - area.w);
    const float dt = anim::lastDt();
    // The target keeps the selected card in the middle (clamped); dragging moves the row directly.
    if (!down_) {
        const float target = std::clamp(sel_ * cardStep_ - (area.w - rw) / 2, 0.0f, maxScroll_);
        sx_.s = anim::kGentle;
        sx_.set(target);
        sx_.step(dt);
        scroll_ = sx_.value;
    } else if (!dragging_) {
        sx_.snap(scroll_);
    }
    const float x0 = area.x - scroll_ + (content < area.w ? (area.w - content) / 2 : 0);
    const SDL_Rect clip{static_cast<int>(std::floor(area.x)), 0, static_cast<int>(std::ceil(area.w)), static_cast<int>(kit::canvas().h) + 1};
    SDL_Rect old{};
    const bool had = SDL_RenderIsClipEnabled(r) == SDL_TRUE;
    if (had) SDL_RenderGetClipRect(r, &old);
    SDL_RenderSetClipRect(r, &clip);  // SDL scales the clip rect by the render scale
    for (int i = 0; i < 10; ++i) {
        const FRect b{x0 + i * cardStep_, area.y + 3, rw, ch};
        if (b.r() < area.x - 2 || b.x > area.r() + 2) continue;
        drawCard(r, skin, i, b, t, true);
    }
    rim_.draw(r, kit::rCard + 1, false);
    if (had) SDL_RenderSetClipRect(r, &old);
    else SDL_RenderSetClipRect(r, nullptr);
    // Edge fades where more cards wait.
    const float fw = 14;
    for (int s = 0; s < 8; ++s) {
        const float a = (1.0f - s / 8.0f) * 0.9f, w = fw / 8;
        if (scroll_ > 1) kit::fill(r, {area.x + s * w, area.y, w, ch + 6}, kit::withAlpha(L.bg, a));
        if (scroll_ < maxScroll_ - 1) kit::fill(r, {area.r() - (s + 1) * w, area.y, w, ch + 6}, kit::withAlpha(L.bg, a));
    }
    // Page dots, one per card.
    const float dy = area.b() - dotsH / 2, dsp = 6, dx0 = area.cx() - 4.5f * dsp;
    for (int i = 0; i < 10; ++i) {
        if (i == sel_) kit::roundFill(r, {dx0 + i * dsp - 2.5f, dy - 1.2f, 5, 2.4f}, 1.2f, L.accent);
        else kit::circle(r, dx0 + i * dsp, dy, 1.0f, kit::withAlpha(L.textDim, 0.7f));
    }
    // Long-press (hold a card still for 0.45 s) opens the details.
    if (down_ && !dragging_ && !longFired_ && tapped_ >= 0 && anim::now() - downAt_ > 0.45f && tapped_ == hover_) {
        longFired_ = true;
        sel_ = tapped_;
        anim::cue(UiSfx::Ok, 0.35f, 20);
        openDetails();
    }
}

// The selected card's story: title, the number, what it counts. `big` is the 3DS / TV top screen (no "Esc" hint).
void StatsScreen::drawDetailsBody(SDL_Renderer* r, FRect inner, int counterIdx, bool big) {
    const kit::Look& L = kit::look();
    const Counter c = static_cast<Counter>(counterIdx);
    kit::textSpaced(r, "DETAILS", inner.x, inner.y, 3.6f, L.textDim, 0.1f);
    kit::textMid(r, stats::title(c), inner.x, inner.y + 6, 14, 9.0f, L.text, kit::Align::Left, kit::Weight::Heavy);
    kit::textMid(r, withCommas(stats::get(c)), inner.x, inner.y + 22, 24, 17.0f, L.accent, kit::Align::Left, kit::Weight::Heavy);
    std::string line, word, text = describe(c);
    float y = inner.y + 50;
    auto flush = [&] {
        if (line.empty()) return;
        kit::text(r, line, inner.x, y, kBody, L.textSoft);
        y += kit::lineH(kBody) + 0.5f;
        line.clear();
    };
    for (size_t i = 0; i <= text.size(); ++i) {
        if (i == text.size() || text[i] == ' ') {
            if (!word.empty()) {
                const std::string trial = line.empty() ? word : line + " " + word;
                if (kit::textW(trial, kBody) > inner.w) { flush(); line = word; }
                else line = trial;
                word.clear();
            }
        } else word.push_back(text[i]);
    }
    flush();
    if (!big) kit::text(r, "Saved in your save file. Press " + Prompt::label(Prompt::Back) + " to go back.", inner.x, inner.b() - kit::lineH(kSmall), kSmall, L.textDim);
}

void StatsScreen::drawTop(SDL_Renderer* r, const UiSkin& skin) { render(r, skin, Layout::Top); }
void StatsScreen::drawBottom(SDL_Renderer* r, const UiSkin& skin) { render(r, skin, Layout::Bottom); }
void StatsScreen::draw(SDL_Renderer* r, const UiSkin& skin) { render(r, skin, forced_); }

void StatsScreen::render(SDL_Renderer* r, const UiSkin& skin, Layout want) {
    kit::loadFonts(r);
    kit::setPixelFont(&skin);
    loadArt(r);
    const kit::Canvas cv = kit::begin(r);
    const kit::Look& L = kit::look();
    const float t = anim::now() - openedAt_;
    Layout lay = want == Layout::Auto ? Layout::Single : want;
    back_ = {};

    kit::fill(r, {0, 0, cv.w, cv.h}, L.bg);
    const float sl = safe_.l, st = safe_.t, sr = safe_.r, sb = safe_.b;
    const float m = 12;

    if (lay == Layout::Top) {
        // The 3DS top screen / TV: big avatar, name, flag, coins, and the selected card with its story. Nothing to tap here.
        const FRect head{m, 8, cv.w - 2 * m, 84};
        drawHeader(r, skin, head, true);
        const FRect det{m, head.b() + 6, cv.w - 2 * m, cv.h - head.b() - 6 - 8};
        kit::panel(r, det);
        const float ch = det.h - 10, cw = ch * kAspect;
        drawCard(r, skin, sel_, {det.r() - cw - 6, det.y + 5, cw, ch}, t, false);
        drawDetailsBody(r, {det.x + 8, det.y + 8, det.w - cw - 26, det.h - 16}, static_cast<int>(kOrder[sel_]), true);
        kit::end(r);
        return;
    }

    if (lay == Layout::Bottom) {
        // The 3DS bottom screen / GamePad: only the cards and Back.
        const float gm = 8;
        // The shared Back sits in the top-left corner (design pass); the cards fill the rest.
        const float top = kit::kBackY + kit::kBackH + 4;
        drawCards(r, skin, {gm, top, cv.w - 2 * gm, cv.h - top - gm}, t, false);
        back_ = kit::backRect();
        kit::backButton(r, {back_.contains(px_, py_), down_ && back_.contains(px_, py_), false, false});
        kit::textMid(r, "Tap a card", cv.w - gm, kit::kBackY, kit::kBackH, kSmall, L.textDim, kit::Align::Right, kit::Weight::Bold);
    } else {
        // PC / TV / Wii U off-TV / tablets / phones: header, the cards (grid or one row by fit), footer.
        // The header starts right of the shared Back (top-left corner, design pass).
        const float hx = std::max(m + sl, kit::backRect().r() + 6);
        const FRect head{hx, 6 + st, cv.w - hx - m - sr, 30};
        drawHeader(r, skin, head, false);
        const float footH = 22 + sb;
        drawCards(r, skin, {m + sl, head.b() + 6, cv.w - 2 * m - sl - sr, cv.h - footH - head.b() - 10}, t, lay == Layout::Portrait || cv.w < cv.h * 1.1f);
        const FRect bar{0, cv.h - footH, cv.w, footH};
        kit::fill(r, bar, kit::withAlpha(L.panel, 0.92f));
        kit::fill(r, {0, bar.y, cv.w, 0.4f}, L.border);
        back_ = kit::backRect();
        kit::backButton(r, {back_.contains(px_, py_), down_ && back_.contains(px_, py_), false, false});
        const std::string hint = rowMode_ ? std::string("Swipe or arrows, hold for details") : (cv.pixel ? Prompt::move() + " move, " + Prompt::label(Prompt::Confirm) + " details, " + Prompt::label(Prompt::Back) + " back" : std::string("Counted from your play: saved in your save file"));
        if (cv.w >= 200) kit::textMid(r, hint, cv.w - m - sr, bar.y, 22, kSmall, L.textDim, kit::Align::Right, kit::Weight::Bold);
    }

    // ---- details window for the selected card
    const float dOpen = anim::ease(anim::id("stats.details"), details_ ? 1.0f : 0.0f, anim::kGentle);
    if (dOpen > 0.01f) {
        kit::scrim(r, 0.55f * std::clamp(dOpen, 0.0f, 1.0f));
        const float w = std::min(cv.w - 2 * m, 190.0f), h = 118;
        const FRect win{(cv.w - w) / 2, (cv.h - h) / 2, w, h};
        kit::Opacity op(std::clamp(dOpen, 0.0f, 1.0f));
        kit::window(r, win, std::clamp(dOpen, 0.0f, 1.0f));
        drawDetailsBody(r, win.inset(10), static_cast<int>(kOrder[sel_]), false);
    }
    kit::end(r);
}

}  // namespace mvr
