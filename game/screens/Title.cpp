// The title screen (D2): PRESS ANY KEY TO START, then the kit home screen over the attract stage.
// D1b: was the `Title` code of app/main.cpp (tick, frame, event loop).
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"
#include "game/screens/FriendPlay.h"
#include "game/profile/AvatarPresets.h"

namespace mvr::screens {

bool Title::lanAvailable() {
#ifdef MVR_FRIEND_ROOMS
    return true;
#else
    return false;
#endif
}

void Title::challengeRace(std::vector<std::string> pool, std::vector<std::string> personal) {
    friends = std::make_shared<FriendPlay>();
    friends->openChallengeRace(std::move(pool), std::move(personal));
    a.screen = ScreenId::Title;
}

bool Title::event(SDL_Event& e) {
    if (friends) {
        if (friends->browsing()) {
            if (e.type == SDL_MOUSEWHEEL) { a.stageSelect.wheel(e.wheel.y); return true; }
            if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN) {
                const MenuPointer p = menuPointer(e);
                a.stageSelect.pointer(p.mx + screenLayout().menuX,p.my + screenLayout().menuY,p.click);
                return true;
            }
            return false;
        }
        if (friends->racing() && (e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) && e.key.keysym.sym == SDLK_x)
            return true;  // X runs here. In the title's menu input mapper it would also cancel.
        if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) friends->pause();
        if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN) {
            auto h = e;
            a.window.toUi(h);
            const bool motion = e.type == SDL_MOUSEMOTION;
            const float k = screenLayout().uiScale / kit::scaleFor(screenLayout().outH);
            friends->pointer((motion?h.motion.x:h.button.x)*k,(motion?h.motion.y:h.button.y)*k,!motion && h.button.button==SDL_BUTTON_LEFT);
            return true;
        }
        return false;
    }
    if (e.type == SDL_MOUSEWHEEL) { a.title->wheel(e.wheel.y > 0 ? -1 : 1); return true; }  // D2: wheel steps the tiles
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN) {
        SDL_Event h = e;  // title picture menu: hover focuses, left click activates
        a.window.toUi(h);
        const bool motion = e.type == SDL_MOUSEMOTION;
        if (!motion && h.button.button == SDL_BUTTON_LEFT && a.args.oursOnly && a.title->hitGraphicsButton(h.button.x, h.button.y)) {
            a.askYesNo("The graphics pack is not installed, so the built-in Stickman style is playing. To get the Mario styles, "
                       "download the Graphics Pack from the project page and put its folder next to the game (or list it in data_folders.txt).",
                       "Close", "OK", [&](bool) { a.title->showMenu(); a.screen = ScreenId::Title; });
            return true;
        }
        if (!motion && a.updateAvailable && h.button.button == SDL_BUTTON_LEFT && a.title->hitNotice(h.button.x, h.button.y)) { a.openUpdate(); return true; }
        a.title->pointer(motion ? h.motion.x : h.button.x, motion ? h.motion.y : h.button.y, !motion && h.button.button == SDL_BUTTON_LEFT);
        return true;
    }
    if (a.updateAvailable && e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_u) { a.openUpdate(); return true; }
    return false;
}

bool Title::pad(const PadEvent& p) {
    if (friends) {
        if (!friends->racing()) return false;
        if (p.down && !p.repeat && p.button == PadButton::Back) { friends->backDuringPlay(); return true; }
        if (p.down && !p.repeat && p.button == PadButton::Start) friends->pause();
        return true;
    }
    if (!p.down || p.repeat || a.title->pressStart()) return false;
    using namespace PadButton;
    if (p.button == Y && a.updateAvailable) { a.openUpdate(); return true; }
    if (p.button == X && a.flags().allowsDevOverlays) { a.openStats(); return true; }
    // The pad's Back no longer opens the workshop: it is a dev tool (F6 only, never shown to players; Anthony, 2026-12-01).
    return false;
}

