#include "game/states/ProfileHub.h"
#include "engine/platform/GamePad.h"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <set>
#include "engine/platform/Screen.h"
#include "engine/platform/Vfs.h"
#include "engine/render/TextureCache.h"
#include "engine/ui/UiKit.h"
#include "game/player/Costume.h"
#include "game/profile/Profile.h"
#include "game/profile/Shop.h"
#include "game/profile/Stats.h"
#include "game/states/StatsScreen.h"

namespace mvr {

namespace {
using kit::FRect;
using kit::Icon;
constexpr float kM = 12, kGap = 6, kSmall = 13.0f / 3, kBody = 14.0f / 3, kRowH = 24;

SpriteSheet tryLoad(const std::string& dir, const std::string& name) {
    try {
        return loadSprite(dir, name);
    } catch (...) {
        return {};
    }
}

bool blank(const pixelart::Bitmap& b) {
    for (int y = 0; y < b.h; ++y)
        for (int x = 0; x < b.w; ++x)
            if (pixelart::channel(b.get(x, y), 3) != 0) return false;
    return true;
}

// The painted 16 x 16 icon inside a circle (like the title chip): a disc, the pixels whose centre is inside it, a ring.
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

// A small rounded label with an icon, right-aligned to `right`; returns its left edge. (kit::chip draws a coloured dot, not an icon.)
float pill(SDL_Renderer* r, float right, float cy, const std::string& label, Icon ic, kit::Argb ink, kit::Argb fill) {
    const float h = 12, w = kit::textW(label, kSmall, kit::Weight::Bold) + 22;
    const FRect rc{right - w, cy - h / 2, w, h};
    kit::roundFill(r, rc, h / 2, fill);
    kit::icon(r, ic, rc.x + 7, rc.cy(), 7, ink);
    kit::textMid(r, label, rc.x + 14, rc.y, rc.h, kSmall, ink, kit::Align::Left, kit::Weight::Bold);
    return rc.x;
}

std::string withCommas(uint64_t v) {
    std::string s = std::to_string(v), out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (i && (s.size() - i) % 3 == 0) out.push_back(',');
        out.push_back(s[i]);
    }
    return out;
}
}  // namespace

void ProfileHub::load(const std::string& spriteDir) { flags_ = tryLoad(spriteDir, "WorldFlag"); }

// Frame 0 of the costume's sheet, cut out once and kept as a texture (like the Shop's picture).
SDL_Texture* ProfileHub::costumeThumb(SDL_Renderer* r, int id) {
    if (auto it = thumbs_.find(id); it != thumbs_.end()) return it->second.tex;
    Thumb th;
    costume::Sheet sheet;
    if (costume::load(dataDirs_, id, sheet) && !sheet.sheet.frames.empty())
        if (SDL_Surface* png = vfs::loadSurface(sheet.sheet.image + ".png")) {
            const SpriteFrame& f = sheet.sheet.frames[0];
            if (SDL_Surface* cut = SDL_CreateRGBSurfaceWithFormat(0, std::max(1, f.w), std::max(1, f.h), 32, SDL_PIXELFORMAT_ARGB8888)) {
                SDL_Rect src{f.x, f.y, f.w, f.h};
                SDL_SetSurfaceBlendMode(png, SDL_BLENDMODE_NONE);
                SDL_BlitSurface(png, &src, cut, nullptr);
                th.tex = SDL_CreateTextureFromSurface(r, cut);
                if (th.tex) SDL_SetTextureBlendMode(th.tex, SDL_BLENDMODE_BLEND);
                th.w = f.w;
                th.h = f.h;
                SDL_FreeSurface(cut);
            }
            SDL_FreeSurface(png);
        }
    thumbs_[id] = th;
    return th.tex;
}

void ProfileHub::close() {
    for (auto& kv : thumbs_)
        if (kv.second.tex) SDL_DestroyTexture(kv.second.tex);
    thumbs_.clear();
}

void ProfileHub::setAvatar(const pixelart::Bitmap& avatar) {
    profile::Profile p = profile::current();
    p.avatar = avatar;
    profile::setCurrent(p);
}

