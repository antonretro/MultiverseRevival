#include "game/editor/MusicPicker.h"
#include "engine/platform/GamePad.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>

#include "engine/audio/Audio.h"
#include "engine/platform/FileDialog.h"
#include "game/editor/EditorLook.h"

namespace mvr {

namespace {

constexpr int kRowH = 11;

std::string fitText(const UiSkin& skin, std::string s, int maxPx) {
    if (skin.font().textWidth(s) <= maxPx) return s;
    while (!s.empty() && skin.font().textWidth(s + "~") > maxPx) s.pop_back();
    return s + "~";
}

std::string clock(int ms) {
    if (ms < 0) return "-";
    char buf[32];
    std::snprintf(buf, sizeof buf, "%d:%02d.%d", ms / 60000, (ms / 1000) % 60, (ms / 100) % 10);
    return buf;
}

std::string extOf(const std::string& path) {
    std::string e = std::filesystem::path(path).extension().string();
    for (char& c : e) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return e.empty() ? e : e.substr(1);
}

}  // namespace

void MusicPicker::open(const std::string& current, bool area) {
    area_ = area;
    musiclib::rescan();
    build(current);
    status_.clear();
    statusTicks_ = 0;
    previewPath_.clear();
    loopDirty_ = false;
}

void MusicPicker::close() {
    if (!previewPath_.empty()) Audio::get().stopBGM();
    previewPath_.clear();
}

void MusicPicker::build(const std::string& focusId) {
    rows_.clear();
    rows_.push_back({false, area_ ? "Stage music (no area song)" : "Style music (default)", -1});
    const auto& songs = musiclib::songs();
    std::string game;
    focus_ = 0;
    for (size_t i = 0; i < songs.size(); ++i) {
        if (songs[i].game != game) {
            game = songs[i].game;
            rows_.push_back({true, game, -1});
        }
        if (!focusId.empty() && songs[i].id == focusId) focus_ = static_cast<int>(rows_.size());
        rows_.push_back({false, songs[i].title + (songs[i].midi && songs[i].title.find("MIDI") == std::string::npos ? "  (MIDI)" : ""), static_cast<int>(i)});
    }
    const int visible = listRect().h / kRowH;
    scroll_ = std::clamp(focus_ - visible / 2, 0, std::max(0, static_cast<int>(rows_.size()) - visible));
}

const SongInfo* MusicPicker::focusedSong() const {
    if (focus_ < 0 || focus_ >= static_cast<int>(rows_.size()) || rows_[size_t(focus_)].song < 0) return nullptr;
    const auto& songs = musiclib::songs();
    const int i = rows_[size_t(focus_)].song;
    return i < static_cast<int>(songs.size()) ? &songs[size_t(i)] : nullptr;
}

std::string MusicPicker::chosen() const {
    const SongInfo* s = focusedSong();
    return s ? s->id : std::string();
}

void MusicPicker::move(int delta) {
    const int n = static_cast<int>(rows_.size());
    if (n == 0) return;
    int f = focus_;
    const int step = delta > 0 ? 1 : -1;
    for (int k = 0; k < std::abs(delta); ++k) {
        int g = f + step;
        while (g >= 0 && g < n && rows_[size_t(g)].header) g += step;
        if (g < 0 || g >= n) break;
        f = g;
    }
    focus_ = f;
    const int visible = listRect().h / kRowH;
    if (focus_ < scroll_ + 1) scroll_ = std::max(0, focus_ - 1);
    if (focus_ >= scroll_ + visible) scroll_ = focus_ - visible + 1;
}

void MusicPicker::preview(bool restart) {
    const SongInfo* s = focusedSong();
    Audio& a = Audio::get();
    if (!s) { a.stopBGM(); previewPath_.clear(); return; }
    if (!restart && previewPath_ == s->path) { a.stopBGM(); previewPath_.clear(); return; }  // toggle off
    previewPath_ = s->path;
    a.restartBGM(s->path, true);
    edit_ = a.bgmLoop();
    if (!edit_.valid()) edit_ = {0, std::max(0, a.bgmLengthMs())};
    loopDirty_ = false;
    if (!a.enabled()) { status_ = "No sound device"; statusTicks_ = 180; }
}

void MusicPicker::nudgeLoop(bool begin, int ms) {
    Audio& a = Audio::get();
    const SongInfo* s = focusedSong();
    if (!s || previewPath_ != s->path) { status_ = Prompt::pick("Preview the song first (Space)", "Preview the song first ({X})"); statusTicks_ = 150; return; }
    const int len = std::max(0, a.bgmLengthMs());
    if (begin) edit_.beginMs = std::clamp(edit_.beginMs + ms, 0, std::max(0, edit_.endMs - 100));
    else edit_.endMs = std::clamp(edit_.endMs + ms, edit_.beginMs + 100, len);
    a.setBgmLoop(edit_);
    loopDirty_ = true;
}

void MusicPicker::saveLoop() {
    const SongInfo* s = focusedSong();
    if (!s || previewPath_ != s->path) { status_ = Prompt::pick("Preview the song first (Space)", "Preview the song first ({X})"); statusTicks_ = 150; return; }
    SongMeta meta = musiclib::readMeta(s->path);
    meta.loop = edit_;
    meta.autoLoop = false;
    if (musiclib::writeMeta(s->path, meta)) { status_ = "Loop saved"; loopDirty_ = false; Audio::get().forget(s->path); previewPath_.clear(); preview(true); }
    else status_ = "Can't save here (packed song): copy it to Music/Custom";
    statusTicks_ = 180;
}

void MusicPicker::resetLoop() {
    const SongInfo* s = focusedSong();
    if (!s) return;
    SongMeta meta = musiclib::readMeta(s->path);
    meta.loop.reset();
    meta.autoLoop = false;
    musiclib::writeMeta(s->path, meta);
    Audio::get().forget(s->path);
    preview(true);  // tags / MIDI markers, else a fresh search
    status_ = "Loop found again";
    statusTicks_ = 150;
}

void MusicPicker::cycleSoundFont() {
    const SongInfo* s = focusedSong();
    if (!s || !s->midi) { status_ = "SoundFonts are for MIDI songs"; statusTicks_ = 150; return; }
    std::vector<std::string> opts{""};
    for (const std::string& n : musiclib::soundFontNames()) opts.push_back(n);
    opts.push_back("default");
    SongMeta meta = musiclib::readMeta(s->path);
    auto it = std::find(opts.begin(), opts.end(), meta.soundFont);
    meta.soundFont = it == opts.end() || it + 1 == opts.end() ? opts.front() : *(it + 1);
    meta.loop.reset();  // the loop came from the old render
    if (!musiclib::writeMeta(s->path, meta)) { status_ = "Can't save here (packed song)"; statusTicks_ = 150; return; }
    Audio::get().forget(s->path);
    preview(true);
    status_ = "SoundFont: " + (meta.soundFont.empty() ? std::string("style's") : meta.soundFont);
    statusTicks_ = 180;
}

bool MusicPicker::importFile(const std::string& path) {
    std::string err, note;
    const std::string id = musiclib::importSong(path, err, note);
    if (id.empty()) { status_ = "Import failed: " + err; statusTicks_ = 240; return false; }
    build(id);
    status_ = "Imported " + id + (note.empty() ? "" : " (" + note + ")");
    statusTicks_ = 240;
    preview(true);
    return true;
}

MusicPicker::Result MusicPicker::handleEvent(const SDL_Event& e) {
    const bool shift = (SDL_GetModState() & KMOD_SHIFT) != 0;
    const int stepMs = shift ? 1000 : 100;
    if (e.type == SDL_MOUSEWHEEL) { move(e.wheel.y > 0 ? -3 : 3); return Result::None; }
    if (e.type == SDL_MOUSEBUTTONDOWN) {
        const UiRect lr = listRect();
        if (lr.contains(e.button.x, e.button.y)) {
            const int row = scroll_ + (e.button.y - lr.y) / kRowH;
            if (row >= 0 && row < static_cast<int>(rows_.size()) && !rows_[size_t(row)].header) {
                const bool again = row == focus_;
                focus_ = row;
                if (e.button.clicks >= 2) return Result::Assign;
                if (!again || e.button.button == SDL_BUTTON_RIGHT) preview(true);
            }
        }
        return Result::None;
    }
    if (e.type != SDL_KEYDOWN) return Result::None;
    switch (e.key.keysym.sym) {
        case SDLK_UP: move(-1); break;
        case SDLK_DOWN: move(1); break;
        case SDLK_PAGEUP: move(-10); break;
        case SDLK_PAGEDOWN: move(10); break;
        case SDLK_HOME: focus_ = 0; scroll_ = 0; break;
        case SDLK_END: move(100000); break;
        case SDLK_RETURN: case SDLK_KP_ENTER: return Result::Assign;
        case SDLK_ESCAPE: return Result::Cancel;
        case SDLK_SPACE: case SDLK_p: preview(false); break;
        case SDLK_LEFTBRACKET: nudgeLoop(true, -stepMs); break;
        case SDLK_RIGHTBRACKET: nudgeLoop(true, stepMs); break;
        case SDLK_COMMA: nudgeLoop(false, -stepMs); break;
        case SDLK_PERIOD: nudgeLoop(false, stepMs); break;
        case SDLK_t:  // hear the seam: 3 s before the loop end
            if (!previewPath_.empty()) Audio::get().seekBGM(std::max(0, edit_.endMs - 3000));
            break;
        case SDLK_s: saveLoop(); break;
        case SDLK_a: resetLoop(); break;
        case SDLK_f: cycleSoundFont(); break;
        case SDLK_n: if (area_) return Result::TypeName; break;
        case SDLK_i: {
            const std::string path = openFileDialog("Import song", std::string("Songs (ogg, mp3, wav, aif, mid)") + '\0' +
                                                   "*.ogg;*.mp3;*.wav;*.aif;*.aiff;*.mid;*.midi" + '\0' + '\0');
#ifdef _WIN32
            if (!path.empty()) importFile(path);
            break;
#else
            if (!path.empty()) { importFile(path); break; }
            return Result::ImportPrompt;  // no native dialog: type a path
#endif
        }
        default: break;
    }
    return Result::None;
}

void MusicPicker::draw(SDL_Renderer* r, const UiSkin& skin) {
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    edlook::window(r, skin, {2, 2, 412, 236}, area_ ? "BGM Area song" : "Stage music");
    const EditorLook& L = edlook::cur();
    const UiRect lr = listRect();
    edlook::fill(r, lr, L.bg);
    const int visible = lr.h / kRowH;
    for (int i = 0; i < visible; ++i) {
        const int ri = scroll_ + i;
        if (ri >= static_cast<int>(rows_.size())) break;
        const Row& row = rows_[size_t(ri)];
        const int y = lr.y + i * kRowH + 1;
        if (row.header) {
            skin.text(r, fitText(skin, row.text, lr.w - 12), lr.x + 3, y, edlook::focus(), BitmapFont::Align::Left, false);
            continue;
        }
        const bool foc = ri == focus_;
        if (foc) edlook::fill(r, {lr.x + 1, y - 1, lr.w - 10, kRowH}, L.hover);
        const bool playing = row.song >= 0 && !previewPath_.empty() && focusedSong() && foc && previewPath_ == focusedSong()->path;
        std::string label = (playing ? "> " : "  ") + row.text;
        skin.text(r, fitText(skin, label, lr.w - 16), lr.x + 8, y, foc ? edlook::focus() : edlook::text(), BitmapFont::Align::Left, false);
    }
    skin.scrollbar(r, {lr.x + lr.w - 8, lr.y, 8, lr.h}, scroll_, visible, static_cast<int>(rows_.size()));

    // ---- details
    const int x = 250, w = 158;
    int y = 22;
    auto line = [&](const std::string& s, unsigned colour) {
        skin.text(r, fitText(skin, s, w), x, y, colour, BitmapFont::Align::Left, false);
        y += 11;
    };
    const SongInfo* s = focusedSong();
    if (!s) {
        line(area_ ? "No area song:" : "No library song:", edlook::focus());
        line(area_ ? "the stage music plays." : "the style's own BGM plays.", edlook::text());
        y += 6;
        line(std::to_string(musiclib::songs().size()) + " songs in the library", edlook::textDim());
        if (musiclib::roots().empty()) line("(no Music folder found)", edlook::textDim());
    } else {
        line(s->title, edlook::focus());
        line(s->game + "  " + extOf(s->path), edlook::textDim());
        Audio& a = Audio::get();
        const bool playing = previewPath_ == s->path;
        if (playing) {
            line(clock(a.bgmPositionMs()) + " / " + clock(a.bgmLengthMs()) + (a.bgmRendering() ? "  rendering" : ""), edlook::text());
            line("Loop " + clock(edit_.beginMs) + " - " + clock(edit_.endMs) + (loopDirty_ ? " *" : ""), edlook::text());
            const SongMeta meta = musiclib::readMeta(s->path);
            if (meta.autoLoop && !loopDirty_) line("(loop found automatically)", edlook::textDim());
        } else {
            line(Prompt::pick("Space: preview", "{X}: preview"), edlook::textDim());
        }
        if (s->midi) {
            const SongMeta meta = musiclib::readMeta(s->path);
            std::string font = a.soundFontFor(meta.soundFont);
            font = font.empty() ? std::string("none found") : std::filesystem::path(font).filename().string();
            line("SoundFont: " + font + (meta.soundFont.empty() ? "" : " (set)"), edlook::text());
        }
        y += 4;
        // this track's credit (credits.json "tracks"), then the game's lines
        std::vector<std::pair<std::string, unsigned>> lines;
        if (auto c = musiclib::trackCredit(*s)) {
            if (!c->original.empty()) lines.push_back({"From: " + c->original, edlook::text()});
            if (!c->composer.empty()) lines.push_back({"By: " + c->composer, edlook::text()});
            if (!c->porter.empty()) lines.push_back({"Ported by: " + c->porter, edlook::text()});
            if (c->unconfirmed) lines.push_back({"(unconfirmed)", edlook::textDim()});
        }
        for (const std::string& c : musiclib::credits(s->game)) lines.push_back({c, edlook::textDim()});
        for (const auto& [c, colour] : lines) {  // word-wrapped to the column
            std::string cur;
            size_t p = 0;
            while (p <= c.size() && y <= 186) {
                size_t e = c.find(' ', p);
                if (e == std::string::npos) e = c.size();
                const std::string word = c.substr(p, e - p);
                const std::string next = cur.empty() ? word : cur + " " + word;
                if (!cur.empty() && skin.font().textWidth(next) > w) { line(cur, colour); cur = word; }
                else cur = next;
                p = e + 1;
            }
            if (!cur.empty() && y <= 186) line(cur, colour);
        }
    }

    // ---- footer
    const int fy = 210;
    skin.text(r, Prompt::pick("Enter: use  Space: preview  I: import" + std::string(area_ ? "  N: type name" : "") + "  Esc: back",
                              "{OK}: use  {X}: preview  {BACK}: back"),
              8, fy, edlook::textDim(), BitmapFont::Align::Left, false);
    skin.text(r, Prompt::pick("[ ] loop start  , . end  T test  S save  A auto  F font", "{LB} {RB} loop start  {LT} {RT} end  {Y} test  {RS} save"),
              8, fy + 11, edlook::textDim(), BitmapFont::Align::Left, false);
    if (statusTicks_ > 0) {
        --statusTicks_;
        skin.text(r, fitText(skin, status_, 400), 208, 198, edlook::focus(), BitmapFont::Align::Center, false);
    }
}

}  // namespace mvr