void Title::update(const UiInput& in) {
    if (friends) {
        if (!friends->update(a,in)) { friends.reset(); a.title->showMenu(); }
        return;
    }
    // Beta 7 (Anthony): the menu tour, the first time the menu shows (Help > Menu tour plays it again).
    if (!a.config.menuTourDone && !a.title->pressStart() && !a.title->touring() && a.args.padScript.empty()) a.title->startTour();
    const bool wasTouring = a.title->touring();
    const auto act = a.title->update(in);
    if (wasTouring && !a.title->touring() && !a.config.menuTourDone) {
        a.config.menuTourDone = true;
        if (!a.config.save(a.configPath)) SDL_Log("Could not save %s", a.configPath.c_str());
    }
    switch (act) {
        case mvr::TitleScreen::Action::TourDone:
            break;
        case mvr::TitleScreen::Action::NewGame:
            friends = std::make_shared<FriendPlay>();
            break;
        case mvr::TitleScreen::Action::StagePack: a.endRun(); a.irisThrough([&] { a.openPackPicker(); }); break;
        case mvr::TitleScreen::Action::Challenge: a.endRun(); a.irisThrough([&] { a.openChallenge(); }); break;
        case mvr::TitleScreen::Action::StageSelect:  // the "LEVELS" row
            a.endRun();
            a.irisThrough([&] { a.offerTutorial([&] { a.levelsHub->open(); a.screen = ScreenId::Levels; }); });
            break;
        case mvr::TitleScreen::Action::Options: a.openOptions(ScreenId::Title); break;
        case mvr::TitleScreen::Action::Profile:  // the player card: the Profile screen (tabs Profile | Stats | Items)
            a.openProfile(0);
            break;
        case mvr::TitleScreen::Action::Credits: a.credits.open(); a.screen = ScreenId::Credits; break;
        case mvr::TitleScreen::Action::Music:  // the jukebox: every BGM track, by style
            a.musicScreen.scan(a.args.dataDirs);
            a.musicScreen.open();
            a.screen = ScreenId::Music;
            break;
        case mvr::TitleScreen::Action::Shop:  // coins buy extras (name change coupon)
            a.shopReturn = ScreenId::Title;
            a.shopScreen.open(a.args.dataDirs);
            a.screen = ScreenId::Shop;
            break;
        case mvr::TitleScreen::Action::Packs:  // Beta 7: Theme Packs (install styles, costumes, music, stages)
            static_cast<ThemePacks*>(a.screens.get(ScreenId::ThemePacks))->startList();
            a.packsReturn = ScreenId::Title;  // from the title, Back is the title (never a stale editor return)
            a.screen = ScreenId::ThemePacks;
            break;
        case mvr::TitleScreen::Action::Gallery:  // Screenshots: the pictures F12 took
            a.galleryScreen.open(mvr::gallery::shotsDir());
            a.screen = ScreenId::Gallery;
            break;
        case mvr::TitleScreen::Action::Help:  // its own screen now; Options is the gear icon (and a button inside Help)
            a.helpScreen.open(a.config);
            a.screen = ScreenId::Help;
            break;
        case mvr::TitleScreen::Action::Mail:  // the local inbox (welcome + what's new per version)
            a.mailAll = mvr::mail::build(a.changes, mvr::profile::current().name);
            a.mailBuilt = true;
            a.mailScreen.open(a.mailAll);
            a.screen = ScreenId::Mail;
            break;
        case mvr::TitleScreen::Action::Messages:
        case mvr::TitleScreen::Action::Friends:  // need the online service: a real screen that says so
            a.socialScreen.setFallbackAvatar(a.avatarFace);
            a.socialScreen.setOnline(false);
            a.socialScreen.open(act == mvr::TitleScreen::Action::Messages ? mvr::SocialScreen::Kind::Chat : mvr::SocialScreen::Kind::Friends);
            a.screen = ScreenId::Social;
            break;
        case mvr::TitleScreen::Action::Editor:  // Create: MY LEVELS first (Anthony: "like Mario Maker's Coursebot");
            a.endRun();                         // its "+ New level" card or a level's Edit opens the editor
            a.openMyLevels();
            break;
        case mvr::TitleScreen::Action::Quit:  // the Exit icon: ask first, so a stray click never closes the game
            a.askYesNo("Quit Multiverse Revival?", "No, stay", "Yes, quit", [&](bool yes) {
                if (yes) a.quit = true;
                else { a.title->showMenu(); a.screen = ScreenId::Title; }
            });
            break;
        default: break;
    }
}

void Title::music() {
    a.playTitleBgm();
}

const MenuScreenBase* Title::menu() {
    if (friends) return friends->browsing() ? &a.stageSelect : nullptr;
    return a.title.get();
}

void Title::drawUi(SDL_Renderer* r, [[maybe_unused]] int uw, [[maybe_unused]] int uh) {
    if (friends) { friends->draw(a,r); return; }
    a.musicScreen.prewarm(a.args.dataDirs);  // list the jukebox tracks in the background while the title is up
    if (a.avatarFaceOf != a.config.character) {  // the default face follows Options > Character
        a.avatarFaceOf = a.config.character;
        a.avatarFace = mvr::profile::characterFace(a.avatarDirs, a.config.character);
        a.profileScreen.setFallbackAvatar(a.avatarFace);
        a.slotScreen.setFallbackAvatar(a.avatarFace);
    }
    if (!a.mailBuilt) {  // the inbox is built once for the unread dot, and again each time it is opened
        a.mailAll = mvr::mail::build(a.changes, mvr::profile::current().name);
        a.mailBuilt = true;
    }
    a.title->setHome(a.args.classicMenus ? TitleScreen::Home::List : static_cast<TitleScreen::Home>(a.config.homeLayout));
    a.title->setGraphicsNotice(a.args.oursOnly);
    a.title->setUnreadMail(mvr::mail::unread(a.mailAll));
    a.title->setProfile(mvr::profile::current().name, mvr::profile::shownAvatar(mvr::profile::current().avatar, a.avatarFace),
                      mvr::profile::current().flag, mvr::profile::current().avatarBg);
    mvr::kit::setStyle(a.viewer.styleName(), 0, a.config.uiAccent);  // the accent follows the stage behind
    a.title->draw(r, a.skin);  // D2: the kit home screen over the whole UI canvas (top bar, tiles, footer)
}

}  // namespace mvr::screens
