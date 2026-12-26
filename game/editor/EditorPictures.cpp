// The Pictures window: the level's pixel art as real thumbnails, and "My pictures", kept for every level (the original's
// "PixelArtFavorites", kept as MyLevels/PixelArtFavourites.json; its own file format was not looked at, so its files are not read).
//   - from a Picture row (Pixel Art): a click picks it
//   - from a Frames row (Animated Pixel Art, Pixel Art Wall, characters): clicks add frames in order, the strip shows them, a click there
//     takes one out, Done writes the original's comma list ("Art1,Art2")
//   - from Manage: a click edits a level picture, or puts one of My pictures into this level
// The star on a tile (F, pad X) keeps a picture or forgets it. Arrows / Enter / Tab / Backspace / Esc do the same as the mouse.
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <SDL.h>
#include "engine/platform/Vfs.h"
#include "engine/platform/Window.h"
#include "engine/ui/Anim.h"
#include "engine/ui/Kit.h"
#include "game/editor/Editor.h"
#include "game/objects/NonPlayerCharacter.h"
#include "game/ui/MenuPane.h"

namespace fs = std::filesystem;
using nlohmann::json;

namespace mvr {

namespace {

constexpr int kHead = 18, kFoot = 20, kTile = 40, kGap = 1, kStrip = 34, kFrame = 20, kStar = 10;

struct Geo {
    UiRect win, tab[2], grid, strip, cancel, fresh, done;
    int cols = 1, rows = 1;
    UiRect tile(int i) const { return {grid.x + i % cols * (kTile + kGap), grid.y + i / cols * (kTile + kGap), kTile, kTile}; }
    UiRect star(int i) const { const UiRect t = tile(i); return {t.x + kTile - kStar - 1, t.y + 1, kStar, kStar}; }
    UiRect frame(int i) const { return {strip.x + i * (kFrame + 2), strip.y + 11, kFrame, kFrame}; }
    int frames() const { return strip.w / (kFrame + 2); }
};

Geo geo(const UiRect& win, bool multi) {
    Geo g;
    g.win = win;
    g.tab[0] = {win.x + win.w - 146, win.y + 3, 70, 12};
    g.tab[1] = {win.x + win.w - 74, win.y + 3, 70, 12};
    const int footY = win.y + win.h - kFoot;
    g.strip = {win.x + 6, footY - kStrip, win.w - 12, multi ? kStrip : 0};
    g.grid = {win.x + 6, win.y + kHead + 4, win.w - 12, (multi ? g.strip.y : footY) - win.y - kHead - 6};
    g.cols = std::max(1, (g.grid.w + kGap) / (kTile + kGap));
    g.rows = std::max(1, (g.grid.h + kGap) / (kTile + kGap));
    g.cancel = {win.x + 6, footY + 3, 56, 14};
    g.fresh = {win.x + 66, footY + 3, 76, 14};
    g.done = {win.x + win.w - 62, footY + 3, 56, 14};
    return g;
}

std::string idOf(const json& t) { return t.is_object() && t.contains("ID") && t["ID"].is_string() ? t["ID"].get<std::string>() : std::string(); }
bool samePicture(const json& a, const json& b) {
    return a.is_object() && b.is_object() && a.value("Width", 0) == b.value("Width", 0) && a.value("Height", 0) == b.value("Height", 0) &&
           a.value("Data", json()) == b.value("Data", json());
}

}  // namespace

fs::path Editor::favouritePicturesFile() const { return fs::u8path(saveDir_) / "PixelArtFavourites.json"; }

void Editor::loadFavouritePictures() {
    favPics_ = json::array();
    std::ifstream in(favouritePicturesFile(), std::ios::binary);
    if (!in) return;
    json j = json::parse(in, nullptr, false);
    if (j.is_object() && j.contains("Texture") && j["Texture"].is_array())
        for (json& t : j["Texture"])
            if (!idOf(t).empty()) favPics_.push_back(std::move(t));
}

bool Editor::saveFavouritePictures() const {
    std::error_code ec;
    fs::create_directories(favouritePicturesFile().parent_path(), ec);
    const std::string text = json{{"Texture", favPics_}}.dump(1);
    return vfs::writeFileAtomic(favouritePicturesFile().string(), text.data(), text.size());
}

// Keeps a picture in My pictures, or forgets the one that is already there.
bool Editor::toggleFavouritePicture(const json& entry) {
    if (!favPics_.is_array()) loadFavouritePictures();
    for (size_t i = 0; i < favPics_.size(); ++i)
        if (samePicture(favPics_[i], entry)) {
            favPics_.erase(i);
            saveFavouritePictures();
            toast("Taken out of My pictures: " + idOf(entry));
            return false;
        }
    favPics_.push_back(entry);
    if (saveFavouritePictures()) toast("Kept in My pictures: " + idOf(entry));
    else toast("My pictures could not be saved");
    return true;
}

// Puts a kept picture into this level (once) and returns the ID it has here.
std::string Editor::addPictureToLevel(const json& entry) {
    json& main = viewer_.mainStageData();
    if (!main["Texture"].is_array()) main["Texture"] = json::array();
    std::string id = idOf(entry);
    for (const json& t : main["Texture"])
        if (samePicture(t, entry)) return idOf(t);
    const auto taken = [&](const std::string& s) {
        return std::any_of(main["Texture"].begin(), main["Texture"].end(), [&](const json& t) { return idOf(t) == s; });
    };
    if (taken(id)) id = pixelart::nextId(main["Texture"]);
    json copy = entry;
    copy["ID"] = id;
    main["Texture"].push_back(copy);
    if (viewer_.stage() != 0) viewer_.levelData()["Texture"] = main["Texture"];  // the open sub-stage draws from its own view
    viewer_.objectsChanged();
    dirty_ = true;
    return id;
}

// f == nullptr: opened from Manage (browse); else the row that asks for a picture (multi: a list of frames).
void Editor::openPictures(const Field* f, json* data, std::function<void(const std::string&)> changed, bool multi) {
    loadFavouritePictures();
    pics_ = {};
    pics_.back = mode_ == Mode::Pictures ? Mode::Edit : mode_;
    pics_.data = data;
    pics_.multi = f && multi;
    pics_.browse = !f;
    if (f) {
        pics_.key = f->key;
        pics_.changed = std::move(changed);
        if (multi && data) pics_.frames = NonPlayerCharacter::splitIds(fieldValue(*f, *data));
    }
    const auto it = viewer_.levelData().find("Texture");
    if (it == viewer_.levelData().end() || !it->is_array() || it->empty()) pics_.tab = favPics_.empty() ? 0 : 1;
    mode_ = Mode::Pictures;
    refreshPictures();
}

void Editor::clearPictureThumbs() {
    for (auto& [key, t] : picThumbs_)
        if (t.tex) SDL_DestroyTexture(t.tex);
    picThumbs_.clear();
}

void Editor::refreshPictures() {
    clearPictureThumbs();
    pics_.list = json::array();
    if (pics_.tab == 1) pics_.list = favPics_;
    else if (const auto it = viewer_.levelData().find("Texture"); it != viewer_.levelData().end() && it->is_array())
        for (const json& t : *it)
            if (!idOf(t).empty()) pics_.list.push_back(t);
    pics_.focus = std::clamp(pics_.focus, 0, std::max(0, static_cast<int>(pics_.list.size()) - 1));
}

void Editor::closePictures() {
    mode_ = pics_.back;
    clearPictureThumbs();
    pics_ = {};
}

void Editor::pickPicture(int i) {
    if (i < 0 || i >= static_cast<int>(pics_.list.size())) return;
    const json entry = pics_.list[static_cast<size_t>(i)];
    if (pics_.browse) {
        if (pics_.tab == 1) {
            pushUndo();
            toast("In this level now: " + addPictureToLevel(entry));
            return;
        }
        const json& all = viewer_.levelData()["Texture"];
        for (size_t k = 0; k < all.size(); ++k)
            if (idOf(all[k]) == idOf(entry)) {
                closePictures();
                openPixelArt(static_cast<int>(k));
                return;
            }
        return;
    }
    if (!pics_.undoDone && (pics_.tab == 1 || !pics_.multi)) { pushUndo(); pics_.undoDone = true; }  // one undo step for the whole visit
    const std::string id = pics_.tab == 1 ? addPictureToLevel(entry) : idOf(entry);
    if (pics_.multi) {
        if (pics_.frames.size() < 64) pics_.frames.push_back(id);
        return;
    }
    (*pics_.data)[pics_.key] = id;
    const auto changed = pics_.changed;
    const std::string key = pics_.key;
    closePictures();
    if (changed) changed(key);
}

void Editor::finishPictures() {
    if (!pics_.multi) { closePictures(); return; }
    if (!pics_.undoDone) pushUndo();
    std::string list;
    for (const std::string& id : pics_.frames) list += (list.empty() ? "" : ",") + id;
    (*pics_.data)[pics_.key] = list;
    const auto changed = pics_.changed;
    const std::string key = pics_.key;
    closePictures();
    if (changed) changed(key);
}

void Editor::handlePicturesEvent(const SDL_Event& e) {
    const Geo g = geo(settingsRect(), pics_.multi);
    const int n = static_cast<int>(pics_.list.size()), page = g.cols * g.rows;
    const auto star = [&](int i) {
        if (i < 0 || i >= n) return;
        toggleFavouritePicture(json(pics_.list[static_cast<size_t>(i)]));
        if (pics_.tab == 1) refreshPictures();
    };
    const auto tab = [&](int t) { pics_.tab = t; pics_.focus = pics_.top = 0; refreshPictures(); };
    const auto fresh = [&] {
        closePictures();
        if (viewer_.stage() != 0) switchStage(0);  // pixel art belongs to the main stage
        openPixelArt(-1);
    };
    const auto show = [&] {  // keep the focus on screen
        const int row = pics_.focus / g.cols;
        pics_.top = std::clamp(pics_.top, std::max(0, row - g.rows + 1), row);
    };
    if (e.type == SDL_MOUSEMOTION) { mouseX_ = e.motion.x; mouseY_ = e.motion.y; return; }
    if (e.type == SDL_MOUSEWHEEL) {
        const int last = std::max(0, (n + g.cols - 1) / g.cols - g.rows);
        pics_.top = std::clamp(pics_.top - e.wheel.y, 0, last);
        pics_.focus = std::clamp(pics_.focus, pics_.top * g.cols, std::max(pics_.top * g.cols, std::min(n, pics_.top * g.cols + page) - 1));
        return;
    }
    if (e.type == SDL_MOUSEBUTTONDOWN) {
        const int mx = e.button.x, my = e.button.y;
        if (!g.win.contains(mx, my) || g.cancel.contains(mx, my)) { closePictures(); return; }
        for (int t = 0; t < 2; ++t)
            if (g.tab[t].contains(mx, my)) { tab(t); return; }
        if (g.fresh.contains(mx, my)) { fresh(); return; }
        if (pics_.multi && g.done.contains(mx, my)) { finishPictures(); return; }
        if (pics_.multi)
            for (int i = 0; i < std::min(g.frames(), static_cast<int>(pics_.frames.size())); ++i)
                if (g.frame(i).contains(mx, my)) { pics_.frames.erase(pics_.frames.begin() + i); return; }
        for (int i = 0; i < page && pics_.top * g.cols + i < n; ++i) {
            const int idx = pics_.top * g.cols + i;
            if (!g.tile(i).contains(mx, my)) continue;
            pics_.focus = idx;
            if (g.star(i).contains(mx, my)) star(idx);
            else pickPicture(idx);
            return;
        }
        return;
    }
    if (e.type != SDL_KEYDOWN) return;
    switch (e.key.keysym.sym) {
        case SDLK_ESCAPE: closePictures(); return;
        case SDLK_TAB: tab(1 - pics_.tab); return;
        case SDLK_f: star(pics_.focus); return;
        case SDLK_n: fresh(); return;
        case SDLK_BACKSPACE: case SDLK_DELETE: if (!pics_.frames.empty()) pics_.frames.pop_back(); return;
        case SDLK_LEFT: pics_.focus = std::max(0, pics_.focus - 1); show(); return;
        case SDLK_RIGHT: pics_.focus = std::min(std::max(0, n - 1), pics_.focus + 1); show(); return;
        case SDLK_UP: if (pics_.focus >= g.cols) pics_.focus -= g.cols; show(); return;
        case SDLK_DOWN: if (pics_.focus + g.cols < n) pics_.focus += g.cols; show(); return;
        case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_z: case SDLK_SPACE: pickPicture(pics_.focus); return;
        case SDLK_s: if (pics_.multi) finishPictures(); return;
        default: return;
    }
}

void Editor::drawPictureThumb(const json& entry, const std::string& key, SDL_Rect box) {
    if (!picThumbs_.count(key)) {  // unpacked once, only what is on screen
        PictureThumb& t = picThumbs_[key];
        const std::vector<PixelArtImage> art = loadPixelArtImages(json::array({entry}));
        if (!art.empty()) {
            const PixelArtImage& im = art[0];
            if (SDL_Surface* s = SDL_CreateRGBSurfaceWithFormatFrom(const_cast<uint8_t*>(im.rgba.data()), im.width, im.height, 32, im.width * 4, SDL_PIXELFORMAT_RGBA32)) {
                t.tex = SDL_CreateTextureFromSurface(r_, s);
                SDL_FreeSurface(s);
                t.w = im.width;
                t.h = im.height;
            }
        }
        if (t.tex) SDL_SetTextureScaleMode(t.tex, SDL_ScaleModeNearest);
    }
    const PictureThumb& t = picThumbs_[key];
    if (!t.tex || t.w <= 0 || t.h <= 0) return;
    const float k = std::min(static_cast<float>(box.w) / t.w, static_cast<float>(box.h) / t.h);
    const float s = k >= 1.0f ? std::floor(k) : k;
    const SDL_FRect dst{box.x + (box.w - t.w * s) / 2, box.y + (box.h - t.h * s) / 2, t.w * s, t.h * s};
    SDL_RenderCopyF(r_, t.tex, nullptr, &dst);
}

void Editor::drawPictures() {
    const Geo g = geo(settingsRect(), pics_.multi);
    const int n = static_cast<int>(pics_.list.size()), page = g.cols * g.rows;
    kit::loadFonts(r_);
    kit::setPixelFont(&skin_);
    SDL_Rect area;
    SDL_RenderGetViewport(r_, &area);
    kit::beginScaled(r_, static_cast<float>(screenLayout().uiScale));
    SDL_RenderSetViewport(r_, &area);
    const kit::Look& K = kit::look();
    const auto F = [](const UiRect& u) { return kit::FRect{static_cast<float>(u.x), static_cast<float>(u.y), static_cast<float>(u.w), static_cast<float>(u.h)}; };
    const auto over = [&](const UiRect& u) { return u.contains(mouseX_, mouseY_); };
    constexpr float kTxt = 6.0f, kTiny = 4.6f;
    const kit::FRect win = F(g.win);
    kit::window(r_, win);
    kit::headerStrip(r_, {win.x, win.y, win.w, static_cast<float>(kHead)});
    kit::icon(r_, kit::Icon::Picture, win.x + 10, win.y + kHead / 2.0f, 8, K.accent, true);
    kit::textMid(r_, pics_.browse ? "Pictures" : pics_.multi ? "Pick the frames" : "Pick a picture", win.x + 18, win.y, static_cast<float>(kHead), 7, K.text,
                 kit::Align::Left, kit::Weight::Bold);
    const char* names[2] = {"This level", "My pictures"};
    for (int t = 0; t < 2; ++t)
        kit::button(r_, anim::id("pics.tab", static_cast<uint32_t>(t) + 1), F(g.tab[t]), names[t], pics_.tab == t, {over(g.tab[t]), false, false, false},
                    t ? kit::Icon::Star : kit::Icon::None, kTiny);
    if (!n)
        kit::textMid(r_, pics_.tab ? "Nothing kept yet. Click the star on a picture to keep it for every level." : "No pictures in this level yet.",
                     win.cx(), F(g.grid).y, 40, 5.0f, K.textDim, kit::Align::Center);
    for (int i = 0; i < page && pics_.top * g.cols + i < n; ++i) {
        const int idx = pics_.top * g.cols + i;
        const json& entry = pics_.list[static_cast<size_t>(idx)];
        const kit::FRect rc = F(g.tile(i));
        kit::roundFill(r_, rc, 3, over(g.tile(i)) ? kit::withAlpha(K.accent, 0.25f) : K.panelAlt);
        if (idx == pics_.focus) kit::focusRing(r_, rc, 3);
        drawPictureThumb(entry, std::to_string(pics_.tab) + ":" + std::to_string(idx), {g.tile(i).x + 3, g.tile(i).y + 3, kTile - 6, kTile - 12});
        kit::textMid(r_, kit::fit(idOf(entry), kTiny, rc.w - 4), rc.cx(), rc.b() - 8, 7, kTiny, K.textSoft, kit::Align::Center);
        const bool kept = std::any_of(favPics_.begin(), favPics_.end(), [&](const json& t) { return samePicture(t, entry); });
        const kit::FRect st = F(g.star(i));
        if (kept || over(g.tile(i)) || idx == pics_.focus)
            kit::icon(r_, kit::Icon::Star, st.cx(), st.cy(), 7, kept ? K.accent : over(g.star(i)) ? K.text : K.textDim, kept);
    }
    pane::scrollbar(r_, {win.r() - 4, F(g.grid).y, 2, F(g.grid).h}, static_cast<float>(pics_.top), static_cast<float>(g.rows),
                    static_cast<float>((n + g.cols - 1) / g.cols), false);
    if (pics_.multi) {
        const kit::FRect st = F(g.strip);
        kit::divider(r_, st.x, st.y, st.w);
        const int shown = std::min(g.frames(), static_cast<int>(pics_.frames.size()));
        kit::textMid(r_, pics_.frames.empty() ? "Click pictures in the order they should play" :
                         std::to_string(pics_.frames.size()) + (pics_.frames.size() == 1 ? " frame" : " frames") + ". Click one here to take it out.",
                     st.x, st.y + 1, 9, kTiny, K.textDim);
        const auto tex = viewer_.levelData().find("Texture");
        for (int i = 0; i < shown; ++i) {
            const UiRect f = g.frame(i);
            kit::roundFill(r_, F(f), 2, over(f) ? kit::withAlpha(K.danger, 0.35f) : K.panelAlt);
            if (tex != viewer_.levelData().end() && tex->is_array())
                for (const json& t : *tex)
                    if (idOf(t) == pics_.frames[static_cast<size_t>(i)]) {
                        drawPictureThumb(t, "f:" + idOf(t), {f.x + 2, f.y + 2, f.w - 4, f.h - 4});
                        break;
                    }
        }
    }
    kit::divider(r_, win.x, win.b() - kFoot, win.w);
    kit::button(r_, anim::id("pics.cancel"), F(g.cancel), pics_.browse ? "Close" : "Cancel", false, {over(g.cancel), false, false, false}, kit::Icon::None, kTiny);
    kit::button(r_, anim::id("pics.new"), F(g.fresh), "Draw a new one", false, {over(g.fresh), false, false, false}, kit::Icon::Plus, kTiny);
    if (pics_.multi) kit::button(r_, anim::id("pics.done"), F(g.done), "Done", true, {over(g.done), false, false, false}, kit::Icon::Check, kTiny);
    else kit::textMid(r_, pics_.browse ? "Click: edit or add. Star: keep." : "Click a picture to use it", win.r() - 6, win.b() - kFoot, kFoot, kTiny, K.textDim, kit::Align::Right);
    kit::end(r_);
}

}  // namespace mvr