void ProfileHub::open(int tab) {
    tab_ = std::clamp(tab, 0, static_cast<int>(kTabCount) - 1);
    group_ = kGroupContent;
    row_ = 0;
    px_ = py_ = -1;
    pendingBack_ = pendingShop_ = false;
    pendingTab_ = pendingRow_ = -1;
    if (tab_ == kStats && stats_) stats_->openEmbedded();
    anim::cue(UiSfx::Pop);
}

void ProfileHub::resume() {
    pendingBack_ = pendingShop_ = false;
    pendingTab_ = pendingRow_ = -1;
    px_ = py_ = -1;  // the pointer moved while another screen was up
}

void ProfileHub::setTab(int t) {
    t = std::clamp(t, 0, static_cast<int>(kTabCount) - 1);
    if (t == tab_) return;
    tab_ = t;
    row_ = 0;
    if (tab_ == kStats && stats_) stats_->openEmbedded();
    anim::cue(UiSfx::Tab);
}

void ProfileHub::changeTab(int dir) { setTab(tab_ + dir); }

// Left / Right on a row: the country flag (None, then every frame), the ready-made avatars, the icon colour.
ProfileHub::Action ProfileHub::adjust(int dir) {
    profile::Profile p = profile::current();
    if (row_ == kRowFlag) {
        const int next = profile::clampFlag(p.flag + dir);  // None < 0 < 1 < ... < 44
        if (next == p.flag) return Action::None;
        p.flag = next;
        profile::setCurrent(p);
        anim::cue(UiSfx::Move);
        return Action::Changed;
    }
    if (row_ == kRowBg) {
        const int n = static_cast<int>(profile::kAvatarBgs.size());
        p.avatarBg = (p.avatarBg + dir + n) % n;
        profile::setCurrent(p);
        anim::cue(UiSfx::Move);
        return Action::Changed;
    }
    if (row_ == kRowAvatar && !presets_.empty()) {
        const int n = static_cast<int>(presets_.size());
        preset_ = preset_ < 0 ? (dir < 0 ? n - 1 : 0) : (preset_ + dir + n) % n;
        p.avatar = presets_[static_cast<size_t>(preset_)].second;
        p.activeSlot = -1;  // a built-in icon is not one of the saved slots (like the icon picker)
        profile::setCurrent(p);
        anim::cue(UiSfx::Move);
        return Action::Changed;
    }
    return Action::None;
}

ProfileHub::Action ProfileHub::activate() {
    if (group_ == kGroupBack) { anim::cue(UiSfx::Back); return Action::Back; }
    if (tab_ == kItems) { anim::cue(UiSfx::Ok); return Action::OpenShop; }
    if (tab_ != kProfile) return Action::None;
    anim::cue(UiSfx::Ok);
    if (row_ == kRowName) return Action::EditName;
    if (row_ == kRowAvatar) return Action::PaintAvatar;
    if (row_ == kRowBg) return adjust(1);
    return Action::None;
}

ProfileHub::Action ProfileHub::update(const UiInput& in) {
    if (pendingBack_) { pendingBack_ = false; anim::cue(UiSfx::Back); return Action::Back; }
    if (pendingTab_ >= 0) { setTab(pendingTab_); pendingTab_ = -1; group_ = kGroupTabs; }
    if (pendingShop_) { pendingShop_ = false; anim::cue(UiSfx::Ok); return Action::OpenShop; }
    if (pendingRow_ >= 0) {
        row_ = pendingRow_;
        pendingRow_ = -1;
        group_ = kGroupContent;
        if (row_ == kRowName || row_ == kRowAvatar || row_ == kRowBg) return activate();
        return Action::None;
    }
    if (in.cancel) { anim::cue(UiSfx::Back); return Action::Back; }
    if (in.prevTab) changeTab(-1);
    if (in.nextTab) changeTab(1);
    const int lastRow = tab_ == kProfile ? kRowCount - 1 : 0;
    if (group_ == kGroupTabs) {
        if (in.left) changeTab(-1);
        if (in.right) changeTab(1);
        if (in.up) { group_ = kGroupBack; anim::cue(UiSfx::Move); }
        if (in.down) { group_ = kGroupContent; row_ = 0; anim::cue(UiSfx::Move); }
        if (in.confirm) { group_ = kGroupContent; row_ = 0; }
        return Action::None;
    }
    if (group_ == kGroupBack) {  // the shared Back, top-left
        if (in.down) { group_ = kGroupTabs; anim::cue(UiSfx::Move); }
        if (in.confirm) return activate();
        return Action::None;
    }
    // the content
    if (tab_ == kStats && stats_) {
        if (in.up) {
            if (stats_->atTop()) { group_ = kGroupTabs; anim::cue(UiSfx::Move); }
            else stats_->key(SDLK_UP);
        }
        if (in.down) stats_->key(SDLK_DOWN);
        return Action::None;
    }
    if (in.up) {
        if (row_ > 0) { --row_; anim::cue(UiSfx::Move); }
        else { group_ = kGroupTabs; anim::cue(UiSfx::Move); }
    }
    if (in.down && row_ < lastRow) { ++row_; anim::cue(UiSfx::Move); }
    if (tab_ == kProfile && (in.left || in.right)) return adjust(in.left ? -1 : 1);
    if (in.confirm) return activate();
    return Action::None;
}

