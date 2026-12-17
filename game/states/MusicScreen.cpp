#include "game/states/MusicScreen.h"
#include "engine/platform/GamePad.h"
#include <SDL.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <map>
#include <set>
#include "engine/audio/Audio.h"
#include "engine/assets/StyleCatalog.h"
#include "engine/platform/Screen.h"
#include "engine/platform/Vfs.h"

namespace mvr {

namespace {
using kit::FRect;
using kit::Icon;
namespace fs = std::filesystem;

constexpr float kM = 12, kGap = 6;
constexpr float kSmall = 13.0f / 3;
constexpr float kPad = 3;  // a list's inner padding (top and bottom)

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
bool isMusicFile(const fs::path& p) {
    const std::string e = lower(p.extension().string());
    return e == ".ogg" || e == ".mp3" || e == ".wav" || e == ".mid" || e == ".midi";
}
}  // namespace

MusicScreen::PackDirs MusicScreen::packDirs() {
    PackDirs out;
    for (const auto& pack : StyleCatalog::packs()) out.emplace_back(pack.style, pack.folder);
    return out;
}

void MusicScreen::scan(const std::vector<std::string>& dataDirs, bool force) { scanWith(dataDirs, packDirs(), force); }

void MusicScreen::scanWith(const std::vector<std::string>& dataDirs, const PackDirs& packs, bool force) {
    const Uint64 t0 = SDL_GetPerformanceCounter();
    std::string key;
    for (const std::string& d : dataDirs) key += d + "|";
    for (const auto& pack : packs) key += pack.second + "|";
    if (!force && !groups_.empty() && key == scanKey_) {  // the cached list: nothing to read
        SDL_Log("music: list cached (%d groups)", static_cast<int>(groups_.size()));
        return;
    }
    if (job_.valid()) {  // the title already started listing on a worker: take its list
        std::unique_ptr<MusicScreen> done = job_.get();
        if (!force && done && done->scanKey_ == key && !done->groups_.empty()) {
            groups_ = std::move(done->groups_);
            scanKey_ = key;
            group_ = track_ = 0;
            column_ = kGroups;
            playG_ = playT_ = -1;
            scroll_[0] = scroll_[1] = 0;
            SDL_Log("music: list from the background scan (%d tracks), waited %.1f ms", trackCount(),
                    1000.0 * static_cast<double>(SDL_GetPerformanceCounter() - t0) / static_cast<double>(SDL_GetPerformanceFrequency()));
            return;
        }
    }
    scanKey_ = key;
    groups_.clear();
    std::map<std::string, Group> styles;  // sorted by style name
    Group general;
    general.title = "Menus and general";
    std::set<std::string> seenGeneral;
    std::map<std::string, std::set<std::string>> seenStyle;
    auto addTracks = [&](Group& g, std::set<std::string>& seen, const fs::path& dir) {
        if (!vfs::isDir(dir)) return;
        for (const vfs::Entry& e : vfs::list(dir)) {
            if (e.is_directory() || !isMusicFile(e.path())) continue;
            const std::string stem = e.path().stem().string();
            if (!seen.insert(lower(stem)).second) continue;  // a same-named track in an earlier data folder wins
            g.tracks.push_back({stem, stem, dir.generic_string(), e.path().filename().string()});
        }
    };
    for (const std::string& root : dataDirs) {
        const fs::path res = fs::path(root) / "Resources";
        addTracks(general, seenGeneral, res / "BGM");
        for (const vfs::Entry& e : vfs::list(res / "GameThemes")) {
            if (!e.is_directory()) continue;
            const std::string style = e.path().filename().string();
            Group& g = styles[style];
            g.title = style;
            addTracks(g, seenStyle[style], e.path() / "BGM");
        }
    }
    for (const auto& [style, folder] : packs) {
        Group& group = styles[style];
        group.title = style;
        addTracks(group, seenStyle[style], fs::path(folder) / "BGM");
    }
    auto byTitle = [](const Track& a, const Track& b) { return lower(a.title) < lower(b.title); };
    std::sort(general.tracks.begin(), general.tracks.end(), byTitle);  // sorted across the data folders, not per folder
    for (auto& [name, g] : styles) std::sort(g.tracks.begin(), g.tracks.end(), byTitle);
    if (!general.tracks.empty()) groups_.push_back(std::move(general));
    for (auto& [name, g] : styles)
        if (!g.tracks.empty()) groups_.push_back(std::move(g));
    group_ = track_ = 0;
    column_ = kGroups;
    playG_ = playT_ = -1;
    scroll_[0] = scroll_[1] = 0;
    SDL_Log("music: list scanned, %d tracks in %.1f ms", trackCount(),
            1000.0 * static_cast<double>(SDL_GetPerformanceCounter() - t0) / static_cast<double>(SDL_GetPerformanceFrequency()));
}

void MusicScreen::prewarm(const std::vector<std::string>& dataDirs) {
#if defined(__3DS__) || defined(__WII__) || defined(__WIIU__)
    (void)dataDirs;  // the consoles list on demand (no worker threads here)
#else
    if (job_.valid() || !groups_.empty()) return;
    // The pack list is copied here, on the main thread: the worker never reads StyleCatalog's global list (a pack mounted
    // meanwhile rebuilds it, StyleCatalog::rescan; review).
    job_ = std::async(std::launch::async, [dataDirs, packs = packDirs()] {
        auto m = std::make_unique<MusicScreen>();
        m->scanWith(dataDirs, packs);
        return m;
    });
#endif
}

std::string MusicScreen::titleTrackPath() const {
    if (track_ < 0 || track_ >= rowCount(kTracks)) return {};
    const Track& track = groups_[static_cast<size_t>(group_)].tracks[static_cast<size_t>(track_)];
    return track.dir + "/" + track.file;
}

int MusicScreen::trackCount() const {
    int n = 0;
    for (const Group& g : groups_) n += static_cast<int>(g.tracks.size());
    return n;
}

const MusicScreen::Track* MusicScreen::nowPlaying() const {
    if (playG_ < 0 || playG_ >= static_cast<int>(groups_.size())) return nullptr;
    const Group& g = groups_[static_cast<size_t>(playG_)];
    return playT_ >= 0 && playT_ < static_cast<int>(g.tracks.size()) ? &g.tracks[static_cast<size_t>(playT_)] : nullptr;
}

// ---------------------------------------------------------------- scrolling model

int MusicScreen::rowCount(int col) const {
    if (col == kGroups) return static_cast<int>(groups_.size());
    return group_ >= 0 && group_ < static_cast<int>(groups_.size()) ? static_cast<int>(groups_[static_cast<size_t>(group_)].tracks.size()) : 0;
}

float MusicScreen::maxScroll(int col) const { return std::max(0.0f, rowCount(col) * kRowH - view_[col]); }

void MusicScreen::setViewHeights(float groupsH, float tracksH) {
    view_[kGroups] = std::max(kRowH, groupsH);
    view_[kTracks] = std::max(kRowH, tracksH);
    for (int c = 0; c < 2; ++c) scroll_[c] = std::clamp(scroll_[c], 0.0f, maxScroll(c));
}

void MusicScreen::scrollBy(int col, float dy) { scroll_[col] = std::clamp(scroll_[col] + dy, 0.0f, maxScroll(col)); }

void MusicScreen::ensureVisible(int col) {
    const int sel = selectedRow(col);
    if (sel < 0 || sel >= rowCount(col)) return;
    const float top = sel * kRowH, bottom = top + kRowH;
    if (top < scroll_[col]) scroll_[col] = top;
    else if (bottom > scroll_[col] + view_[col]) scroll_[col] = bottom - view_[col];
    scroll_[col] = std::clamp(scroll_[col], 0.0f, maxScroll(col));
}

bool MusicScreen::rowFullyVisible(int col, int index) const {
    if (index < 0 || index >= rowCount(col)) return false;
    const float top = index * kRowH - scroll_[col], bottom = top + kRowH;
    return top >= -0.001f && bottom <= view_[col] + 0.001f;
}

void MusicScreen::open() {
    active_ = true;
    paused_ = false;
    down_ = dragging_ = false;
    pressCol_ = pressRow_ = thumbCol_ = -1;
    playG_ = playT_ = -1;
    group_ = track_ = 0;
    column_ = kGroups;
    scroll_[0] = scroll_[1] = 0;
    rim_.hide();
    anim::cue(UiSfx::Pop);
}

void MusicScreen::close(bool keepPlaying) {
    if (!active_) return;
    if (!keepPlaying) Audio::get().stopBGM();
    active_ = false;
    playG_ = playT_ = -1;
}

void MusicScreen::play(int g, int t) {
    if (g < 0 || g >= static_cast<int>(groups_.size())) return;
    const Group& grp = groups_[static_cast<size_t>(g)];
    if (t < 0 || t >= static_cast<int>(grp.tracks.size())) return;
    const Track& tr = grp.tracks[static_cast<size_t>(t)];
    Audio& au = Audio::get();
    // By full path: a name with a folder in it is a file for Audio, cached under that path, so SMB's "Overworld" and SMW's never mix.
    const std::string full = (fs::path(tr.dir) / tr.file).generic_string();
    if (au.bgm() == full) au.restartBGM(full, true);  // the same song again: cached, instant
    else au.playBGMAsync(full, true);                 // decoded on a worker: "Loading music" spinner, the list stays alive (b55)
    au.pauseBGM(false);
    playG_ = g;
    playT_ = t;
    paused_ = false;
}

void MusicScreen::seekBy(int ms) {
    const int len = Audio::get().bgmLengthMs();
    if (playG_ < 0 || len <= 0) return;
    Audio::get().seekBGM(std::clamp(Audio::get().bgmPositionMs() + ms, 0, len - 1));
    anim::cue(UiSfx::Tick);
}

void MusicScreen::togglePause() {
    if (playG_ < 0) {
        play(group_, track_);
        return;
    }
    paused_ = !paused_;
    Audio::get().pauseBGM(paused_);
}

void MusicScreen::step(int dir) {
    const int g = playG_ >= 0 ? playG_ : group_;
    if (g < 0 || g >= static_cast<int>(groups_.size()) || groups_[static_cast<size_t>(g)].tracks.empty()) return;
    const int n = static_cast<int>(groups_[static_cast<size_t>(g)].tracks.size());
    const int from = playG_ >= 0 ? playT_ : track_ - dir;
    const int t = ((from + dir) % n + n) % n;
    if (g == group_) {
        track_ = t;
        ensureVisible(kTracks);  // the track that starts is shown
    }
    play(g, t);
}

void MusicScreen::move(int dy) {
    if (groups_.empty()) return;
    if (column_ == kGroups) {
        const int n = static_cast<int>(groups_.size());
        const int g = std::clamp(group_ + dy, 0, n - 1);
        if (g != group_) {
            group_ = g;
            track_ = 0;
            scroll_[kTracks] = 0;
            ensureVisible(kGroups);
            anim::cue(UiSfx::Move);
        }
    } else {
        const int n = rowCount(kTracks);
        const int t = std::clamp(track_ + dy, 0, std::max(0, n - 1));
        if (t != track_) {
            track_ = t;
            ensureVisible(kTracks);
            anim::cue(UiSfx::Move);
        }
    }
}

MusicScreen::Action MusicScreen::update(const UiInput& in) {
    if (pendingTitle_ != Action::None) {
        const Action action = pendingTitle_;
        pendingTitle_ = Action::None;
        return action;
    }
    if (!active_) return Action::None;
    if (pendingBack_) {
        pendingBack_ = false;
        anim::cue(UiSfx::Back);
        return Action::Back;
    }
    if (in.cancel) {
        anim::cue(UiSfx::Back);
        if (column_ == kTracks) { column_ = kGroups; ensureVisible(kGroups); return Action::None; }
        return Action::Back;
    }
    if (in.up) move(-1);
    if (in.down) move(1);
    if (in.left && column_ == kTracks) { column_ = kGroups; ensureVisible(kGroups); anim::cue(UiSfx::Move); }
    if (in.right && column_ == kGroups && rowCount(kTracks) > 0) {
        column_ = kTracks;
        ensureVisible(kTracks);
        anim::cue(UiSfx::Move);
    }
    if (in.prevTab) step(-1);
    if (in.nextTab) step(1);
    if (in.confirm) {
        if (column_ == kGroups) {
            if (rowCount(kTracks) > 0) { column_ = kTracks; ensureVisible(kTracks); anim::cue(UiSfx::Ok); }
        } else if (playG_ == group_ && playT_ == track_) {
            togglePause();
            anim::cue(UiSfx::Tick);
        } else {
            play(group_, track_);
            anim::cue(UiSfx::Ok);
        }
    }
    return Action::None;
}

void MusicScreen::wheel(int dy) {
    int col = column_;
    if (hit_.panel[kGroups].contains(px_, py_)) col = kGroups;
    else if (hit_.panel[kTracks].contains(px_, py_)) col = kTracks;
    scrollBy(col, -dy * kRowH * 2);  // the selection is NOT pulled back into view: the wheel may scroll away from it
}

void MusicScreen::activateRow(int col, int index) {
    if (col == kGroups) {
        if (group_ != index) { group_ = index; track_ = 0; scroll_[kTracks] = 0; }
        column_ = kGroups;
        ensureVisible(kGroups);
        anim::cue(UiSfx::Move);
    } else {
        column_ = kTracks;
        if (playG_ == group_ && playT_ == index) togglePause();
        else play(group_, index);
        track_ = index;
        ensureVisible(kTracks);
        anim::cue(UiSfx::Ok);
    }
}

// Pointer: buttons act on the press; a row acts on the RELEASE when it was not dragged (a drag scrolls the list, so touch can
// scroll without playing); a press on a scrollbar thumb drags it.
void MusicScreen::pointer(int uiX, int uiY, bool click, bool held) {
    const float k = static_cast<float>(screenLayout().uiScale) / kit::scaleFor(screenLayout().outH);
    px_ = uiX * k;
    py_ = uiY * k;
    auto dragThumbTo = [&] {  // the thumb follows the pointer (and so does the list)
        const int c = thumbCol_;
        const float room = std::max(1.0f, hit_.track[c].h - hit_.thumb[c].h);
        const float top = std::clamp(py_ - thumbGrab_ - hit_.track[c].y, 0.0f, room);
        scroll_[c] = std::clamp(top / room * maxScroll(c), 0.0f, maxScroll(c));
        dragging_ = true;
    };
    if (click) {
        down_ = true;
        dragging_ = false;
        pressCol_ = pressRow_ = thumbCol_ = -1;
        if (hit_.titleOriginal.contains(px_, py_)) { pendingTitle_ = Action::TitleOriginal; anim::cue(UiSfx::Ok); down_ = false; return; }
        if (hit_.titleShuffle.contains(px_, py_)) { pendingTitle_ = Action::TitleShuffle; anim::cue(UiSfx::Ok); down_ = false; return; }
        if (hit_.titleTrack.contains(px_, py_) && !titleTrackPath().empty()) { pendingTitle_ = Action::TitleTrack; anim::cue(UiSfx::Ok); down_ = false; return; }
        if (hit_.back.contains(px_, py_)) { pendingBack_ = true; down_ = false; return; }
        if (hit_.prev.contains(px_, py_)) { step(-1); anim::cue(UiSfx::Tick); down_ = false; return; }
        if (hit_.next.contains(px_, py_)) { step(1); anim::cue(UiSfx::Tick); down_ = false; return; }
        if (hit_.play.contains(px_, py_)) { togglePause(); anim::cue(UiSfx::Tick); down_ = false; return; }
        if (hit_.bar.contains(px_, py_) && playG_ >= 0) {
            const int len = Audio::get().bgmLengthMs();
            if (len > 0) Audio::get().seekBGM(static_cast<int>(len * std::clamp((px_ - hit_.bar.x) / hit_.bar.w, 0.0f, 1.0f)));
            down_ = false;
            return;
        }
        for (int c = 0; c < 2; ++c) {
            if (hit_.thumb[c].w > 0 && hit_.thumb[c].contains(px_, py_)) {
                thumbCol_ = c;
                thumbGrab_ = py_ - hit_.thumb[c].y;
                return;
            }
            if (hit_.track[c].w > 0 && hit_.track[c].contains(px_, py_) && maxScroll(c) > 0) {  // a click on the bar's track: jump there
                thumbCol_ = c;
                thumbGrab_ = hit_.thumb[c].h / 2;
            }
        }
        if (thumbCol_ >= 0) { dragThumbTo(); return; }
        {
            const auto& rows = hit_.groupRows;
            for (size_t i = 0; i < rows.size(); ++i)
                if (rows[i].contains(px_, py_)) { pressCol_ = kGroups; pressRow_ = hit_.groupIdx[i]; }
            for (size_t i = 0; i < hit_.trackRows.size(); ++i)
                if (hit_.trackRows[i].contains(px_, py_)) { pressCol_ = kTracks; pressRow_ = hit_.trackIdx[i]; }
            if (pressCol_ < 0)
                for (int c = 0; c < 2; ++c)
                    if (hit_.panel[c].contains(px_, py_)) pressCol_ = c;  // a press on the empty part of a list still drags it
            pressY_ = py_;
            pressScroll_ = pressCol_ >= 0 ? scroll_[pressCol_] : 0;
        }
        return;
    }
    if (down_ && held) {
        if (thumbCol_ >= 0) {  // drag the scrollbar
            dragThumbTo();
        } else if (pressCol_ >= 0 && (dragging_ || std::fabs(py_ - pressY_) > 4)) {  // drag the list (touch)
            dragging_ = true;
            scroll_[pressCol_] = std::clamp(pressScroll_ - (py_ - pressY_), 0.0f, maxScroll(pressCol_));
        }
        return;
    }
    if (down_ && !held) {  // released
        const bool wasDrag = dragging_;
        const int col = pressCol_, row = pressRow_;
        down_ = dragging_ = false;
        pressCol_ = pressRow_ = thumbCol_ = -1;
        if (!wasDrag && col >= 0 && row >= 0) activateRow(col, row);
    }
}

std::string MusicScreen::timeText(int ms) const {
    if (ms < 0) ms = 0;
    const int s = ms / 1000;
    char b[16];
    std::snprintf(b, sizeof b, "%d:%02d", s / 60, s % 60);
    return b;
}

void MusicScreen::draw(SDL_Renderer* r, const UiSkin& skin) {
    kit::loadFonts(r);
    kit::setPixelFont(&skin);
    const kit::Canvas cv = kit::begin(r);
    const kit::Look& L = kit::look();
    kit::fill(r, {0, 0, cv.w, cv.h}, kit::withAlpha(L.bg, 0.94f));
    hit_ = {};

    // ---- header
    const float hx = std::max(kM, kit::backRect().r() + 6);  // right of the shared Back (design pass)
    const FRect head{hx, 8, cv.w - hx - kM, 26};
    kit::panel(r, head);
    kit::icon(r, Icon::Music, head.x + 14, head.cy(), 14, L.accent, true);
    kit::textMid(r, "Music", head.x + 28, head.y, head.h, 9.0f, L.text, kit::Align::Left, kit::Weight::Heavy);
    // right-aligned pills sized by their labels (the pixel font at 400x240 is wider than a fixed 30-55 u pill)
    float titleX = head.r() - 5;
    auto titleButton = [&](kit::FRect& rc, int slot, const char* label) {
        const float w = std::max(30.0f, kit::textW(label, kSmall, kit::Weight::Bold) + 12.0f);
        titleX -= w;
        rc = {titleX, head.cy() - 8, w, 16};
        titleX -= 3;
        kit::button(r, anim::id("music.title", slot), rc, label, false,
                    {rc.contains(px_, py_), false, false, false}, Icon::None, kSmall);
    };
    titleButton(hit_.titleTrack, 1, "Use track");
    titleButton(hit_.titleShuffle, 2, "Shuffle");
    titleButton(hit_.titleOriginal, 3, "Original");

    // ---- columns
    const float top = head.b() + kGap, barH = 40, footH = 24;
    const float bottom = cv.h - footH - barH - kGap * 2;
    const float leftW = std::min(130.0f, cv.w * 0.32f);
    const FRect left{kM, top, leftW, bottom - top}, right{kM + leftW + kGap, top, cv.w - 2 * kM - leftW - kGap, bottom - top};
    kit::panel(r, left);
    kit::panel(r, right);
    hit_.panel[kGroups] = left;
    hit_.panel[kTracks] = right;
    setViewHeights(left.h - 2 * kPad, right.h - 2 * kPad);  // the scroll model learns how much of each list is visible
    if (groups_.empty()) {
        kit::textMid(r, "No music found in the game data.", right.x + 8, right.y, 20, 5.0f, L.textDim);
    }
    bool rimTarget = false;  // the focused row is on screen this frame (else the gliding rim has nothing to sit on)
    auto column = [&](const FRect& area, int col) {
        const bool focused = column_ == col;
        const bool isGroups = col == kGroups;
        const int count = rowCount(col);
        const int sel = selectedRow(col);
        const float viewH = view_[col];
        const float maxS = maxScroll(col);
        // The drawn offset eases toward the real one, and never leaves 0 .. maxScroll (a spring overshoot would cut the first row).
        const float eased = std::clamp(anim::ease(anim::id("music.scroll", static_cast<uint32_t>(col) + 1), scroll_[col], anim::kSnappy), 0.0f, maxS);
        SDL_Rect old{};
        const bool had = SDL_RenderIsClipEnabled(r) == SDL_TRUE;
        if (had) SDL_RenderGetClipRect(r, &old);
        const SDL_Rect clip{static_cast<int>(std::floor(area.x)), static_cast<int>(std::floor(area.y + kPad)), static_cast<int>(std::ceil(area.w)),
                            static_cast<int>(std::ceil(viewH))};
        SDL_RenderSetClipRect(r, &clip);  // SDL scales the clip rect by the render scale
        for (int i = 0; i < count; ++i) {
            const FRect row{area.x + 3, area.y + kPad + i * kRowH - eased, area.w - 8, kRowH - 1};
            if (row.b() < area.y || row.y > area.b()) continue;
            const bool on = i == sel;
            const bool playingRow = isGroups ? playG_ == i : (playG_ == group_ && playT_ == i);
            if (on) {
                kit::roundFill(r, row, kit::rSmall, focused ? kit::withAlpha(L.accent, 0.9f) : kit::withAlpha(L.accent, 0.28f));
                if (focused) {
                    rim_.to(row);
                    rimTarget = true;
                }
            } else if (row.contains(px_, py_) && !dragging_) {
                kit::roundFill(r, row, kit::rSmall, L.hover);
            }
            const kit::Argb ink = on && focused ? L.accentText : L.text;
            std::string title;
            if (isGroups) title = groups_[static_cast<size_t>(i)].title;
            else title = groups_[static_cast<size_t>(group_)].tracks[static_cast<size_t>(i)].title;
            const float tx = row.x + (isGroups ? 5 : 16);
            if (!isGroups) {
                kit::icon(r, playingRow && !paused_ ? Icon::Sound : Icon::Music, row.x + 8, row.cy(), 8, on && focused ? L.accentText : (playingRow ? L.accent : L.textDim), playingRow);
            } else if (playingRow) {
                kit::icon(r, Icon::Sound, row.r() - 8, row.cy(), 8, on && focused ? L.accentText : L.accent, true);
            }
            const float maxW = row.r() - tx - (isGroups ? (playingRow ? 18 : 22) : 6);
            kit::textMid(r, kit::fit(title, 5.0f, maxW), tx, row.y, row.h, 5.0f, ink, kit::Align::Left, kit::Weight::Bold);
            if (isGroups) {
                kit::textMid(r, std::to_string(groups_[static_cast<size_t>(i)].tracks.size()), row.r() - 5 - (playingRow ? 11 : 0), row.y, row.h, kSmall,
                             on && focused ? kit::withAlpha(L.accentText, 0.75f) : L.textDim, kit::Align::Right);
            }
            // only the part of the row that is inside the list can be hit
            const FRect visible{row.x, std::max(row.y, area.y + kPad), row.w, std::min(row.b(), area.y + kPad + viewH) - std::max(row.y, area.y + kPad)};
            if (visible.h > 0) {
                (isGroups ? hit_.groupRows : hit_.trackRows).push_back(visible);
                (isGroups ? hit_.groupIdx : hit_.trackIdx).push_back(i);
            }
        }
        if (had) SDL_RenderSetClipRect(r, &old);
        else SDL_RenderSetClipRect(r, nullptr);
        if (maxS > 0) {  // the scrollbar: a track you can click and a thumb you can drag
            const FRect trk{area.r() - 5, area.y + kPad, 4, viewH};
            const float th = std::max(10.0f, viewH * viewH / (viewH + maxS));
            const FRect thumb{trk.x, trk.y + (viewH - th) * (eased / maxS), trk.w, th};
            kit::roundFill(r, trk, 2, kit::withAlpha(L.textDim, 0.12f));
            const bool grab = thumbCol_ == col || thumb.contains(px_, py_);
            kit::roundFill(r, thumb, 2, kit::withAlpha(grab ? L.text : L.textDim, grab ? 0.8f : 0.55f));
            hit_.track[col] = {trk.x - 2, trk.y, trk.w + 4, trk.h};
            hit_.thumb[col] = {thumb.x - 2, thumb.y, thumb.w + 4, thumb.h};
        }
    };
    column(left, kGroups);
    column(right, kTracks);
    // The focus rim glides (spring) toward the focused row. Drawn unclipped it floated over the header gap and the top of the
    // list (the "grey box" under Back) whenever its row was scrolled out or the focus had just jumped. It now only exists while
    // a focused row is on screen, and is clipped to the lists' rows.
    if (!rimTarget) rim_.hide();
    if (rim_.shown()) {
        SDL_Rect oldRim{};
        const bool hadRim = SDL_RenderIsClipEnabled(r) == SDL_TRUE;
        if (hadRim) SDL_RenderGetClipRect(r, &oldRim);
        const SDL_Rect rc{static_cast<int>(std::floor(left.x)), static_cast<int>(std::floor(top + kPad)), static_cast<int>(std::ceil(right.r() - left.x)),
                          static_cast<int>(std::ceil(view_[kGroups]))};
        SDL_RenderSetClipRect(r, &rc);
        rim_.draw(r, kit::rSmall + 1, false);
        if (hadRim) SDL_RenderSetClipRect(r, &oldRim);
        else SDL_RenderSetClipRect(r, nullptr);
    }

    // ---- transport bar
    const FRect bar{kM, bottom + kGap, cv.w - 2 * kM, barH};
    kit::panel(r, bar);
    const Track* np = nowPlaying();
    const float btn = 18, by = bar.y + 5;
    const float cx = bar.cx();
    hit_.prev = {cx - btn * 1.5f - 4, by, btn, btn};
    hit_.play = {cx - btn / 2, by, btn, btn};
    hit_.next = {cx + btn * 0.5f + 4, by, btn, btn};
    auto hov = [&](const FRect& b) { return kit::Interact{b.contains(px_, py_), false, false, np == nullptr && &b != &hit_.play}; };
    kit::iconButton(r, anim::id("music.prev"), hit_.prev, Icon::Left, hov(hit_.prev));
    kit::iconButton(r, anim::id("music.play"), hit_.play, np && !paused_ ? Icon::Pause : Icon::Play, hov(hit_.play), true);
    kit::iconButton(r, anim::id("music.next"), hit_.next, Icon::Right, hov(hit_.next));
    const std::string name = np ? np->title : "Pick a track";
    kit::textMid(r, kit::fit(name, 5.0f, cx - btn * 1.5f - 20 - bar.x), bar.x + 8, by, btn, 5.0f, np ? L.text : L.textDim, kit::Align::Left, kit::Weight::Bold);
    if (np) {
        const std::string grp = groups_[static_cast<size_t>(playG_)].title;
        kit::textMid(r, kit::fit(grp, kSmall, bar.r() - (cx + btn * 1.5f + 12) - 8), bar.r() - 8, by, btn, kSmall, L.textDim, kit::Align::Right);
    }
    // progress
    Audio& au = Audio::get();
    const int pos = au.bgmPositionMs(), len = au.bgmLengthMs();
    hit_.bar = {bar.x + 8, bar.b() - 12, bar.w - 16, 4};
    kit::roundFill(r, hit_.bar, 2, kit::withAlpha(L.textDim, 0.3f));
    if (np && len > 0 && pos >= 0) {
        const float f = std::clamp(static_cast<float>(pos) / static_cast<float>(len), 0.0f, 1.0f);
        kit::roundFill(r, {hit_.bar.x, hit_.bar.y, std::max(3.0f, hit_.bar.w * f), hit_.bar.h}, 2, L.accent);
        kit::textMid(r, timeText(pos), hit_.bar.x, hit_.bar.y - 9, 8, kSmall, L.textDim, kit::Align::Left);
        kit::textMid(r, timeText(len), hit_.bar.r(), hit_.bar.y - 9, 8, kSmall, L.textDim, kit::Align::Right);
    } else if (np && !au.enabled()) {
        kit::textMid(r, "No audio device", hit_.bar.x, hit_.bar.y - 9, 8, kSmall, L.warn, kit::Align::Left);
    }

    // ---- footer
    const FRect foot{0, cv.h - footH, cv.w, footH};
    kit::fill(r, foot, kit::withAlpha(L.panel, 0.92f));
    kit::fill(r, {0, foot.y, cv.w, 0.4f}, L.border);
    hit_.back = kit::backRect();
    kit::backButton(r, {hit_.back.contains(px_, py_), false, false, false});
    if (cv.w >= 200)  // the hint shortens (and is fitted) on the 400x240 pixel screen, so it never runs into Back
        kit::textMid(r, kit::fit(cv.pixel ? Prompt::label(Prompt::Confirm) + " play  " + Prompt::tabs() + " skip  " + Prompt::label(Prompt::Back) + " back" : "Up / down choose   " + Prompt::label(Prompt::Confirm) + " play   " + Prompt::tabs() + " previous / next   " + Prompt::label(Prompt::Back) + " back", kSmall,
                                  cv.w - 2 * kM, kit::Weight::Bold),
                     cv.w - kM, foot.y, footH, kSmall, L.textDim, kit::Align::Right, kit::Weight::Bold);
    kit::end(r);
}

}  // namespace mvr
