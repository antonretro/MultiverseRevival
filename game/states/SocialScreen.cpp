#include "game/states/SocialScreen.h"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include "engine/platform/Screen.h"
#include "game/profile/Profile.h"

namespace mvr {

namespace {
using kit::FRect;
using kit::Icon;
constexpr float kM = 12, kSmall = 13.0f / 3, kBody = 14.0f / 3;

bool blank(const pixelart::Bitmap& b) {
    for (int y = 0; y < b.h; ++y)
        for (int x = 0; x < b.w; ++x)
            if (pixelart::channel(b.get(x, y), 3) != 0) return false;
    return true;
}

// The painted 16 x 16 icon inside a circle (like the title chip and the stats header).
void circleAvatar(SDL_Renderer* r, const pixelart::Bitmap& b, uint32_t bg, float cx, float cy, float rad, kit::Argb ring) {
    const kit::Look& L = kit::look();
    kit::circle(r, cx, cy, rad + 1.4f, ring);
    kit::circle(r, cx, cy, rad + 0.5f, kit::argb(0xFFFFFF));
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

// Word-wraps into lines of at most maxW and draws them; returns the y below the last line.
float paragraph(SDL_Renderer* r, const std::string& text, float x, float y, float maxW, float size, kit::Argb color, kit::Align align = kit::Align::Left) {
    std::string line, word;
    float yy = y;
    auto flush = [&] {
        if (line.empty()) return;
        kit::text(r, line, align == kit::Align::Center ? x + maxW / 2 : x, yy, size, color, align);
        yy += kit::lineH(size) + 1;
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

const char* SocialScreen::title(Kind k) { return k == Kind::Chat ? "Messages" : "Friends"; }

const char* SocialScreen::tagline(Kind k) {
    return k == Kind::Chat ? "Talk to other players and read what they say about your stages. This needs the online service, which is not available yet."
                           : "Add friends, see who is online and play each other's stages. This needs the online service, which is not available yet.";
}

const std::vector<std::pair<kit::Icon, const char*>>& SocialScreen::features(Kind k) {
    static const std::vector<std::pair<kit::Icon, const char*>> chat = {
        {Icon::Messages, "Private messages with friends"},
        {Icon::Comment, "Comments on the stages you play and make"},
        {Icon::Mail, "Replies land in your Mail"}};
    static const std::vector<std::pair<kit::Icon, const char*>> friends = {
        {Icon::Friends, "Add friends by name or ID"},
        {Icon::Eye, "See who is online and what they are playing"},
        {Icon::Mail, "Send them mail and stage tips"}};
    return k == Kind::Chat ? chat : friends;
}

void SocialScreen::open(Kind kind) {
    kind_ = kind;
    active_ = true;
    focus_ = 0;
    pendingBack_ = pendingSettings_ = false;
    anim::cue(UiSfx::Pop);
}

SocialScreen::Action SocialScreen::update(const UiInput& in) {
    if (!active_) return Action::None;
    if (pendingBack_) { pendingBack_ = false; anim::cue(UiSfx::Back); return Action::Back; }
    if (pendingSettings_) { pendingSettings_ = false; anim::cue(UiSfx::Ok); return Action::OnlineSettings; }
    if (in.cancel) { anim::cue(UiSfx::Back); return Action::Back; }
    if (in.left || in.right) { focus_ = 1 - focus_; anim::cue(UiSfx::Move); }
    if (in.confirm) {
        anim::cue(focus_ == 0 ? UiSfx::Back : UiSfx::Ok);
        return focus_ == 0 ? Action::Back : Action::OnlineSettings;
    }
    return Action::None;
}

void SocialScreen::pointer(int uiX, int uiY, bool click) {
    const float k = static_cast<float>(screenLayout().uiScale) / kit::scaleFor(screenLayout().outH);
    px_ = uiX * k;
    py_ = uiY * k;
    if (back_.contains(px_, py_)) focus_ = 0;
    else if (settings_.contains(px_, py_)) focus_ = 1;
    if (!click) return;
    if (back_.contains(px_, py_)) pendingBack_ = true;
    else if (settings_.contains(px_, py_)) pendingSettings_ = true;
}

void SocialScreen::draw(SDL_Renderer* r, const UiSkin& skin) {
    kit::loadFonts(r);
    kit::setPixelFont(&skin);
    const kit::Canvas cv = kit::begin(r);
    const kit::Look& L = kit::look();
    kit::fill(r, {0, 0, cv.w, cv.h}, kit::withAlpha(L.bg, 0.94f));
    const Icon icon = kind_ == Kind::Chat ? Icon::Messages : Icon::Friends;

    // header
    const float hx = std::max(kM, kit::backRect().r() + 6);  // right of the shared Back (design pass)
    const FRect head{hx, 8, cv.w - hx - kM, 26};
    kit::panel(r, head);
    kit::icon(r, icon, head.x + 14, head.cy(), 14, L.accent, true);
    kit::textMid(r, title(kind_), head.x + 28, head.y, head.h, 9.0f, L.text, kit::Align::Left, kit::Weight::Heavy);
    kit::chip(r, head.r() - 64, head.cy() - 5, "Online: not yet", L.warn);

    // the card
    const float footH = 26;
    const FRect area{kM, head.b() + 6, cv.w - 2 * kM, cv.h - head.b() - 6 - footH - 6};
    const float w = std::min(area.w, 300.0f);
    const FRect card{area.cx() - w / 2, area.y, w, area.h};
    kit::panel(r, card);
    const float badge = 18;
    kit::circle(r, card.cx(), card.y + 8 + badge, badge, kit::withAlpha(L.accent, 0.22f));
    kit::ring(r, card.cx(), card.y + 8 + badge, badge, 0.6f, kit::withAlpha(L.accent, 0.7f));
    kit::icon(r, icon, card.cx(), card.y + 8 + badge, 20, L.accent, true);
    float y = card.y + 8 + badge * 2 + 5;
    kit::textMid(r, "Online coming soon", card.cx(), y, 12, 8.0f, L.text, kit::Align::Center, kit::Weight::Heavy);
    y += 14;
    y = paragraph(r, tagline(kind_), card.x + 14, y, card.w - 28, kSmall, L.textSoft, kit::Align::Center);
    y += 3;
    for (const auto& [ic, text] : features(kind_)) {
        if (y + 11 > card.b() - 34) break;
        kit::icon(r, ic, card.x + 22, y + 5, 7, L.accent);
        kit::textMid(r, kit::fit(text, kBody, card.w - 50), card.x + 32, y, 10, kBody, L.text);
        y += 12;
    }
    // your player card
    const FRect me{card.x + 10, card.b() - 30, card.w - 20, 24};
    kit::roundFill(r, me, kit::rCard, kit::withAlpha(L.bg, 0.6f));
    kit::roundFrame(r, me, kit::rCard, 0.4f, L.rim);
    const profile::Profile& pr = profile::current();
    const pixelart::Bitmap& face = blank(pr.avatar) && fallback_.w > 0 ? fallback_ : pr.avatar;
    circleAvatar(r, face, profile::avatarBgArgb(pr.avatarBg), me.x + 13, me.cy(), 9, L.accent);
    kit::textMid(r, kit::fit(pr.name, 6.0f, me.w - 100), me.x + 27, me.y, me.h, 6.0f, L.text, kit::Align::Left, kit::Weight::Bold);
    kit::chip(r, me.r() - 44, me.cy() - 5, online_ ? "Online" : "Offline", online_ ? L.ok : L.textDim);

    // footer
    const FRect foot{0, cv.h - footH, cv.w, footH};
    kit::fill(r, foot, kit::withAlpha(L.panel, 0.92f));
    kit::fill(r, {0, foot.y, cv.w, 0.4f}, L.border);
    settings_ = {kM, foot.y + 4, 74, footH - 8};  // left edge: Back moved to the top-left (review)
    back_ = kit::backRect();  // the shared Back, top-left (design pass)
    kit::backButton(r, {back_.contains(px_, py_), false, focus_ == 0, false});
    kit::button(r, anim::id("social.settings"), settings_, "Online settings", false, {settings_.contains(px_, py_), false, focus_ == 1, false}, Icon::Gear);
    kit::end(r);
}

}  // namespace mvr
