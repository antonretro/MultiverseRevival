#pragma once
#include <SDL_keycode.h>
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
// Mouse / touch: click a row, the three round buttons, Back; the wheel scrolls the focused column.
// Leaving restores the audio folders the screen found (the title's) and stops the jukebox, so the title music comes back.
class MusicScreen {
public:
    struct Track {
        std::string title;  // the file name without extension ("Overworld")
        std::string name;   // what Audio::playBGM looks up (the same)
        std::string dir;    // the BGM folder it was found in
    };
    struct Group {
        std::string title;
        std::vector<Track> tracks;
    };
    enum class Action { None, Back };
    enum Column { kGroups, kTracks };

    // Lists the BGM of every data folder (pack and disk through the Vfs). Same-named tracks keep the first folder's file.
    void scan(const std::vector<std::string>& dataDirs);
    const std::vector<Group>& groups() const { return groups_; }
    int trackCount() const;

    void open();   // remembers the audio folders, focus on the first group
    void close();  // restores them and stops the music (the title picks its own up again)
    bool active() const { return active_; }

    Action update(const UiInput& in);
    void pointer(int uiX, int uiY, bool click);
    void wheel(int dy);
    void draw(SDL_Renderer* r, const UiSkin& skin);

    // State (tests, screenshots).
    int group() const { return group_; }
    int track() const { return track_; }
    int column() const { return column_; }
    bool playing() const { return playG_ >= 0 && !paused_; }
    bool hasNowPlaying() const { return playG_ >= 0; }
    const Track* nowPlaying() const;
    void play(int g, int t);  // starts a track (restarts it when it is the one playing)
    void togglePause();       // play <-> pause the current track; nothing playing: plays the focused track
    void step(int dir);       // the next / previous track in the playing group (wraps)

private:
    void move(int dy);
    std::string timeText(int ms) const;
    std::vector<Group> groups_;
    bool active_ = false, paused_ = false;
    int group_ = 0, track_ = 0, column_ = kGroups;
    int playG_ = -1, playT_ = -1;
    std::vector<std::string> savedSound_, savedBgm_;
    bool pendingBack_ = false;  // the Back button was clicked: update() reports it
    float px_ = -1, py_ = -1;
    bool down_ = false;
    float scroll_[2] = {0, 0};
    kit::FocusRim rim_;
    struct Hit {
        std::vector<kit::FRect> groupRows, trackRows;
        std::vector<int> groupIdx, trackIdx;
        kit::FRect prev, play, next, back, bar;
    } hit_;
};

}  // namespace mvr
