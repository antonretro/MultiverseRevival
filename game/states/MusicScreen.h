#pragma once
#include <SDL_keycode.h>
#include <future>
#include <memory>
#include <string>
#include <vector>
#include "engine/ui/Anim.h"
#include "engine/ui/Kit.h"
#include "engine/ui/UiKit.h"

struct SDL_Renderer;

namespace mvr {

// The jukebox (title > Music icon; 1.0 title icon row, ours): every BGM track the installed games ship, listed by style, with
// play / pause, previous / next and a progress bar. Plays through Audio (the one BGM channel), looping each track like the
// stages do. Left column = the groups ("Menus and general" = Resources/BGM, then one per GameThemes/<Style>/BGM folder),
// right column = the group's tracks. Keys / pad: up / down move, left / right switch column, Enter plays (a group: opens its
// tracks), Enter on the playing track pauses it, Q / E (L / R) previous / next track, Esc back (tracks -> groups -> title).
// Mouse / touch: click (release) a row, the three round buttons, Back; the wheel scrolls the list under the pointer; drag a list
// or its scrollbar to scroll it; the progress bar seeks.
// A track plays by its full file path (Audio treats a name with a folder in it as a path), so two tracks with the same name in
// different styles are never mixed up and the audio search folders are never touched: leaving only stops the jukebox, and the
// title (or whatever the attract stage loaded) picks its own music up again.
//
// Scrolling (a model of its own, so tests need no window): each list has an offset in u, clamped to 0 .. maxScroll, and the
// selected row is scrolled fully into view whenever the SELECTION changes (keys, clicks, next / previous), never every frame, so
// the wheel and drag can scroll away from it. The first and the last row are always fully reachable.
class MusicScreen {
public:
    struct Track {
        std::string title;  // the file name without extension ("Overworld")
        std::string name;   // the file name without extension (what the stages call it)
        std::string dir;    // the BGM folder it was found in
        std::string file;   // the file name with its extension: dir + file is the path the jukebox plays
    };
    struct Group {
        std::string title;
        std::vector<Track> tracks;
    };
    enum class Action { None, Back, TitleOriginal, TitleShuffle, TitleTrack };
    enum Column { kGroups, kTracks };
    static constexpr float kRowH = 14;  // one list row, in u

    // Lists the BGM of every data folder (pack and disk through the Vfs). Same-named tracks keep the first folder's file.
    // Lists every BGM track by name only (no file is opened or decoded). The list is cached between visits: the same data folders
    // and style packs reuse it, so reopening the jukebox is instant. `force` rescans.
    void scan(const std::vector<std::string>& dataDirs, bool force = false);
    // The style packs scan() lists (style, folder): StyleCatalog::packs() read on the calling thread. prewarm takes this copy on
    // the main thread for its worker (review: a pack mounted meanwhile rebuilds that list, StyleCatalog::rescan).
    using PackDirs = std::vector<std::pair<std::string, std::string>>;
    static PackDirs packDirs();
    void scanWith(const std::vector<std::string>& dataDirs, const PackDirs& packs, bool force = false);
    // Starts listing the tracks on a worker thread (the title calls it once it is up), so opening the jukebox finds the list ready.
    // scan() picks the finished list up (or waits for the rest of it). Harmless to call again.
    void prewarm(const std::vector<std::string>& dataDirs);
    const std::vector<Group>& groups() const { return groups_; }
    int trackCount() const;

    void open();                       // focus on the first group
    void close(bool keepPlaying = false);  // keepPlaying: Odyssey-style menu jukebox keeps the track going
    bool active() const { return active_; }

    Action update(const UiInput& in);
    // held = the left button is down. A press starts a click or a drag; the release activates a row that was not dragged.
    void pointer(int uiX, int uiY, bool click, bool held = false);
    void wheel(int dy);  // the list under the pointer, else the focused one
    void draw(SDL_Renderer* r, const UiSkin& skin);

    // State (tests, screenshots).
    int group() const { return group_; }
    int track() const { return track_; }
    int column() const { return column_; }
    bool playing() const { return playG_ >= 0 && !paused_; }
    bool hasNowPlaying() const { return playG_ >= 0; }
    const Track* nowPlaying() const;
    std::string titleTrackPath() const;
    void play(int g, int t);  // starts a track (restarts it when it is the one playing)
    void togglePause();       // play <-> pause the current track; nothing playing: plays the focused track
    void step(int dir);       // the next / previous track in the playing group (wraps)
    void seekBy(int ms);      // pad LT / RT: jump in the playing track

    // Scrolling model (see above). setViewHeights is called by draw() with the lists' visible heights.
    void setViewHeights(float groupsH, float tracksH);
    int rowCount(int col) const;
    float scrollOffset(int col) const { return scroll_[col]; }
    float maxScroll(int col) const;
    void scrollBy(int col, float dy);  // clamped
    void ensureVisible(int col);       // the selected row fully inside the view
    bool rowFullyVisible(int col, int index) const;
    int selectedRow(int col) const { return col == kGroups ? group_ : track_; }

private:
    void move(int dy);
    void activateRow(int col, int index);
    std::string timeText(int ms) const;
    std::vector<Group> groups_;
    std::future<std::unique_ptr<MusicScreen>> job_;  // the prewarm
    std::string scanKey_;  // the data folders + style packs the cached list was made for
    bool active_ = false, paused_ = false;
    int group_ = 0, track_ = 0, column_ = kGroups;
    int playG_ = -1, playT_ = -1;
    bool pendingBack_ = false;
    Action pendingTitle_ = Action::None;
    float px_ = -1, py_ = -1;
    float scroll_[2] = {0, 0}, view_[2] = {120, 120};
    // pointer state: a press on a row, a drag of the list, a drag of a scrollbar thumb
    bool down_ = false, dragging_ = false;
    int pressCol_ = -1, pressRow_ = -1, thumbCol_ = -1;
    float pressY_ = 0, pressScroll_ = 0, thumbGrab_ = 0;
    kit::FocusRim rim_;
    struct Hit {
        std::vector<kit::FRect> groupRows, trackRows;
        std::vector<int> groupIdx, trackIdx;
        kit::FRect prev, play, next, back, bar, titleOriginal, titleShuffle, titleTrack;
        kit::FRect panel[2], thumb[2], track[2];  // list panels, scrollbar thumbs and their tracks
    } hit_;
};

}  // namespace mvr
