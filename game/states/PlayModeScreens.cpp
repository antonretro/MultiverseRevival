#include "game/states/PlayModeScreens.h"
#include "engine/platform/GamePad.h"
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <functional>
#include <cctype>
#include <cmath>
#include <filesystem>
#include "engine/assets/StyleCatalog.h"
#include "engine/platform/Screen.h"
#include "engine/ui/Anim.h"
#include "engine/render/TextureCache.h"
#include "game/ui/Hud.h"

namespace mvr {

namespace {
using kit::FRect;
using kit::Icon;

constexpr float kSmall = 13.0f / 3, kBody = 14.0f / 3, kTitle = 20.0f / 3, kEdge = 6;

// "EASY" -> "Easy" (the original's names are upper case; the kit's labels are not).
std::string nice(const char* s) {
    std::string out = s;
    for (size_t i = 1; i < out.size(); ++i) out[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(out[i])));
    return out;
}

bool mouseHeld() { return (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_LMASK) != 0; }

// Menu-area pixels (what main.cpp hands to pointer()) -> the kit's design units on the current canvas.
void toKit(int x, int y, float& px, float& py) {
    const ScreenLayout& sl = screenLayout();
    const float k = static_cast<float>(sl.uiScale) / kit::scaleFor(sl.outH);
    px = (static_cast<float>(x) + static_cast<float>(sl.menuX)) * k;
    py = (static_cast<float>(y) + static_cast<float>(sl.menuY)) * k;
}

struct Frame {
    FRect win, head, body, foot;
    bool compact = false;
    bool back = false;  // the screen shows the shared Back: the window stays below it (design pass)
};

// The window: centred, wantW x wantH u at most; the whole canvas on a phone held upright. footH 0 = no footer strip.
Frame makeFrame(const kit::Canvas& cv, float wantW, float wantH, float footH, bool back = false) {
    Frame f;
    f.compact = cv.w <= 320;  // the 3DS bottom screen too: the compact Back (circle) and a full-screen window (review)
    f.back = back;
    // With the shared Back in the top-left corner, a full window starts under it (compact: the title moves right).
    const float topMin = back && !f.compact ? kit::kBackY + kit::kBackH + 3 : 6;
    const float W = f.compact ? cv.w : std::min(wantW, cv.w - 16);
    const float H = f.compact ? cv.h : std::min(wantH, cv.h - topMin - 6);
    const float y = f.compact ? 0 : std::max(topMin, std::round((cv.h - H) / 2));
    f.win = {std::round((cv.w - W) / 2), y, W, H};
    const float headH = 22;
    f.head = {f.win.x, f.win.y, W, headH};
    f.foot = {f.win.x, f.win.b() - footH, W, footH};
    f.body = {f.win.x, f.win.y + headH, W, H - headH - footH};
    return f;
}

// The travel scene lives behind the existing menu. Movement never gates input.
// Zero is the launch pad. A positive number is the destination, not the score.
void challengeSky(SDL_Renderer* r, const UiSkin& skin, const Frame& frame, int planet, int ship, float opened, bool summary = false, int flight = 0, bool* hasShip = nullptr) {
    const auto& cv = kit::canvas();
    const bool moving = !anim::reduceMotion() && anim::menuAnimations() && !anim::light();
    const float t = moving ? std::max(0.f, anim::now() - opened) : 0.f;
    const float u = moving ? std::min(1.f, t / .72f) : 1.f;
    const float progress = !summary ? 0.f : u * u * (3.f - 2.f * u);
    auto& cache = skin.textures();
    SDL_Texture* atlas = cache.exists("ChallengeMode") ? cache.get("ChallengeMode") : nullptr;
    int w = 0, h = 0;
    if (atlas && (SDL_QueryTexture(atlas, nullptr, nullptr, &w, &h) || w != 512 || h != 512)) atlas = nullptr;
    if (hasShip) *hasShip = atlas != nullptr;
    // Some packs also include the separate distant sky. Keep it still at
    // the launch site and on results, then switch to the scrolling flight tiles.
    auto* distant = (!atlas || !planet || summary) && cache.exists("FarBackgroundSpace")
                       ? cache.get("FarBackgroundSpace") : nullptr;
    if (distant && (SDL_QueryTexture(distant, nullptr, nullptr, &w, &h) || w < 1 || h < 1))
        distant = nullptr;
    if (!atlas && !distant) {
        const int bands = anim::light() ? 10 : 48;
        for (int i = 0; i < bands; ++i)
            kit::fill(r, {0, cv.h * i / bands, cv.w, cv.h / bands + 1},
                      kit::mix(kit::argb(0x0A1234), kit::argb(0x534092), float(i) / (bands - 1)));
        return;
    }
    // At fractional UI scales adjacent SDL destinations can round a pixel apart.
    // Match the opaque black of the source sky underneath the star tiles.
    kit::fill(r, {0, 0, cv.w, cv.h}, kit::argb(0x000000));
    auto sprite = [&](SDL_Rect src, float x, float y, float scale) {
        const SDL_FRect dst{std::round(x), std::round(y), src.w * scale, src.h * scale};
        SDL_RenderCopyF(r, atlas, &src, &dst);
    };
    if (distant) {
        for (float y = 0; y < cv.h; y += h)
            for (float x = 0; x < cv.w; x += w) {
                const SDL_FRect dst{x, y, float(w), float(h)};
                SDL_RenderCopyF(r, distant, nullptr, &dst);
            }
        if (!atlas) return;
    } else {
        // The sheet has two rows of six separate star tiles, with 1px gutters.
        // Scroll the tiles as one field, with no motion in reduced-motion mode.
        const int drift = flight ? flight * 56 / 78 : int(progress * 18);
        for (int row = 0; row * 64 < cv.h + 64; ++row)
            for (int col = 0; col * 64 < cv.w; ++col) {
                const int tile = (col + 5 * row + 3 * ship) % 12;
                sprite({48 + 65 * (tile % 6), 208 + 65 * (tile / 6), 64, 64},
                       col * 64, (row - 1) * 64 + drift, 1);
            }
    }
    // Narrow windows reserve a strip above the planet card. On wide screens
    // the rocket and its destination flank the card.
    const bool across = frame.win.x < 42;
    const float left = across ? cv.w * .26f : frame.win.x * .5f;
    const float right = cv.w - left;
    const float py = across ? frame.win.y * .5f : cv.h * .29f;
    const float size = across ? std::clamp(frame.win.y - 6, 22.f, 44.f) : std::min(72.f, frame.win.x * .75f);
    // The planets are packed edge to edge at different widths. The last
    // three blue circles are blanks, so they are not destinations.
    static constexpr SDL_Rect worlds[] = {
        {0,104,24,24}, {25,96,32,32}, {58,96,32,32}, {91,100,24,24}, {116,101,30,22},
        {147,101,30,22}, {178,96,32,32}, {211,101,30,22}, {242,96,32,32}, {275,101,30,22},
        {306,96,32,32}, {339,96,32,32}, {372,96,32,32}, {405,96,32,32}, {0,160,32,32},
        {33,160,32,32}, {66,160,32,32}, {99,164,24,24}, {124,164,24,24}, {149,164,24,24},
        {174,164,24,24}, {199,165,30,22}, {230,165,30,22}, {261,160,32,32}, {294,160,32,32}
    };
    constexpr int worldCount = sizeof(worlds) / sizeof(worlds[0]);
    const int index = (std::max(1, planet) - 1) % worldCount;
    auto globe = [&](int n, float x, float y, float d) {
        const auto src = worlds[n];
        sprite(src, x - d/2, y - d*src.h/(2*src.w), d/src.w);
    };
    if (flight) {
        // Lift vertically, bank into orbit and slow down on the approach.
        auto ease = [flight](float start, float end) {
            const float f = std::clamp((flight-start)/(end-start), 0.f, 1.f);
            return f*f*(3.f-2.f*f);
        };
        const float lift = ease(6, 47), arc = ease(22, 78), zoom = ease(42, 78);
        const float padX = cv.w*.21f, base = cv.h-14.f + cv.h*.52f*ease(16,54);
        const float scale = std::clamp(cv.h/155.f, .75f, 2.2f);
        const float planetX = cv.w*(.77f-.05f*zoom), planetY = cv.h*(.32f+.04f*zoom);
        const float diameter = cv.h*(.14f+.30f*zoom);
        globe(index,planetX,planetY,diameter);
        sprite({395,45,20,19},cv.w*(.48f-.34f*arc),cv.h*(.08f+.15f*lift),1.f);
        static constexpr SDL_Rect pads[] = {{79,402,33,28},{147,396,41,34},{221,390,37,40},{288,384,45,46}};
        const auto pad = pads[ship];
        for (float x=0; x<cv.w; x+=128) sprite({0,430,128,14},x,base,1);
        sprite(pad,padX-pad.w*.5f*scale,base-pad.h*scale,scale);
        sprite({400,15,14,17},padX+30*scale,base-17*scale,scale);
        const float x = padX+(planetX-cv.h*.265f-padX)*arc;
        const float y = (cv.h-14-16*scale)*(1-lift)+cv.h*.42f*lift;
        const float z = scale*(1-.68f*arc);
        const SDL_Rect src{ship*96+((flight/4)%3)*32,0,32,80};
        const SDL_FRect dst{x-16*z,y-48*z,32*z,80*z};
        const SDL_FPoint pivot{16*z,48*z};
        SDL_RenderCopyExF(r,atlas,&src,&dst,73*ease(17,50),&pivot,SDL_FLIP_NONE);
        return;
    }
    globe(across ? index : (index+6)%worldCount, right, py, size);
    if (!across) globe(index, left, cv.h*.21f, size*.58f);
    const float ground = across ? frame.win.y - 2 : cv.h - 14;
    const float scale = across ? .65f : std::clamp(frame.win.x / 56.f, .8f, 1.75f);
    if (!across) {
        for (float x = 0; x < cv.w; x += 128) sprite({0,430,128,14}, x, ground, 1);
        static constexpr SDL_Rect pads[] = {{79,402,33,28},{147,396,41,34},{221,390,37,40},{288,384,45,46}};
        const auto pad = pads[ship];
        sprite(pad, left - pad.w*.5f*scale, ground - pad.h*scale, scale);
        // Alternate the satellite, rocks and discarded equipment each stop.
        static constexpr SDL_Rect orbit[] = {
            {395,45,20,19},{416,41,23,23},{440,52,13,12},{400,72,7,8},
            {412,72,14,8},{432,72,14,8},{448,66,13,14},{454,32,47,32}
        };
        const auto obj = orbit[(planet + ship) % 8];
        const float z = std::min(1.25f, (frame.win.x - 8) / obj.w);
        sprite(obj, obj.x == 454 ? cv.w - obj.w*z : right - obj.w*z*.5f, obj.x == 454 ? cv.h - obj.h*z : cv.h*.64f - obj.h*z*.5f + progress*6, z);
        static constexpr SDL_Rect crew[] = {{400,15,14,17},{421,16,16,16},{444,10,15,22}};
        const auto astronaut = crew[(planet + ship) % 3];
        sprite(astronaut, right - astronaut.w*scale*.5f, ground - astronaut.h*scale, scale);
        if (planet && !cv.pixel && !summary) {
            for (float tick = cv.h*.21f + size*.32f + 5; tick < ground - pad.h*scale - 4; tick += 12)
                sprite({68,361,7,7}, left-3, tick, .75f);
        }
    }
    const float x = across ? left + progress * (right - size - left) : left;
    const float y = across ? py : ground - 16*scale - progress*(ground-cv.h*.45f-16*scale);
    const int phase = moving && planet && !summary ? int(t*10) % 3 : 0;
    sprite({ship*96 + phase*32, 0, 32, 80}, x-16*scale, y-48*scale, scale);
    if (moving && planet && !summary && !across && u < 1.f) {
        const SDL_Rect exhaust[] = {{82,359,9,9}, {100,360,8,8}, {117,363,6,5}};
        const auto spark = exhaust[phase];
        if (y + 39*scale < ground)
            sprite(spark, x - .5f*spark.w*scale, y + 28*scale, scale);
    }
}

float chipW(std::string_view s, bool dot) {
    return (dot ? 8.0f / 3 : 4.0f) + (dot ? 8.0f : 0.0f) + kit::textW(s, kSmall, kit::Weight::Bold) + 4;
}

float btnH(const kit::Canvas& cv) { return cv.pixel || cv.w < 300 ? 18.0f : 15.0f; }
float btnW(std::string_view s, bool icon) { return kit::textW(s, kBody, kit::Weight::Bold) + 40.0f / 3 + (icon ? 16.0f / 3 + 8.0f / 3 : 0); }

kit::Interact bi(bool over, bool kbd, bool disabled = false) { return {over || kbd, over && mouseHeld(), false, disabled}; }

std::vector<std::string> wrapText(const std::string& s, float size, float maxW, kit::Weight w, size_t maxLines) {
    std::vector<std::string> lines;
    std::string line, word;
    auto flush = [&] {
        if (!line.empty()) lines.push_back(line);
        line.clear();
    };
    for (size_t i = 0; i <= s.size(); ++i) {
        if (i == s.size() || s[i] == ' ') {
            if (word.empty()) continue;
            const std::string trial = line.empty() ? word : line + " " + word;
            if (!line.empty() && kit::textW(trial, size, w) > maxW) {
                flush();
                line = word;
            } else {
                line = trial;
            }
            word.clear();
        } else {
            word.push_back(s[i]);
        }
    }
    flush();
    if (lines.size() > maxLines) {
        lines.resize(maxLines);
        lines.back() += "...";
    }
    for (std::string& l : lines) l = kit::fit(l, size, maxW, w);
    return lines;
}

// Clips drawing to a kit rectangle (SDL scales the clip by the render scale).
struct Clip {
    SDL_Renderer* r;
    SDL_Rect old{};
    bool had;
    Clip(SDL_Renderer* rr, FRect rc) : r(rr), had(SDL_RenderIsClipEnabled(rr) == SDL_TRUE) {
        if (had) SDL_RenderGetClipRect(r, &old);
        const int x0 = static_cast<int>(std::floor(rc.x)), y0 = static_cast<int>(std::floor(rc.y));
        const SDL_Rect c{x0, y0, static_cast<int>(std::ceil(rc.r())) - x0, static_cast<int>(std::ceil(rc.b())) - y0};
        SDL_RenderSetClipRect(r, &c);
    }
    ~Clip() { SDL_RenderSetClipRect(r, had ? &old : nullptr); }
};

float openP(float openAt) { return anim::openProgress(anim::now() - openAt); }

// The glass window: scrim, shell, header strip with the icon and title (a tag chip on the right), optional footer strip.
// Returns true when the open animation put the window on a layer (the caller ends it with paneEnd).
bool paneBegin(SDL_Renderer* r, kit::Layer& layer, float openAt, const Frame& f, Icon icon, std::string_view title,
               std::string_view tag, float footH, bool adventureHeader = false, bool space = false) {
    const kit::Look& lk = kit::look();
    if (!space) kit::scrim(r, 0.4f * anim::kOut.at(anim::reduceMotion() ? 1.0f : std::clamp((anim::now() - openAt) / anim::tMove, 0.0f, 1.0f)));
    const bool layered = openP(openAt) < 1 && layer.begin(r);
    kit::window(r, f.win);
    kit::roundFill(r, {f.win.x, f.win.y, f.win.w, f.head.h + kit::windowR()}, kit::windowR(), lk.panelAlt);
    if (adventureHeader) {
        kit::stripedHeader(r, f.head, lk.accent, kit::windowR());
        kit::fill(r, {f.head.x, f.head.b() - 2.0f, f.head.w, 2.0f}, kit::mix(lk.accent, kit::argb(0x000000), 0.55f));
    }
    if (footH > 0) kit::roundFill(r, {f.win.x, f.win.b() - footH - kit::windowR(), f.win.w, footH + kit::windowR()}, kit::windowR(), lk.panelAlt);
    kit::fill(r, footH > 0 ? f.body : kit::FRect{f.body.x, f.body.y, f.body.w, std::max(0.0f, f.body.h - kit::windowR())}, lk.window);  // keep the rounded bottom corners (#82)
    const float px1 = 1.0f / kit::canvas().scale;
    kit::fill(r, {f.win.x, f.body.y - px1, f.win.w, px1}, lk.border);
    if (footH > 0) kit::fill(r, {f.win.x, f.body.b(), f.win.w, px1}, lk.border);
    float x = f.win.x + kEdge;
    if (f.back && f.compact) x = std::max(x, kit::backRect(true).r() + 4);  // right of the compact Back
    kit::icon(r, icon, x + kit::kHeaderTitleIcon / 2, f.head.cy(), kit::kHeaderTitleIcon,
              adventureHeader ? kit::argb(0xFFFFFF) : lk.accent, true);
    x += kit::kHeaderTitleIcon + 10.0f / 3;
    const float tagW = tag.empty() || f.compact ? 0.0f : chipW(tag, false);
    const float titleW = f.win.r() - kEdge - tagW - 8 - x;
    if (adventureHeader)
        kit::displayText(r, kit::fit(title, kit::kHeaderTitle, titleW, kit::Weight::Display), x, f.head.y, f.head.h,
                         kit::kHeaderTitle, kit::Align::Left, kit::argb(0xFFFFFF));
    else
        kit::textMid(r, kit::fit(title, kit::kHeaderTitle, titleW, kit::Weight::Heavy), x, f.head.y, f.head.h,
                     kit::kHeaderTitle, lk.text, kit::Align::Left, kit::Weight::Heavy);
    if (tagW > 0) kit::chip(r, f.win.r() - kEdge - tagW, f.head.cy() - 5, tag);
    return layered;
}

void paneEnd(SDL_Renderer* r, kit::Layer& layer, bool layered, float openAt, const Frame& f) {
    kit::roundFrame(r, f.win, kit::windowR(), 1.0f / kit::canvas().scale, kit::look().rim);  // the glass rim over the strips
    if (layered) layer.end(r, anim::kOut.at(openP(openAt)), 0.94f + 0.06f * anim::kSnap.at(openP(openAt)), 0);
}

void sectionLabel(SDL_Renderer* r, std::string_view s, float x, float y) {
    kit::textSpaced(r, s, x, y, 3.6f, kit::look().textDim, 0.1f);
}

// Chips flowing left to right inside [x, x + w], wrapping down; returns the y under the last row.
float chipFlow(SDL_Renderer* r, const std::vector<std::pair<std::string, kit::Argb>>& chips, float x, float y, float w, bool draw) {
    float cx = x;
    for (const auto& c : chips) {
        const float cw = chipW(c.first, c.second != 0);
        if (cx > x && cx + cw > x + w) {
            cx = x;
            y += 12;
        }
        if (draw) kit::chip(r, cx, y, c.first, c.second);
        cx += cw + 3;
    }
    return y + 10;
}

// ================================================================ Stage Pack layout

struct SPL {
    Frame f;
    FRect list, detail, back, play, find, edit;
    FRect maker[4];  // Edit pack's footer: Up, Down, Remove, Upload
    bool wide = false;
    float rowH = 20;
};
constexpr const char* kFindLabel = "Find a stage pack";
constexpr const char* kEditLabel = "Edit pack";
constexpr const char* kMakerLabels[4] = {"Up", "Down", "Remove", "Upload"};
constexpr Icon kMakerIcons[4] = {Icon::ArrowsV, Icon::ArrowsV, Icon::Trash, Icon::Export};

SPL spLayout(const kit::Canvas& cv) {
    SPL s;
    s.f = makeFrame(cv, 372, 214, 28, true);
    s.wide = s.f.win.w >= 320;
    const FRect b = s.f.body.inset(6);
    const float lw = s.wide ? std::round(b.w * (cv.pixel ? 0.58f : 0.5f)) : b.w;
    s.list = {b.x, b.y, lw, b.h};
    if (s.wide) s.detail = {b.x + lw + 6, b.y, b.w - lw - 6, b.h};
    s.rowH = kit::lineH(kBody) + kit::lineH(kSmall) + (cv.pixel ? 11 : 8);
    const float bh = btnH(cv);
    const float pw = btnW("Install", true);  // Play, or Install / Again on the levels server's list (Beta 7): one width
    s.back = kit::backRect(s.f.compact);  // the shared Back (top-left corner)
    s.play = {s.f.foot.r() - kEdge - pw, s.f.foot.cy() - bh / 2, pw, bh};
    const float fw = btnW(kFindLabel, true);  // Beta 7: the levels server's stage packs (a real button, never key-only)
    s.find = {s.play.x - 6 - fw, s.play.y, fw, bh};
    const float ew = btnW(kEditLabel, true);  // your own pack: order, Remove, Upload
    s.edit = {s.find.x - 6 - ew, s.play.y, ew, bh};
    float x = s.f.foot.r() - kEdge;
    for (int i = 3; i >= 0; --i) {
        const float w = btnW(kMakerLabels[i], true);
        x -= w;
        s.maker[i] = {x, s.play.y, w, bh};
        x -= 6;
    }
    return s;
}
}  // namespace