void ProfileHub::wheel(int dy) {
    if (tab_ == kStats && stats_) stats_->wheel(dy);
}

void ProfileHub::pointer(int uiX, int uiY, bool down, bool up) {
    const float k = static_cast<float>(screenLayout().uiScale) / kit::scaleFor(screenLayout().outH);
    px_ = uiX * k;
    py_ = uiY * k;
    if (tab_ == kStats && stats_ && content_.contains(px_, py_)) stats_->pointer(uiX, uiY, down, up);
    else if (tab_ == kStats && stats_ && up) stats_->pointer(uiX, uiY, false, true);
    if (!down) return;
    if (back_.contains(px_, py_)) { pendingBack_ = true; return; }
    for (size_t i = 0; i < tabRects_.size(); ++i)
        if (tabRects_[i].contains(px_, py_)) { pendingTab_ = static_cast<int>(i); return; }
    if (tab_ == kItems && shop_.contains(px_, py_)) { pendingShop_ = true; return; }
    if (tab_ == kProfile)
        for (size_t i = 0; i < rowRects_.size(); ++i)
            if (rowRects_[i].contains(px_, py_)) {
                if (static_cast<int>(i) == kRowFlag || static_cast<int>(i) == kRowBg || static_cast<int>(i) == kRowAvatar) {
                    // left half steps back, right half forward (like the old value rows); the name row opens the name screen
                    row_ = static_cast<int>(i);
                    group_ = kGroupContent;
                    if (i == kRowFlag) { adjust(px_ < rowRects_[i].cx() ? -1 : 1); return; }
                    if (i == kRowBg) { adjust(px_ < rowRects_[i].cx() ? -1 : 1); return; }
                }
                pendingRow_ = static_cast<int>(i);
                return;
            }
}

