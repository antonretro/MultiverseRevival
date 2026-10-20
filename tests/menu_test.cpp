// Menu flow checks for the title, pause, options, stage intro and result screens (no window).
// Run: build/mvr_menu_tests   (exit code 0 = all passed)
#include <cstdio>
#include "game/states/MenuScreens.h"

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

int main() {
    {
        TitleScreen t;
        CHECK(t.menu().focus() == TitleScreen::kPlay, "Title starts on Play");
        CHECK(t.update(press(&UiInput::down)) == TitleScreen::Action::None, "Moving is not an action");
        CHECK(t.menu().focus() == TitleScreen::kOptions, "Down skips the disabled Editor");
        CHECK(t.sound() == MenuSound::Move, "Moving cues MenuTok");
        CHECK(t.update(kIdle) == TitleScreen::Action::None && t.sound().empty(), "Idle frame: no action, no sound");
        CHECK(t.update(press(&UiInput::confirm)) == TitleScreen::Action::Options, "Confirm on Options opens Options");
        CHECK(t.sound() == MenuSound::Confirm, "Confirm cues MenuTak");
        t.update(press(&UiInput::up));
        CHECK(t.menu().focus() == TitleScreen::kPlay, "Up from Options skips Editor back to Play");
        CHECK(t.update(press(&UiInput::confirm)) == TitleScreen::Action::Play, "Confirm on Play starts the game");
        t.update(press(&UiInput::up));
        CHECK(t.menu().focus() == TitleScreen::kQuit, "Up from the top wraps to Quit");
        t.update(press(&UiInput::down));
        CHECK(t.update(press(&UiInput::cancel)) == TitleScreen::Action::None, "Back on the title does not quit");
        CHECK(t.menu().focus() == TitleScreen::kQuit && t.sound() == MenuSound::Move, "Back jumps to Quit");
        CHECK(t.update(press(&UiInput::cancel)) == TitleScreen::Action::None && t.sound().empty(),
              "A second Back stays on Quit");
        CHECK(t.update(press(&UiInput::confirm)) == TitleScreen::Action::Quit, "Confirm on Quit quits");
        t.setEditorEnabled(true);
        t.menu().setFocus(TitleScreen::kPlay);
        t.update(press(&UiInput::down));
        CHECK(t.update(press(&UiInput::confirm)) == TitleScreen::Action::Editor, "Enabled Editor can be chosen");
    }
    {
        PauseMenu p;
        p.open();
        CHECK(p.sound() == MenuSound::Pause, "Opening the pause cues the Pause sound");
        CHECK(p.menu().focus() == PauseMenu::kContinue, "Pause starts on Continue");
        CHECK(p.update(press(&UiInput::cancel)) == PauseMenu::Action::Continue, "Back resumes (Esc in the original)");
        p.open();
        p.update(press(&UiInput::down));
        CHECK(p.update(press(&UiInput::confirm)) == PauseMenu::Action::Retry, "Second item is Retry");
        p.open();
        p.update(press(&UiInput::up));
        CHECK(p.update(press(&UiInput::confirm)) == PauseMenu::Action::ExitLevel, "Up from Continue wraps to Exit level");
        p.open();
        int prev = p.dimLevel(), frames = 0;
        bool monotonic = true;
        while (p.dimLevel() < PauseMenu::kDimTarget && frames < 100) {
            p.update(kIdle);
            monotonic = monotonic && p.dimLevel() > prev;
            prev = p.dimLevel();
            ++frames;
        }
        CHECK(monotonic && p.dimLevel() == PauseMenu::kDimTarget, "Dim eases up to its target without overshoot");
        CHECK(frames <= 12, "Dim fade is short (under 12 frames)");
    }
    {
        OptionsScreen o;
        o.open();
        CHECK(o.update(press(&UiInput::right)) == OptionsScreen::Action::None, "Music at 100 cannot go higher");
        CHECK(o.update(press(&UiInput::left)) == OptionsScreen::Action::Changed && o.musicVolume == 90,
              "Left lowers music by 10");
        CHECK(o.sound() == MenuSound::Move, "Changing a value cues MenuTok");
        for (int i = 0; i < 20; ++i) o.update(press(&UiInput::left));
        CHECK(o.musicVolume == 0, "Music clamps at 0");
        o.update(press(&UiInput::down));
        o.update(press(&UiInput::left));
        CHECK(o.soundVolume == 90 && o.musicVolume == 0, "Left on Sound changes only sound");
        o.update(press(&UiInput::down));
        CHECK(o.update(press(&UiInput::left)) == OptionsScreen::Action::None, "Left on Back does nothing");
        CHECK(o.update(press(&UiInput::confirm)) == OptionsScreen::Action::Back, "Confirm on Back leaves");
        o.open();
        CHECK(o.update(press(&UiInput::cancel)) == OptionsScreen::Action::Back, "Cancel leaves Options");
    }
    {
        StageIntroCard c;
        c.open("1-1", 5);
        int frames = 0;
        while (c.update(press(&UiInput::confirm)) == StageIntroCard::Action::None && frames < 1000) ++frames;
        CHECK(frames + 1 == StageIntroCard::kHoldFrames, "Intro card holds 150 frames and ignores confirm");
        CHECK(c.update(kIdle) == StageIntroCard::Action::Done, "Intro stays Done");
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
    std::printf(failures ? "\n%d check(s) FAILED\n" : "\nall checks passed\n", failures);
    return failures ? 1 : 0;
}