// ================================================================ StagePackScreen

void StagePackScreen::open(const std::vector<StagePackInfo>& packs, int focus) {
    packs_.clear();
    for (const StagePackInfo& p : packs)
        packs_.push_back({p.name, p.group, p.creator, p.stages,
                          p.source == LevelSource::Mine && p.serverId == 0 && p.hasPackFile ? p.dir : std::string()});
    // Keep real indices stable, including on return from editing. This row has no editable directory.
    if (TitleScreen::adventureAvailable()) {
        packs_.push_back({"Classic Adventure", "Save slots", {}, {}, {}});
        for (const auto& p : packs)
            if (p.hasPackFile && std::filesystem::path(p.dir).filename() == "Classic") {
                packs_.back().stages = p.stages;
                break;
            }
    }
    online_ = loading_ = maker_ = false;
    editClicked_ = false;
    makerClicked_ = -1;
    rows_.clear();
    onlineError_.clear();
    busy_.clear();
    findClicked_ = false;
    focus_ = 0;
    scroll_ = 0;
    hoverRow_ = -1;
    hoverBtn_ = -1;
    setFocus(std::clamp(focus, 0, std::max(0, static_cast<int>(packs_.size()) - 1)));
    anim::snapId(anim::id("pack.scroll"), scroll_);
    openAt_ = anim::now();
    clicked_ = backClicked_ = false;
    rim_.hide();
    hoverSound_.clear();
    sound_.clear();
}

void StagePackScreen::openOnline() {
    localFocus_ = focus_;
    online_ = loading_ = true;
    rows_.clear();
    onlineError_.clear();
    busy_.clear();
    focus_ = 0;
    scroll_ = 0;
    hoverRow_ = hoverBtn_ = -1;
    anim::snapId(anim::id("pack.scroll"), scroll_);
    rim_.hide();
}

void StagePackScreen::setOnline(const std::vector<OnlinePackRow>& rows, const std::string& error) {
    const int keep = selectedOnline() ? selectedOnline()->id : 0;  // a refresh after an install keeps the focused pack
    rows_ = rows;
    onlineError_ = error;
    loading_ = false;
    int f = 0;
    for (size_t i = 0; i < rows_.size(); ++i)
        if (rows_[i].id == keep) f = static_cast<int>(i);
    setFocus(f);
}

const OnlinePackRow* StagePackScreen::selectedOnline() const {
    if (!online_ || focus_ < 0 || focus_ >= static_cast<int>(rows_.size())) return nullptr;
    return &rows_[static_cast<size_t>(focus_)];
}

std::string StagePackScreen::editDir() const {
    if (online_ || maker_ || focus_ < 0 || focus_ >= static_cast<int>(packs_.size())) return {};
    return packs_[static_cast<size_t>(focus_)].editDir;
}

void StagePackScreen::openMaker(const std::string& name, const std::vector<std::string>& stages, int focus) {
    localFocus_ = focus_;
    maker_ = true;
    makerName_ = name;
    makerBtn_ = 0;
    makerClicked_ = -1;
    busy_.clear();
    scroll_ = 0;
    hoverRow_ = hoverBtn_ = -1;
    anim::snapId(anim::id("pack.scroll"), scroll_);
    rim_.hide();
    setMaker(stages, focus);
}

void StagePackScreen::setMaker(const std::vector<std::string>& stages, int focus) {
    makerStages_ = stages;
    focus_ = 0;
    setFocus(focus);
}

StagePackScreen::Hits StagePackScreen::hits() const {
    const SPL s = spLayout(kit::canvas());
    Hits h;
    h.list = s.list;
    h.back = s.back;
    h.rowH = s.rowH;
    if (maker_) {
        for (int i = 0; i < 4; ++i) h.makerBtn[i] = s.maker[i];
        return h;
    }
    h.play = s.play;
    if (!online_) {
        h.find = s.find;
        if (!editDir().empty()) h.edit = s.edit;
    }
    return h;
}

FRect StagePackScreen::rowRect(int i) const {
    const Hits h = hits();
    return {h.list.x, h.list.y + (static_cast<float>(i) - scroll_) * h.rowH, h.list.w, h.rowH - 2};
}

void StagePackScreen::setFocus(int i) {
    const int n = count();
    if (n == 0) return;
    focus_ = std::clamp(i, 0, n - 1);
    const Hits h = hits();
    const float rows = std::max(1.0f, std::floor(h.list.h / h.rowH));
    if (static_cast<float>(focus_) < scroll_) scroll_ = static_cast<float>(focus_);
    if (static_cast<float>(focus_) > scroll_ + rows - 1) scroll_ = static_cast<float>(focus_) - rows + 1;
    scroll_ = std::clamp(scroll_, 0.0f, std::max(0.0f, static_cast<float>(n) - rows));
}

