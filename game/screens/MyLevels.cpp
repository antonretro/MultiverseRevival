// MY LEVELS (title > Create): the Coursebot-like grid of the player's own levels (game/states/MyLevelsScreen.h).
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"

namespace mvr::screens {

bool MyLevels::event(SDL_Event& e) {
    if (e.type == SDL_MOUSEWHEEL) {
        a.myLevels.wheel(e.wheel.y);
        return true;
    }
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN) {
        const MenuPointer p = menuPointer(e);
        a.myLevels.pointer(p.mx + mvr::screenLayout().menuX, p.my + mvr::screenLayout().menuY, p.click);
        return true;
    }
    if (e.type == SDL_TEXTINPUT) return a.myLevels.text(e.text.text);
    if (e.type == SDL_KEYDOWN && a.myLevels.typing()) return a.myLevels.key(e.key.keysym.sym);  // Rename
    return false;
}

void MyLevels::update(const UiInput& in) {
    switch (a.myLevels.update(in)) {
        case mvr::MyLevelsScreen::Action::Back:
            a.title->showMenu();
            a.screen = ScreenId::Title;
            break;
        case mvr::MyLevelsScreen::Action::NewLevel: {
            const std::string name = a.myLevels.newLevelName();
            a.fadeThrough([this, name] {
                a.endRun();
                a.fromHub = false;
                a.editorToMyLevels = true;  // leaving the editor comes back here
                a.viewer.newLevel(name);
                a.editor->open();
                a.screen = ScreenId::Editor;
                if (!a.config.reduceMotion) {  // the zoom-in the title's Editor tile had
                    a.editor->setZoom(a.kEditorZoomFrom, false);
                    a.editorZoomIn = a.kEditorZoomFrames;
                }
            });
            break;
        }
        case mvr::MyLevelsScreen::Action::Edit:
            if (a.openInEditor(a.myLevels.chosenPath(), false)) a.editorToMyLevels = true;
            break;
        case mvr::MyLevelsScreen::Action::Play:
            a.fromHub = false;
            a.clearCheck = false;
            a.startFromTitle(a.viewer.addLevelFile(a.myLevels.chosenPath()));
            break;
        default: break;
    }
}

void MyLevels::music() {
    a.audio.playBGM(mvr::TitleScreen::kBgm);
}

const MenuScreenBase* MyLevels::menu() {
    return &a.myLevels;
}

void MyLevels::drawUi(SDL_Renderer* r, [[maybe_unused]] int uw, [[maybe_unused]] int uh) {
    a.myLevels.draw(r, a.skin);
}

}  // namespace mvr::screens
