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

// The picture of a stamp (the kit icon nearest to it; the names are the captions).
static kit::Icon stampIcon(int index) {
    static const Icon icons[] = {Icon::Star, Icon::Coin, Icon::Char, Icon::Heart, Icon::Help, Icon::Trophy, Icon::Fire, Icon::Flag};
    return icons[std::clamp(index, 0, 7)];
}

// Stamps 1-8: their kit icon. Stamps 9+ (Beta 7): our profile icon of the same name, as a picture.
void SocialScreen::drawStamp(SDL_Renderer* r, int index, float cx, float cy, float size, kit::Argb c, bool on) {
    if (!stampTexMade_) {
        stampTexMade_ = true;
        const auto& all = presets::stamps();
        stampTex_.assign(all.size(), nullptr);
        for (size_t i = 8; i < all.size(); ++i)
            for (auto& [name, bmp] : stampPics_) {
                if (name != all[i].name || bmp.w <= 0) continue;
                SDL_Surface* s = SDL_CreateRGBSurfaceWithFormatFrom(bmp.px.data(), bmp.w, bmp.h, 32, bmp.w * 4, SDL_PIXELFORMAT_RGBA32);
                if (s) {
                    stampTex_[i] = SDL_CreateTextureFromSurface(r, s);
                    SDL_FreeSurface(s);
                    if (stampTex_[i]) SDL_SetTextureScaleMode(stampTex_[i], SDL_ScaleModeNearest);
                }
                break;
            }
    }
    if (index >= 8 && static_cast<size_t>(index) < stampTex_.size() && stampTex_[static_cast<size_t>(index)]) {
        const float s = size * 1.3f;
        const SDL_FRect d{cx - s / 2, cy - s / 2, s, s};
        SDL_RenderCopyF(r, stampTex_[static_cast<size_t>(index)], nullptr, &d);
        return;
    }
    kit::icon(r, index < 8 ? stampIcon(index) : Icon::Star, cx, cy, size, c, on);
}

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
    group_ = kPhrases;
    slotFocus_ = stampFocus_ = 0;
    toast_ = 0;
    pendingPhrase_ = pendingSlot_ = pendingStamp_ = -1;
    pendingSend_ = false;
    composer_ = presets::Composer();
    pendingBack_ = pendingSettings_ = false;
    anim::cue(UiSfx::Pop);
}

void SocialScreen::sendPressed() {
    // Sending needs the online service, which is not available yet: say so (what would be sent is already shown as the preview).
    toast_ = 150;
    anim::cue(UiSfx::Back);
}