void StagePackScreen::pointer(int x, int y, bool click) {
    const bool moved = x != lastX_ || y != lastY_;
    lastX_ = x;
    lastY_ = y;
    toKit(x, y, ptrX_, ptrY_);
    const Hits h = hits();
    hoverRow_ = -1;
    hoverBtn_ = h.back.contains(ptrX_, ptrY_)                                    ? 0
                : h.play.w > 0 && h.play.contains(ptrX_, ptrY_) && count() > 0   ? 1
                : h.find.w > 0 && h.find.contains(ptrX_, ptrY_)                  ? 2
                : h.edit.w > 0 && h.edit.contains(ptrX_, ptrY_)                  ? 3
                                                                                 : -1;
    for (int i = 0; maker_ && hoverBtn_ < 0 && i < 4; ++i)  // Edit pack's footer: 10 + button
        if (h.makerBtn[i].contains(ptrX_, ptrY_)) hoverBtn_ = 10 + i;
    if (hoverBtn_ >= 0) {
        if (click) {
            if (hoverBtn_ >= 10) {
                makerBtn_ = hoverBtn_ - 10;
                makerClicked_ = makerBtn_;
            } else {
                (hoverBtn_ == 0 ? backClicked_ : hoverBtn_ == 2 ? findClicked_ : hoverBtn_ == 3 ? editClicked_ : clicked_) = true;
            }
        }
        return;
    }
    if (!h.list.contains(ptrX_, ptrY_) || count() == 0) return;
    const int row = static_cast<int>(std::floor((ptrY_ - h.list.y) / h.rowH + scroll_));
    if (row < 0 || row >= count()) return;
    hoverRow_ = row;
    if ((moved || click) && row != focus_) {
        setFocus(row);
        hoverSound_ = MenuSound::Move;
    }
    if (click && !maker_) clicked_ = true;  // Edit pack: a click on a row only picks it
}

void StagePackScreen::wheel(int dy) {
    if (dy == 0 || count() == 0) return;
    const int before = focus_;
    setFocus(focus_ - dy);
    if (focus_ != before) hoverSound_ = MenuSound::Move;
}

StagePackScreen::Action StagePackScreen::update(const UiInput& in) {
    const bool clicked = clicked_, back = backClicked_, find = findClicked_, edit = editClicked_;
    const int makerClick = makerClicked_;
    clicked_ = backClicked_ = findClicked_ = editClicked_ = false;
    makerClicked_ = -1;
    const std::string hover = hoverSound_;  // a hover / wheel cue from this frame's events, played once
    hoverSound_.clear();
    sound_.clear();
    if (in.cancel || back) {
        if (back) sound_ = MenuSound::Confirm;
        // Back from the online list / Edit pack: the local list again (the caller rescans). A job in progress finishes first.
        if ((online_ || maker_) && busy_.empty()) return Action::Reload;
        return online_ || maker_ ? Action::None : Action::Back;
    }
    if (maker_) {  // Edit pack: Up / Down rows, Left / Right footer button, confirm presses it, L / R move the stage
        if (!busy_.empty()) return Action::None;
        int press = makerClick;
        if (in.confirm && count() > 0) press = makerBtn_;
        if (in.prevTab && count() > 0) press = 0;
        if (in.nextTab && count() > 0) press = 1;
        if (press >= 0 && (count() > 0 || press == 3)) {
            sound_ = MenuSound::Confirm;
            makerCmd_ = static_cast<MakerCmd>(press);
            return Action::MakerCmd;
        }
        if (in.left || in.right) {
            makerBtn_ = (makerBtn_ + (in.left ? 3 : 1)) % 4;
            sound_ = MenuSound::Move;
            return Action::None;
        }
    }
    if (!online_ && !maker_ && edit && !editDir().empty()) {
        sound_ = MenuSound::Confirm;
        return Action::Edit;
    }
    // The footer button (or the pad's Y / the F key: pressFind()) opens Find.
    if (!online_ && !maker_ && find) {
        sound_ = MenuSound::Confirm;
        return Action::Find;
    }
    if ((in.confirm || clicked) && count() > 0 && !maker_) {
        if (online_ && !busy_.empty()) return Action::None;
        sound_ = MenuSound::Confirm;
        return online_ ? Action::Install : Action::Play;
    }
    const int n = count();
    int step = in.up ? -1 : in.down ? 1 : in.prevTab ? -5 : in.nextTab ? 5 : 0;
    if (step != 0 && n > 0) {
        const int before = focus_;
        int to = focus_ + step;
        if (std::abs(step) == 1) to = (to + n) % n;  // a single step wraps; a page step stops at the ends
        setFocus(to);
        if (focus_ != before) {
            sound_ = MenuSound::Move;
            return Action::None;
        }
    }
    sound_ = hover;
    return Action::None;
}

void StagePackScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    kit::loadFonts(r);
    kit::setPixelFont(&skin);
    const kit::Canvas cv = kit::begin(r);
    const kit::Look& lk = kit::look();
    const SPL s = spLayout(cv);
    const int n = count();
    const std::string unit = maker_ ? (n == 1 ? " stage" : " stages") : (n == 1 ? " pack" : " packs");
    const bool layered = paneBegin(r, layer_, openAt_, s.f, online_ ? Icon::Cloud : maker_ ? Icon::Pencil : Icon::Flag,
                                   online_ ? "Find a Stage Pack" : maker_ ? "Edit pack: " + makerName_ : std::string("Select Stage Pack"),
                                   n > 0 ? std::to_string(n) + unit : std::string(), 28, true);

    if (n == 0 && maker_) {  // Edit pack with no stages left
        const float cy = s.f.body.cy();
        kit::icon(r, Icon::Pencil, s.f.win.cx(), cy - 16, 20, lk.textDim);
        kit::text(r, "This stage pack has no stages", s.f.win.cx(), cy - 2, kTitle, lk.text, kit::Align::Center, kit::Weight::Heavy);
        kit::text(r, "In the editor: File > Save to stage pack...", s.f.win.cx(), cy + 10, kBody, lk.textDim, kit::Align::Center);
    } else if (n == 0) {
        const float cy = s.f.body.cy();
        // Online: loading, the server's error (offline, ...), or no packs yet. Local: where pack folders go.
        const char* head = !online_ ? "No stage packs found" : loading_ ? "Loading stage packs..." : !onlineError_.empty() ? "Could not load the stage packs" : "No stage packs on the server yet";
        const std::string body = !online_ ? "Pack folders go in Resources/Map or in your MyLevels folder, or press Find a stage pack."
                                 : loading_ ? std::string() : onlineError_;
        kit::icon(r, online_ ? Icon::Cloud : Icon::Info, s.f.win.cx(), cy - 16, 20, lk.textDim);
        kit::text(r, head, s.f.win.cx(), cy - 2, kTitle, lk.text, kit::Align::Center, kit::Weight::Heavy);
        const auto lines = wrapText(body, kBody, s.f.body.w - 40, kit::Weight::Regular, 3);
        float y = cy + 10;
        for (const std::string& l : lines) {
            kit::text(r, l, s.f.win.cx(), y, kBody, lk.textDim, kit::Align::Center);
            y += kit::lineH(kBody);
        }
    } else {
        // ---- the list
        const float sc = anim::ease(anim::id("pack.scroll"), scroll_, anim::kSnappy);
        const float rows = std::max(1.0f, std::floor(s.list.h / s.rowH));
        const bool bar = static_cast<float>(n) > rows;
        const float barW = bar ? 4.0f : 0.0f;
        {
            Clip clip(r, s.list.inset(-1, 0));
            for (int i = 0; i < n; ++i) {
                const FRect rc{s.list.x, s.list.y + (static_cast<float>(i) - sc) * s.rowH, s.list.w - barW, s.rowH - 2};
                if (rc.b() < s.list.y - 2 || rc.y > s.list.b() + 2) continue;
                const bool foc = i == focus_, hov = i == hoverRow_;
                // One row's text: a local pack, or a pack on the levels server (Beta 7).
                Pack p;
                size_t stageCount = 0;
                if (maker_) {  // Edit pack: "1. Stage name", the first plays first
                    p.name = std::to_string(i + 1) + ".  " + makerStages_[static_cast<size_t>(i)];
                    p.group = i == 0 ? "Plays first" : std::string();
                } else if (online_) {
                    const OnlinePackRow& o = rows_[static_cast<size_t>(i)];
                    p.name = o.name;
                    p.group = o.installed ? "Installed" : o.official ? "Official" : std::string();
                    p.creator = o.creator;
                    stageCount = static_cast<size_t>(std::max(0, o.levels));
                } else {
                    p = packs_[static_cast<size_t>(i)];
                    stageCount = p.stages.size();
                }
                kit::roundFill(r, rc, kit::rCard, foc ? lk.hover : hov ? kit::withAlpha(lk.hover, 0.5f) : kit::withAlpha(lk.panel, 0.55f));
                if (foc) kit::roundFill(r, {rc.x + 1.5f, rc.y + rc.h * 0.2f, 1.5f, rc.h * 0.6f}, 0.75f, lk.accent);
                const float sz = rc.h - 8;
                const FRect tile{rc.x + 5, rc.cy() - sz / 2, sz, sz};
                kit::roundFill(r, tile, kit::rSmall, foc ? kit::withAlpha(lk.accent, 0.22f) : lk.panelAlt);
                kit::icon(r, online_ ? (rows_[static_cast<size_t>(i)].installed ? Icon::Check : Icon::Cloud) : Icon::Flag, tile.cx(), tile.cy(),
                          sz * 0.66f, foc ? lk.accent : lk.icon, foc);
                const float tx = tile.r() + 5;
                const std::string cnt = maker_ ? std::string() : std::to_string(stageCount) + (stageCount == 1 ? " stage" : " stages");
                const float cw = kit::textW(cnt, kSmall, kit::Weight::Bold);
                kit::text(r, cnt, rc.r() - 5, rc.y + 4, kSmall, foc ? lk.accent : lk.textDim, kit::Align::Right, kit::Weight::Bold);
                kit::text(r, kit::fit(p.name, kBody, rc.r() - tx - cw - 12, kit::Weight::Bold), tx, rc.y + 3, kBody, lk.text, kit::Align::Left,
                          kit::Weight::Bold);
                std::string sub = p.group;
                if (!p.creator.empty()) sub += (sub.empty() ? "by " : "  by ") + p.creator;
                kit::text(r, kit::fit(sub, kSmall, rc.r() - tx - 6), tx, rc.y + 3 + kit::lineH(kBody) + (cv.pixel ? 2 : 0), kSmall, lk.textDim);
            }
            if (bar) {
                const FRect track{s.list.r() - 2.2f, s.list.y + 1, 1.6f, s.list.h - 2};
                kit::roundFill(r, track, 0.8f, lk.border);
                const float th = std::max(10.0f, track.h * rows / static_cast<float>(n));
                const float ty = track.y + (track.h - th) * (sc / std::max(1.0f, static_cast<float>(n) - rows));
                kit::roundFill(r, {track.x, ty, track.w, th}, 0.8f, lk.textDim);
            }
            // The one focus rim glides between rows.
            if (focus_ >= 0 && focus_ < n) {
                rim_.to({s.list.x, s.list.y + (static_cast<float>(focus_) - sc) * s.rowH, s.list.w - barW, s.rowH - 2}, !rim_.shown());
                rim_.draw(r, kit::rCard, cv.pixel);
            }
        }
        // ---- the details of the focused pack on the levels server (Beta 7)
        if (online_ && s.wide && focus_ >= 0 && focus_ < n) {
            const OnlinePackRow& o = rows_[static_cast<size_t>(focus_)];
            kit::panel(r, s.detail);
            const FRect in = s.detail.inset(8);
            float y = in.y;
            kit::icon(r, Icon::Cloud, in.x + 5, y + 5.5f, 11, lk.accent, true);
            sectionLabel(r, o.official ? "OFFICIAL STAGE PACK" : "STAGE PACK", in.x + 14, y + 2);
            y += 12;
            for (const std::string& l : wrapText(o.name, 8.0f, in.w, kit::Weight::Heavy, 2)) {
                kit::text(r, l, in.x, y, 8.0f, lk.text, kit::Align::Left, kit::Weight::Heavy);
                y += kit::lineH(8.0f);
            }
            y += 3;
            std::vector<std::pair<std::string, kit::Argb>> chips;
            chips.push_back({std::to_string(o.levels) + (o.levels == 1 ? " stage" : " stages"), lk.ok});
            if (o.downloads > 0) chips.push_back({std::to_string(o.downloads) + (o.downloads == 1 ? " download" : " downloads"), 0});
            if (o.installed) chips.push_back({"Installed", lk.accent});
            y = chipFlow(r, chips, in.x, y, in.w, true) + 3;
            if (!o.creator.empty()) {
                kit::text(r, kit::fit("by " + o.creator, kBody, in.w), in.x, y, kBody, lk.textSoft);
                y += kit::lineH(kBody) + 2;
            }
            if (!o.styles.empty()) {  // the styles it needs; a missing one downloads after the install (missing-pack prompt)
                y += 2;
                sectionLabel(r, "STYLES", in.x, y);
                y += kit::lineH(kSmall) + 1;
                const float lh = kit::lineH(kSmall) + 0.5f;
                for (const std::string& st : o.styles) {
                    if (y + lh > in.b() - kit::lineH(kSmall) - 3) break;
                    const bool missing = std::find(o.missingStyles.begin(), o.missingStyles.end(), st) != o.missingStyles.end();
                    kit::circle(r, in.x + 3, y + lh / 2 - 0.3f, 0.9f, missing ? lk.warn : lk.ok);
                    kit::text(r, kit::fit(StyleCatalog::displayName(st) + (missing ? "  (not installed)" : ""), kSmall, in.w - 8), in.x + 8, y,
                              kSmall, missing ? lk.warn : lk.textSoft);
                    y += lh;
                }
            }
            kit::text(r, kit::fit(o.installed ? "Installed: it is in your stage pack list" : "Install puts it in your stage pack list", kSmall, in.w),
                      in.x, in.b() - kit::lineH(kSmall), kSmall, lk.textDim);
        }
        // ---- Edit pack: what the buttons do
        if (maker_ && s.wide) {
            kit::panel(r, s.detail);
            const FRect in = s.detail.inset(8);
            float y = in.y;
            kit::icon(r, Icon::Pencil, in.x + 5, y + 5.5f, 11, lk.accent, true);
            sectionLabel(r, "YOUR STAGE PACK", in.x + 14, y + 2);
            y += 12;
            for (const std::string& l : wrapText(makerName_, 8.0f, in.w, kit::Weight::Heavy, 2)) {
                kit::text(r, l, in.x, y, 8.0f, lk.text, kit::Align::Left, kit::Weight::Heavy);
                y += kit::lineH(8.0f);
            }
            y += 4;
            const char* lines[] = {"Up / Down: change the play order", "Remove: takes the stage out (your level stays)",
                                   "Upload: shares the pack on the level server", "Add stages from the editor: File > Save to stage pack..."};
            for (const char* t : lines)
                for (const std::string& l : wrapText(t, kSmall, in.w, kit::Weight::Regular, 2)) {
                    if (y + kit::lineH(kSmall) > in.b()) break;
                    kit::text(r, l, in.x, y, kSmall, lk.textSoft);
                    y += kit::lineH(kSmall) + 0.5f;
                }
        }
        // ---- the details of the focused pack
        if (!online_ && !maker_ && s.wide && focus_ >= 0 && focus_ < n) {
            const Pack& p = packs_[static_cast<size_t>(focus_)];
            kit::panel(r, s.detail);
            const FRect in = s.detail.inset(8);
            float y = in.y;
            kit::icon(r, Icon::Flag, in.x + 5, y + 5.5f, 11, lk.accent, true);
            sectionLabel(r, "STAGE PACK", in.x + 14, y + 2);
            y += 12;
            for (const std::string& l : wrapText(p.name, 8.0f, in.w, kit::Weight::Heavy, 2)) {
                kit::text(r, l, in.x, y, 8.0f, lk.text, kit::Align::Left, kit::Weight::Heavy);
                y += kit::lineH(8.0f);
            }
            y += 3;
            std::vector<std::pair<std::string, kit::Argb>> chips;
            if (!p.group.empty()) chips.push_back({p.group, 0});
            chips.push_back({std::to_string(p.stages.size()) + (p.stages.size() == 1 ? " stage" : " stages"), lk.ok});
            y = chipFlow(r, chips, in.x, y, in.w, true) + 3;
            if (!p.creator.empty()) {
                kit::text(r, kit::fit("by " + p.creator, kBody, in.w), in.x, y, kBody, lk.textSoft);
                y += kit::lineH(kBody) + 2;
            }
            const float hintH = kit::lineH(kSmall);
            std::vector<std::string> names;
            for (const std::string& st : p.stages)
                if (!st.empty()) names.push_back(std::filesystem::path(st).stem().string());
            if (!names.empty() && !cv.pixel) {
                y += 2;
                sectionLabel(r, "STAGES", in.x, y);
                y += kit::lineH(kSmall) + 1;
                const float lh = kit::lineH(kSmall) + 0.5f;
                const int fit = std::max(0, static_cast<int>(std::floor((in.b() - hintH - 3 - y) / lh)));
                const int show = static_cast<int>(names.size()) <= fit ? static_cast<int>(names.size()) : std::max(0, fit - 1);
                for (int i = 0; i < show; ++i) {
                    kit::text(r, kit::fit(names[static_cast<size_t>(i)], kSmall, in.w - 8), in.x + 8, y, kSmall, lk.textSoft);
                    kit::circle(r, in.x + 3, y + lh / 2 - 0.3f, 0.9f, lk.textDim);
                    y += lh;
                }
                if (show < static_cast<int>(names.size()) && fit > 0)
                    kit::text(r, "+ " + std::to_string(names.size() - static_cast<size_t>(show)) + " more", in.x + 8, y, kSmall, lk.textDim);
            }
            kit::text(r, kit::fit("Plays from the first stage", kSmall, in.w), in.x, in.b() - hintH, kSmall, lk.textDim);
        }
    }

    // ---- footer: Back, hint, count, Play
    {
        const bool hasPacks = n > 0;
        const OnlinePackRow* sel = selectedOnline();
        float right = s.play.x - 8;
        if (maker_) {  // Edit pack: Up, Down, Remove, Upload (the focused one is primary; Left / Right move it)
            static const uint32_t kIds[4] = {anim::id("pack.up"), anim::id("pack.down"), anim::id("pack.remove"), anim::id("pack.upload")};
            for (int i = 0; i < 4; ++i)
                kit::button(r, kIds[i], s.maker[i], kMakerLabels[i], i == makerBtn_,
                            bi(hoverBtn_ == 10 + i, busy_.empty() && (hasPacks || i == 3)), kMakerIcons[i]);
            right = s.maker[0].x - 8;
        } else if (online_) {
            kit::button(r, anim::id("pack.play"), s.play, sel && sel->installed ? "Again" : "Install", true,
                        bi(hoverBtn_ == 1, hasPacks && busy_.empty()), Icon::Import);
        } else {
            kit::button(r, anim::id("pack.play"), s.play, "Play", true, bi(hoverBtn_ == 1, hasPacks), Icon::Play);
            // Beta 7: the levels server's packs; your own pack's Edit pack
            kit::button(r, anim::id("pack.find"), s.find, kFindLabel, false, bi(hoverBtn_ == 2, true), Icon::Cloud);
            right = s.find.x - 8;
            if (!editDir().empty()) {
                kit::button(r, anim::id("pack.edit"), s.edit, kEditLabel, false, bi(hoverBtn_ == 3, true), Icon::Pencil);
                right = s.edit.x - 8;
            }
        }
        if (!busy_.empty()) {  // an install in progress: its line takes the footer's hint place
            kit::textMid(r, kit::fit(busy_, kSmall, right - s.f.foot.x - kEdge), s.f.foot.x + kEdge, s.f.foot.y, s.f.foot.h, kSmall, lk.accent,
                         kit::Align::Left, kit::Weight::Bold);
            right = s.f.foot.x;  // no hint
        }
        if (hasPacks) {
            const std::string c = std::to_string(focus_ + 1) + " / " + std::to_string(n);
            kit::textMid(r, c, right, s.f.foot.y, s.f.foot.h, kSmall, lk.textDim, kit::Align::Right, kit::Weight::Bold);
            right -= kit::textW(c, kSmall, kit::Weight::Bold) + 10;
        }
        const char* verb = maker_ ? "press" : online_ ? "install" : "play";
        const std::string hint = cv.pixel ? "Up/Down browse, " + Prompt::label(Prompt::Confirm) + " " + verb
                                          : "Up / Down to browse, " + Prompt::tabs() + " skip 5, " + Prompt::label(Prompt::Confirm) + " to " + verb;
        const float hw = kit::textW(hint, kSmall, kit::Weight::Bold);
        const float left = s.f.foot.x + kEdge;
        if (right - left >= hw) kit::textMid(r, hint, left, s.f.foot.y, s.f.foot.h, kSmall, lk.textDim, kit::Align::Left, kit::Weight::Bold);
    }
    paneEnd(r, layer_, layered, openAt_, s.f);
    kit::backButton(r, bi(hoverBtn_ == 0, false), s.f.compact);
    kit::end(r);
}

