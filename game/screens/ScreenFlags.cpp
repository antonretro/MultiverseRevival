// Per-screen flags (D1b, docs/screens_refactor.md).
#include "game/screens/ScreenFlags.h"
#include <initializer_list>

namespace mvr {

namespace {
constexpr bool any(ScreenId s, std::initializer_list<ScreenId> list) {
    for (ScreenId x : list)
        if (x == s) return true;
    return false;
}
}  // namespace

ScreenFlags flagsFor(ScreenId s, const NavState& nav) {
    using S = ScreenId;
    ScreenFlags f;
    const bool fromTitle = nav.optionsReturn == S::Title;
    f.inOptions = any(s, {S::Options, S::Controls, S::Profile, S::Avatar}) || (s == S::Changelog && nav.changelogReturn == S::Options);
    f.overTitle = any(s, {S::Title, S::StageSelect, S::Levels, S::Credits, S::Update, S::StagePack, S::Challenge, S::Planet,
                          S::Adventure, S::Worlds, S::Ask, S::PickIcon, S::Name, S::Music, S::Social, S::Mail, S::Help, S::Gallery, S::Shop, S::MyLevels, S::ThemePacks}) ||
                  (s == S::Summary && !nav.viewerPlaying) ||
                  (any(s, {S::Options, S::Controls, S::Profile, S::Avatar}) && fromTitle) ||
                  (s == S::Changelog && (nav.changelogReturn == S::Title || fromTitle));
    f.attractFade = any(s, {S::Title, S::StageSelect, S::Levels, S::Credits, S::Options, S::Controls, S::Profile, S::Avatar,
                            S::StagePack, S::Challenge, S::Planet, S::Adventure, S::Worlds, S::Changelog, S::Ask, S::Music, S::Social, S::Mail, S::Help, S::Gallery, S::Shop, S::MyLevels, S::ThemePacks});
    f.kitAccent = any(s, {S::StageSelect, S::Credits, S::Controls, S::Pause, S::Confirm, S::Result, S::Ask, S::Server, S::Update,
                          S::Changelog, S::Music, S::Social, S::Mail, S::Help, S::Gallery, S::Shop, S::MyLevels, S::ThemePacks});
    f.pausesMusic = any(s, {S::Pause, S::Confirm}) || (f.inOptions && nav.optionsReturn == S::Pause);
    if (s == S::Ask && nav.askOverHub) {  // the viewer holds the level just opened: no title demo may run on it
        f.overTitle = false;
        f.attractFade = false;
    }
    if (s == S::ThemePacks && nav.packsOverEditor) {  // the viewer holds the edit level: no title demo may pan or replace it
        f.overTitle = false;
        f.attractFade = false;
    }
    if (s == S::Ask && nav.askOverPause) {  // asked over a paused stage: no title demo runs on it, its music stays held
        f.overTitle = false;
        f.attractFade = false;
        f.pausesMusic = true;
    }
    f.allowsWorkshop = any(s, {S::Title, S::Levels, S::Play, S::Pause}) || (s == S::Editor && !nav.editorPlaytesting);
    f.allowsDevOverlays = s != S::Play && s != S::Editor;
    // Touch overlay only where Mario is played (Beta 5): menus get plain taps, so no d-pad / button zone eats a tap on a row.
    f.touchOverlay = s == S::Play || (s == S::Editor && nav.editorPlaytesting);
    f.savesStats = s != S::Play;
    f.makesThumbs = s == S::Levels || s == S::MyLevels || (s == S::Editor && nav.editorPicking);
    f.startCancels = s == S::Pause;
    f.playBottom = any(s, {S::Play, S::Pause, S::Confirm});
    f.modal = any(s, {S::Ask, S::Confirm});  // yes / no questions sit above everything (b6-polish3: Options > Restart now)
    return f;
}

bool stageInputGated(ScreenId s, bool transitionActive, bool attractDemo) {
    if (s == ScreenId::Intro) return true;  // the stage intro card: its own select reads the menu input, never the stage
    return transitionActive && !attractDemo;
}

}  // namespace mvr