SocialScreen::Action SocialScreen::update(const UiInput& in) {
    if (!active_) return Action::None;
    if (toast_ > 0) --toast_;
    if (pendingBack_) { pendingBack_ = false; anim::cue(UiSfx::Back); return Action::Back; }
    if (pendingSettings_) { pendingSettings_ = false; anim::cue(UiSfx::Ok); return Action::OnlineSettings; }
    if (kind_ == Kind::Chat) {  // the composer: clicks first, then keys
        if (pendingPhrase_ >= 0) { composer_.selectPhrase(pendingPhrase_); group_ = kPhrases; pendingPhrase_ = -1; anim::cue(UiSfx::Move); }
        if (pendingSlot_ >= 0) { slotFocus_ = pendingSlot_; composer_.cycleWord(pendingSlot_, 1); group_ = kWords; pendingSlot_ = -1; anim::cue(UiSfx::Move); }
        if (pendingStamp_ >= 0) { stampFocus_ = pendingStamp_; composer_.selectStamp(pendingStamp_); group_ = kStamps; pendingStamp_ = -1; anim::cue(UiSfx::Ok); }
        if (pendingSend_) { pendingSend_ = false; sendPressed(); }
        if (in.cancel) { anim::cue(UiSfx::Back); return Action::Back; }
        const int ns = static_cast<int>(presets::stamps().size());
        auto groupOk = [&](int g) { return g != kWords || composer_.slotCount() > 0; };  // no word group for a phrase without slots or a stamp
        if (in.down || in.up) {
            int g = group_;
            do { g += in.down ? 1 : -1; } while (g >= 0 && g < kGroupCount && !groupOk(g));
            if (g >= 0 && g < kGroupCount) { group_ = g; anim::cue(UiSfx::Move); }
        }
        const int dir = (in.right ? 1 : 0) - (in.left ? 1 : 0);
        if (dir != 0) {
            if (group_ == kPhrases) { composer_.selectPhrase(composer_.phraseIndex() + dir); anim::cue(UiSfx::Move); }
            else if (group_ == kWords) { composer_.cycleWord(slotFocus_, dir); anim::cue(UiSfx::Move); }
            else if (group_ == kStamps) { stampFocus_ = std::clamp(stampFocus_ + dir, 0, ns - 1); anim::cue(UiSfx::Move); }
            else { focus_ = std::clamp(focus_ + dir, 0, 2); anim::cue(UiSfx::Move); }
        }
        if (in.confirm) {
            if (group_ == kWords) { const int n = std::max(1, composer_.slotCount()); slotFocus_ = (slotFocus_ + 1) % n; anim::cue(UiSfx::Move); }
            else if (group_ == kStamps) { composer_.selectStamp(stampFocus_); anim::cue(UiSfx::Ok); }
            else if (group_ == kPhrases) { composer_.selectPhrase(composer_.phraseIndex()); anim::cue(UiSfx::Ok); }
            else if (focus_ == 0) { anim::cue(UiSfx::Back); return Action::Back; }
            else if (focus_ == 1) { anim::cue(UiSfx::Ok); return Action::OnlineSettings; }
            else sendPressed();
        }
        return Action::None;
    }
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
    else if (kind_ == Kind::Chat && send_.contains(px_, py_)) focus_ = 2;
    if (!click) return;
    if (back_.contains(px_, py_)) pendingBack_ = true;
    else if (settings_.contains(px_, py_)) pendingSettings_ = true;
    else if (kind_ == Kind::Chat) {
        if (send_.contains(px_, py_)) pendingSend_ = true;
        for (size_t i = 0; i < phraseRects_.size(); ++i)
            if (phraseRects_[i].contains(px_, py_)) pendingPhrase_ = static_cast<int>(i);
        for (size_t i = 0; i < slotRects_.size(); ++i)
            if (slotRects_[i].contains(px_, py_)) pendingSlot_ = static_cast<int>(i);
        for (size_t i = 0; i < stampRects_.size(); ++i)
            if (stampRects_[i].contains(px_, py_)) pendingStamp_ = static_cast<int>(i);
    }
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
    {  // the chip sits right-aligned by its measured width (the pixel font at 400x240 is wider than the old fixed 64 u)
        const float cw = 8.0f / 3 + 8 + kit::textW("Online: not yet", 13.0f / 3, kit::Weight::Bold) + 4;
        const float tEnd = head.x + 28 + kit::textW(title(kind_), 9.0f, kit::Weight::Heavy) + 8;
        if (head.r() - 8 - cw > tEnd) kit::chip(r, head.r() - 8 - cw, head.cy() - 5, "Online: not yet", L.warn);
    }

    // the card
    const float footH = 26;
    const FRect area{kM, head.b() + 6, cv.w - 2 * kM, cv.h - head.b() - 6 - footH - 6};
    const float w = std::min(area.w, 300.0f);
    const FRect card{area.cx() - w / 2, area.y, w, area.h};
    kit::panel(r, card);
    if (kind_ == Kind::Chat) {
        drawComposer(r, card, cv);
        drawFoot(r, cv, footH);
        kit::end(r);
        return;
    }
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

    drawFoot(r, cv, footH);
    kit::end(r);
}