// ================================================================ Theme Packs (Beta 7)

namespace {
// The Mario Core pack (shared sounds, music and SMB) is listed with the styles it serves.
bool inTab(const std::string& rowKind, const std::string& tabKind) {
    return rowKind == tabKind || (tabKind == "style" && rowKind == "core");
}

struct TPL {
    Frame f;
    FRect strip, list, detail, back, all, select, install, retry, importStyle;
    bool wide = false;
    float rowH = 16;
};
constexpr const char* kFilters[3] = {"All", "Installed", "Not installed"};

TPL tpLayout(const kit::Canvas& cv) {
    TPL s;
    s.f = makeFrame(cv, 372, 214, 28, true);
    s.wide = s.f.win.w >= 320;
    const FRect b = s.f.body.inset(6);
    s.strip = {b.x, b.y, b.w, 14};  // the kind tabs (left) and the filter (right)
    const FRect rest{b.x, b.y + 18, b.w, b.h - 18};
    const float lw = s.wide ? std::round(rest.w * 0.6f) : rest.w;
    s.list = {rest.x, rest.y, lw, rest.h};
    if (s.wide) s.detail = {rest.x + lw + 6, rest.y, rest.w - lw - 6, rest.h};
    s.rowH = kit::lineH(kBody) + (cv.pixel ? 8 : 6);
    const float bh = btnH(cv);
    s.back = kit::backRect(s.f.compact);
    const float iw = btnW("Install (000)", true), sw = btnW("Select all", true), aw = btnW("Install all", true);
    s.install = {s.f.foot.r() - kEdge - iw, s.f.foot.cy() - bh / 2, iw, bh};
    s.select = {s.install.x - 6 - sw, s.install.y, sw, bh};
    s.all = {s.select.x - 6 - aw, s.install.y, aw, bh};
    s.retry = s.install;
#if defined(_WIN32) || defined(__ANDROID__)
    s.importStyle = {s.f.foot.x + kEdge, s.install.y, btnW("Import style", true), bh};
#endif
    return s;
}

std::string sizeText(uint64_t b) {
    char buf[32];
    if (b >= 1024ull * 1024) std::snprintf(buf, sizeof buf, "%.1f MB", static_cast<double>(b) / (1024.0 * 1024.0));
    else std::snprintf(buf, sizeof buf, "%llu KB", static_cast<unsigned long long>((b + 1023) / 1024));
    return buf;
}
}  // namespace

void ThemePacksScreen::open() {
    importClicked_ = false;
    rows_.clear();
    checked_.clear();
    loading_ = true;
    error_.clear();
    pending_.clear();
    focus_ = 0;
    zone_ = 0;
    btnFocus_ = 3;
    scroll_ = 0;
    hoverRow_ = hoverBtn_ = -1;
    backClicked_ = installClicked_ = allClicked_ = selectClicked_ = retryClicked_ = false;
    toggleRow_ = tabClicked_ = filterClicked_ = -1;
    openAt_ = anim::now();
    rim_.hide();
    hoverSound_.clear();
    sound_.clear();
}

void ThemePacksScreen::setList(const std::vector<ThemePackRow>& rows, const std::vector<Tab>& tabs, const std::string& error) {
    rows_ = rows;
    checked_.assign(rows_.size(), false);
    tabs_ = tabs;
    if (tabs_.empty()) tabs_ = {{"style", "Styles"}, {"costume", "Costumes"}, {"icons", "Icons"}, {"music", "Music"}, {"levels", "Stages"}};
    tab_ = std::clamp(tab_, 0, static_cast<int>(tabs_.size()) - 1);
    loading_ = false;
    error_ = error;
    focus_ = 0;
    scroll_ = 0;
}

void ThemePacksScreen::markInstalled(const std::vector<std::string>& ids) {
    if (ids.empty()) return;
    int removedBefore = 0;
    bool shrank = false;
    int visible = 0;
    for (size_t i = 0; i < rows_.size(); ++i) {
        const bool shownMissing = filter_ == 2 && !rows_[i].present() && inTab(rows_[i].kind, tabs_[tab_].kind);
        if (!rows_[i].installed && std::find(ids.begin(), ids.end(), rows_[i].id) != ids.end()) {
            if (shownMissing) {
                shrank = true;
                if (visible < focus_) ++removedBefore;
            }
            rows_[i].installed = true;
            rows_[i].outdated = false;
            rows_[i].fromFile = false;  // downloaded from the signed list now
            checked_[i] = false;
        }
        if (shownMissing) ++visible;
    }
    if (shrank) setFocus(focus_ - removedBefore);
}

SDL_Texture* ThemePacksScreen::iconFor(SDL_Renderer* r, const std::string& id) const {
    if (const auto t = iconTex_.find(id); t != iconTex_.end()) return t->second;
    const auto f = iconFiles_.find(id);
    if (f == iconFiles_.end()) return nullptr;  // not downloaded (yet): asked again next frame
    SDL_Texture* tex = IMG_LoadTexture(r, f->second.c_str());
    if (tex) SDL_SetTextureScaleMode(tex, SDL_ScaleModeNearest);  // pixel art
    iconTex_[id] = tex;  // kept for the session (a few KB each)
    return tex;
}

