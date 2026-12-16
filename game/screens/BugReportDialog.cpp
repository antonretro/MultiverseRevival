#include "game/screens/BugReportDialog.h"
#include <algorithm>
#include <filesystem>
#include "engine/platform/OpenLink.h"
#include "engine/ui/Anim.h"
#include "game/states/GalleryScreen.h"

namespace mvr {

namespace {
bool linkOk(const std::string& url) { return url.rfind("https://", 0) == 0; }

std::string utf8(const std::u8string& s) { return std::string(s.begin(), s.end()); }  // C++20 u8string -> the kit's text

// `s` cut from the left with a leading "..." until it fits `maxW` (a long folder path keeps its end).
std::string fitLeft(const std::string& s, float size, float maxW, kit::Weight w) {
    if (kit::textW(s, size, w) <= maxW) return s;
    for (size_t cut = 1; cut < s.size(); ++cut) {
        const std::string t = "..." + s.substr(cut);
        if (kit::textW(t, size, w) <= maxW) return t;
    }
    return "...";
}
}  // namespace

void BugReportDialog::open(const std::string& zip, const std::string& ownDiscordUrl, const std::string& communityUrl) {
    const std::filesystem::path p = std::filesystem::u8path(zip);
    zip_ = zip;
    file_ = utf8(p.filename().u8string());
    folder_ = utf8(p.parent_path().make_preferred().u8string());
    ownUrl_ = linkOk(ownDiscordUrl) ? ownDiscordUrl : "";
    communityUrl_ = linkOk(communityUrl) ? communityUrl : "";
    buttons_.clear();
    if (GalleryScreen::canOpenFolder()) buttons_.push_back({"Open folder", kit::Icon::Folder, Act::Folder});
    if (!ownUrl_.empty()) buttons_.push_back({"Open Anthony's Discord", kit::Icon::Messages, Act::OwnDiscord});
    if (!communityUrl_.empty()) buttons_.push_back({"Open neoarc's Discord", kit::Icon::Friends, Act::Community});
    buttons_.push_back({"Close", kit::Icon::Close, Act::Close});
    focus_ = static_cast<int>(buttons_.size()) - 1;  // the safe choice: Close
    hit_.assign(buttons_.size(), {});
    ptrX_ = ptrY_ = -1;
    px_ = py_ = -1;
    pendingClick_ = false;
    rim_.hide();
    chrome_.open();
    active_ = true;
}

void BugReportDialog::pointer(int x, int y, bool click) {
    if (!active_) return;
    const bool moved = ptrX_ >= 0 && (x != ptrX_ || y != ptrY_);
    ptrX_ = x;
    ptrY_ = y;
    pane::toKit(x, y, px_, py_);
    if (!moved && !click) return;
    for (size_t i = 0; i < hit_.size(); ++i) {
        if (!hit_[i].contains(px_, py_)) continue;
        if (static_cast<int>(i) != focus_) { focus_ = static_cast<int>(i); anim::cue(UiSfx::Move); }
        if (click) pendingClick_ = true;
    }
}

void BugReportDialog::press(Act a) {
    switch (a) {
        case Act::Folder: {
            std::string url = utf8(std::filesystem::u8path(zip_).parent_path().generic_u8string());
            for (size_t p; (p = url.find(' ')) != std::string::npos;) url.replace(p, 1, "%20");
            SDL_OpenURL(("file:///" + url).c_str());
            anim::cue(UiSfx::Ok);
            break;
        }
        case Act::OwnDiscord: links::open(ownUrl_); anim::cue(UiSfx::Ok); break;  // no browser: link + QR code (N-21)
        case Act::Community: links::open(communityUrl_); anim::cue(UiSfx::Ok); break;
        case Act::Close: active_ = false; anim::cue(UiSfx::Back); break;
    }
}

void BugReportDialog::update(const UiInput& in) {
    if (!active_ || buttons_.empty()) return;
    if (in.cancel) { press(Act::Close); return; }
    const int n = static_cast<int>(buttons_.size());
    const int was = focus_;
    if (in.up || in.left) focus_ = std::max(0, focus_ - 1);
    if (in.down || in.right) focus_ = std::min(n - 1, focus_ + 1);
    if (focus_ != was) anim::cue(UiSfx::Move);
    const bool click = pendingClick_;
    pendingClick_ = false;
    if (in.confirm || click) press(buttons_[static_cast<size_t>(focus_)].act);
}

void BugReportDialog::draw(SDL_Renderer* r, const UiSkin& skin) const {
    if (!active_) return;
    const kit::Canvas cv = chrome_.start(r, skin);
    const kit::Look& L = kit::look();
    const bool pixel = cv.pixel;
    const float pad = pixel ? 8.0f : 12.0f, bh = pane::buttonH(), gap = 4, secGap = 8;
    const float tTitle = pixel ? pane::kBody : pane::kTitle, tBody = pane::kBody, tSmall = pane::kBody;  // the folder path: kSmall dropped "_" and "l"
    const float W = std::min(cv.w - 16, 280.0f);
    const float innerW = W - 2 * pad;
    const float badgeD = pixel ? 16.0f : 20.0f;

    // The text of each part, measured first (the window's height comes from it).
    const std::string ownLine = ownUrl_.empty() ? "Anthony's Discord link coming soon" : "Send this file in Anthony's Discord, #bug-reports";
    const auto sendLines = pane::wrap(ownLine, tBody, innerW, 3, kit::Weight::Bold);
    const auto commLines = pane::wrap("More stages and community: neoarc's Mario Multiverse Discord", tBody, innerW, 3, kit::Weight::Bold);
    const std::string folderLine = fitLeft(folder_, tSmall, innerW, kit::Weight::Regular);
    const std::string fileLine = fitLeft(file_, tBody, innerW, kit::Weight::Bold);
    const float lhB = kit::lineH(tBody) + 1.5f, lhS = kit::lineH(tSmall) + 1.5f;
    auto has = [&](Act a) { return std::any_of(buttons_.begin(), buttons_.end(), [&](const Button& b) { return b.act == a; }); };
    auto index = [&](Act a) {
        for (size_t i = 0; i < buttons_.size(); ++i)
            if (buttons_[i].act == a) return static_cast<int>(i);
        return -1;
    };

    const float headH = std::max(badgeD, kit::lineH(tTitle));
    float H = pad + headH + secGap;
    H += lhB + lhS + (has(Act::Folder) ? gap + bh : 0) + secGap;                                          // the file
    H += lhB * static_cast<float>(sendLines.size()) + (has(Act::OwnDiscord) ? gap + bh : 0) + secGap;   // Anthony's Discord
    H += lhB * static_cast<float>(commLines.size()) + (has(Act::Community) ? gap + bh : 0) + secGap;    // neoarc's Discord
    H += bh + pad;                                                                                       // Close
    const pane::Frame f = chrome_.shell(r, W, H, 0, 0, 0.6f);

    const float x0 = f.win.x + pad;
    float y = f.win.y + pad;
    {  // header: a check badge in the "ok" colour + the title
        const float cx = x0 + badgeD / 2, cy = y + headH / 2;
        kit::circle(r, cx, cy, badgeD / 2, kit::withAlpha(L.ok, 0.16f));
        kit::ring(r, cx, cy, badgeD / 2 - 0.5f, 1.0f, kit::withAlpha(L.ok, 0.7f));
        kit::icon(r, kit::Icon::Check, cx, cy, badgeD * 0.55f, L.ok, true);
        kit::text(r, "Bug report saved", x0 + badgeD + 6, y + (headH - kit::lineH(tTitle)) / 2, tTitle, L.text, kit::Align::Left,
                  kit::Weight::Heavy);
        y += headH + secGap;
    }
    auto lines = [&](const std::vector<std::string>& ls, float size, kit::Argb c, kit::Weight w, float lh) {
        for (const std::string& l : ls) {
            kit::text(r, l, x0, y + (lh - kit::lineH(size)) / 2, size, c, kit::Align::Left, w);
            y += lh;
        }
    };
    auto buttonAt = [&](Act a, bool right) {
        const int i = index(a);
        if (i < 0) return;
        const Button& b = buttons_[static_cast<size_t>(i)];
        const float bw = std::min(innerW, pane::buttonW({b.label, b.icon, false}, bh));
        hit_[static_cast<size_t>(i)] = {right ? f.win.r() - pad - bw : x0, y, bw, bh};
        y += bh;
    };
    lines({fileLine}, tBody, L.text, kit::Weight::Bold, lhB);
    lines({folderLine}, tSmall, L.textDim, kit::Weight::Regular, lhS);
    if (has(Act::Folder)) { y += gap; buttonAt(Act::Folder, false); }
    y += secGap;
    lines(sendLines, tBody, ownUrl_.empty() ? L.textDim : L.text, kit::Weight::Bold, lhB);
    if (has(Act::OwnDiscord)) { y += gap; buttonAt(Act::OwnDiscord, false); }
    y += secGap;
    lines(commLines, tBody, L.text, kit::Weight::Bold, lhB);
    if (has(Act::Community)) { y += gap; buttonAt(Act::Community, false); }
    y += secGap;
    buttonAt(Act::Close, true);

    for (size_t i = 0; i < buttons_.size(); ++i) {
        const bool hov = hit_[i].contains(px_, py_);
        kit::button(r, anim::id("bugrep.b", static_cast<uint32_t>(i) + 1), hit_[i], buttons_[i].label, static_cast<int>(i) == focus_,
                    {hov, hov && pane::mouseHeld(), false, false}, buttons_[i].icon);
    }
    rim_.to(hit_[static_cast<size_t>(focus_)], !rim_.shown());
    rim_.draw(r, kit::rSmall, pixel);
    chrome_.finish(r, f);
}

}  // namespace mvr
