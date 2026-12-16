// The screen registry and the AppScreen defaults (D1b, docs/screens_refactor.md).
#include "game/screens/Screens.h"
#include "engine/platform/Screen.h"
#include "game/screens/AppContext.h"

namespace mvr {

void AppScreen::drawWorld(double alpha) { a.viewer.render(alpha); }

AppScreen::MenuPointer AppScreen::menuPointer(const SDL_Event& e) const {
    SDL_Event h = e;
    a.window.toUi(h);
    MenuPointer p;
    p.motion = e.type == SDL_MOUSEMOTION;
    p.mx = (p.motion ? h.motion.x : h.button.x) - mvr::screenLayout().menuX;
    p.my = (p.motion ? h.motion.y : h.button.y) - mvr::screenLayout().menuY;
    p.click = !p.motion && h.button.button == SDL_BUTTON_LEFT;
    return p;
}

// Every ScreenId has its screen (AppContext::current() relies on it), in ScreenId order.
void makeScreens(AppContext& a, ScreenStack& stack) {
    using namespace screens;
    stack.add(ScreenId::Title, std::make_unique<Title>(a));
    stack.add(ScreenId::StageSelect, std::make_unique<StageSelect>(a));
    stack.add(ScreenId::Levels, std::make_unique<Levels>(a));
    stack.add(ScreenId::Options, std::make_unique<Options>(a));
    stack.add(ScreenId::Controls, std::make_unique<Controls>(a));
    stack.add(ScreenId::Credits, std::make_unique<Credits>(a));
    stack.add(ScreenId::Intro, std::make_unique<Intro>(a));
    stack.add(ScreenId::Play, std::make_unique<Play>(a));
    stack.add(ScreenId::Pause, std::make_unique<Pause>(a));
    stack.add(ScreenId::Confirm, std::make_unique<Confirm>(a));
    stack.add(ScreenId::Result, std::make_unique<Result>(a));
    stack.add(ScreenId::Editor, std::make_unique<screens::Editor>(a));
    stack.add(ScreenId::StagePack, std::make_unique<StagePack>(a));
    stack.add(ScreenId::Challenge, std::make_unique<Challenge>(a));
    stack.add(ScreenId::Planet, std::make_unique<Planet>(a));
    stack.add(ScreenId::Summary, std::make_unique<Summary>(a));
    stack.add(ScreenId::Profile, std::make_unique<Profile>(a));
    stack.add(ScreenId::Avatar, std::make_unique<Avatar>(a));
    stack.add(ScreenId::Adventure, std::make_unique<Adventure>(a));
    stack.add(ScreenId::Worlds, std::make_unique<Worlds>(a));
    stack.add(ScreenId::Changelog, std::make_unique<Changelog>(a));
    stack.add(ScreenId::Ask, std::make_unique<Ask>(a));
    stack.add(ScreenId::Update, std::make_unique<Update>(a));
    stack.add(ScreenId::Map, std::make_unique<Map>(a));
    stack.add(ScreenId::PickIcon, std::make_unique<PickIcon>(a));
    stack.add(ScreenId::Name, std::make_unique<Name>(a));
    stack.add(ScreenId::Server, std::make_unique<Server>(a));
    stack.add(ScreenId::Music, std::make_unique<Music>(a));
    stack.add(ScreenId::Social, std::make_unique<Social>(a));
    stack.add(ScreenId::Mail, std::make_unique<Mail>(a));
    stack.add(ScreenId::Help, std::make_unique<Help>(a));
    stack.add(ScreenId::Gallery, std::make_unique<Gallery>(a));
    stack.add(ScreenId::Shop, std::make_unique<Shop>(a));
    stack.add(ScreenId::MyLevels, std::make_unique<MyLevels>(a));
    stack.add(ScreenId::StageClear, std::make_unique<StageClear>(a));
    stack.add(ScreenId::ThemePacks, std::make_unique<ThemePacks>(a));
}

}  // namespace mvr