void ThemePacksScreen::drawIcon(SDL_Renderer* r, const std::string& id, const FRect& box) const {
    SDL_Texture* tex = iconFor(r, id);
    if (!tex) return;
    const float a = anim::fade(anim::id("tp.icon", static_cast<uint32_t>(std::hash<std::string>{}(id))), 1.0f, 0.18f);
    SDL_SetTextureAlphaMod(tex, static_cast<Uint8>(255 * std::clamp(a, 0.0f, 1.0f)));
    const SDL_FRect d{box.x, box.y, box.w, box.h};
    SDL_RenderCopyF(r, tex, nullptr, &d);
    SDL_SetTextureAlphaMod(tex, 255);
}

std::vector<int> ThemePacksScreen::shown() const {
    std::vector<int> out;
    const std::string kind = tabs_.empty() ? std::string() : tabs_[static_cast<size_t>(tab_)].kind;
    for (size_t i = 0; i < rows_.size(); ++i) {
        const ThemePackRow& r = rows_[i];
        if (!inTab(r.kind, kind)) continue;
        if ((filter_ == 1 && !r.present()) || (filter_ == 2 && r.present())) continue;
        out.push_back(static_cast<int>(i));
    }
    return out;
}

int ThemePacksScreen::installedIn(const std::string& kind, int* total) const {
    int n = 0, t = 0;
    for (const ThemePackRow& r : rows_)
        if (inTab(r.kind, kind)) {
            ++t;
            if (r.present()) ++n;
        }
    if (total) *total = t;
    return n;
}

ThemePacksScreen::Hits ThemePacksScreen::hits() const {
    const TPL s = tpLayout(kit::canvas());
    Hits h;
    h.list = s.list;
    h.back = s.back;
    h.rowH = s.rowH;
    h.importStyle = s.importStyle;
    if (!error_.empty() && rows_.empty()) {
        h.retry = s.retry;
        return h;
    }
    if (!loading_) {
        h.all = s.all;
        h.select = s.select;
        h.install = s.install;
        h.tabs = tabRects_;
        float x = s.strip.r();
        for (int i = 2; i >= 0; --i) {  // the filter, right-aligned in the strip (draw() uses the same rects)
            const float w = kit::textW(kFilters[i], kSmall, kit::Weight::Bold) + 8;
            x -= w;
            h.filters.insert(h.filters.begin(), FRect{x, s.strip.y, w, s.strip.h});
            x -= 2;
        }
    }
    return h;
}

void ThemePacksScreen::setFocus(int i) {
    const int n = static_cast<int>(shown().size());
    if (n == 0) { focus_ = 0; scroll_ = 0; return; }
    focus_ = std::clamp(i, 0, n - 1);
    const Hits h = hits();
    const float rows = std::max(1.0f, std::floor(h.list.h / h.rowH));
    if (static_cast<float>(focus_) < scroll_) scroll_ = static_cast<float>(focus_);
    if (static_cast<float>(focus_) > scroll_ + rows - 1) scroll_ = static_cast<float>(focus_) - rows + 1;
    scroll_ = std::clamp(scroll_, 0.0f, std::max(0.0f, static_cast<float>(n) - rows));
}

void ThemePacksScreen::pointer(int x, int y, bool click) {
    toKit(x, y, ptrX_, ptrY_);
    const Hits h = hits();
    hoverRow_ = -1;
    auto in = [&](const FRect& r) { return r.w > 0 && r.contains(ptrX_, ptrY_); };
    hoverBtn_ = in(h.back) ? 0 : in(h.all) ? 1 : in(h.select) ? 2 : in(h.install) ? 3 : in(h.retry) ? 4 : in(h.importStyle) ? 5 : -1;
    if (hoverBtn_ == 5) { if (click) pressImport(); return; }
    if (hoverBtn_ >= 0) {
        if (click) (hoverBtn_ == 0 ? backClicked_ : hoverBtn_ == 1 ? allClicked_ : hoverBtn_ == 2 ? selectClicked_ : hoverBtn_ == 3 ? installClicked_ : retryClicked_) = true;
        return;
    }
    for (size_t i = 0; i < h.tabs.size(); ++i)
        if (in(h.tabs[i])) { if (click) tabClicked_ = static_cast<int>(i); return; }
    for (size_t i = 0; i < h.filters.size(); ++i)
        if (in(h.filters[i])) { if (click) filterClicked_ = static_cast<int>(i); return; }
    const int n = static_cast<int>(shown().size());
    if (!h.list.contains(ptrX_, ptrY_) || n == 0) return;
    const int row = static_cast<int>(std::floor((ptrY_ - h.list.y) / h.rowH + scroll_));
    if (row < 0 || row >= n) return;
    hoverRow_ = row;
    // A pointer passing over the list must not change the pack being read.
    if (!click) return;
    zone_ = 0;
    setFocus(row);
    const auto& pack = rows_[shown()[row]];
    // Installed styles have a separate Make copy action at the right edge.
    if (pack.installed && pack.kind == "style" &&
        ptrX_ < h.list.r() - kit::textW("Make copy", kSmall, kit::Weight::Bold) - 14) {
        hoverSound_ = MenuSound::Move;
        return;
    }
    toggleRow_ = row;
}

void ThemePacksScreen::wheel(int dy) {
    if (dy == 0) return;
    const Hits h = hits();
    const float rows = std::max(1.0f, std::floor(h.list.h / h.rowH));
    const float end = std::max(0.0f, static_cast<float>(shown().size()) - rows);
    scroll_ = std::clamp(scroll_ - static_cast<float>(dy), 0.0f, end);
    hoverRow_ = -1;
}

ThemePacksScreen::Action ThemePacksScreen::update(const UiInput& in) {
    const bool import = importClicked_;
    importClicked_ = false;
    const bool back = backClicked_, inst = installClicked_, all = allClicked_, sel = selectClicked_, retry = retryClicked_;
    const int toggle = toggleRow_, tab = tabClicked_, filt = filterClicked_;
    backClicked_ = installClicked_ = allClicked_ = selectClicked_ = retryClicked_ = false;
    toggleRow_ = tabClicked_ = filterClicked_ = -1;
    const std::string hover = hoverSound_;
    hoverSound_.clear();
    sound_.clear();
    if (in.cancel || back) {
        if (back) sound_ = MenuSound::Confirm;
        return Action::Back;  // a download carries on in the background (the toast says when it is done)
    }
#if defined(_WIN32) || defined(__ANDROID__)
    if (import && busy_.empty()) return Action::ImportStyle;
#else
    (void)import;
#endif
    if (retry || (in.confirm && !loading_ && rows_.empty() && !error_.empty())) {
        sound_ = MenuSound::Confirm;
        return Action::Retry;
    }
    if (loading_ || rows_.empty()) { sound_ = hover; return Action::None; }
    const std::vector<int> vis = shown();
    // D-pad zones (TV box test, N-12): a remote has no Y / L / R, so the tabs (above the list) and the footer's Install all /
    // Select all / Install (below it) are reached with Up / Down and stepped with Left / Right; OK presses.
    if ((zone_ == 1 || zone_ == 2) && (in.prevTab || in.nextTab)) zone_ = 0;  // review: L / R still change the tab from any zone
    if (zone_ == 2) {  // the kind tabs
        const int nt = static_cast<int>(tabs_.size());
        if (in.up) { zone_ = 1; btnFocus_ = 3; sound_ = MenuSound::Move; return Action::None; }
        if (in.left || in.right) {
            tab_ = (tab_ + (in.left ? nt - 1 : 1)) % nt;
            focus_ = 0;
            scroll_ = 0;
            sound_ = MenuSound::Move;
            return Action::None;
        }
        if (in.down || in.confirm) { zone_ = 0; sound_ = MenuSound::Move; return Action::None; }
        if (tab < 0 && filt < 0 && toggle < 0 && !inst && !all && !sel) { sound_ = hover; return Action::None; }
        zone_ = 0;  // a click elsewhere: back to the list
    } else if (zone_ == 1) {  // the footer buttons
        if (in.down) { zone_ = 2; sound_ = MenuSound::Move; return Action::None; }
        if (in.left || in.right) {
            const int nb = std::clamp(btnFocus_ + (in.left ? -1 : 1), hits().importStyle.w > 0 ? 0 : 1, 3);
            if (nb != btnFocus_) { btnFocus_ = nb; sound_ = MenuSound::Move; }
            return Action::None;
        }
        if (in.up) { zone_ = 0; sound_ = MenuSound::Move; return Action::None; }
        if (in.confirm) {
            if (btnFocus_ == 0) pressImport();
            else if (btnFocus_ == 2) selectClicked_ = true;
            else if (btnFocus_ == 1) allClicked_ = true;
            else installClicked_ = true;
            const Action a = update(UiInput{});  // the same path as a click on that button
            zone_ = 1;  // the focus stays on the button pressed
            return a;
        }
        if (tab < 0 && filt < 0 && toggle < 0 && !inst && !all && !sel) { sound_ = hover; return Action::None; }
        zone_ = 0;
    } else if (in.right && focus_ >= 0 && focus_ < static_cast<int>(vis.size()) && checked_[vis[focus_]]) {
        // No Y button on a TV remote. Jump directly to Install, leaving the list position intact.
        zone_ = 1;
        btnFocus_ = 3;
        sound_ = MenuSound::Move;
        return Action::None;
    } else if (in.up && (vis.empty() || focus_ == 0)) {  // review: an empty filter list still reaches the tabs
        zone_ = 2;
        sound_ = MenuSound::Move;
        return Action::None;
    } else if (vis.empty() ? in.down : (in.down && focus_ == static_cast<int>(vis.size()) - 1)) {
        zone_ = 1;
        sound_ = MenuSound::Move;
        return Action::None;
    }
    // Tabs: L / R or a click. Filter: Left / Right or a click.
    int newTab = tab;
    if (in.prevTab) newTab = (tab_ + static_cast<int>(tabs_.size()) - 1) % static_cast<int>(tabs_.size());
    if (in.nextTab) newTab = (tab_ + 1) % static_cast<int>(tabs_.size());
    if (newTab >= 0 && newTab != tab_) {
        tab_ = newTab;
        focus_ = 0;
        scroll_ = 0;
        sound_ = MenuSound::Move;
        return Action::None;
    }
    int newFilter = filt;
    if (in.left) newFilter = (filter_ + 2) % 3;
    if (in.right) newFilter = (filter_ + 1) % 3;
    if (newFilter >= 0 && newFilter != filter_) {
        filter_ = newFilter;
        focus_ = 0;
        scroll_ = 0;
        sound_ = MenuSound::Move;
        return Action::None;
    }
    // Tick: confirm on the focused row, or a click on a row (installed rows have nothing to tick).
    const int t = toggle >= 0 ? toggle : (in.confirm && !vis.empty() ? focus_ : -1);
    if (t >= 0 && t < static_cast<int>(vis.size())) {
        const size_t i = static_cast<size_t>(vis[static_cast<size_t>(t)]);
        if (!rows_[i].installed) {
            checked_[i] = !checked_[i];
            sound_ = MenuSound::Confirm;
        } else if (busy_.empty() && rows_[i].kind == "style") {
            copyId_ = rows_[i].id;
            sound_ = MenuSound::Confirm;
            return Action::CopyStyle;
        }
        return Action::None;
    }
    if (sel) {  // Select all / Clear: every not-installed row in the list shown
        bool any = false;
        for (int v : vis) any = any || (!rows_[static_cast<size_t>(v)].installed && !checked_[static_cast<size_t>(v)]);
        for (int v : vis)
            if (!rows_[static_cast<size_t>(v)].installed) checked_[static_cast<size_t>(v)] = any;
        sound_ = MenuSound::Confirm;
        return Action::None;
    }
    if ((inst || all) && busy_.empty()) {
        pending_.clear();
        const std::string kind = tabs_[static_cast<size_t>(tab_)].kind;
        for (size_t i = 0; i < rows_.size(); ++i)
            if (!rows_[i].installed && (all ? inTab(rows_[i].kind, kind) : static_cast<bool>(checked_[i]))) pending_.push_back(rows_[i].id);
        if (pending_.empty()) return Action::None;
        sound_ = MenuSound::Confirm;
        return Action::Install;
    }
    const int n = static_cast<int>(vis.size());
    const int step = in.up ? -1 : in.down ? 1 : 0;
    if (step != 0 && n > 0) {
        const int before = focus_;
        setFocus((focus_ + step + n) % n);
        if (focus_ != before) { sound_ = MenuSound::Move; return Action::None; }
    }
    sound_ = hover;
    return Action::None;
}

void ThemePacksScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    kit::loadFonts(r);
    kit::setPixelFont(&skin);
    const kit::Canvas cv = kit::begin(r);
    const kit::Look& lk = kit::look();
    const TPL s = tpLayout(cv);
    const std::string kind = tabs_.empty() ? std::string() : tabs_[static_cast<size_t>(tab_)].kind;
    int total = 0;
    const int have = installedIn(kind, &total);
    const std::string tag = loading_ || rows_.empty() ? std::string() : std::to_string(have) + " / " + std::to_string(total) + " installed";
    const bool layered = paneBegin(r, layer_, openAt_, s.f, Icon::Import, "Theme Packs", tag, 28);
    const auto vis = shown();

    if (loading_ || rows_.empty()) {
        const float cy = s.f.body.cy();
        const char* head = loading_ ? "Loading the pack list..." : "Could not load the pack list";
        kit::icon(r, Icon::Cloud, s.f.win.cx(), cy - 16, 20, lk.textDim);
        kit::text(r, head, s.f.win.cx(), cy - 2, kTitle, lk.text, kit::Align::Center, kit::Weight::Heavy);
        if (!loading_)
            kit::text(r, kit::fit(error_, kBody, s.f.body.w - 40), s.f.win.cx(), cy + 10, kBody, lk.textDim, kit::Align::Center);
    } else {
        // ---- kind tabs + filter
        std::vector<kit::TabItem> items;
        for (const Tab& t : tabs_) items.push_back({t.label, Icon::None});
        tabRects_.clear();
        kit::tabs(r, anim::id("tp.tabs"), s.strip, items, tab_, -1, &tabRects_, kSmall, false, zone_ == 2);  // N-12: D-pad focus
        const Hits h = hits();
        for (size_t i = 0; i < h.filters.size(); ++i) {
            const bool on = static_cast<int>(i) == filter_;
            const FRect& fr = h.filters[i];
            kit::roundFill(r, fr, fr.h / 2, on ? lk.accent : kit::withAlpha(lk.panel, 0.6f));
            kit::textMid(r, kFilters[i], fr.cx(), fr.y, fr.h, kSmall, on ? lk.accentText : lk.textDim, kit::Align::Center, kit::Weight::Bold);
        }
        // ---- rows
        const int n = static_cast<int>(vis.size());
        if (n == 0) {
            kit::text(r, filter_ == 1 ? "None installed yet: tick some and press Install." : "Everything here is installed!", s.list.cx(),
                      s.list.y + 20, kBody, lk.textDim, kit::Align::Center);
        }
        const float sc = scroll_;  // draw and hit-test the same row even during rapid wheel input
        {
            Clip clip(r, s.list.inset(-1, 0));
            for (int k = 0; k < n; ++k) {
                const FRect rc{s.list.x, s.list.y + (static_cast<float>(k) - sc) * s.rowH, s.list.w - 4, s.rowH - 2};
                if (rc.b() < s.list.y - 2 || rc.y > s.list.b() + 2) continue;
                const ThemePackRow& row = rows_[static_cast<size_t>(vis[static_cast<size_t>(k)])];
                const bool foc = zone_ == 0 && k == focus_, hov = k == hoverRow_, on = checked_[static_cast<size_t>(vis[static_cast<size_t>(k)])];
                kit::roundFill(r, rc, kit::rCard, foc ? lk.hover : hov ? kit::withAlpha(lk.hover, 0.5f) : kit::withAlpha(lk.panel, 0.55f));
                // The check mark (installed rows show a green tick and cannot be ticked).
                const float bs = rc.h - 6;
                const FRect box{rc.x + 4, rc.cy() - bs / 2, bs, bs};
                if (row.installed) {
                    kit::roundFill(r, box, 1.5f, kit::withAlpha(lk.ok, 0.25f));
                    kit::icon(r, Icon::Check, box.cx(), box.cy(), bs * 0.8f, lk.ok, true);
                } else {
                    kit::roundFill(r, box, 1.5f, on ? lk.accent : lk.panelAlt);
                    kit::roundFrame(r, box, 1.5f, 0.6f, on ? lk.accent : lk.border);
                    if (on) kit::icon(r, Icon::Check, box.cx(), box.cy(), bs * 0.8f, lk.accentText, true);
                }
                // The pack's picture (downloaded with the list), then its name.
                const float ps = rc.h - 2;
                const FRect pic{box.r() + 4, rc.cy() - ps / 2, ps, ps};
                kit::roundFill(r, pic, 1.5f, kit::withAlpha(lk.panelAlt, 0.8f));
                drawIcon(r, row.id, pic);
                const std::string right = row.installed && row.kind == "style" ? "Make copy"
                                        : row.outdated ? "Update " + sizeText(row.size) : row.fromFile ? std::string("From file")
                                        : row.installed ? std::string("Installed") : sizeText(row.size);
                const float rw = kit::textW(right, kSmall, kit::Weight::Bold);
                kit::textMid(r, right, rc.r() - 5, rc.y, rc.h, kSmall, row.installed ? lk.ok : lk.textDim, kit::Align::Right, kit::Weight::Bold);
                kit::textMid(r, kit::fit(row.name, kBody, rc.r() - pic.r() - rw - 16, kit::Weight::Bold), pic.r() + 5, rc.y, rc.h, kBody, lk.text,
                             kit::Align::Left, kit::Weight::Bold);
            }
            if (focus_ >= 0 && focus_ < n) {
                rim_.to({s.list.x, s.list.y + (static_cast<float>(focus_) - sc) * s.rowH, s.list.w - 4, s.rowH - 2}, !rim_.shown());
                rim_.draw(r, kit::rCard, cv.pixel);
            }
        }
        // ---- the focused pack
        if (s.wide && focus_ >= 0 && focus_ < n) {
            const ThemePackRow& row = rows_[static_cast<size_t>(vis[static_cast<size_t>(focus_)])];
            kit::panel(r, s.detail);
            const FRect inr = s.detail.inset(8);
            float y = inr.y;
            sectionLabel(r, tabs_[static_cast<size_t>(tab_)].label, inr.x, y);
            y += 10;
            for (const std::string& l : wrapText(row.name, 8.0f, inr.w, kit::Weight::Heavy, 2)) {
                kit::text(r, l, inr.x, y, 8.0f, lk.text, kit::Align::Left, kit::Weight::Heavy);
                y += kit::lineH(8.0f);
            }
            y += 3;
            std::vector<std::pair<std::string, kit::Argb>> chips;
            if (row.fromFile) chips.push_back({"Installed from file", lk.accent});  // not from the signed list
            if (!row.fromFile || row.outdated)
                chips.push_back({row.installed ? "Installed" : row.outdated ? "Update available" : "Not installed", row.installed ? lk.ok : lk.warn});
            chips.push_back({sizeText(row.size), 0});
            y = chipFlow(r, chips, inr.x, y, inr.w, true) + 4;
            // The big picture: as wide as the panel allows, square (the icons are 96 x 96), leaving room for the text.
            if (iconFor(r, row.id)) {
                const float big = std::min({inr.w, inr.b() - y - 4 * kit::lineH(kSmall), 96.0f});
                if (big >= 24) {
                    const FRect pic{inr.x, y, big, big};
                    kit::roundFill(r, pic.inset(-1), 2.0f, kit::withAlpha(lk.border, 0.6f));
                    drawIcon(r, row.id, pic);
                    y += big + 5;
                }
            }
            for (const std::string& l : wrapText(row.description, kSmall, inr.w, kit::Weight::Regular, 5)) {
                kit::text(r, l, inr.x, y, kSmall, lk.textSoft);
                y += kit::lineH(kSmall) + 0.5f;
            }
            if (kind == "costume")
                kit::text(r, kit::fit("Costumes are optional: levels play without them", kSmall, inr.w), inr.x, inr.b() - kit::lineH(kSmall),
                          kSmall, lk.textDim);
        }
    }

    // ---- footer
    {
        float left = s.f.foot.x + kEdge;
        if (s.importStyle.w > 0) {
            auto st = bi(hoverBtn_ == 5, false, !busy_.empty());
            st.focused = zone_ == 1 && btnFocus_ == 0;
            kit::button(r, anim::id("tp.importStyle"), s.importStyle, "Import style", false, st, Icon::Folder);
            left = s.importStyle.r() + 6;
        }
        if (!error_.empty() && rows_.empty()) {
            kit::button(r, anim::id("tp.retry"), s.retry, "Try again", true, bi(hoverBtn_ == 4, true), Icon::Reset);
        } else if (!loading_) {
            int nChecked = 0;
            for (size_t i = 0; i < rows_.size(); ++i) nChecked += checked_[i] && !rows_[i].installed ? 1 : 0;
            const bool idle = busy_.empty();
            // N-12: the D-pad's footer focus shows as the kit focus ring
            auto padOn = [&](int b) { return zone_ == 1 && btnFocus_ == b; };
            kit::Interact allSt = bi(hoverBtn_ == 1, false, !idle || have == total), selSt = bi(hoverBtn_ == 2, false),
                          instSt = bi(hoverBtn_ == 3, false, !idle || nChecked == 0);
            allSt.focused = padOn(1);
            selSt.focused = padOn(2);
            instSt.focused = padOn(3);
            kit::button(r, anim::id("tp.all"), s.all, "Install all", false, allSt, Icon::Import);
            const auto& visible = vis;
            const bool clear = std::any_of(visible.begin(), visible.end(), [&](int i) { return checked_[i]; }) &&
                               std::all_of(visible.begin(), visible.end(), [&](int i) { return rows_[i].installed || checked_[i]; });
            kit::button(r, anim::id("tp.select"), s.select, clear ? "Clear" : "Select all", false, selSt, Icon::Check);
            kit::button(r, anim::id("tp.install"), s.install, "Install (" + std::to_string(nChecked) + ")", true, instSt, Icon::Import);
            const float right = s.all.x - 8;
            const auto ok = Prompt::label(Prompt::Confirm);
            const bool onChecked = focus_ >= 0 && focus_ < static_cast<int>(visible.size()) && checked_[visible[focus_]];
            std::string line = ok + " select   " + (PadPrompts::tvBox ? "Up to tabs" : Prompt::tabs() + " tabs");
            if (!idle) line = busy_;
            else if (zone_ == 1) line = ok + " confirm   Up to list";
            else if (zone_ == 2) line = "Left / Right tabs   Up to actions";
            else if (nChecked > 0) {
                if (PadPrompts::tvBox) line = onChecked ? "Right to Install" : ok + " select   Up to tabs";
                else line = Prompt::label(Prompt::Alt2, "I") + " install" + (onChecked ? "   Right to Install" : "   " + ok + " select");
            }
            kit::textMid(r, kit::fit(line, kSmall, right - left), left, s.f.foot.y, s.f.foot.h, kSmall, busy_.empty() ? lk.textDim : lk.accent,
                         kit::Align::Left, kit::Weight::Bold);
        }
    }
    paneEnd(r, layer_, layered, openAt_, s.f);
    kit::backButton(r, bi(hoverBtn_ == 0, false), s.f.compact);
    kit::end(r);
}

// ================================================================ Challenge layout

namespace {
struct CHL {
    Frame f;
    FRect setup, board, diffRow, modeRow, hdRow, diffCtl, modeCtl, back, start, lan;
    bool wide = false, diffStep = false, modeStep = false;
    float chipsY = 0;
};

CHL chLayout(const kit::Canvas& cv) {
    CHL c;
    c.f = makeFrame(cv, 384, 212, 28, true);
    c.wide = c.f.win.w >= 340;
    const FRect b = c.f.body.inset(6);
    if (c.wide) {
        const float sw = std::round(b.w * 0.55f);
        c.setup = {b.x, b.y, sw, b.h};
        c.board = {b.x + sw + 6, b.y, b.w - sw - 6, b.h};
    } else {
        const float sh = std::round(b.h * 0.62f);
        c.setup = {b.x, b.y, b.w, sh};
        c.board = {b.x, b.y + sh + 4, b.w, b.h - sh - 4};
    }
    const FRect in = c.setup.inset(8, 6);
    const float lab = kit::lineH(kSmall), ctl = cv.pixel ? 16.0f : 17.0f;
    const float rowH = lab + 3 + ctl + (cv.pixel ? 6 : 9);
    float y = in.y;
    c.diffRow = {in.x - 3, y, in.w + 6, rowH};
    c.diffStep = kit::segmentedWidth({"Easy", "Normal", "Hard", "Hell"}, 13.0f / 3) > in.w;
    c.diffCtl = {in.x, y + lab + 3, c.diffStep ? in.w : kit::segmentedWidth({"Easy", "Normal", "Hard", "Hell"}, 13.0f / 3), ctl};
    y += rowH + 4;
    c.modeRow = {in.x - 3, y, in.w + 6, rowH};
    c.modeStep = kit::segmentedWidth({"Lives", "One life"}, 13.0f / 3) > in.w;
    c.modeCtl = {in.x, y + lab + 3, c.modeStep ? in.w : kit::segmentedWidth({"Lives", "One life"}, 13.0f / 3), ctl};
    y += rowH + 2;
    c.hdRow = {in.x - 3, y, in.w + 6, kit::kSwitchH + 5};  // one line: the name and its switch
    y += c.hdRow.h + 4;
    c.chipsY = y;
    const float bh = btnH(cv);
    const float sw = btnW("Play", true);
    c.back = kit::backRect(c.f.compact);  // the shared Back (top-left corner)
    c.start = {c.f.foot.r() - kEdge - sw, c.f.foot.cy() - bh / 2, sw, bh};
    const float lw = btnW("LAN race", true) + 6;
    c.lan = {c.start.x - lw - 6, c.start.y, lw, bh};
    return c;
}
}  // namespace

// ================================================================ ChallengeScreen

void ChallengeScreen::open(const ChallengeRecords* records, bool noHd, bool lan) {
    lan_ = lan;
    records_ = records;
    noHd_ = noHd;
    menu_ = UiMenu{};
    menu_.wrap = true;
    for (int i = 0; i <= (lan_ ? kLan : kBack); ++i) menu_.add("");
    relabel();
    menu_.setFocus(kStart);
    clicked_ = -1;
    hits_.valid = false;
    openAt_ = anim::now();
    rim_.hide();
    hoverSound_.clear();
    sound_.clear();
}