void ProfileHub::drawHeader(SDL_Renderer* r, const UiSkin& skin, FRect head) {
    const kit::Look& L = kit::look();
    const profile::Profile& pr = profile::current();
    kit::panel(r, head);
    const pixelart::Bitmap& face = blank(pr.avatar) && fallback_.w > 0 ? fallback_ : pr.avatar;
    const float rad = std::min(14.0f, head.h / 2 - 3);
    const float cx = head.x + rad + 8;
    circleAvatar(r, face, profile::avatarBgArgb(pr.avatarBg), cx, head.cy(), rad, L.accent);
    const float tx = cx + rad + 8;
    const std::string coins = withCommas(stats::get(stats::Coins));
    const float bw = std::max(46.0f, kit::textW(coins, 8, kit::Weight::Heavy) + 30.0f);
    const std::string nm = kit::fit(pr.name, 8.0f, head.r() - tx - bw - 18, kit::Weight::Heavy);
    kit::textMid(r, nm, tx, head.cy() - 11, 12, 8.0f, L.text, kit::Align::Left, kit::Weight::Heavy);
    const float fx = tx + kit::textW(nm, 8.0f, kit::Weight::Heavy) + 5;
    if (pr.flag >= 0 && pr.flag < static_cast<int>(flags_.frames.size())) {
        if (SDL_Texture* tex = skin.textures().get(flags_.image)) {
            const SpriteFrame& f = flags_.frames[static_cast<size_t>(pr.flag)];
            const SDL_Rect src{f.x, f.y, f.w, f.h};
            const SDL_FRect dst{fx, head.cy() - 11 + 0.5f, static_cast<float>(f.w), static_cast<float>(f.h)};
            SDL_RenderCopyF(r, tex, &src, &dst);
            kit::roundFrame(r, {dst.x, dst.y, dst.w, dst.h}, 0.5f, 0.5f, kit::argb(0x000000, 90));
        }
    }
    kit::textMid(r, "Local profile", tx, head.cy() + 1, 9, kSmall, L.textDim);
    const FRect box{head.r() - bw - 6, head.y + 4, bw, head.h - 8};
    kit::roundFill(r, box, kit::rCard, kit::withAlpha(L.bg, 0.6f));
    kit::roundFrame(r, box, kit::rCard, 0.4f, L.rim);
    kit::icon(r, Icon::Coin, box.x + 8, box.cy(), 7, L.accent);
    if (!kit::canvas().pixel) kit::text(r, "COINS", box.x + 15, box.y + 1.5f, 3.4f, L.textDim, kit::Align::Left, kit::Weight::Bold);
    kit::textMid(r, coins, box.x + 15, kit::canvas().pixel ? box.y : box.y + 5.0f, kit::canvas().pixel ? box.h : 11.0f, 8, L.text, kit::Align::Left, kit::Weight::Heavy);
}

void ProfileHub::drawProfileTab(SDL_Renderer* r, const UiSkin& skin, FRect area) {
    const kit::Look& L = kit::look();
    const profile::Profile& p = profile::current();
    kit::panel(r, area);
    rowRects_.assign(kRowCount, {});
    const char* labels[kRowCount] = {"Name", "Country flag", "Avatar", "Icon colour"};
    const Icon icons[kRowCount] = {Icon::Pencil, Icon::Flag, Icon::Char, Icon::Palette};
    float y = area.y + 8;
    for (int i = 0; i < kRowCount; ++i) {
        const FRect rc{area.x + 8, y, area.w - 16, kRowH};
        rowRects_[static_cast<size_t>(i)] = rc;
        const bool on = group_ == kGroupContent && row_ == i;
        kit::roundFill(r, rc, kit::rCard, on ? kit::withAlpha(L.accent, 0.92f) : rc.contains(px_, py_) ? L.hover : kit::withAlpha(L.bg, 0.5f));
        const kit::Argb ink = on ? L.accentText : L.text;
        kit::icon(r, icons[i], rc.x + 11, rc.cy(), 10, on ? L.accentText : L.accent);
        kit::textMid(r, labels[i], rc.x + 24, rc.y, rc.h, 6.0f, ink, kit::Align::Left, kit::Weight::Bold);
        const float right = rc.r() - 8;
        if (i == kRowName) {
            const float pl = pill(r, right, rc.cy(), shop::state().coupons > 0 ? "Rename" : "Rename: 1 coupon", Icon::Pencil, on ? L.accent : L.accentText,
                                  on ? L.accentText : L.accent);
            kit::textMid(r, kit::fit(p.name, 6.5f, pl - rc.x - 40, kit::Weight::Heavy), pl - 8, rc.y, rc.h, 6.5f, ink, kit::Align::Right, kit::Weight::Heavy);
        } else if (i == kRowFlag) {
            if (p.flag == profile::kNoFlag) {
                kit::textMid(r, "None", right, rc.y, rc.h, 6.0f, ink, kit::Align::Right, kit::Weight::Bold);
            } else if (p.flag < static_cast<int>(flags_.frames.size())) {
                if (SDL_Texture* tex = skin.textures().get(flags_.image)) {
                    const SpriteFrame& f = flags_.frames[static_cast<size_t>(p.flag)];
                    const SDL_Rect src{f.x, f.y, f.w, f.h};
                    const SDL_FRect dst{right - f.w, rc.cy() - f.h / 2.0f, static_cast<float>(f.w), static_cast<float>(f.h)};
                    SDL_RenderCopyF(r, tex, &src, &dst);
                }
            } else {
                kit::textMid(r, "#" + std::to_string(p.flag + 1), right, rc.y, rc.h, 6.0f, ink, kit::Align::Right, kit::Weight::Bold);
            }
            if (on) { kit::icon(r, Icon::Left, rc.r() - 44, rc.cy(), 5, ink); kit::icon(r, Icon::Right, rc.r() - 5, rc.cy(), 5, ink); }
        } else if (i == kRowAvatar) {
            const pixelart::Bitmap& face = blank(p.avatar) && fallback_.w > 0 ? fallback_ : p.avatar;
            const float pl = pill(r, right, rc.cy(), "Pick or paint", Icon::Palette, on ? L.accent : L.accentText, on ? L.accentText : L.accent);
            circleAvatar(r, face, profile::avatarBgArgb(p.avatarBg), pl - 14, rc.cy(), 8, on ? L.accentText : L.accent);
        } else {
            const uint32_t c = profile::avatarBgArgb(p.avatarBg);
            if (!c) kit::textMid(r, "None", right - 12, rc.y, rc.h, 6.0f, ink, kit::Align::Right, kit::Weight::Bold);
            else {
                kit::circle(r, right - 16, rc.cy(), 8, kit::argb(0x000000));
                kit::circle(r, right - 16, rc.cy(), 7, kit::argb(c & 0xFFFFFF));
            }
            if (on) { kit::icon(r, Icon::Left, right - 34, rc.cy(), 5, ink); kit::icon(r, Icon::Right, right - 2, rc.cy(), 5, ink); }
        }
        y += kRowH + 4;
    }
    const std::string have = std::to_string(shop::state().coupons);
    const std::string full = "Renaming costs one Name change coupon (the first name is free). You have " + have + ".";
    const std::string shortText = "Rename: 1 coupon (first name free). You have " + have + ".";
    const float room = area.w - 20;
    kit::textMid(r, kit::textW(full, kSmall) <= room ? full : kit::fit(shortText, kSmall, room), area.x + 10, area.b() - 18, 12, kSmall, L.textDim);
}

