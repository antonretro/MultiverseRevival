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

constexpr float kSmall = 13.0f / 3, kBody = 14.0f / 3;
constexpr float kRowH = 16, kHeadH = 12;  // a stat row, a group header

// ---- THE STAT TABLE: one line per stat, in list order. A new stat = one line here + its counter in game/profile/Stats.h + its art file.
// Icons come from the kit's glyph set only. Art files are in data/ours/Profile/: the five "top" ones are cut from neoarc's profile screen,
// the bottom five are his sketch cards.
struct StatDef {
    Counter id;
    const char* group;
    const char* name;
    Icon icon;
    const char* art;
    const char* desc;
};
const StatDef kDefs[] = {
    {stats::Doors, "Play", "Doors entered", Icon::Door, "stat_top_1_door", "Every time you walk through a door and arrive on the other side, in any stage."},
    {stats::StagesCleared, "Play", "Stages cleared", Icon::Goal, "stat_bottom_1", "Each time you touch the goal pole and finish a stage."},
    {stats::Deaths, "Play", "Deaths", Icon::Skull, "stat_top_3_death", "Every life you lose: enemies, pits, lava and the clock."},
    {stats::Stomps, "Enemies", "Enemies stomped", Icon::Stomp, "stat_top_2_stomp", "Enemies you land on from above and defeat."},
    {stats::Fireballs, "Enemies", "Fireballs thrown", Icon::Fire, "stat_top_4_fire", "Fireballs you shoot as Fire Mario."},
    {stats::Coins, "Items", "Total coins", Icon::Coin, "stat_top_5_coins", "Every coin you pick up, big coins included, counted one by one."},
    {stats::YoshiRides, "Items", "Yoshi rides", Icon::Egg, "stat_bottom_2", "Each time you hop onto a Yoshi."},
    {stats::StagesMade, "Editor", "Stages made", Icon::Build, "stat_bottom_5", "Stages you saved for the first time in the editor."},
    {stats::StagesLiked, "Online", "Stages liked", Icon::Heart, "stat_bottom_3_thumbs_up", "Stages you gave a Like in the Levels hub. A repeat Like does not count twice."},
    {stats::Comments, "Online", "Comments", Icon::Comment, "stat_bottom_4_speech", "Comments you left on stages. Counted once the online comment box is in the game."},
};
constexpr int kStatCount = static_cast<int>(sizeof(kDefs) / sizeof(kDefs[0]));

// The list's rows: a header whenever the group changes, then the stat.
struct Row {
    bool header;
    int stat;  // the stat index, or the first stat of the group for a header
    float y, h;
};
std::vector<Row> buildRows(float* total = nullptr) {
    std::vector<Row> rows;
    float y = 0;
    const char* group = nullptr;
    for (int i = 0; i < kStatCount; ++i) {
        if (!group || std::string(group) != kDefs[i].group) {
            group = kDefs[i].group;
            rows.push_back({true, i, y, kHeadH});
            y += kHeadH;
        }
        rows.push_back({false, i, y, kRowH});
        y += kRowH;
    }
    if (total) *total = y;
    return rows;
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

// Word-wraps into lines of at most maxW; returns the y below.
float paragraph(SDL_Renderer* r, const std::string& text, float x, float y, float maxW, float size, kit::Argb color) {
    std::string line, word;
    float yy = y;
    auto flush = [&] {
        if (line.empty()) return;
        kit::text(r, line, x, yy, size, color);
        yy += kit::lineH(size) + 0.5f;
        line.clear();
    };
    for (size_t i = 0; i <= text.size(); ++i) {
        if (i == text.size() || text[i] == ' ') {
            if (!word.empty()) {
                const std::string trial = line.empty() ? word : line + " " + word;
                if (kit::textW(trial, size) > maxW) { flush(); line = word; }
                else line = trial;
                word.clear();
            }
        } else word.push_back(text[i]);
    }
    flush();
    return yy;
}
}  // namespace

int StatsScreen::statCount() { return kStatCount; }
Counter StatsScreen::counterAt(int i) { return kDefs[std::clamp(i, 0, kStatCount - 1)].id; }
const char* StatsScreen::groupAt(int i) { return kDefs[std::clamp(i, 0, kStatCount - 1)].group; }
const char* StatsScreen::nameAt(int i) { return kDefs[std::clamp(i, 0, kStatCount - 1)].name; }