void ChallengeScreen::relabel() {
    if (menu_.items.size() <= kBack) return;
    menu_.items[kNoHd].label = noHd_ ? "No HD styles: on" : "No HD styles: off";
    menu_.items[kDifficulty].label = std::string("< ") + challengeDifficultyName(diff_) + " >";
    menu_.items[kLifeMode].label = std::string("< ") + challengeLifeModeName(mode_) + " >";
    menu_.items[kStart].label = "Play";
    if (lan_) menu_.items[kLan].label = "LAN race";
    menu_.items[kBack].label = "Back";
}

void ChallengeScreen::change(int row, int dir) {
    if (row == kDifficulty) diff_ = static_cast<ChallengeDifficulty>((int(diff_) + dir + kChallengeDifficulties) % kChallengeDifficulties);
    else if (row == kLifeMode) mode_ = mode_ == ChallengeLifeMode::Lives ? ChallengeLifeMode::OneLife : ChallengeLifeMode::Lives;
    else if (row == kNoHd) noHd_ = !noHd_;
    else return;
    relabel();
    sound_ = MenuSound::Move;
}

void ChallengeScreen::choose(int row, int index) {
    if (row == kDifficulty) {
        const ChallengeDifficulty d = static_cast<ChallengeDifficulty>(std::clamp(index, 0, kChallengeDifficulties - 1));
        if (d == diff_) return;
        diff_ = d;
    } else if (row == kLifeMode) {
        const ChallengeLifeMode m = index == 0 ? ChallengeLifeMode::Lives : ChallengeLifeMode::OneLife;
        if (m == mode_) return;
        mode_ = m;
    } else {
        return;
    }
    relabel();
    sound_ = MenuSound::Move;
}

void ChallengeScreen::pointer(int x, int y, bool click) {
    const bool moved = x != lastX_ || y != lastY_;
    lastX_ = x;
    lastY_ = y;
    toKit(x, y, ptrX_, ptrY_);
    const CHL c = chLayout(kit::canvas());
    int row = -1, code = 0;
    if (c.back.contains(ptrX_, ptrY_)) row = kBack;
    else if (c.start.contains(ptrX_, ptrY_)) row = kStart;
    else if (lan_ && c.lan.contains(ptrX_, ptrY_)) row = kLan;
    else if (c.diffRow.contains(ptrX_, ptrY_)) row = kDifficulty;
    else if (c.modeRow.contains(ptrX_, ptrY_)) row = kLifeMode;
    else if (c.hdRow.contains(ptrX_, ptrY_)) row = kNoHd;
    if (row < 0) return;
    if (row == kDifficulty || row == kLifeMode) {
        const FRect ctl = row == kDifficulty ? c.diffCtl : c.modeCtl;
        const bool step = row == kDifficulty ? c.diffStep : c.modeStep;
        if (ctl.contains(ptrX_, ptrY_)) {
            if (step) {
                code = ptrX_ < ctl.cx() ? 100 : 101;
            } else {
                const std::vector<std::string> opts = row == kDifficulty ? std::vector<std::string>{"Easy", "Normal", "Hard", "Hell"}
                                                                           : std::vector<std::string>{"Lives", "One life"};
                float px = ctl.x + 1;
                for (size_t i = 0; i < opts.size(); ++i) {
                    const float w = kit::textW(opts[i], 13.0f / 3, kit::Weight::Bold) + 2 * 14.0f / 3;
                    if (ptrX_ >= px && ptrX_ < px + w) code = static_cast<int>(i) + 1;
                    px += w;
                }
            }
        }
    }
    if ((moved || click) && row != menu_.focus()) {
        menu_.setFocus(row);
        hoverSound_ = MenuSound::Move;
    }
    if (click) clicked_ = row | (code << 8);
}

ChallengeScreen::Action ChallengeScreen::update(const UiInput& in) {
    const int clicked = clicked_;
    clicked_ = -1;
    const std::string hover = hoverSound_;  // played once
    hoverSound_.clear();
    sound_.clear();
    if (clicked >= 0) {
        const int row = clicked & 0xFF, code = clicked >> 8;
        if (row == kDifficulty || row == kLifeMode) {
            if (code >= 100) change(row, code == 100 ? -1 : 1);
            else if (code > 0) choose(row, code - 1);
            else change(row, 1);
            return Action::None;
        }
        if (row == kNoHd) { change(row, 1); return Action::None; }
        sound_ = MenuSound::Confirm;
        return row == kStart ? Action::Start : row == kLan ? Action::Lan : Action::Back;
    }
    sound_ = hover;
    const int f = menu_.focus();
    if ((in.left || in.right) && (f == kDifficulty || f == kLifeMode || f == kNoHd)) {
        change(f, in.left ? -1 : 1);
        return Action::None;
    }
    if ((in.left || in.right) && (f == kStart || f == kBack || f == kLan)) {
        const bool stepToLan = lan_ && ((f == kStart && in.left) || (f == kBack && in.right));
        const int to = stepToLan ? kLan : in.left ? kBack : kStart;
        if (to != f) {
            menu_.setFocus(to);
            sound_ = MenuSound::Move;
        }
        return Action::None;
    }
    if (in.left || in.right) return Action::None;
    const UiMenu::Event e = menu_.update(in);
    if (e == UiMenu::Event::Cancelled) return Action::Back;
    cue(e);
    if (e != UiMenu::Event::Activated) return Action::None;
    if (f == kDifficulty || f == kLifeMode || f == kNoHd) { change(f, 1); return Action::None; }
    return f == kStart ? Action::Start : f == kLan ? Action::Lan : Action::Back;
}

void ChallengeScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    kit::loadFonts(r);
    kit::setPixelFont(&skin);
    const kit::Canvas cv = kit::begin(r);
    const kit::Look& lk = kit::look();
    const CHL c = chLayout(cv);
    const int focus = menu_.focus();
    challengeSky(r, skin, c.f, 0, int(diff_), openAt_);
    const bool layered = paneBegin(r, layer_, openAt_, c.f, Icon::Trophy, "Challenge", "Offline", 28, true, true);

    // On a full-screen handheld menu, keep a small launch emblem in the header.
    if (c.f.compact && cv.w >= 210) {
        const float x = c.f.head.r() - 14, y = c.f.head.cy();
        kit::circle(r, x, y, 7.f, kit::argb(0x14234F));
        kit::circle(r, x, y, 5.f, kit::argb(0x6BE5F1));
        kit::circle(r, x+1, y+1, 3.f, kit::argb(0x4988E9));
        kit::fill(r, {x-8,y,16,1}, kit::argb(0xFFDF92));
    }
    // ---- setup panel
    kit::panel(r, c.setup);
    auto row = [&](int which, const char* name, FRect rowRc, FRect ctl, bool step, const std::vector<std::string>& opts, int sel,
                   std::vector<FRect>& out) {
        const bool foc = focus == which;
        const bool hov = rowRc.contains(ptrX_, ptrY_);
        kit::propRow(r, anim::id(name), rowRc, {hov, false, foc, false});
        sectionLabel(r, name, rowRc.x + 3, rowRc.y + 1.5f);
        if (step) {
            kit::roundFill(r, ctl, kit::rCard, lk.bg);
            kit::roundFrame(r, ctl, kit::rCard, 1.0f / cv.scale, lk.border);
            kit::stepper(r, 0, ctl, opts[static_cast<size_t>(sel)], foc || hov);
            out = {ctl};
        } else {
            kit::segmented(r, anim::id(name, 7), ctl, opts, sel, &out);
        }
    };
    std::vector<FRect> dRects, mRects;
    row(kDifficulty, "DIFFICULTY", c.diffRow, c.diffCtl, c.diffStep, {"Easy", "Normal", "Hard", "Hell"}, static_cast<int>(diff_), dRects);
    row(kLifeMode, "MODE", c.modeRow, c.modeCtl, c.modeStep, {"Lives", "One life"}, mode_ == ChallengeLifeMode::Lives ? 0 : 1, mRects);
    kit::propRow(r, anim::id("ch.hd"), c.hdRow, {c.hdRow.contains(ptrX_, ptrY_), false, focus == kNoHd, false});
    kit::textMid(r, "No HD styles", c.hdRow.x + 3, c.hdRow.y, c.hdRow.h, kBody, lk.text, kit::Align::Left, kit::Weight::Bold);
    kit::toggle(r, anim::id("ch.hdsw"), c.hdRow.r() - 4 - kit::kSwitchW, c.hdRow.cy() - kit::kSwitchH / 2, noHd_);
    hits_.diff = dRects;
    hits_.mode = mRects;
    hits_.valid = true;

    const ChallengeRules rules = challengeRules(diff_, mode_);
    const FRect in = c.setup.inset(8, 6);
    std::vector<std::pair<std::string, kit::Argb>> chips;
    chips.push_back({rules.startLives == 0 ? std::string("One try") : "Lives " + std::to_string(rules.startLives), lk.ok});
    chips.push_back({"Skips " + std::to_string(rules.skips), lk.accent});
    if (rules.timePercent != 100) chips.push_back({"Time " + std::to_string(rules.timePercent) + "%", lk.warn});
    if (!rules.keepPower) chips.push_back({"No power-up carry", lk.danger});
    const float after = chipFlow(r, chips, in.x, c.chipsY, in.w, true);
    const float subH = kit::lineH(kBody);
    if (after + subH + 4 <= c.setup.b() - 4)
        kit::text(r, kit::fit("Each planet is a random level.", kBody, in.w), in.x, c.setup.b() - 6 - subH, kBody, lk.textSoft);

    // ---- the leaderboard (this mode's best run per difficulty)
    kit::panel(r, c.board);
    {
        const FRect bi2 = c.board.inset(8, 6);
        kit::icon(r, Icon::Trophy, bi2.x + 5, bi2.y + 5.5f, 10, lk.accent, true);
        sectionLabel(r, "LEADERBOARD", bi2.x + 14, bi2.y + 2);
        const float top = bi2.y + 14;
        const float rh = std::min(kit::lineH(kBody) + kit::lineH(kSmall) + (cv.pixel ? 7 : 8), (bi2.b() - top) / static_cast<float>(kChallengeDifficulties));
        for (int d = 0; d < kChallengeDifficulties; ++d) {
            const auto diff = static_cast<ChallengeDifficulty>(d);
            const ChallengeRecord rec = records_ ? records_->best(diff, mode_) : ChallengeRecord{};
            const FRect rc{bi2.x - 2, top + static_cast<float>(d) * rh, bi2.w + 4, rh - 1.5f};
            const bool cur = diff == diff_;
            if (cur) {
                kit::roundFill(r, rc, kit::rCard, kit::withAlpha(lk.accent, 0.16f));
                kit::roundFill(r, {rc.x + 0.5f, rc.y + rc.h * 0.2f, 1.5f, rc.h * 0.6f}, 0.75f, lk.accent);
            }
            const std::string dn = nice(challengeDifficultyName(diff));
            if (rh < kit::lineH(kBody) + kit::lineH(kSmall) + 2) {
                // Short rows (the 3DS bottom screen: the board sits under the setup): one line each, the name and the
                // result, no date, so the rows never overlap (design pass 3DS fit).
                kit::textMid(r, dn, rc.x + 6, rc.y, rc.h, kBody, cur ? lk.text : lk.textSoft, kit::Align::Left, kit::Weight::Bold);
                kit::textMid(r, rec.date.empty() ? std::string("-") : std::to_string(rec.cleared) + " cleared", rc.r() - 6, rc.y, rc.h, kBody,
                             rec.date.empty() ? lk.textDim : cur ? lk.accent : lk.text, kit::Align::Right, kit::Weight::Bold);
                continue;
            }
            kit::text(r, dn, rc.x + 6, rc.y + 2, kBody, cur ? lk.text : lk.textSoft, kit::Align::Left, kit::Weight::Bold);
            if (rec.date.empty()) {
                kit::text(r, "No run yet", rc.x + 6, rc.y + 2 + kit::lineH(kBody) + (cv.pixel ? 1 : 0), kSmall, lk.textDim);
                kit::textMid(r, "-", rc.r() - 6, rc.y, rc.h, kBody, lk.textDim, kit::Align::Right, kit::Weight::Bold);
            } else {
                kit::text(r, rec.date, rc.x + 6, rc.y + 2 + kit::lineH(kBody) + (cv.pixel ? 1 : 0), kSmall, lk.textDim);
                const std::string cl = std::to_string(rec.cleared);
                if (cv.pixel) {
                    kit::text(r, cl + " cleared", rc.r() - 6, rc.y + 2, kBody, cur ? lk.accent : lk.text, kit::Align::Right, kit::Weight::Bold);
                    continue;
                }
                kit::textMid(r, cl, rc.r() - 6 - kit::textW(" cleared", kSmall), rc.y, rc.h, 7.0f, cur ? lk.accent : lk.text, kit::Align::Right,
                             kit::Weight::Heavy);
                kit::textMid(r, " cleared", rc.r() - 6, rc.y + 1.5f, rc.h, kSmall, lk.textDim, kit::Align::Right);
            }
        }
    }

    // ---- footer
    if (lan_) kit::button(r, anim::id("ch.lan"), c.lan, "LAN race", false, bi(c.lan.contains(ptrX_, ptrY_), focus == kLan), Icon::Friends);
    kit::button(r, anim::id("ch.start"), c.start, "Play", true, bi(c.start.contains(ptrX_, ptrY_), focus == kStart), Icon::Play);
    {
        const std::string hint = cv.pixel ? "Left/Right change, " + Prompt::label(Prompt::Confirm) + " start" : "Left / Right changes a setting, " + Prompt::label(Prompt::Confirm) + " starts";
        const float hw = kit::textW(hint, kSmall, kit::Weight::Bold);
        const float left = c.f.foot.x + kEdge, right = (lan_ ? c.lan.x : c.start.x) - 8;
        if (right - left >= hw) kit::textMid(r, hint, left, c.f.foot.y, c.f.foot.h, kSmall, lk.textDim, kit::Align::Left, kit::Weight::Bold);
    }

    // ---- the focus rim
    {
        FRect target = focus == kDifficulty ? c.diffCtl : focus == kLifeMode ? c.modeCtl : focus == kNoHd ? c.hdRow : focus == kStart ? c.start : focus == kLan ? c.lan : c.back;
        const float rad = focus == kStart || focus == kLan || focus == kBack ? kit::pressR(target) : kit::rCard;  // pills (Modern) / boxes (Classic)
        if (focus == kDifficulty || focus == kLifeMode) target = target.inset(-1.5f);
        rim_.to(target, !rim_.shown());
        rim_.draw(r, rad, cv.pixel);
    }
    paneEnd(r, layer_, layered, openAt_, c.f);
    kit::backButton(r, bi(c.back.contains(ptrX_, ptrY_), false), c.f.compact);  // focus shows as the rim above
    kit::end(r);
}

