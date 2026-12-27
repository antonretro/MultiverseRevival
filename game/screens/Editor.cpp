// The level editor (game/editor/Editor.h): first-time tips, the pad cursor, play-test In game, exit to the title / LEVELS.
// D1b: was the `Editor` code of app/main.cpp (tick, frame, event loop).
#include "game/screens/AppContext.h"
#include "engine/platform/GamePad.h"
#include "engine/platform/Screen.h"
#include "engine/ui/Kit.h"
#include <algorithm>
#include "game/screens/Screens.h"

namespace mvr::screens {

using Fx = AppContext::Fx;

bool Editor::event(SDL_Event& e) {
    if (a.editorTip >= 0 && (e.type == SDL_KEYDOWN || e.type == SDL_MOUSEBUTTONDOWN)) {
        // First-time editor tips: any key or click shows the next one, Esc skips the rest.
        if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE) a.editorTip = -1;
        else if (++a.editorTip >= static_cast<int>(mvr::tutorial::editorTips().size())) a.editorTip = -1;
        mvr::playSE(mvr::MenuSound::Confirm);
        return true;
    }
    if ((e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) && a.editor->playtesting()) {  // the play-test uses the player's key bindings, like Play
        const int k = a.config.levelKey(e.key.keysym.sym);
        if (k < 0) return true;
        e.key.keysym.sym = k;
    }
    a.window.toUi(e);
    if (e.type == SDL_MOUSEMOTION) { a.padCursorX = e.motion.x; a.padCursorY = e.motion.y; }
    a.editor->handleEvent(e);
    return true;
}

bool Editor::pad(const PadEvent& p) {
    if (a.editorTip >= 0) {  // first-time tips: B / Back skip them, any other button shows the next one
        if (!p.down || p.repeat) return true;
        if (p.button == PadButton::B || p.button == PadButton::Back) a.editorTip = -1;
        else if (++a.editorTip >= static_cast<int>(mvr::tutorial::editorTips().size())) a.editorTip = -1;
        mvr::playSE(mvr::MenuSound::Confirm);
        return true;
    }
    a.onEditorPad(p);
    return true;
}

bool Editor::touch(const TouchEdge& t) {
    // Editing: the editor takes the mouse (and on the 3DS the stylus), not the touch controls. Play-testing (Beta 5): the
    // touch controls drive Mario like in Play, and Start / Back leave the play-test (Esc).
    if (!a.editor->playtesting()) return true;
    using mvr::TouchButton;
    using mvr::GameConfig;
    SDL_Keycode k = SDLK_UNKNOWN;
    switch (t.button) {
        case TouchButton::Left: k = a.defaultKeys[GameConfig::kLeft]; break;
        case TouchButton::Right: k = a.defaultKeys[GameConfig::kRight]; break;
        case TouchButton::Up: k = a.defaultKeys[GameConfig::kUp]; break;
        case TouchButton::Down: k = a.defaultKeys[GameConfig::kDown]; break;
        case TouchButton::Jump: k = a.defaultKeys[GameConfig::kJump]; break;
        case TouchButton::Run: k = a.defaultKeys[GameConfig::kRun]; break;
        case TouchButton::Item: k = a.defaultKeys[GameConfig::kItem]; break;  // the Item Box
        case TouchButton::Start:
        case TouchButton::Back: k = SDLK_ESCAPE; break;
        default: break;
    }
    if (k != SDLK_UNKNOWN) a.editor->handleEvent(a.keyEvent(k, t.down));
    return true;
}

