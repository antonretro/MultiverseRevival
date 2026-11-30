#include "game/states/MusicScreen.h"
#include <SDL.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <map>
#include <set>
#include "engine/audio/Audio.h"
#include "engine/platform/Screen.h"
#include "engine/platform/Vfs.h"

namespace mvr {

namespace {
using kit::FRect;
using kit::Icon;
namespace fs = std::filesystem;

constexpr float kRowH = 14, kM = 12, kGap = 6;
constexpr float kSmall = 13.0f / 3;

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
bool isMusicFile(const fs::path& p) {
    const std::string e = lower(p.extension().string());
    return e == ".ogg" || e == ".mp3" || e == ".wav";
}
}  // namespace

void MusicScreen::scan(const std::vector<std::string>& dataDirs) {
    groups_.clear();
    std::map<std::string, Group> styles;  // sorted by style name
    Group general;
    general.title = "Menus and general";
    std::set<std::string> seenGeneral;
    std::map<std::string, std::set<std::string>> seenStyle;
    auto addTracks = [&](Group& g, std::set<std::string>& seen, const fs::path& dir) {
        if (!vfs::isDir(dir)) return;
        std::vector<Track> found;
        for (const vfs::Entry& e : vfs::list(dir)) {
            if (e.is_directory() || !isMusicFile(e.path())) continue;
            const std::string stem = e.path().stem().string();
            if (!seen.insert(lower(stem)).second) continue;  // a same-named track in an earlier data folder wins
            found.push_back({stem, stem, dir.generic_string(), e.path().filename().string()});
        }
        std::sort(found.begin(), found.end(), [](const Track& a, const Track& b) { return lower(a.title) < lower(b.title); });
        g.tracks.insert(g.tracks.end(), found.begin(), found.end());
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
    auto byTitle = [](const Track& a, const Track& b) { return lower(a.title) < lower(b.title); };
    std::sort(general.tracks.begin(), general.tracks.end(), byTitle);  // sorted across the data folders, not per folder
    for (auto& [name, g] : styles) std::sort(g.tracks.begin(), g.tracks.end(), byTitle);
    if (!general.tracks.empty()) groups_.push_back(std::move(general));
    for (auto& [name, g] : styles)
        if (!g.tracks.empty()) groups_.push_back(std::move(g));
    group_ = track_ = 0;
    column_ = kGroups;
    playG_ = playT_ = -1;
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

void MusicScreen::open() {
    active_ = true;
    paused_ = false;
    playG_ = playT_ = -1;
    group_ = track_ = 0;
    column_ = kGroups;
    scroll_[0] = scroll_[1] = 0;
    rim_.hide();
    anim::cue(UiSfx::Pop);
}

void MusicScreen::close() {
    if (!active_) return;
    Audio::get().stopBGM();  // the audio folders were never touched, so whatever the stage behind loaded is still right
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
    au.restartBGM((fs::path(tr.dir) / tr.file).generic_string(), true);
    au.pauseBGM(false);
    playG_ = g;
    playT_ = t;
    paused_ = false;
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
    if (g == group_) track_ = t;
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
            anim::cue(UiSfx::Move);
        }
    } else {
        const int n = static_cast<int>(groups_[static_cast<size_t>(group_)].tracks.size());
        const int t = std::clamp(track_ + dy, 0, std::max(0, n - 1));
        if (t != track_) {
            track_ = t;
            anim::cue(UiSfx::Move);
        }
    }
}

MusicScreen::Action MusicScreen::update(const UiInput& in) {
    if (!active_) return Action::None;
    if (pendingBack_) {
        pendingBack_ = false;
        anim::cue(UiSfx::Back);
        return Action::Back;
    }
    if (in.cancel) {
        anim::cue(UiSfx::Back);
        if (column_ == kTracks) { column_ = kGroups; return Action::None; }
        return Action::Back;
    }
    if (in.up) move(-1);
    if (in.down) move(1);
    if (in.left && column_ == kTracks) { column_ = kGroups; anim::cue(UiSfx::Move); }
    if (in.right && column_ == kGroups && !groups_.empty() && !groups_[static_cast<size_t>(group_)].tracks.empty()) {
        column_ = kTracks;
        anim::cue(UiSfx::Move);
    }
    if (in.prevTab) step(-1);
    if (in.nextTab) step(1);
    if (in.confirm) {
        if (column_ == kGroups) {
            if (!groups_.empty() && !groups_[static_cast<size_t>(group_)].tracks.empty()) { column_ = kTracks; anim::cue(UiSfx::Ok); }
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
    scroll_[column_] = std::max(0.0f, scroll_[column_] - dy * kRowH * 2);
}

void MusicScreen::pointer(int uiX, int uiY, bool click) {
    const float k = static_cast<float>(screenLayout().uiScale) / kit::scaleFor(screenLayout().outH);
    px_ = uiX * k;
    py_ = uiY * k;
    if (!click) return;
    if (hit_.back.contains(px_, py_)) {
        pendingBack_ = true;
        return;
    }
    if (hit_.prev.contains(px_, py_)) { step(-1); anim::cue(UiSfx::Tick); return; }
    if (hit_.next.contains(px_, py_)) { step(1); anim::cue(UiSfx::Tick); return; }
    if (hit_.play.contains(px_, py_)) { togglePause(); anim::cue(UiSfx::Tick); return; }
    if (hit_.bar.contains(px_, py_) && playG_ >= 0) {
        const int len = Audio::get().bgmLengthMs();
        if (len > 0) Audio::get().seekBGM(static_cast<int>(len * std::clamp((px_ - hit_.bar.x) / hit_.bar.w, 0.0f, 1.0f)));
        return;
    }
    for (size_t i = 0; i < hit_.groupRows.size(); ++i)
        if (hit_.groupRows[i].contains(px_, py_)) {
            if (group_ != hit_.groupIdx[i]) { group_ = hit_.groupIdx[i]; track_ = 0; scroll_[kTracks] = 0; }
            column_ = kGroups;
            anim::cue(UiSfx::Move);
            return;
        }
    for (size_t i = 0; i < hit_.trackRows.size(); ++i)
        if (hit_.trackRows[i].contains(px_, py_)) {
            const int t = hit_.trackIdx[i];
            column_ = kTracks;
            if (playG_ == group_ && playT_ == t) togglePause();
            else play(group_, t);
            track_ = t;
            anim::cue(UiSfx::Ok);
            return;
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
    const FRect head{kM, 8, cv.w - 2 * kM, 26};
    kit::panel(r, head);
    kit::icon(r, Icon::Music, head.x + 14, head.cy(), 14, L.accent, true);
    kit::textMid(r, "Music", head.x + 28, head.y, head.h, 9.0f, L.text, kit::Align::Left, kit::Weight::Heavy);
    const std::string sub = std::to_string(trackCount()) + (trackCount() == 1 ? " track" : " tracks") + " in " + std::to_string(groups_.size()) +
                            (groups_.size() == 1 ? " group" : " groups");
    kit::textMid(r, sub, head.r() - 8, head.y, head.h, kSmall, L.textDim, kit::Align::Right);

    // ---- columns
    const float top = head.b() + kGap, barH = 40, footH = 24;
    const float bottom = cv.h - footH - barH - kGap * 2;
    const float leftW = std::min(130.0f, cv.w * 0.32f);
    const FRect left{kM, top, leftW, bottom - top}, right{kM + leftW + kGap, top, cv.w - 2 * kM - leftW - kGap, bottom - top};
    kit::panel(r, left);
    kit::panel(r, right);
    if (groups_.empty()) {
        kit::textMid(r, "No music found in the game data.", right.x + 8, right.y, 20, 5.0f, L.textDim);
    }
    auto column = [&](const FRect& area, int col) {
        const bool focused = column_ == col;
        const bool isGroups = col == kGroups;
        const int count = isGroups ? static_cast<int>(groups_.size()) : (groups_.empty() ? 0 : static_cast<int>(groups_[static_cast<size_t>(group_)].tracks.size()));
        const int sel = isGroups ? group_ : track_;
        const float viewH = area.h - 6;
        // keep the selected row in view, and the wheel's offset inside the list
        float& sc = scroll_[col];
        const float maxScroll = std::max(0.0f, count * kRowH - viewH);
        const float selTop = sel * kRowH, selBot = selTop + kRowH;
        if (focused) {
            if (selTop < sc) sc = selTop;
            else if (selBot > sc + viewH) sc = selBot - viewH;
        }
        sc = std::clamp(sc, 0.0f, maxScroll);
        const float eased = anim::ease(anim::id("music.scroll", static_cast<uint32_t>(col) + 1), sc, anim::kSnappy);
        SDL_Rect old{};
        const bool had = SDL_RenderIsClipEnabled(r) == SDL_TRUE;
        if (had) SDL_RenderGetClipRect(r, &old);
        const SDL_Rect clip{static_cast<int>(std::floor(area.x)), static_cast<int>(std::floor(area.y + 3)), static_cast<int>(std::ceil(area.w)),
                            static_cast<int>(viewH)};
        SDL_RenderSetClipRect(r, &clip);  // SDL scales the clip rect by the render scale
        for (int i = 0; i < count; ++i) {
            const FRect row{area.x + 3, area.y + 3 + i * kRowH - eased, area.w - 6, kRowH - 1};
            if (row.b() < area.y || row.y > area.b()) continue;
            const bool on = i == sel;
            const bool playingRow = isGroups ? playG_ == i : (playG_ == group_ && playT_ == i);
            if (on) {
                kit::roundFill(r, row, kit::rSmall, focused ? kit::withAlpha(L.accent, 0.9f) : kit::withAlpha(L.accent, 0.28f));
                if (focused && col == column_) rim_.to(row);
            } else if (row.contains(px_, py_)) {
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
            (isGroups ? hit_.groupRows : hit_.trackRows).push_back(row);
            (isGroups ? hit_.groupIdx : hit_.trackIdx).push_back(i);
        }
        if (had) SDL_RenderSetClipRect(r, &old);
        else SDL_RenderSetClipRect(r, nullptr);
        if (maxScroll > 0) {  // a thin scroll thumb
            const float th = std::max(10.0f, viewH * viewH / (viewH + maxScroll));
            kit::roundFill(r, {area.r() - 3, area.y + 3 + (viewH - th) * (eased / maxScroll), 1.5f, th}, 0.75f, kit::withAlpha(L.textDim, 0.6f));
        }
    };
    column(left, kGroups);
    column(right, kTracks);
    rim_.draw(r, kit::rSmall + 1, false);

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
    hit_.back = {kM, foot.y + 3, 44, footH - 6};
    kit::button(r, anim::id("music.back"), hit_.back, "Back", false, {hit_.back.contains(px_, py_), false, false, false}, Icon::Left);
    if (cv.w >= 200)  // the hint shortens (and is fitted) on the 400x240 pixel screen, so it never runs into Back
        kit::textMid(r, kit::fit(cv.pixel ? "Enter play  Q/E skip  Esc back" : "Up / down choose   Enter play   Q / E previous / next   Esc back", kSmall,
                                  cv.w - 2 * kM - hit_.back.w - 8, kit::Weight::Bold),
                     cv.w - kM, foot.y, footH, kSmall, L.textDim, kit::Align::Right, kit::Weight::Bold);
    kit::end(r);
}

}  // namespace mvr