// ================================================================ ChallengePlanetScreen

namespace {
struct PL {
    Frame f;
    std::vector<FRect> btn;
    float infoTop = 0, infoBottom = 0;
};

PL plLayout(const kit::Canvas& cv, int buttons) {
    PL p;
    p.f = makeFrame(cv, 300, cv.pixel ? 196.0f : 168.0f, 0);
    if (p.f.compact && cv.h >= 236) {
        const float sky = std::min(58.f, cv.h - 196);
        p.f.win.y += sky;
        p.f.win.h -= sky;
        p.f.head.y += sky;
        p.f.body.y += sky;
        p.f.body.h -= sky;
    }
    const float bh = cv.pixel || cv.w < 300 ? 18.0f : 16.0f, gap = 5;
    const float bw = cv.pixel ? p.f.body.w - 16 : std::min(250.0f, p.f.body.w - 24);
    const float block = static_cast<float>(buttons) * bh + static_cast<float>(buttons - 1) * gap;
    float y = p.f.body.b() - 10 - block;
    for (int i = 0; i < buttons; ++i) {
        p.btn.push_back({p.f.win.cx() - bw / 2, y, bw, bh});
        y += bh + gap;
    }
    p.infoTop = p.f.body.y + 8;
    p.infoBottom = p.btn.front().y - 6;
    return p;
}
}  // namespace

void ChallengePlanetScreen::open(const ChallengeRun& run, bool won) {
    won_ = won;
    hasShip_ = false;
    flight_ = run.planet() == 1 ? 1 : 0;
    title_ = "Mystery level";
    creator_.clear();
    cleared_ = run.clearedCount();
    skips_ = run.skipsLeft();
    planet_ = run.planet();
    ship_ = int(run.difficulty());
    warning_ = false;
    openAt_ = anim::now();
    build();
}

void ChallengePlanetScreen::build() {
    menu_ = UiMenu{};
    if (warning_) {
        head_ = "Quit this run?";
        menu_.add("Keep playing");
        menu_.add("Quit run");
    } else {
        head_ = won_ ? "Level Clear!" : "Planet " + std::to_string(planet_);
        menu_.add("Play level");
        menu_.add("Skip planet", -1, skips_ > 0);
        menu_.add("Quit");
    }
    menu_.setFocus(0);
    clicked_ = -1;
    rim_.hide();
    hoverSound_.clear();
    sound_.clear();
}

void ChallengePlanetScreen::pointer(int x, int y, bool click) {
    if (flight_) return;
    const bool moved = x != lastX_ || y != lastY_;
    lastX_ = x;
    lastY_ = y;
    toKit(x, y, ptrX_, ptrY_);
    const PL p = plLayout(kit::canvas(), static_cast<int>(menu_.items.size()));
    for (size_t i = 0; i < p.btn.size(); ++i) {
        if (!p.btn[i].contains(ptrX_, ptrY_) || !menu_.items[i].enabled) continue;
        const int hit = static_cast<int>(i);
        if ((moved || click) && hit != menu_.focus()) {
            menu_.setFocus(hit);
            hoverSound_ = MenuSound::Move;
        }
        if (click) clicked_ = hit;
        return;
    }
}

ChallengePlanetScreen::Action ChallengePlanetScreen::update(const UiInput& in) {
    if (flight_) {
        sound_.clear();
        if (anim::reduceMotion() || !anim::menuAnimations() || anim::light() ||
            (flight_ > 1 && !hasShip_) || flight_ >= 78) return Action::Go;
        ++flight_;
        return Action::None;
    }
    int pick = clicked_;
    clicked_ = -1;
    const std::string hover = hoverSound_;  // played once
    hoverSound_.clear();
    sound_.clear();
    if (pick < 0) {
        sound_ = hover;
        const UiMenu::Event e = menu_.update(in);
        if (e == UiMenu::Event::Cancelled) {
            if (warning_) { warning_ = false; build(); return Action::None; }
            warning_ = true;  // Back asks before quitting, like Quit
            build();
            return Action::None;
        }
        cue(e);
        if (e != UiMenu::Event::Activated) return Action::None;
        pick = menu_.focus();
    } else {
        sound_ = MenuSound::Confirm;
    }
    if (warning_) {
        if (pick == 1) return Action::Quit;
        warning_ = false;
        build();
        return Action::None;
    }
    if (pick == 0) {
        if (!hasShip_) return Action::Go;
        flight_ = 1;
        return Action::None;
    }
    if (pick == 1) return Action::Skip;
    warning_ = true;
    build();
    return Action::None;
}

void ChallengePlanetScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    kit::loadFonts(r);
    kit::setPixelFont(&skin);
    const kit::Canvas cv = kit::begin(r);
    const kit::Look& lk = kit::look();
    const int count = static_cast<int>(menu_.items.size());
    const PL p = plLayout(cv, count);
    challengeSky(r, skin, p.f, planet_, ship_, openAt_, false, flight_, &hasShip_);
    if (flight_) { kit::end(r); return; }
    const bool layered = paneBegin(r, layer_, openAt_, p.f, warning_ ? Icon::Warning : Icon::Flag, head_,
                                   std::string(), 0, !warning_, true);
    const float cx = p.f.win.cx();
    if (warning_) {
        const float mid = (p.infoTop + p.infoBottom) / 2;
        kit::circle(r, cx, mid - 12, 11, kit::withAlpha(lk.warn, 0.18f));
        kit::icon(r, Icon::Warning, cx, mid - 12, 16, lk.warn, true);
        float y = mid + 5;
        for (const std::string& l : wrapText("You will lose your progress in this run.", kBody, p.f.body.w - 36, kit::Weight::Regular, 3)) {
            kit::text(r, l, cx, y, kBody, lk.text, kit::Align::Center);
            y += kit::lineH(kBody);
        }
    } else {
        float y = p.infoTop;
        const std::string next = "PLANET " + std::to_string(planet_);
        kit::textSpaced(r, next, cx - kit::textSpacedW(next, 3.6f, 0.1f) / 2, y, 3.6f, lk.textDim, 0.1f);
        y += kit::lineH(kSmall) + 2;
        for (const std::string& l : wrapText(title_.empty() ? std::string("Stage") : title_, 8.0f, p.f.body.w - 36, kit::Weight::Heavy, 2)) {
            kit::text(r, l, cx, y, 8.0f, lk.text, kit::Align::Center, kit::Weight::Heavy);
            y += kit::lineH(8.0f);
        }
        if (!creator_.empty()) {
            kit::text(r, kit::fit("by " + creator_, kBody, p.f.body.w - 36), cx, y, kBody, lk.textSoft, kit::Align::Center);
            y += kit::lineH(kBody);
        }
        std::vector<std::pair<std::string, kit::Argb>> chips{{"Cleared " + std::to_string(cleared_), lk.ok}, {"Skips left " + std::to_string(skips_), lk.accent}};
        float tw = -3;
        for (const auto& ch : chips) tw += chipW(ch.first, true) + 3;
        const float cy = std::min(y + 4, p.infoBottom - 10);
        chipFlow(r, chips, cx - tw / 2, cy, tw + 1, true);
    }
    for (int i = 0; i < count; ++i) {
        const UiButton& b = menu_.items[static_cast<size_t>(i)];
        const bool primary = i == 0;
        const Icon g = kit::canvas().pixel ? Icon::None : warning_ ? (i == 0 ? Icon::Play : Icon::Exit) : (i == 0 ? Icon::Play : i == 1 ? Icon::Right : Icon::Exit);
        const FRect rc = p.btn[static_cast<size_t>(i)];
        const std::string text = kit::fit(b.label, kBody, rc.w - 40.0f / 3 - 16.0f / 3 - 8.0f / 3 - 4, kit::Weight::Bold);
        kit::button(r, anim::id("pl.btn", static_cast<uint32_t>(i)), rc, text, primary, bi(rc.contains(ptrX_, ptrY_) && b.enabled, menu_.focus() == i, !b.enabled), g);
    }
    if (menu_.focus() >= 0 && menu_.focus() < count) {
        rim_.to(p.btn[static_cast<size_t>(menu_.focus())], !rim_.shown());
        rim_.draw(r, kit::rSmall, cv.pixel);
    }
    paneEnd(r, layer_, layered, openAt_, p.f);
    kit::end(r);
}

// ================================================================ RunSummaryScreen

void RunSummaryScreen::open(std::string title, std::vector<std::string> lines, int planet, int ship) {
    planet_ = planet;
    ship_ = ship;
    title_ = std::move(title);
    lines_ = std::move(lines);
    frame_ = 0;
    clicked_ = false;
    openAt_ = anim::now();
    sound_.clear();
}

RunSummaryScreen::Action RunSummaryScreen::update(const UiInput& in) {
    sound_.clear();
    ++frame_;
    const bool click = clicked_;
    clicked_ = false;
    if (frame_ < 30) return Action::None;  // ours: a short hold so a held jump key does not skip it
    if (in.confirm || in.cancel || click) {
        sound_ = MenuSound::Confirm;
        return Action::Done;
    }
    return Action::None;
}

void RunSummaryScreen::draw(SDL_Renderer* r, const UiSkin& skin) const {
    kit::loadFonts(r);
    kit::setPixelFont(&skin);
    const kit::Canvas cv = kit::begin(r);
    const kit::Look& lk = kit::look();
    const float lh = kit::lineH(kBody) + 3, bh = btnH(cv);
    const float H = 22 + 16 + static_cast<float>(lines_.size()) * lh + 14 + bh + 12;
    const Frame f = makeFrame(cv, 270, H, 0);
    if (planet_ > 0) challengeSky(r, skin, f, planet_, ship_, openAt_, true);
    const bool layered = paneBegin(r, layer_, openAt_, f, Icon::Trophy, title_, std::string(), 0, planet_ > 0, planet_ > 0);
    const float t = anim::reduceMotion() ? 9.0f : anim::now() - openAt_;
    const float cx = f.win.cx();
    float y = f.body.y + 10;
    for (size_t i = 0; i < lines_.size(); ++i) {
        const float a = std::clamp((t - 0.12f - 0.07f * static_cast<float>(i)) / 0.2f, 0.0f, 1.0f);
        kit::Opacity op(a);
        const bool first = i == 0;
        kit::text(r, kit::fit(lines_[i], first ? 7.0f : kBody, f.body.w - 24, first ? kit::Weight::Heavy : kit::Weight::Regular), cx, y + (1 - a) * 3,
                  first ? 7.0f : kBody, first ? lk.accent : lk.text, kit::Align::Center, first ? kit::Weight::Heavy : kit::Weight::Regular);
        y += lh;
    }
    kit::divider(r, f.win.x + 24, y + 4, f.win.w - 48);
    const bool ready = frame_ >= 30;
    const float bw = btnW("Continue", true) + 6;
    const FRect b{cx - bw / 2, f.body.b() - 12 - bh, bw, bh};
    const float a = anim::fade(anim::id("sum.btn"), ready ? 1.0f : 0.0f, 0.2f);
    {
        kit::Opacity op(a);
        kit::button(r, anim::id("sum.cont"), b, "Continue", true, {true, false, false, false}, Icon::Right);
        kit::focusRing(r, b, kit::pressR(b), a);
    }
    paneEnd(r, layer_, layered, openAt_, f);
    kit::end(r);
}

}  // namespace mvr
