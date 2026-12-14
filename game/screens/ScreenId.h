#pragma once
// The app's screens (D1b; the old `Screen` enum of app/main.cpp, same order). docs/screens_refactor.md.
namespace mvr {

enum class ScreenId { Title, StageSelect, Levels, Options, Controls, Credits, Intro, Play, Pause, Confirm, Result, Editor,
                      StagePack, Challenge, Planet, Summary, Profile, Avatar, Adventure, Worlds, Changelog, Ask, Update, Map, PickIcon, Name, Server, Music, Social, Mail, Help, Gallery, Shop, MyLevels, StageClear,
                      ThemePacks };  // Beta 7: the Theme Packs screen (title top bar > Packs)

constexpr int kScreenCount = static_cast<int>(ScreenId::ThemePacks) + 1;

}  // namespace mvr