void StatsScreen::load(const std::string& spriteDir) {
    flags_ = tryLoad(spriteDir, "WorldFlag");
    items_ = tryLoad(spriteDir, "Item");
}

void StatsScreen::loadArt(SDL_Renderer* r) {
    if (artTried_) return;
    artTried_ = true;
    art_.assign(static_cast<size_t>(kStatCount), nullptr);
    for (int i = 0; i < kStatCount; ++i)
        for (const std::string& d : artDirs_) {
            const std::string p = d + "/Profile/" + kDefs[i].art + ".png";
            if (!vfs::exists(p)) continue;
            art_[static_cast<size_t>(i)] = vfs::loadTexture(r, p);
            if (art_[static_cast<size_t>(i)]) {
                SDL_SetTextureScaleMode(art_[static_cast<size_t>(i)], SDL_ScaleModeNearest);  // crisp pixels, never blurred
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
    scroll_ = 0;
    openedAt_ = anim::now();
    anim::cue(UiSfx::Pop);
}

void StatsScreen::close() {
    active_ = false;
    details_ = false;
}

void StatsScreen::openEmbedded() {
    details_ = false;
    down_ = dragging_ = false;
    sel_ = 0;
    hover_ = -1;
    scroll_ = 0;
    openedAt_ = anim::now();
}

void StatsScreen::drawEmbedded(SDL_Renderer* r, const UiSkin& skin, FRect area) {
    loadArt(r);
    rowMode_ = false;
    const float t = anim::now() - openedAt_;
    if (area.w >= 250) {  // list and preview side by side
        const float lw = std::floor(area.w * 0.6f) - 3;
        drawList(r, {area.x, area.y, lw, area.h}, t);
        drawPreview(r, skin, {area.x + lw + 6, area.y, area.w - lw - 6, area.h}, false);
    } else {  // stacked: the list above, the preview below
        const float lh = std::floor(area.h * 0.55f) - 3;
        drawList(r, {area.x, area.y, area.w, lh}, t);
        drawPreview(r, skin, {area.x, area.y + lh + 6, area.w, area.h - lh - 6}, false);
    }
}

void StatsScreen::select(int index) {
    index = std::clamp(index, 0, kStatCount - 1);
    if (index != sel_) anim::cue(UiSfx::Move);
    sel_ = index;
    // keep the selected row (and its group header, for the first of a group) in view
    float total = 0;
    const std::vector<Row> rows = buildRows(&total);
    for (size_t k = 0; k < rows.size(); ++k) {
        if (rows[k].header || rows[k].stat != sel_) continue;
        float top = rows[k].y, bottom = rows[k].y + rows[k].h;
        if (k > 0 && rows[k - 1].header) top = rows[k - 1].y;
        if (top < scroll_) scroll_ = top;
        else if (bottom > scroll_ + viewH_) scroll_ = bottom - viewH_;
    }
    scroll_ = std::clamp(scroll_, 0.0f, std::max(0.0f, total - viewH_));
}

void StatsScreen::move(int by) { select(sel_ + by); }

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
            case SDLK_UP: details_ = false; move(-1); break;
            case SDLK_DOWN: details_ = false; move(1); break;
            default: break;
        }
        return false;
    }
    switch (k) {
        case SDLK_UP: move(-1); break;
        case SDLK_DOWN: move(1); break;
        case SDLK_PAGEUP: move(-4); break;
        case SDLK_PAGEDOWN: move(4); break;
        case SDLK_HOME: select(0); break;
        case SDLK_END: select(kStatCount - 1); break;
        case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_SPACE:
            if (rowMode_) openDetails();  // the list-only layout has no preview panel: the details window shows the story
            break;
        case SDLK_ESCAPE: case SDLK_BACKSPACE: case SDLK_F8:
            anim::cue(UiSfx::Back);
            close();
            return true;
        default: break;
    }
    return false;
}

void StatsScreen::wheel(int dy) {
    float total = 0;
    buildRows(&total);
    scroll_ = std::clamp(scroll_ - dy * kRowH * 2, 0.0f, std::max(0.0f, total - viewH_));
}

