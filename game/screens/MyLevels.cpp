// MY LEVELS (title > Create): the Coursebot-like grid of the player's own levels (game/states/MyLevelsScreen.h).
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"
#include "engine/platform/FileDialog.h"
#include "game/levels/ImportOld.h"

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
    if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_i && !e.key.repeat) {  // Import from an older version
        a.myLevels.requestImport();
        return true;
    }
    return false;
}

bool MyLevels::pad(const PadEvent& p) {
    if (p.down && p.button == mvr::PadButton::Y && !a.myLevels.typing()) {  // Import from an older version
        a.myLevels.requestImport();
        return true;
    }
    return false;
}

// Import from an older version (1.0 B3d): pick the old game's Mario.exe (or a level in its Resources\Map); its own levels
// and downloads are copied into MyLevels (game/levels/ImportOld.h). The old folder is only read.
void MyLevels::importOld() {
    static const char kFilter[] = "Mario Multiverse (Mario.exe or a level)\0*.exe;*.mmr;*.sfmb_map;*.map\0All files\0*.*\0";
#ifdef __ANDROID__  // the picker hands over single files, and this needs the old game's whole folder
    const std::string picked;
    (void)kFilter;
#else
    const std::string picked = mvr::openFileDialog("Import from an older version: pick its Mario.exe",
                                                   std::string(kFilter, sizeof kFilter), "");
#endif
    if (picked.empty()) {
#ifdef _WIN32
        a.myLevels.setStatus("Import: nothing picked");
#else
        a.myLevels.setStatus("Import: copy the old game's Resources/Map levels into MyLevels (no file picker here)");
#endif
        return;
    }
    const mvr::importold::Result res = mvr::importold::importLevels(mvr::importold::findRoot(picked), a.saveDir, a.args.dataDirs);
    if (res.levels + res.downloaded > 0) {
        a.myLevels.open(a.saveDir);
        if (a.levelsHub) a.levelsHub->rescanMine();
    }
    a.myLevels.setStatus(res.summary());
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
            a.playFrom = AppContext::PlayFrom::MyLevels;
            a.clearCheck = false;
            a.startFromTitle(a.viewer.addLevelFile(a.myLevels.chosenPath()));
            break;
        case mvr::MyLevelsScreen::Action::Import: importOld(); break;
        default: break;
    }
}

void MyLevels::music() {
    a.playTitleBgm();
}

const MenuScreenBase* MyLevels::menu() {
    return &a.myLevels;
}

void MyLevels::drawUi(SDL_Renderer* r, [[maybe_unused]] int uw, [[maybe_unused]] int uh) {
    a.myLevels.draw(r, a.skin);
}

}  // namespace mvr::screens
