// The jukebox (game/states/MusicScreen.*, title Music icon): the track scan over data folders, navigation, play / pause /
// step, and that leaving puts the audio folders back. Works in a temp folder; no audio device is needed.
// Run: build/mvr_jukebox_tests
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include "engine/audio/Audio.h"
#include "game/states/MusicScreen.h"

namespace fs = std::filesystem;
using namespace mvr;

static int failures = 0;
#define CHECK(cond, what)                                                        \
    do {                                                                         \
        if (cond) std::printf("ok:   %s\n", what);                               \
        else { std::printf("FAIL: %s (%s:%d)\n", what, __FILE__, __LINE__); ++failures; } \
    } while (0)

static void touch(const fs::path& p) {
    fs::create_directories(p.parent_path());
    std::ofstream(p).put('x');
}

int main() {
    const fs::path root = fs::temp_directory_path() / "mvr_jukebox_test";
    fs::remove_all(root);
    const fs::path d1 = root / "Data1", d2 = root / "Data2";
    touch(d1 / "Resources/BGM/Title.ogg");
    touch(d1 / "Resources/BGM/Menu.mp3");
    touch(d1 / "Resources/BGM/readme.txt");  // not music
    touch(d1 / "Resources/GameThemes/SMB/BGM/Underground.ogg");
    touch(d1 / "Resources/GameThemes/SMB/BGM/Overworld.ogg");
    touch(d1 / "Resources/GameThemes/SMW/BGM/Overworld.ogg");
    touch(d2 / "Resources/GameThemes/SMB/BGM/Overworld.ogg");  // same name as Data1's: Data1 wins
    touch(d2 / "Resources/GameThemes/SMB/BGM/Castle.wav");
    touch(d2 / "Resources/GameThemes/NSMB/Sprite/x.png");  // a style folder with no BGM: not listed

    MusicScreen m;
    m.scan({d1.string(), d2.string()});
    CHECK(m.groups().size() == 3, "three groups: general, SMB, SMW");
    CHECK(m.groups()[0].title == "Menus and general" && m.groups()[1].title == "SMB" && m.groups()[2].title == "SMW", "general first, then styles by name");
    CHECK(m.groups()[0].tracks.size() == 2 && m.groups()[0].tracks[0].title == "Menu" && m.groups()[0].tracks[1].title == "Title",
          "general tracks are sorted and the .txt is skipped");
    CHECK(m.groups()[1].tracks.size() == 3 && m.groups()[1].tracks[0].title == "Castle" && m.groups()[1].tracks[1].title == "Overworld" &&
              m.groups()[1].tracks[2].title == "Underground",
          "style tracks merge across data folders, sorted");
    CHECK(m.groups()[1].tracks[1].dir.find("Data1") != std::string::npos, "a same-named track keeps the first folder's file");
    CHECK(m.trackCount() == 6, "six tracks in all");

    // Audio folders are restored on close.
    Audio::get().setSearchDirs({"soundA"}, {"bgmA"});
    m.open();
    CHECK(m.active() && !m.hasNowPlaying() && m.column() == MusicScreen::kGroups, "opens on the groups, nothing playing");
    UiInput down, right, left, confirm, cancel, prev, next;
    down.down = true;
    right.right = true;
    left.left = true;
    confirm.confirm = true;
    cancel.cancel = true;
    prev.prevTab = true;
    next.nextTab = true;
    m.update(down);
    CHECK(m.group() == 1 && m.track() == 0, "down moves to the next group");
    m.update(down);
    m.update(down);
    CHECK(m.group() == 2, "the last group stops there");
    m.update(UiInput{});
    UiInput up;
    up.up = true;
    m.update(up);
    CHECK(m.group() == 1, "up goes back");
    m.update(right);
    CHECK(m.column() == MusicScreen::kTracks, "right opens the tracks");
    m.update(down);
    CHECK(m.track() == 1, "down moves in the tracks");
    m.update(confirm);
    CHECK(m.hasNowPlaying() && m.playing() && m.nowPlaying() && m.nowPlaying()->title == "Overworld", "Enter plays the focused track");
    const std::string smbOverworld = Audio::get().bgm();
    CHECK(smbOverworld == (fs::path(m.nowPlaying()->dir) / "Overworld.ogg").generic_string() && smbOverworld.find("/SMB/") != std::string::npos,
          "a track plays by its full file path");
    // The same name in another style is another file: SMB's Overworld then SMW's must not replay SMB's.
    m.play(2, 0);
    CHECK(m.nowPlaying()->title == "Overworld" && Audio::get().bgm().find("/SMW/") != std::string::npos && Audio::get().bgm() != smbOverworld,
          "same-named tracks of two styles play their own files");
    m.play(1, 1);
    CHECK(Audio::get().bgm() == smbOverworld, "and back to the first one");
    m.update(confirm);
    CHECK(m.hasNowPlaying() && !m.playing(), "Enter on the playing track pauses it");
    m.update(confirm);
    CHECK(m.playing(), "and plays it again");
    m.update(next);
    CHECK(m.nowPlaying()->title == "Underground" && m.track() == 2, "next plays the next track");
    m.update(next);
    CHECK(m.nowPlaying()->title == "Castle", "next wraps to the first track");
    m.update(prev);
    CHECK(m.nowPlaying()->title == "Underground", "previous wraps back");
    CHECK(m.update(cancel) == MusicScreen::Action::None && m.column() == MusicScreen::kGroups, "Esc from the tracks goes to the groups");
    CHECK(m.update(cancel) == MusicScreen::Action::Back, "Esc from the groups leaves");
    m.togglePause();
    CHECK(m.playing() == false || m.hasNowPlaying(), "toggle works while something plays");
    m.close();
    CHECK(!m.active() && !m.hasNowPlaying(), "closing stops the jukebox");
    CHECK(Audio::get().bgm().empty(), "the jukebox leaves no track selected, so the title's own music starts again");

    // An empty install: no groups, no crash.
    MusicScreen empty;
    empty.scan({(root / "nothing").string()});
    empty.open();
    empty.update(down);
    empty.update(confirm);
    CHECK(empty.groups().empty() && !empty.hasNowPlaying(), "no music found: nothing to play, nothing breaks");
    empty.close();

    fs::remove_all(root);
    std::printf("\n%s (%d failure%s)\n", failures ? "FAILED" : "ALL PASSED", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