void Editor::update(const UiInput& in) {
    if (a.editorZoomIn > 0) {  // the title -> editor zoom-in (ease-out)
        --a.editorZoomIn;
        const double t = 1.0 - static_cast<double>(a.editorZoomIn) / a.kEditorZoomFrames, e = 1.0 - (1.0 - t) * (1.0 - t);
        a.editor->setZoom(static_cast<int>(std::lround(a.kEditorZoomFrom + (a.editor->comfortZoom() - a.kEditorZoomFrom) * e)), false);
    }
    if (!a.config.editorTipsShown && a.editor->editing()) {  // the first time the editor opens: its tips (ours)
        a.config.editorTipsShown = true;
        a.saveConfig();
        a.editorTip = 0;
    }
    if (std::string upMsg, upCode; a.uploader->poll(upMsg, &upCode)) {
        if (!upCode.empty()) { SDL_SetClipboardText(upCode.c_str()); upMsg += " (code copied)"; }
        a.editor->showMessage(upMsg);
    }  // "Upload level online" finished
    a.tickEditorPad();
    if (a.editor->prompting() && a.wantsOsk() && !a.osk.active())  // a text prompt with a pad: the on-screen keyboard
        a.osk.open(a.editor->promptLabel(), a.editor->promptValue(), 4096, mvr::OnScreenKeyboard::Kind::Text,  // level codes are long
                   [this](const std::string& t) { a.editor->answerPrompt(t, true); }, [this] { a.editor->answerPrompt("", false); });
    if (const auto act = a.editor->tick(); act == mvr::Editor::Action::PlayInGame) {
        // Editor "In game": the saved level in the normal game flow (stage intro, HUD, lives).
        const size_t idx = a.editor->playLevelIndex();
        a.playFrom = AppContext::PlayFrom::Editor;  // Back goes to the editor
        a.transition(Fx::CircleClose, 30, [&, idx] { a.viewer.newGame(); a.startLevel(idx); });
    } else if (act == mvr::Editor::Action::Exit && a.editor->takeGoHome()) {  // the title bar's Home: the title screen
        a.editorToMyLevels = false;
        a.fadeThrough([&] {
            a.viewer.setPlaying(false);
            a.openAttract();
            a.title->showMenu();
            a.screen = ScreenId::Title;
        });
    } else if (act == mvr::Editor::Action::Exit && a.editorToMyLevels) {  // back to MY LEVELS, on the level just edited
        a.editorToMyLevels = false;
        const std::string edited = a.viewer.currentFile();
        a.fadeThrough([&, edited] {
            a.openAttract();
            a.openMyLevels(edited);
        });
    } else if (act == mvr::Editor::Action::Exit && a.fromHub) {  // back to LEVELS, attract stage behind it
        a.fadeThrough([&] {
            a.openAttract();
            a.levelsHub->resume();
            a.screen = ScreenId::Levels;
        });
    } else if (act == mvr::Editor::Action::Exit) {
        a.fadeThrough([&] {
            a.viewer.setPlaying(false);
            a.attractX = a.viewer.cameraX();  // the attract scroll carries on from where the editor was
            a.viewer.setPlaceholderDrawer([](const mvr::PlacedObject&, int, int) { return true; });
            a.title->showMenu();
            a.screen = ScreenId::Title;
        });
    }
}

void Editor::music() {
    if (!a.viewer.playing()) a.audio.stopBGM();  // music only while play-testing
}

void Editor::drawWorld(double alpha) {
    a.editor->renderWorld(alpha);
}

void Editor::drawUi(SDL_Renderer* r, [[maybe_unused]] int uw, [[maybe_unused]] int uh) {
#ifndef __3DS__
    a.editor->renderUi();
#endif
    static const bool cleanVideo = std::getenv("MVR_CLEAN") != nullptr;  // trailers: no tips in the picture
    if (!cleanVideo && a.editorTip >= 0 && a.editorTip < static_cast<int>(mvr::tutorial::editorTips().size())) {  // first-time tips (ours)
        const auto& tip = mvr::tutorial::editorTips()[static_cast<size_t>(a.editorTip)];
        a.menuArea([&] {
            mvr::drawTipBox(r, a.skin, tip.title, tip.text, "Tip " + std::to_string(a.editorTip + 1) + "/" +
                            std::to_string(mvr::tutorial::editorTips().size()) + "   " + (mvr::PadPrompts::active ? mvr::Prompt::label(mvr::Prompt::Confirm) : std::string("any key")) + ": next   " + mvr::Prompt::label(mvr::Prompt::Back) + ": skip", 70);
        });
    }
    if (mvr::PadPrompts::active && a.editor->editing()) {
        // The pad cursor (design pass polish): a cross in the area accent (the Editor's ?-block gold) with a dark outline
        // and a small open centre. Sized in UI units, so it grows with Options > UI size and the window.
        const mvr::kit::Canvas cv = mvr::kit::begin(r);
        const float k = static_cast<float>(mvr::screenLayout().uiScale) / cv.scale;  // UI units -> kit units
        const float cx = a.padCursorX * k, cy = a.padCursorY * k;
        const float arm = 8 * k, gap = 2 * k, th = std::max(1.2f, 2.2f * k), ol = std::max(0.7f, 1.0f * k);
        const mvr::kit::Argb dark = mvr::kit::argb(0x101014, 0xE6), acc = mvr::kit::look().accent;
        for (int pass = 0; pass < 2; ++pass) {
            const float g = pass == 0 ? ol : 0;  // the outline pass is wider by `ol` on every side
            const mvr::kit::Argb c = pass == 0 ? dark : acc;
            for (int s = -1; s <= 1; s += 2) {
                const float a0 = gap - (pass == 0 ? ol * 0.5f : 0), a1 = arm + g;
                mvr::kit::roundFill(r, {s < 0 ? cx - a1 : cx + a0, cy - th / 2 - g, a1 - a0, th + 2 * g}, th / 2 + g, c);
                mvr::kit::roundFill(r, {cx - th / 2 - g, s < 0 ? cy - a1 : cy + a0, th + 2 * g, a1 - a0}, th / 2 + g, c);
            }
        }
        mvr::kit::circle(r, cx, cy, th * 0.45f, acc);  // the hot spot
        mvr::kit::end(r);
    }
}

}  // namespace mvr::screens