void SocialScreen::drawFoot(SDL_Renderer* r, const kit::Canvas& cv, float footH) {
    const kit::Look& L = kit::look();
    const FRect foot{0, cv.h - footH, cv.w, footH};
    kit::fill(r, foot, kit::withAlpha(L.panel, 0.92f));
    kit::fill(r, {0, foot.y, cv.w, 0.4f}, L.border);
    settings_ = {kM, foot.y + 4, 74, footH - 8};  // the shared Back is top-left now
    const bool chat = kind_ == Kind::Chat;
    const bool footFocus = !chat || group_ == kFoot;
    back_ = kit::backRect();  // the shared Back, top-left (design pass)
    kit::backButton(r, {back_.contains(px_, py_), false, footFocus && focus_ == 0, false});
    kit::button(r, anim::id("social.settings"), settings_, "Online settings", false, {settings_.contains(px_, py_), false, footFocus && focus_ == 1, false}, Icon::Gear);
    if (chat) {
        send_ = {cv.w - kM - 56, foot.y + 4, 56, footH - 8};
        kit::button(r, anim::id("social.send"), send_, "Send", true, {send_.contains(px_, py_), false, footFocus && focus_ == 2, !online_}, Icon::Messages);
        if (toast_ > 0) kit::textMid(r, kit::fit("Sending needs the online service, which is not available yet.", kSmall, cv.w - 2 * kM - 140),
                                     send_.x - 6, foot.y, footH, kSmall, L.warn, kit::Align::Right, kit::Weight::Bold);
    }
}

