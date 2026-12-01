// The title screen (D2): PRESS ANY KEY TO START, then the kit home screen over the attract stage.
// D1b: was the `Title` code of app/main.cpp (tick, frame, event loop).
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"
#include "game/profile/AvatarPresets.h"

namespace mvr::screens {

bool Title::event(SDL_Event& e) {
    if (e.type == SDL_MOUSEWHEEL) { a.title->wheel(e.wheel.y > 0 ? -1 : 1); return true; }  // D2: wheel steps the tiles
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN) {
        SDL_Event h = e;  // title picture menu: hover focuses, left click activates
        a.window.toUi(h);
        const bool motion = e.type == SDL_MOUSEMOTION;
        if (!motion && a.updateAvailable && h.button.button == SDL_BUTTON_LEFT && a.title->hitNotice(h.button.x, h.button.y)) { a.openUpdate(); return true; }
        a.title->pointer(motion ? h.motion.x : h.button.x, motion ? h.motion.y : h.button.y, !motion && h.button.button == SDL_BUTTON_LEFT);
        return true;
    }
    if (a.updateAvailable && e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_u) { a.openUpdate(); return true; }
    return false;
}

void Title::update(const UiInput& in) {
    switch (const auto act = a.title->update(in); act) {
        case mvr::TitleScreen::Action::NewGame:  // Classic Adventure (1.0 Beta 4): save slots over the Classic pack
            a.endRun();
            a.fromHub = false;
            a.irisThrough([&] { a.offerTutorial([&] { a.openSlots(); }); });
            break;
        case mvr::TitleScreen::Action::StagePack: a.endRun(); a.irisThrough([&] { a.openPackPicker(); }); break;
        case mvr::TitleScreen::Action::Challenge: a.endRun(); a.irisThrough([&] { a.openChallenge(); }); break;
        case mvr::TitleScreen::Action::StageSelect:  // the "LEVELS" row
            a.endRun();
            a.irisThrough([&] { a.offerTutorial([&] { a.levelsHub->open(); a.screen = ScreenId::Levels; }); });
            break;
        case mvr::TitleScreen::Action::Options: a.openOptions(ScreenId::Title); break;
        case mvr::TitleScreen::Action::Profile:  // the chip: Options > Profile (name, icon, flag)
            a.openOptions(ScreenId::Title);
            a.profileNav.enter(ScreenId::Title);  // Back returns to the title, not to Options
            a.profileScreen.open();
            a.screen = ScreenId::Profile;
            break;
        case mvr::TitleScreen::Action::Credits: a.credits.open(); a.screen = ScreenId::Credits; break;
        case mvr::TitleScreen::Action::Music:  // the jukebox: every BGM track, by style
            a.musicScreen.scan(a.args.dataDirs);
            a.musicScreen.open();
            a.screen = ScreenId::Music;
            break;
        case mvr::TitleScreen::Action::Shop:  // coins buy a name change coupon and costumes
            a.shopScreen.open(a.args.dataDirs);
            a.screen = ScreenId::Shop;
            break;
        case mvr::TitleScreen::Action::Gallery:  // installed styles, stage packs and the screenshots F12 took
            a.galleryScreen.open(a.args.dataDirs, a.saveDir, mvr::gallery::shotsDir());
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
        case mvr::TitleScreen::Action::Editor:
            a.fadeThrough([&] {
                a.endRun();
                a.fromHub = false;
                a.editor->open();
                a.screen = ScreenId::Editor;
                if (!a.config.reduceMotion) {
                    a.editor->setZoom(a.kEditorZoomFrom, false);
                    a.editorZoomIn = a.kEditorZoomFrames;
                }
            });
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
    a.audio.playBGM(mvr::TitleScreen::kBgm);
}

const MenuScreenBase* Title::menu() {
    return a.title.get();
}

void Title::drawUi(SDL_Renderer* r, [[maybe_unused]] int uw, [[maybe_unused]] int uh) {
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
    a.title->setUnreadMail(mvr::mail::unread(a.mailAll));
    a.title->setProfile(mvr::profile::current().name, mvr::profile::shownAvatar(mvr::profile::current().avatar, a.avatarFace),
                      mvr::profile::current().flag, mvr::profile::current().avatarBg);
    mvr::kit::setStyle(a.viewer.styleName(), 0, a.config.uiAccent);  // the accent follows the stage behind
    a.title->draw(r, a.skin);  // D2: the kit home screen over the whole UI canvas (top bar, tiles, footer)
}

}  // namespace mvr::screens