void ProfileHub::drawItemsTab(SDL_Renderer* r, FRect area) {
    const kit::Look& L = kit::look();
    kit::panel(r, area);
    float y = area.y + 8;
    const uint64_t coins = stats::get(stats::Coins);
    auto stat = [&](Icon ic, const std::string& label, const std::string& value) {
        const FRect rc{area.x + 8, y, area.w - 16, 20};
        kit::roundFill(r, rc, kit::rCard, kit::withAlpha(L.bg, 0.5f));
        kit::icon(r, ic, rc.x + 11, rc.cy(), 9, L.accent);
        kit::textMid(r, label, rc.x + 24, rc.y, rc.h, 6.0f, L.text, kit::Align::Left, kit::Weight::Bold);
        kit::textMid(r, value, rc.r() - 8, rc.y, rc.h, 6.5f, L.text, kit::Align::Right, kit::Weight::Heavy);
        y += 24;
    };
    stat(Icon::Coin, "Coins to spend", withCommas(static_cast<uint64_t>(shop::balance(coins))));
    stat(Icon::Pencil, "Name change coupons", std::to_string(shop::state().coupons));
    kit::text(r, "Costumes you bought", area.x + 10, y + 2, kSmall, L.textDim, kit::Align::Left, kit::Weight::Bold);
    y += 11;
    const std::set<int>& owned = shop::state().costumes;
    if (owned.empty()) {
        kit::textMid(r, kit::fit("None yet. The original game's costumes are free; ours are sold in the Shop.", kBody, area.w - 20), area.x + 10, y, 12, kBody, L.textDim);
    } else {
        float x = area.x + 10;
        const float ch = 26;  // a card: the costume's front frame, then its name
        const float limit = area.b() - 30;  // the Open Shop button lives below this line
        int hidden = 0;
        for (int n : owned) {
            const std::string nm = costume::name(n);
            const float w = ch + 8 + kit::textW(nm, kSmall, kit::Weight::Bold) + 8;
            if (x + w > area.r() - 8) { x = area.x + 10; y += ch + 4; }
            if (y + ch > limit) { ++hidden; continue; }
            const FRect card{x, y, w, ch};
            kit::roundFill(r, card, kit::rCard, kit::withAlpha(L.bg, 0.55f));
            if (SDL_Texture* tex = costumeThumb(r, n)) {
                const Thumb& th = thumbs_[n];
                const float sc = std::min((ch - 4) / th.w, (ch - 4) / th.h);
                const SDL_FRect dst{card.x + ch / 2 - th.w * sc / 2, card.cy() - th.h * sc / 2, th.w * sc, th.h * sc};
                SDL_RenderCopyF(r, tex, nullptr, &dst);
            } else {
                kit::icon(r, Icon::Char, card.x + ch / 2, card.cy(), 12, L.textDim);
            }
            kit::textMid(r, nm, card.x + ch + 4, card.y, card.h, kSmall, L.text, kit::Align::Left, kit::Weight::Bold);
            x += w + 4;
        }
        if (hidden > 0) kit::text(r, "+" + std::to_string(hidden) + " more", area.x + 10, limit + 4, kSmall, L.textDim, kit::Align::Left, kit::Weight::Bold);
    }
    shop_ = {area.r() - 86, area.b() - 24, 78, 18};
    kit::button(r, anim::id("profile.shop"), shop_, "Open Shop", true, {shop_.contains(px_, py_), false, group_ == kGroupContent, false}, Icon::Shop);
}