// The message composer: the message as it will read, the phrases, the words of the chosen phrase, the stamps.
void SocialScreen::drawComposer(SDL_Renderer* r, const FRect& card, const kit::Canvas& cv) {
    const kit::Look& L = kit::look();
    const float pad = 8;
    float y = card.y + 6;
    kit::textMid(r, "Say something", card.x + pad, y, 12, 8.0f, L.text, kit::Align::Left, kit::Weight::Heavy);
    kit::chip(r, card.r() - 70, y + 1, "Pre-made only", L.accent);
    y += 15;
    // the message as the other player reads it (a speech bubble)
    const FRect bub{card.x + pad, y, card.w - 2 * pad, 22};
    kit::roundFill(r, bub, kit::rCard, kit::withAlpha(L.accent, 0.16f));
    kit::roundFrame(r, bub, kit::rCard, 0.5f, kit::withAlpha(L.accent, 0.7f));
    const std::string text = composer_.preview();
    if (composer_.stampMode()) {
        const float s = 14;
        kit::circle(r, bub.x + 14, bub.cy(), s / 2 + 1, kit::withAlpha(L.accent, 0.5f));
        drawStamp(r, composer_.stamp(), bub.x + 14, bub.cy(), s, L.textBright, true);
        kit::textMid(r, kit::fit(presets::stamps()[static_cast<size_t>(composer_.stamp())].name, 6.0f, bub.w - 40), bub.x + 28, bub.y, bub.h, 6.0f, L.text, kit::Align::Left, kit::Weight::Bold);
    } else {
        kit::textMid(r, kit::fit(text, 7.0f, bub.w - 16), bub.cx(), bub.y, bub.h, 7.0f, L.text, kit::Align::Center, kit::Weight::Heavy);
    }
    y = bub.b() + 7;
    // phrases: chips that flow over the lines
    kit::text(r, "Phrases", card.x + pad, y, kSmall, L.textDim, kit::Align::Left, kit::Weight::Bold);
    y += 9;
    phraseRects_.clear();
    float cx = card.x + pad;
    const float rowH = 13;
    for (size_t i = 0; i < presets::phrases().size(); ++i) {
        // the chip shows the phrase with its first words filled in ("Great level!"), the words are picked below
        presets::Message sample;
        sample.phrase = presets::phrases()[i].id;
        for (presets::List l : presets::phrases()[i].slots) sample.words.push_back(presets::wordsOf(l).front()->id);
        std::string label = presets::render(sample);
        const float cwid = kit::textW(label, kSmall, kit::Weight::Bold) + 10;
        if (cx + cwid > card.r() - pad) { cx = card.x + pad; y += rowH + 2; }
        const FRect chip{cx, y, cwid, rowH};
        const bool on = !composer_.stampMode() && static_cast<int>(i) == composer_.phraseIndex();
        const bool focus = group_ == kPhrases && on;
        kit::roundFill(r, chip, rowH / 2, on ? L.accent : chip.contains(px_, py_) ? L.hover : kit::withAlpha(L.bg, 0.6f));
        if (focus) kit::focusRing(r, chip, rowH / 2);
        kit::textMid(r, label, chip.cx(), chip.y, chip.h, kSmall, on ? L.accentText : L.text, kit::Align::Center, kit::Weight::Bold);
        phraseRects_.push_back(chip);
        cx += cwid + 3;
    }
    y += rowH + 6;
    // the words of the chosen phrase
    slotRects_.clear();
    if (composer_.slotCount() > 0) {
        kit::text(r, "Words (Left / Right changes the word)", card.x + pad, y, kSmall, L.textDim, kit::Align::Left, kit::Weight::Bold);
        y += 9;
        float wx = card.x + pad;
        const presets::Phrase& ph = presets::phrases()[static_cast<size_t>(composer_.phraseIndex())];
        for (int s = 0; s < composer_.slotCount(); ++s) {
            const auto list = presets::wordsOf(ph.slots[static_cast<size_t>(s)]);
            const std::string w = list[static_cast<size_t>(composer_.slotWord(s))]->text;
            const float cwid = std::max(46.0f, kit::textW(w, kBody, kit::Weight::Bold) + 22);
            const FRect chip{wx, y, cwid, rowH + 2};
            const bool focus = group_ == kWords && s == slotFocus_;
            kit::roundFill(r, chip, (rowH + 2) / 2, kit::withAlpha(L.accent, 0.35f));
            kit::roundFrame(r, chip, (rowH + 2) / 2, 0.5f, kit::withAlpha(L.accent, 0.8f));
            if (focus) kit::focusRing(r, chip, (rowH + 2) / 2);
            kit::icon(r, Icon::Left, chip.x + 7, chip.cy(), 5, L.textDim);
            kit::icon(r, Icon::Right, chip.r() - 7, chip.cy(), 5, L.textDim);
            kit::textMid(r, w, chip.cx(), chip.y, chip.h, kBody, L.text, kit::Align::Center, kit::Weight::Bold);
            slotRects_.push_back(chip);
            wx += cwid + 4;
        }
        y += rowH + 8;
    }
    // stamps
    kit::text(r, "Stamps", card.x + pad, y, kSmall, L.textDim, kit::Align::Left, kit::Weight::Bold);
    y += 9;
    stampRects_.clear();
    const float sz = 15;  // 36 stamps since Beta 7: they flow over several lines
    float sx = card.x + pad;
    for (size_t i = 0; i < presets::stamps().size(); ++i) {
        if (sx + sz > card.r() - pad) { sx = card.x + pad; y += sz + 3; }
        const FRect b{sx, y, sz, sz};
        const bool on = composer_.stampMode() && composer_.stamp() == static_cast<int>(i);
        const bool focus = group_ == kStamps && static_cast<int>(i) == stampFocus_;
        kit::circle(r, b.cx(), b.cy(), sz / 2, on ? L.accent : b.contains(px_, py_) ? L.hover : kit::withAlpha(L.bg, 0.6f));
        if (focus) kit::ring(r, b.cx(), b.cy(), sz / 2 + 1.5f, 1.2f, L.accent);
        drawStamp(r, static_cast<int>(i), b.cx(), b.cy(), 9, on ? L.accentText : L.text, on);
        stampRects_.push_back(b);
        sx += sz + 3;
    }
    (void)cv;
}

}  // namespace mvr