// Pointer / touch. A press on a row is a tap only when released without dragging; dragging scrolls the list. In the list-only layout a
// second tap on the selected row (or holding still for 0.45 s) opens the details.
void StatsScreen::pointer(int uiX, int uiY, bool down, bool up) {
    const float k = static_cast<float>(screenLayout().uiScale) / kit::scaleFor(screenLayout().outH);
    px_ = uiX * k;
    py_ = uiY * k;
    hover_ = -1;
    for (size_t i = 0; i < rowRects_.size(); ++i)
        if (rowRects_[i].contains(px_, py_)) hover_ = rowStat_[i];
    if (down) {
        down_ = true;
        dragging_ = longFired_ = false;
        downAt_ = anim::now();
        downY_ = py_;
        scrollAtDown_ = scroll_;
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
        if (dragging_ || std::fabs(py_ - downY_) > 4) {
            dragging_ = true;
            float total = 0;
            buildRows(&total);
            scroll_ = std::clamp(scrollAtDown_ - (py_ - downY_), 0.0f, std::max(0.0f, total - viewH_));
        }
        return;
    }
    if (!up) return;
    const bool wasDown = down_;
    down_ = false;
    if (wasDown && dragging_) {
        dragging_ = false;
        return;
    }
    if (!wasDown || longFired_) return;
    if (back_.w > 0 && back_.contains(px_, py_)) {
        anim::cue(UiSfx::Back);
        close();
        return;
    }
    if (tapped_ >= 0 && tapped_ == hover_) {
        if (tapped_ == sel_) {
            if (rowMode_) openDetails();
        } else {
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

// The list: group headers and one row per stat (icon, name, the number right-aligned in plain text), clipped and scrolling.
void StatsScreen::drawList(SDL_Renderer* r, FRect area, float t) {
    const kit::Look& L = kit::look();
    kit::panel(r, area);
    float total = 0;
    const std::vector<Row> rows = buildRows(&total);
    const float pad = 4;
    viewH_ = area.h - 2 * pad;
    scroll_ = std::clamp(scroll_, 0.0f, std::max(0.0f, total - viewH_));
    const float eased = std::clamp(anim::ease(anim::id("stats.scroll"), scroll_, anim::kSnappy), 0.0f, std::max(0.0f, total - viewH_));
    rowRects_.clear();
    rowStat_.clear();
    SDL_Rect old{};
    const bool had = SDL_RenderIsClipEnabled(r) == SDL_TRUE;
    if (had) SDL_RenderGetClipRect(r, &old);
    const SDL_Rect clip{static_cast<int>(std::floor(area.x)), static_cast<int>(std::floor(area.y + pad)), static_cast<int>(std::ceil(area.w)),
                        static_cast<int>(std::ceil(viewH_))};
    SDL_RenderSetClipRect(r, &clip);  // in UI units, like the render scale
    const float reduce = anim::reduceMotion() ? 1.0f : 0.0f;
    for (const Row& row : rows) {
        const FRect rc{area.x + 4, area.y + pad + row.y - eased, area.w - 8, row.h};
        if (rc.b() < area.y || rc.y > area.b()) continue;
        if (row.header) {
            kit::textSpaced(r, kDefs[row.stat].group, rc.x + 5, rc.y + 3, 3.6f, L.textDim, 0.1f);
            kit::fill(r, {rc.x + 5 + kit::textW(kDefs[row.stat].group, 3.6f) + 8, rc.cy() + 1, std::max(0.0f, rc.w - kit::textW(kDefs[row.stat].group, 3.6f) - 18), 0.4f}, L.border);
            continue;
        }
        const int i = row.stat;
        const bool on = i == sel_;
        const StatDef& d = kDefs[i];
        const FRect pill{rc.x, rc.y + 1, rc.w, rc.h - 2};
        if (on) kit::roundFill(r, pill, kit::rSmall, kit::withAlpha(L.accent, 0.92f));
        else if (pill.contains(px_, py_)) kit::roundFill(r, pill, kit::rSmall, L.hover);
        const kit::Argb ink = on ? L.accentText : L.text;
        kit::icon(r, d.icon, pill.x + 9, pill.cy(), 9, on ? L.accentText : L.accent);
        kit::textMid(r, kit::fit(d.name, 5.6f, pill.w - 100, kit::Weight::Bold), pill.x + 19, pill.y, pill.h, 5.6f, ink, kit::Align::Left, kit::Weight::Bold);
        const float delay = anim::stagger(i, 0.04f, 10);
        const float p = reduce > 0 ? 1.0f : std::clamp((t - 0.15f - delay) / 0.7f, 0.0f, 1.0f);
        const uint64_t value = static_cast<uint64_t>(std::llround(static_cast<double>(stats::get(d.id)) * anim::kOut.at(p)));
        kit::textMid(r, withCommas(value), pill.r() - 6, pill.y, pill.h, 7.5f, ink, kit::Align::Right, kit::Weight::Heavy);  // plain text: no shadow, no outline
        const float vy0 = std::max(pill.y, area.y + pad), vy1 = std::min(pill.b(), area.y + pad + viewH_);
        if (vy1 > vy0) { rowRects_.push_back({pill.x, vy0, pill.w, vy1 - vy0}); rowStat_.push_back(i); }
    }
    if (had) SDL_RenderSetClipRect(r, &old);
    else SDL_RenderSetClipRect(r, nullptr);
    if (total > viewH_) {  // scroll bar
        const float th = std::max(10.0f, viewH_ * viewH_ / total);
        kit::roundFill(r, {area.r() - 3.5f, area.y + pad + (viewH_ - th) * (eased / (total - viewH_)), 1.5f, th}, 0.75f, kit::withAlpha(L.textDim, 0.6f));
    }
    // long-press (hold a row still for 0.45 s) opens the details in the list-only layout
    if (rowMode_ && down_ && !dragging_ && !longFired_ && tapped_ >= 0 && anim::now() - downAt_ > 0.45f && tapped_ == hover_) {
        longFired_ = true;
        sel_ = tapped_;
        anim::cue(UiSfx::Ok, 0.35f, 20);
        openDetails();
    }
}

// The selected stat: its picture big and crisp (nearest-neighbour), the name, the number and what is counted.
void StatsScreen::drawPreview(SDL_Renderer* r, const UiSkin&, FRect area, bool big) {
    const kit::Look& L = kit::look();
    const StatDef& d = kDefs[sel_];
    kit::panel(r, area);
    const float pad = 8;
    const float textH = big ? 52.0f : 56.0f;
    FRect pic{area.x + pad, area.y + pad, area.w - 2 * pad, std::max(20.0f, area.h - 2 * pad - textH)};
    SDL_Texture* tex = sel_ < static_cast<int>(art_.size()) ? art_[static_cast<size_t>(sel_)] : nullptr;
    int tw = 0, th = 0;
    if (tex) SDL_QueryTexture(tex, nullptr, nullptr, &tw, &th);
    kit::roundFill(r, pic, kit::rCard, kit::argb(0x111114));
    if (tex && tw > 0 && th > 0) {
        float sc = std::min(pic.w / tw, pic.h / th);
        // whole-number scale when the picture is shown larger than it is (pixel art stays square); smaller shows as it fits
        if (sc >= 1.0f) sc = std::floor(sc);
        const float w = tw * sc, h = th * sc;
        const SDL_FRect dst{std::floor(pic.cx() - w / 2), std::floor(pic.cy() - h / 2), w, h};
        SDL_SetTextureScaleMode(tex, hd_ ? SDL_ScaleModeLinear : SDL_ScaleModeNearest);  // HD style: smooth; pixel art: crisp
        SDL_RenderCopyF(r, tex, nullptr, &dst);
    } else {  // no art file (a pack without data/ours/Profile): the kit glyph
        kit::icon(r, d.icon, pic.cx(), pic.cy(), std::min(pic.w, pic.h) * 0.4f, kit::withAlpha(L.textDim, 0.8f));
    }
    kit::roundFrame(r, pic, kit::rCard, 0.4f, L.rim);
    const float ty = pic.b() + 5;
    kit::textMid(r, kit::fit(d.name, 7.0f, area.w - 2 * pad, kit::Weight::Heavy), area.x + pad, ty, 10, 7.0f, L.text, kit::Align::Left, kit::Weight::Heavy);
    paragraph(r, d.desc, area.x + pad, ty + 12, area.w - 2 * pad, kSmall, L.textSoft);
}

// The selected stat's story in a window (the list-only layout): name, the number, what it counts.
void StatsScreen::drawDetailsBody(SDL_Renderer* r, FRect inner, int index, bool big) {
    const kit::Look& L = kit::look();
    const StatDef& d = kDefs[std::clamp(index, 0, kStatCount - 1)];
    kit::textSpaced(r, "DETAILS", inner.x, inner.y, 3.6f, L.textDim, 0.1f);
    kit::textMid(r, d.name, inner.x, inner.y + 6, 14, 9.0f, L.text, kit::Align::Left, kit::Weight::Heavy);
    kit::textMid(r, withCommas(stats::get(d.id)), inner.x, inner.y + 22, 24, 17.0f, L.accent, kit::Align::Left, kit::Weight::Heavy);
    paragraph(r, d.desc, inner.x, inner.y + 50, inner.w, kBody, L.textSoft);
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
        // The 3DS top screen / TV: big avatar, name, flag, coins, and the selected stat with its picture and story. Nothing to tap here.
        const FRect head{m, 8, cv.w - 2 * m, 84};
        drawHeader(r, skin, head, true);
        drawPreview(r, skin, {m, head.b() + 6, cv.w - 2 * m, cv.h - head.b() - 6 - 8}, true);
        kit::end(r);
        return;
    }

    if (lay == Layout::Bottom) {
        // The 3DS bottom screen / GamePad: only the list and Back.
        rowMode_ = true;
        const float gm = 8;
        // The shared Back sits in the top-left corner (design pass); the list fills the rest.
        const float top = kit::kBackY + kit::kBackH + 4;
        drawList(r, {gm, top, cv.w - 2 * gm, cv.h - top - gm}, t);
        back_ = kit::backRect();
        kit::backButton(r, {back_.contains(px_, py_), down_ && back_.contains(px_, py_), false, false});
        kit::textMid(r, "Tap a row", cv.w - gm, kit::kBackY, kit::kBackH, kSmall, L.textDim, kit::Align::Right, kit::Weight::Bold);
    } else {
        // PC / TV / Wii U off-TV / tablets / phones: header, the list (with the preview beside it when it fits), footer.
        // The header starts right of the shared Back (top-left corner, design pass).
        const float hx = std::max(m + sl, kit::backRect().r() + 6);
        const FRect head{hx, 6 + st, cv.w - hx - m - sr, 30};
        drawHeader(r, skin, head, false);
        const float footH = 22 + sb;
        const FRect main{m + sl, head.b() + 6, cv.w - 2 * m - sl - sr, cv.h - footH - head.b() - 10};
        rowMode_ = lay == Layout::Portrait || main.w < 250;
        if (rowMode_) {
            drawList(r, main, t);
        } else {
            const float lw = std::floor(main.w * 0.6f) - 3;
            drawList(r, {main.x, main.y, lw, main.h}, t);
            drawPreview(r, skin, {main.x + lw + 6, main.y, main.w - lw - 6, main.h}, false);
        }
        const FRect bar{0, cv.h - footH, cv.w, footH};
        kit::fill(r, bar, kit::withAlpha(L.panel, 0.92f));
        kit::fill(r, {0, bar.y, cv.w, 0.4f}, L.border);
        back_ = kit::backRect();
        kit::backButton(r, {back_.contains(px_, py_), down_ && back_.contains(px_, py_), false, false});
        const std::string hint = rowMode_ ? Prompt::pick("Drag or arrows, tap a row for details", "{MOVE} choose   {OK} details   {BACK} back")
                                          : (cv.pixel ? Prompt::move() + " choose, " + Prompt::label(Prompt::Back) + " back" : std::string("Counted from your play: saved in your save file"));
        if (cv.w >= 200) kit::textMid(r, hint, cv.w - m - sr, bar.y, 22, kSmall, L.textDim, kit::Align::Right, kit::Weight::Bold);
    }

    // ---- details window (the list-only layout)
    const float dOpen = anim::ease(anim::id("stats.details"), details_ ? 1.0f : 0.0f, anim::kGentle);
    if (dOpen > 0.01f) {
        kit::scrim(r, 0.55f * std::clamp(dOpen, 0.0f, 1.0f));
        const float w = std::min(cv.w - 2 * m, 190.0f), h = 118;
        const FRect win{(cv.w - w) / 2, (cv.h - h) / 2, w, h};
        kit::Opacity op(std::clamp(dOpen, 0.0f, 1.0f));
        kit::window(r, win, std::clamp(dOpen, 0.0f, 1.0f));
        drawDetailsBody(r, win.inset(10), sel_, false);
    }
    kit::end(r);
}

}  // namespace mvr