void ProfileHub::draw(SDL_Renderer* r, const UiSkin& skin) {
    kit::loadFonts(r);
    kit::setPixelFont(&skin);
    const kit::Canvas cv = kit::begin(r);
    const kit::Look& L = kit::look();
    kit::fill(r, {0, 0, cv.w, cv.h}, kit::withAlpha(L.bg, 0.96f));
    const float hx = std::max(kM, kit::backRect().r() + 6);  // right of the shared Back (design pass)
    drawHeader(r, skin, {hx, 8, cv.w - hx - kM, 30});
    const std::vector<kit::TabItem> items = {{"Profile", Icon::Char}, {"Stats", Icon::Trophy}, {"Items", Icon::Shop}};
    const bool iconsOnly = kit::tabsWidth(items, kBody, false) > cv.w - 2 * kM - 8;
    const FRect track{kM, 38 + kGap, std::min(cv.w - 2 * kM, kit::tabsWidth(items, kBody, iconsOnly) + (cv.pixel ? 18.0f : 6.0f)), 17};  // pixel canvases: a little more room per label
    tabRects_.clear();
    kit::tabs(r, anim::id("profile.tabs"), track, items, tab_, -1, &tabRects_, kBody, iconsOnly, group_ == kGroupTabs);
    {  // what the keys / buttons do (pad parity): tabs, choose, back; the Stats list pages with LT / RT
        const std::string hint = tab_ == kStats ? Prompt::fmt("{TABS} tabs   {MOVE} scroll   {LT:PgUp} / {RT:PgDn} page   {BACK} back")
                                                : Prompt::fmt("{TABS} tabs   {MOVE} choose   {OK} select   {BACK} back");
        const float hx0 = track.r() + 8, hw = cv.w - kM - hx0;
        if (hw > 40) kit::textMid(r, kit::fit(hint, kSmall, hw, kit::Weight::Bold), cv.w - kM, track.y, track.h, kSmall, L.textDim, kit::Align::Right, kit::Weight::Bold);
    }
    content_ = {kM, track.b() + kGap, cv.w - 2 * kM, cv.h - kM - track.b() - kGap};
    rowRects_.clear();
    shop_ = {};
    if (tab_ == kProfile) drawProfileTab(r, skin, content_);
    else if (tab_ == kItems) drawItemsTab(r, content_);
    else if (stats_) stats_->drawEmbedded(r, skin, content_);
    back_ = kit::backRect();  // the shared Back, top-left
    kit::backButton(r, {back_.contains(px_, py_), false, group_ == kGroupBack, false});
    kit::end(r);
}

}  // namespace mvr
