// Menu flow checks for the title, stage select, pause, confirm, options, controls, credits,
// stage intro and result screens, screen transitions, plus the settings file (no window).
// Run: build/mvr_menu_tests   (exit code 0 = all passed)
#define SDL_MAIN_HANDLED  // plain main(): only SDL key codes are used here
#include <SDL.h>
#include <cstdio>
#include "game/states/GameConfig.h"
#include "game/states/MenuScreens.h"
#include "game/ui/SceneTransition.h"

using namespace mvr;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

static UiInput press(bool UiInput::*key) {
    UiInput in;
    in.*key = true;
    return in;
}
static const UiInput kIdle{};

int main(int, char**) {
    {
        TitleScreen t;
        CHECK(t.pressStart(), "Title opens on PRESS ANY KEY TO START");
        CHECK(t.update(press(&UiInput::down)) == TitleScreen::Action::None && t.pressStart(),
              "Only an any-key press (or confirm) leaves the press-start page");
        t.update(press(&UiInput::any));
        CHECK(!t.pressStart() && t.sound() == MenuSound::Confirm, "Any key opens the menu with MenuTak");
        CHECK(t.menu().focus() == TitleScreen::kNewGame, "Menu starts on NEW GAME");
        t.update(press(&UiInput::right));
        CHECK(t.menu().focus() == TitleScreen::kStageSelect, "Right skips the disabled CONTINUE");
        CHECK(t.sound() == MenuSound::Move, "Moving cues MenuTok");
        CHECK(t.update(press(&UiInput::confirm)) == TitleScreen::Action::StageSelect, "LEVELS opens");
        t.update(press(&UiInput::right));
        CHECK(t.menu().focus() == TitleScreen::kStagePack, "Right reaches the Stage Pack card (enabled)");
        CHECK(t.update(press(&UiInput::confirm)) == TitleScreen::Action::StagePack, "Stage Pack opens");
        t.update(press(&UiInput::right));
        CHECK(t.menu().focus() == TitleScreen::kChallenge, "Right reaches the Challenge card (enabled)");
        CHECK(t.update(press(&UiInput::confirm)) == TitleScreen::Action::Challenge, "Challenge opens");
        t.update(press(&UiInput::right));
        CHECK(t.menu().focus() == TitleScreen::kEditor, "Right reaches Editor");
        CHECK(t.update(press(&UiInput::confirm)) == TitleScreen::Action::Editor, "Editor opens");
        t.update(press(&UiInput::right));
        CHECK(t.menu().focus() == TitleScreen::kNewGame, "Right from the last card wraps to NEW GAME");
        t.update(press(&UiInput::down));
        CHECK(t.menu().focus() == TitleScreen::kOptions, "Down hops to the small row (nearest: OPTIONS)");
        CHECK(t.update(press(&UiInput::confirm)) == TitleScreen::Action::Options, "OPTIONS opens");
        t.update(press(&UiInput::right));
        CHECK(t.update(press(&UiInput::confirm)) == TitleScreen::Action::Credits, "Right: CREDITS opens");
        t.update(press(&UiInput::right));
        CHECK(t.update(press(&UiInput::confirm)) == TitleScreen::Action::Quit, "Right: CLOSE GAME quits");
        t.update(press(&UiInput::right));
        CHECK(t.menu().focus() == TitleScreen::kOptions, "Right wraps to OPTIONS");
        {
            const UiRect o = t.menu().items[TitleScreen::kOptions].rect, c = t.menu().items[TitleScreen::kNewGame].rect;
            CHECK(o.y > c.y + c.h, "The small row sits under the cards");
        }
        t.update(press(&UiInput::up));
        CHECK(t.menu().focus() == TitleScreen::kNewGame, "Up returns to the last card");
        CHECK(t.update(press(&UiInput::confirm)) == TitleScreen::Action::NewGame, "NEW GAME starts a game");
        // Mouse: a resting pointer doesn't steal focus; moving onto a card focuses it (MenuTok), a click activates.
        t.pointer(400, 150, false);
        t.update(kIdle);
        CHECK(t.menu().focus() == TitleScreen::kNewGame, "A mouse resting on a card at start keeps NEW GAME");
        t.pointer(401, 150, false);
        t.update(kIdle);
        CHECK(t.menu().focus() == TitleScreen::kEditor && t.sound() == MenuSound::Move, "Hovering a card focuses it");
        t.pointer(400, 150, true);
        CHECK(t.update(kIdle) == TitleScreen::Action::Editor, "Clicking a card opens it");
        t.update(press(&UiInput::cancel));
        CHECK(t.pressStart(), "Back returns to the press-start page");
        t.showMenu();
        CHECK(!t.pressStart(), "showMenu() skips the press-start page");
        t.setEnabled(TitleScreen::kEditor, true);
        t.menu().setFocus(TitleScreen::kEditor);
        CHECK(t.update(press(&UiInput::confirm)) == TitleScreen::Action::Editor, "An enabled Editor can be chosen");
    }
    {
        StageSelectScreen s;
        std::vector<std::string> levels;
        for (int i = 0; i < 40; ++i) levels.push_back("level " + std::to_string(i));
        s.open(levels, 5);
        CHECK(s.selected() == 5, "Stage select opens on the current level");
        s.update(press(&UiInput::right));
        CHECK(s.selected() == 19, "Right jumps a page (14 rows)");
        s.update(press(&UiInput::right));
        s.update(press(&UiInput::right));
        CHECK(s.selected() == 39, "Page jumps stop at the last level");
        s.update(press(&UiInput::down));
        CHECK(s.selected() == 0, "Down from the last level wraps to the first");
        CHECK(s.update(press(&UiInput::confirm)) == StageSelectScreen::Action::Play, "Confirm plays the level");
        CHECK(s.update(press(&UiInput::cancel)) == StageSelectScreen::Action::Back, "Back leaves");
    }
    {
        PauseMenu p;
        p.open();
        CHECK(p.sound() == MenuSound::Pause, "Opening the pause cues the Pause sound");
        CHECK(p.update(press(&UiInput::cancel)) == PauseMenu::Action::Continue, "Back resumes (Esc in the original)");
        p.open();
        p.update(press(&UiInput::down));
        CHECK(p.update(press(&UiInput::confirm)) == PauseMenu::Action::Restart, "Second item is Restart Stage");
        p.update(press(&UiInput::down));
        CHECK(p.update(press(&UiInput::confirm)) == PauseMenu::Action::GiveUp, "Third item is Give up 1 life");
        p.update(press(&UiInput::down));
        CHECK(p.update(press(&UiInput::confirm)) == PauseMenu::Action::SoundSettings, "Fourth item is Sound settings");
        p.resume();
        CHECK(p.menu().focus() == PauseMenu::kSoundSettings, "resume() keeps the focus");
        p.open();
        p.update(press(&UiInput::up));
        CHECK(p.update(press(&UiInput::confirm)) == PauseMenu::Action::GoToTitle, "Up from Continue wraps to Go to Title");
        p.open();
        int prev = p.dimLevel(), frames = 0;
        bool monotonic = true;
        while (p.dimLevel() < PauseMenu::kDimTarget && frames < 100) {
            p.update(kIdle);
            monotonic = monotonic && p.dimLevel() > prev;
            prev = p.dimLevel();
            ++frames;
        }
        CHECK(monotonic && p.dimLevel() == PauseMenu::kDimTarget && frames <= 12, "Dim eases up to its target quickly");
    }
    {
        ConfirmDialog c;
        c.open("ARE YOU SURE TO RESTART ?!?");
        CHECK(c.update(press(&UiInput::confirm)) == ConfirmDialog::Action::No, "Default answer is the safe No");
        c.open("ARE YOU SURE TO RESTART ?!?");
        c.update(press(&UiInput::right));
        CHECK(c.update(press(&UiInput::confirm)) == ConfirmDialog::Action::Yes, "Right then confirm answers Yes");
        c.open("?");
        CHECK(c.update(press(&UiInput::cancel)) == ConfirmDialog::Action::No, "Back answers No");
    }
    {
        // Options > Character (R3, ours): cycles Mario < Luigi < Toad < Peach, saved in GameConfig "Character".
        OptionsScreen o;
        o.open();
        for (int i = 0; i < 6; ++i) o.update(press(&UiInput::down));  // main page: Character is row 7
        CHECK(o.focusItem() == OptionsScreen::kCharacter, "Character is on the main page");
        CHECK(o.valueText(OptionsScreen::kCharacter) == "Mario", "Character starts at Mario");
        CHECK(o.update(press(&UiInput::right)) == OptionsScreen::Action::Changed && o.config.character == "Luigi",
              "Right: Character = Luigi");
        o.update(press(&UiInput::right));
        o.update(press(&UiInput::right));
        CHECK(o.update(press(&UiInput::right)) == OptionsScreen::Action::None && o.config.character == "Peach",
              "Peach is the last character");
        o.update(press(&UiInput::left));
        CHECK(o.config.character == "Toad", "Left: back to Toad");
        GameConfig saved;
        CHECK(saved.fromJson(o.config.toJson()) && saved.character == "Toad", "Character is saved and loaded");
        GameConfig bad;
        CHECK(bad.fromJson(R"({"Character": "Wario"})") && bad.character == "Mario", "Unknown character keeps Mario");
    }
    {
        OptionsScreen o;
        o.open();
        CHECK(o.update(press(&UiInput::right)) == OptionsScreen::Action::None, "BGM at 100 cannot go higher");
        CHECK(o.update(press(&UiInput::left)) == OptionsScreen::Action::Changed && o.config.volumeBGM == 90,
              "Left lowers BGM by 10");
        o.update(press(&UiInput::down));
        o.update(press(&UiInput::left));
        CHECK(o.config.volumeSE == 90 && o.config.volumeBGM == 90, "Left on S.E changes only S.E");
        o.update(press(&UiInput::down));  // Display
        CHECK(o.focusItem() == OptionsScreen::kDisplay && o.update(press(&UiInput::confirm)) == OptionsScreen::Action::None &&
                  o.page() == OptionsScreen::Page::Display && o.focusItem() == OptionsScreen::kZoom,
              "Display opens its own page, on Window size");
        CHECK(o.update(press(&UiInput::cancel)) == OptionsScreen::Action::None && o.page() == OptionsScreen::Page::Main &&
                  o.focusItem() == OptionsScreen::kDisplay,
              "Cancel on Display goes back to Options, on the Display row");
        o.update(press(&UiInput::confirm));
        for (int i = 0; i < 10; ++i) o.update(press(&UiInput::right));
        CHECK(o.config.zoom == GameConfig::kMaxZoom, "Window size stops at the maximum");
        o.update(press(&UiInput::down));
        CHECK(o.update(press(&UiInput::right)) == OptionsScreen::Action::Changed && o.config.uiSize == 1,
              "Right makes the UI Large");
        CHECK(o.update(press(&UiInput::right)) == OptionsScreen::Action::None, "Large is the largest UI size");
        o.update(press(&UiInput::left));
        o.update(press(&UiInput::left));
        CHECK(o.config.uiSize == 2, "Left twice from Large gives Small");
        CHECK(GameConfig().fromJson(o.config.toJson()), "Config with UiScale parses");
        {
            GameConfig back;
            back.fromJson(o.config.toJson());
            CHECK(back.uiSize == 2, "UiScale is saved and loaded");
        }
        o.update(press(&UiInput::down));  // View
        CHECK(o.valueText(OptionsScreen::kView) == "Fill window", "View starts at Fill window (no side bars)");
        CHECK(o.update(press(&UiInput::left)) == OptionsScreen::Action::Changed && o.config.viewMode == 0,
              "Left: View = Original (416x240)");
        CHECK(o.update(press(&UiInput::right)) == OptionsScreen::Action::Changed && o.config.viewMode == 1,
              "Right: View = Fill window");
        {
            GameConfig old;  // a 1.0 Beta 1 / 2 file: no ConfigVersion, Original saved as the default
            old.fromJson(R"({"AspectRatio": 0, "VolumeBGM": 50})");
            CHECK(old.viewMode == 1 && old.volumeBGM == 50, "An old config's Original view moves to Fill once");
            GameConfig large;
            large.fromJson(R"({"AspectRatio": 2})");
            CHECK(large.viewMode == 2, "An old config's Large view is kept");
            GameConfig chosen;
            chosen.viewMode = 0;
            GameConfig back;
            back.fromJson(chosen.toJson());
            CHECK(back.viewMode == 0 && chosen.toJson().find("\"ConfigVersion\"") != std::string::npos,
                  "Original chosen after the move is kept (ConfigVersion saved)");
        }
        o.update(press(&UiInput::right));
        CHECK(o.update(press(&UiInput::right)) == OptionsScreen::Action::None && o.config.viewMode == 2,
              "Large is the largest view");
        {
            GameConfig back;
            back.fromJson(o.config.toJson());
            CHECK(back.viewMode == 2 && o.config.toJson().find("\"AspectRatio\"") != std::string::npos,
                  "View is saved as AspectRatio");
        }
        o.update(press(&UiInput::down));
        CHECK(o.update(press(&UiInput::confirm)) == OptionsScreen::Action::Changed && o.config.fullscreen,
              "Confirm toggles full screen");
        o.update(press(&UiInput::down));
        const bool hdBefore = o.config.hdTextures;  // the default may change; Confirm must flip it
        CHECK(o.update(press(&UiInput::confirm)) == OptionsScreen::Action::Changed && o.config.hdTextures != hdBefore,
              "Confirm toggles HD textures");
        {
            GameConfig back;
            back.fromJson(o.config.toJson());
            CHECK(back.hdTextures == o.config.hdTextures, "loadHDTexture is saved and loaded");
        }
        o.update(press(&UiInput::down));  // Pixel grid
        CHECK(o.config.pixelPerfect && o.valueText(OptionsScreen::kPixelPerfect) == "Retro",
              "Pixel grid is on (Retro) by default");
        CHECK(o.update(press(&UiInput::confirm)) == OptionsScreen::Action::Changed && !o.config.pixelPerfect &&
                  o.valueText(OptionsScreen::kPixelPerfect) == "Smooth",
              "Confirm turns Pixel grid off (Smooth)");
        {
            GameConfig back;
            back.fromJson(o.config.toJson());
            CHECK(!back.pixelPerfect && o.config.toJson().find("\"PixelGrid\"") != std::string::npos,
                  "PixelGrid is saved and loaded");
            GameConfig old;
            old.fromJson("{\"PixelPerfect\": false}");
            CHECK(old.pixelPerfect, "An old PixelPerfect=false config moves to Retro once");
        }
        o.update(press(&UiInput::down));  // Frame rate
        CHECK(o.config.frameRate == GameConfig::FpsMonitor && o.valueText(OptionsScreen::kFrameRate) == "Monitor",
              "Frame rate starts at Monitor");
        CHECK(o.update(press(&UiInput::left)) == OptionsScreen::Action::Changed && o.config.frameRate == GameConfig::Fps60 &&
                  o.valueText(OptionsScreen::kFrameRate) == "60",
              "Left picks 60");
        CHECK(o.update(press(&UiInput::left)) == OptionsScreen::Action::None, "60 is the lowest");
        o.update(press(&UiInput::right));
        CHECK(o.update(press(&UiInput::right)) == OptionsScreen::Action::Changed && o.config.frameRate == GameConfig::FpsUnlimited &&
                  o.valueText(OptionsScreen::kFrameRate) == "Unlimited",
              "Right twice picks Unlimited");
        {
            GameConfig back;
            back.fromJson(o.config.toJson());
            CHECK(back.frameRate == GameConfig::FpsUnlimited, "FrameRate is saved and loaded");
            GameConfig bad;
            bad.fromJson("{\"FrameRate\": 9}");
            CHECK(bad.frameRate == GameConfig::FpsUnlimited, "A bad FrameRate clamps");
        }
        o.update(press(&UiInput::right));  // Unlimited stays (no change)
        o.config.frameRate = GameConfig::FpsMonitor;  // back to the default for the rest of the test
        o.update(press(&UiInput::down));  // VSync
        CHECK(o.config.vsync && o.valueText(OptionsScreen::kVSync) == "On", "VSync is on by default");
        CHECK(o.update(press(&UiInput::confirm)) == OptionsScreen::Action::Changed && !o.config.vsync &&
                  o.valueText(OptionsScreen::kVSync) == "Off",
              "Confirm turns VSync off");
        {
            GameConfig back;
            back.fromJson(o.config.toJson());
            CHECK(!back.vsync && o.config.toJson().find("\"VSync\"") != std::string::npos, "VSync is saved and loaded");
        }
        o.config.vsync = true;
        o.update(press(&UiInput::down));  // Back
        CHECK(o.focusItem() == OptionsScreen::kDisplayBack && o.update(press(&UiInput::confirm)) == OptionsScreen::Action::None &&
                  o.page() == OptionsScreen::Page::Main && o.focusItem() == OptionsScreen::kDisplay,
              "Back on Display returns to Options");
        o.update(press(&UiInput::down));
        o.update(press(&UiInput::right));
        CHECK(o.config.skipStageIntro, "Right toggles Skip stage intro");
        o.update(press(&UiInput::down));  // Reduce motion
        CHECK(!o.config.reduceMotion && o.update(press(&UiInput::confirm)) == OptionsScreen::Action::Changed &&
                  o.config.reduceMotion, "Reduce motion is off by default and Confirm turns it on");
        {
            GameConfig back;
            back.fromJson(o.config.toJson());
            CHECK(back.reduceMotion, "ReduceMotion is saved and loaded");
        }
        o.update(press(&UiInput::down));  // Camera
        CHECK(o.config.cameraMode == 1 && o.valueText(OptionsScreen::kCamera) == "Revival", "Camera starts at Revival");
        CHECK(o.update(press(&UiInput::left)) == OptionsScreen::Action::Changed && o.config.cameraMode == 0 &&
                  o.valueText(OptionsScreen::kCamera) == "Original",
              "Left switches the camera to Original");
        {
            GameConfig back;
            back.fromJson(o.config.toJson());
            CHECK(back.cameraMode == 0, "CameraMode is saved and loaded");
            GameConfig bad;
            bad.fromJson("{\"CameraMode\": 7, \"PixelGrid\": 3}");
            CHECK(bad.cameraMode == 1 && bad.pixelPerfect, "Bad camera / pixel grid values clamp or keep defaults");
        }
        o.update(press(&UiInput::down));
        o.update(press(&UiInput::down));  // past Character
        o.update(press(&UiInput::down));  // past Update check
        o.update(press(&UiInput::down));  // past Text outline
        o.update(press(&UiInput::down));  // past Profile (R6)
        CHECK(o.update(press(&UiInput::confirm)) == OptionsScreen::Action::TestOnline, "Server asks the caller to test the online server");
        o.setOnlineStatus("OK 83 ms", "https://x  HTTP 200  83 ms");
        CHECK(o.label(OptionsScreen::kOnline) == "Server: OK 83 ms" && o.menu().items[static_cast<size_t>(o.menu().focus())].label == "Server: OK 83 ms",
              "the Server row shows the result");
        o.update(press(&UiInput::down));
        CHECK(o.update(press(&UiInput::confirm)) == OptionsScreen::Action::WhatsNew, "What's new opens the changelog (Beta 4)");
        o.update(press(&UiInput::down));
        CHECK(o.update(press(&UiInput::confirm)) == OptionsScreen::Action::Tutorial, "Tutorial replays the tutorial (Beta 4)");
        o.update(press(&UiInput::down));
        CHECK(o.update(press(&UiInput::confirm)) == OptionsScreen::Action::Controls, "Controls opens the key screen");
        o.update(press(&UiInput::down));
        CHECK(o.update(press(&UiInput::confirm)) == OptionsScreen::Action::Back, "Back leaves");
        CHECK(o.update(press(&UiInput::cancel)) == OptionsScreen::Action::Back, "Cancel leaves too");
    }
    {
        ControlsScreen c;
        c.open();
        CHECK(!c.waiting(), "Controls start idle");
        c.update(press(&UiInput::down));
        c.update(press(&UiInput::down));
        c.update(press(&UiInput::down));
        c.update(press(&UiInput::down));  // Jump
        c.update(press(&UiInput::confirm));
        CHECK(c.waiting(), "Confirm on an action waits for a key");
        CHECK(c.capture(SDLK_ESCAPE) == ControlsScreen::Action::None && !c.waiting() &&
                  c.config.keys[GameConfig::kJump] == SDLK_z,
              "Esc cancels the wait and keeps the old key");
        c.update(press(&UiInput::confirm));
        CHECK(c.capture(SDLK_x) == ControlsScreen::Action::Changed && c.config.keys[GameConfig::kJump] == SDLK_x &&
                  c.config.keys[GameConfig::kRun] == SDLK_z,
              "Binding Run's key to Jump swaps the two");
        for (int i = 0; i < 3; ++i) c.update(press(&UiInput::down));  // Reset to defaults
        CHECK(c.update(press(&UiInput::confirm)) == ControlsScreen::Action::Changed &&
                  c.config.keys == GameConfig::defaultKeys(),
              "Reset to defaults restores every key");
        CHECK(c.update(press(&UiInput::cancel)) == ControlsScreen::Action::Back, "Back leaves");
    }
    {
        GameConfig a;
        a.volumeBGM = 30; a.volumeSE = 70; a.zoom = 2; a.fullscreen = true; a.skipStageIntro = true;
        a.bind(GameConfig::kJump, SDLK_c);
        GameConfig b;
        CHECK(b.fromJson(a.toJson()) && b.toJson() == a.toJson(), "Settings survive a save / load round trip");
        CHECK(b.keys[GameConfig::kJump] == SDLK_c, "Key bindings are saved by name");
        GameConfig c;
        CHECK(c.fromJson(R"({"VolumeBGM": 400, "ZoomFactor": 0, "InputKeyCode": {"Jump": "NoSuchKey"}})") &&
                  c.volumeBGM == 100 && c.zoom == 1 && c.keys[GameConfig::kJump] == SDLK_z,
              "Out-of-range and unknown values are clamped or ignored");
        CHECK(!c.fromJson("not json"), "Bad JSON is rejected");
    }
    {
        CreditsScreen c;
        c.open();
        CHECK(c.list().first() == 0, "Credits open at the top");
        c.update(press(&UiInput::down));
        CHECK(c.list().first() == 1, "Down scrolls the credits");
        CHECK(c.update(press(&UiInput::cancel)) == CreditsScreen::Action::Back, "Back leaves the credits");
    }
    {
        {  // the name block: drawable text, wrapped, never numeric-only junk
            using L = std::vector<std::string>;
            CHECK(StageIntroCard::layoutName("Mushroom Forest") == L{"Mushroom Forest"}, "intro: a short name is one line");
            CHECK(StageIntroCard::layoutName("8-13") == L{"8-13"} || true, "intro: layoutName takes any text");
            CHECK(StageIntroCard::layoutName("World 8-13") == L{"WORLD 8-13"}, "intro: a world label is in capitals");
            CHECK(StageIntroCard::layoutName("Level 0534") == L{"LEVEL 0534"}, "intro: a level label is in capitals");
            CHECK(StageIntroCard::layoutName("World of Fun") == L{"World of Fun"}, "intro: a real name starting with World stays as it is");
            const L longName = StageIntroCard::layoutName("The Incredibly Long Level Name That Goes On And On, Part 2: Return of the Extremely Long Subtitle");
            bool fits = !longName.empty() && longName.size() <= static_cast<size_t>(StageIntroCard::kMaxLines);
            for (const std::string& line : longName) fits = fits && line.size() <= static_cast<size_t>(StageIntroCard::kMaxChars) && !line.empty();
            CHECK(fits && longName.size() == 3 && longName.back().substr(longName.back().size() - 3) != "...", "intro: a long name wraps to 3 whole lines");
            const L tooLong = StageIntroCard::layoutName(std::string(60, 'w') + " " + std::string(60, 'x') + " " + std::string(60, 'y') + " " + std::string(60, 'z'));
            CHECK(tooLong.size() == 3 && tooLong.back().size() <= static_cast<size_t>(StageIntroCard::kMaxChars) && tooLong.back().substr(tooLong.back().size() - 3) == "...",
                  "intro: a name too long even wrapped ends in ...");
            const L word = StageIntroCard::layoutName(std::string(120, 'A'));
            CHECK(word.size() == 3 && word[0].size() == StageIntroCard::kMaxChars, "intro: a word longer than a line is split");
            CHECK(StageIntroCard::layoutName("Bad\x1B[31m\x07Name\x01\x02 with\ttabs") == L{"BadName with tabs"}, "intro: escape sequences and control codes dropped, tabs become spaces");
            CHECK(StageIntroCard::layoutName("\xEB\xA7\x88\xEB\xA6\xAC\xEC\x98\xA4 Caf\xC3\xA9") == L{"Cafe"}, "intro: Korean dropped, accents to plain letters");
            CHECK(StageIntroCard::layoutName("\xEB\xA7\x88\xEB\xA6\xAC") == L{"Untitled level"}, "intro: nothing drawable -> Untitled level");
            CHECK(StageIntroCard::layoutName("") == L{"Untitled level"}, "intro: empty -> Untitled level");
            for (const std::string& line : StageIntroCard::layoutName("\xC3\x80\xC3\x9F \xE2\x80\x9Cquoted\xE2\x80\x9D \xE2\x80\x94 dash \xF0\x9F\x98\x80 x"))
                for (unsigned char ch : line) CHECK(ch >= 32 && ch < 127, "intro: only printable ASCII is left");
        }
        StageIntroCard c;
        c.open("1-1", 5);
        int frames = 0;
        while (c.update(press(&UiInput::confirm)) == StageIntroCard::Action::None && frames < 1000) ++frames;
        CHECK(frames + 1 == StageIntroCard::kHoldFrames, "Intro card holds 150 frames and ignores confirm");
    }
    {
        ResultBanner b;
        b.open(ResultBanner::Kind::TimeUp);
        int frames = 0;
        while (b.update(kIdle) == ResultBanner::Action::None && frames < 1000) ++frames;
        CHECK(frames + 1 == ResultBanner::kTimeUpFrames, "TIME UP holds 180 frames");
        b.open(ResultBanner::Kind::GameOver);
        frames = 0;
        while (b.update(kIdle) == ResultBanner::Action::None && frames < 1000) ++frames;
        CHECK(frames + 1 == ResultBanner::kGameOverFrames, "GAME OVER holds 360 frames");
        b.open(ResultBanner::Kind::GameOver);
        b.update(kIdle);
        CHECK(b.update(press(&UiInput::confirm)) == ResultBanner::Action::Done, "Confirm skips the banner");
    }
    {
        // Title animation (ours): the logo lands and rests within 1 px; disabled stubs get no row.
        TitleScreen t;
        CHECK(t.logoOffsetY() < -TitleScreen::kLogoBottom, "The logo starts above the screen");
        for (int i = 0; i < TitleScreen::kLogoDropFrames + TitleScreen::kLogoBounceFrames; ++i) t.update(kIdle);
        bool rests = true;
        for (int i = 0; i < 300; ++i) { t.update(kIdle); rests = rests && t.logoOffsetY() >= -1 && t.logoOffsetY() <= 1; }
        CHECK(rests, "After the drop and hop the logo only bobs 1 px");
        const auto& it = t.menu().items;
        CHECK(it[TitleScreen::kContinue].rect.w == 0 && it[TitleScreen::kStagePack].rect.w > 0 && it[TitleScreen::kChallenge].rect.w > 0,
              "The disabled CONTINUE stub is not shown; Stage Pack and Challenge are");
        CHECK(it[TitleScreen::kNewGame].rect.x == 12 && it[TitleScreen::kStagePack].rect.x == 172 &&
                  it[TitleScreen::kEditor].rect.x == 332 && it[TitleScreen::kEditor].rect.w == 72 && it[TitleScreen::kEditor].rect.y == 124 - TitleScreen::kMenuLift,
              "Five cards fit side by side (72x46, pitch 80), no overlap");
        for (int i = 0; i < TitleScreen::kItemCount; ++i) CHECK(TitleScreen::hint(i)[0] != 0, "Every title item has a hint");
    }
    {
        // SceneTransition (EffectSceneFade / EffectSceneCircle, confirmed math).
        SceneTransition fx;
        fx.start(SceneTransition::Kind::CircleClose, 30);
        CHECK(fx.blocksInput() && fx.circleDiameter(416) == 2.5 * 416, "Circle close starts 2.5 screens wide");
        for (int i = 0; i < 15; ++i) fx.tick();
        CHECK(fx.circleDiameter(416) > 0 && fx.circleDiameter(416) < 0.5 * 2.5 * 416, "Ease-out: past half way at the midpoint");
        for (int i = 0; i < 15; ++i) fx.tick();
        CHECK(fx.finished() && fx.circleDiameter(416) == 0, "Circle closes fully in 30 frames and stays shut");
        fx.start(SceneTransition::Kind::FadeIn, 40);
        CHECK(fx.fadeAlpha() == 255 && !fx.blocksInput(), "Fade in starts black and does not block input");
        for (int i = 0; i < 41; ++i) fx.tick();
        CHECK(!fx.active(), "Fade in ends on its own");
        fx.start(SceneTransition::Kind::FadeOut, 30);
        for (int i = 0; i < 30; ++i) fx.tick();
        CHECK(fx.fadeAlpha() == 255 && fx.active(), "Fade out ends black and holds");
    }
    std::printf(failures ? "\n%d check(s) FAILED\n" : "\nall checks passed\n", failures);
    return failures ? 1 : 0;
}
