// The event loop and the pad / touch input (D1b: were main()'s pollEvents and its input lambdas).
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include <sys/stat.h>
#include "engine/audio/Audio.h"
#include "engine/core/GameLoop.h"
#include "engine/platform/GamePad.h"
#include "engine/platform/TouchControls.h"
#include "engine/platform/Window.h"
#include "engine/render/TextureCache.h"
#include "engine/ui/UiKit.h"
#include "engine/ui/Anim.h"
#include "engine/ui/Kit.h"
#include "game/states/KitDemo.h"
#include "game/ui/OptionsPreview.h"
#include "game/states/StatsScreen.h"
#include "game/states/NavReturn.h"
#include "game/profile/Stats.h"
#include "game/editor/Editor.h"
#include "game/levels/LevelThumbnails.h"
#include "game/levels/PlayModes.h"
#include "game/levels/StageService.h"
#include "game/states/LevelViewer.h"
#include "game/states/RoadmapHub.h"
#include "engine/platform/Vfs.h"
#include "game/states/LevelsHub.h"
#include "game/editor/PixelArtEditor.h"
#include "game/profile/Profile.h"
#include "game/profile/AvatarPresets.h"
#include "game/states/GameConfig.h"
#include "game/levels/OnlineStageService.h"
#include "game/levels/ClearReplay.h"
#include "game/levels/OnlineLevelStore.h"
#include "game/levels/OnlineProbe.h"
#include "game/states/ServerScreen.h"
#include "game/states/UpdateScreen.h"
#include "game/levels/ServerList.h"
#include "game/ui/Changelog.h"
#include "game/update/UpdateCheck.h"
#include "game/levels/OnlineUploader.h"
#include <random>
#include "game/states/MenuScreens.h"
#include "game/states/PlayModeScreens.h"
#include "game/levels/Adventure.h"
#include "game/levels/Tutorial.h"
#include "game/states/AdventureScreens.h"
#include "game/states/WorldMapScreen.h"
#include "game/states/AvatarScreens.h"
#include "game/ui/Changelog.h"
#include "game/ui/Hud.h"
#include "game/ui/SceneTransition.h"
#include "app/Version.h"
#ifdef __3DS__
#include "platform/3ds/N3dsRender.h"
#include "platform/3ds/N3dsSystem.h"
#endif
#ifdef MVR_HAVE_BUILD_H
#include "mvr_build.h"  // MVR_BUILD, written by CMake from git
#endif
#include "game/screens/AppContext.h"

namespace mvr {

namespace fs = std::filesystem;

// Game pad -> the game's own keys, like the original's DirectInput joystick (see the top of this file).
SDL_Event AppContext::keyEvent(SDL_Keycode sym, bool down) {
    SDL_Event k{};
    k.type = down ? SDL_KEYDOWN : SDL_KEYUP;
    k.key.state = down ? SDL_PRESSED : SDL_RELEASED;
    k.key.keysym.sym = sym;
    return k;
}

void AppContext::padMouse(Uint32 type, Uint8 button) {
    SDL_Event m{};
    m.type = type;
    if (type == SDL_MOUSEMOTION) {
        m.motion.x = static_cast<Sint32>(padCursorX);
        m.motion.y = static_cast<Sint32>(padCursorY);
    } else {
        m.button.button = button;
        m.button.state = type == SDL_MOUSEBUTTONDOWN ? SDL_PRESSED : SDL_RELEASED;
        m.button.x = static_cast<Sint32>(padCursorX);
        m.button.y = static_cast<Sint32>(padCursorY);
    }
    editor->handleEvent(m);
}

SDL_Keycode AppContext::padDirKey(int button) {
    switch (button) {
        case mvr::PadButton::DpadLeft: return SDLK_LEFT;
        case mvr::PadButton::DpadRight: return SDLK_RIGHT;
        case mvr::PadButton::DpadUp: return SDLK_UP;
        case mvr::PadButton::DpadDown: return SDLK_DOWN;
        default: return SDLK_UNKNOWN;
    }
}

void AppContext::onEditorPad(const mvr::PadEvent& p) {
    using namespace mvr::PadButton;
    if (editor->playtesting()) {
        const int action = config.actionForPad(p.button);
        if (action == mvr::GameConfig::kPause) {
            if (p.down) editor->handleEvent(keyEvent(SDLK_ESCAPE, true));
        } else if (action >= 0) {
            editor->handleEvent(keyEvent(defaultKeys[action], p.down));
        }
        return;
    }
    if (!editor->editing()) {  // pop-ups: menu keys
        SDL_Keycode k = padDirKey(p.button);
        if (p.button == A) k = SDLK_RETURN;
        if (p.button == B || p.button == Back || p.button == Start) k = SDLK_ESCAPE;
        if (k != SDLK_UNKNOWN && p.down) editor->handleEvent(keyEvent(k, true));
        return;
    }
    if (SDL_Keycode k = padDirKey(p.button); k != SDLK_UNKNOWN) {  // d-pad scrolls (arrow keys)
        editor->handleEvent(keyEvent(k, p.down));
        return;
    }
    switch (p.button) {
        case A: padMouse(p.down ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP, SDL_BUTTON_LEFT); break;
        case B: padMouse(p.down ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP, SDL_BUTTON_RIGHT); break;
        case LeftShoulder: if (p.down) editor->cycleTab(-1); break;
        case RightShoulder: if (p.down) editor->cycleTab(1); break;
        case Y: if (p.down) editor->handleEvent(keyEvent(SDLK_F5, true)); break;
        case LeftTrigger: case RightTrigger:  // LT zoom out, RT zoom in (ours; wheel scrolls, Ctrl+wheel zooms)
            if (p.down) editor->stepZoom(mvr::editorPadZoom(p.button));
            break;
        case Start: case Back: if (p.down) editor->handleEvent(keyEvent(SDLK_ESCAPE, true)); break;
        default: break;
    }
}

void AppContext::onPad(const mvr::PadEvent& p) {
    if (!config.usePad) return;
    using namespace mvr::PadButton;
    if (p.down) {
        mvr::PadPrompts::active = true;
        mvr::PadPrompts::style = pads.style();
    }
    if (workshop.active()) {
        if(p.down){SDL_Keycode key=padDirKey(p.button);if(p.button==A)key=SDLK_RETURN;if(p.button==B||p.button==Back)key=SDLK_ESCAPE;if(p.button==LeftShoulder)key=SDLK_1;if(p.button==RightShoulder)key=SDLK_3;if(key!=SDLK_UNKNOWN)workshop.key(key);}return;
    }
    if (AppScreen* s = screens.get(screen); s && s->pad(p)) return;  // the screen's own pad handling
    if (screen == ScreenId::Editor) { onEditorPad(p); return; }
    if (screen == ScreenId::Play) {
        const int action = config.actionForPad(p.button);
        if (action == mvr::GameConfig::kPause) {
            if (p.down) openPause();
        } else if (action >= 0) {
            SDL_Event k = keyEvent(defaultKeys[action], p.down);
            viewer.handleEvent(k);
        }
        return;
    }
    if (!p.down) return;
    if (screen == ScreenId::Avatar && (p.button == mvr::PadButton::B || p.button == mvr::PadButton::Back)) {
        handleAvatar(keyEvent(SDLK_ESCAPE, true));
        return;
    }
    if (screen == ScreenId::Levels && levelsHub->padButton(p.button)) return;
    if (screen == ScreenId::Controls && controls.waiting()) {
        if (controls.capturePad(p.button) == mvr::ControlsScreen::Action::Changed) {
            config = controls.config;
            saveConfig();
        }
        return;
    }
    ui.any = true;
    switch (p.button) {
        case DpadUp: ui.up = true; break;
        case DpadDown: ui.down = true; break;
        case DpadLeft: ui.left = true; break;
        case DpadRight: ui.right = true; break;
        case A: ui.confirm = true; break;
        case B: case Back: ui.cancel = true; break;
        case Start: (flags().startCancels ? ui.cancel : ui.confirm) = true; break;  // Start resumes, like Esc
        case LeftShoulder: ui.prevTab = true; break;  // tabbed screens (Options, D1)
        case RightShoulder: ui.nextTab = true; break;
        default: break;
    }
}
// Once per tick in the editor: the left stick moves the cursor, the right stick scrolls.
void AppContext::tickEditorPad() {
    if (!config.usePad || pads.count() == 0 || !editor->editing()) return;
    const double sx = pads.stickX(0), sy = pads.stickY(0);
    if (sx != 0 || sy != 0) {
        constexpr double kCursorSpeed = 4.0;  // UI px per tick at full tilt; ours
        padCursorX = std::clamp(padCursorX + sx * kCursorSpeed, 0.0, mvr::screenLayout().uiW - 1.0);
        padCursorY = std::clamp(padCursorY + sy * kCursorSpeed, 0.0, mvr::screenLayout().uiH - 1.0);
        padMouse(SDL_MOUSEMOTION, 0);
        mvr::PadPrompts::active = true;
    }
    const float rx = pads.stickX(1), ry = pads.stickY(1);
    const bool want[4] = {rx < -0.5f, rx > 0.5f, ry < -0.5f, ry > 0.5f};
    const SDL_Keycode keys[4] = {SDLK_LEFT, SDLK_RIGHT, SDLK_UP, SDLK_DOWN};
    for (int i = 0; i < 4; ++i)
        if (want[i] != rightScroll[i]) {
            rightScroll[i] = want[i];
            editor->handleEvent(keyEvent(keys[i], want[i]));
        }
}

void AppContext::onTouch(const mvr::TouchEdge& t) {
    using mvr::TouchButton;
    using mvr::GameConfig;
    if (AppScreen* s = screens.get(screen); s && s->touch(t)) return;  // the screen's own touch handling
    if (screen == ScreenId::Play) {
        switch (t.button) {
            case TouchButton::Left: viewer.handleEvent(keyEvent(defaultKeys[GameConfig::kLeft], t.down)); break;
            case TouchButton::Right: viewer.handleEvent(keyEvent(defaultKeys[GameConfig::kRight], t.down)); break;
            case TouchButton::Up: viewer.handleEvent(keyEvent(defaultKeys[GameConfig::kUp], t.down)); break;
            case TouchButton::Down: viewer.handleEvent(keyEvent(defaultKeys[GameConfig::kDown], t.down)); break;
            case TouchButton::Jump: viewer.handleEvent(keyEvent(defaultKeys[GameConfig::kJump], t.down)); break;
            case TouchButton::Run: viewer.handleEvent(keyEvent(defaultKeys[GameConfig::kRun], t.down)); break;
            case TouchButton::Start:
            case TouchButton::Back: if (t.down) openPause(); break;
            default: break;
        }
        return;
    }
    if (screen == ScreenId::Editor || (screen == ScreenId::Controls && controls.waiting()) || !t.down) return;
    using namespace mvr::PadButton;
    if (screen == ScreenId::Avatar && (t.button == TouchButton::Run || t.button == TouchButton::Back)) {
        handleAvatar(keyEvent(SDLK_ESCAPE, true));
        return;
    }
    if (screen == ScreenId::Levels) {  // the levels hub takes pad buttons
        int pad = -1;
        switch (t.button) {
            case TouchButton::Left: pad = DpadLeft; break;
            case TouchButton::Right: pad = DpadRight; break;
            case TouchButton::Up: pad = DpadUp; break;
            case TouchButton::Down: pad = DpadDown; break;
            case TouchButton::Jump: pad = A; break;
            case TouchButton::Run:
            case TouchButton::Back: pad = B; break;
            case TouchButton::Start: pad = Start; break;
            default: break;
        }
        if (pad >= 0 && levelsHub->padButton(pad)) return;
    }
    ui.any = true;
    switch (t.button) {
        case TouchButton::Left: ui.left = true; break;
        case TouchButton::Right: ui.right = true; break;
        case TouchButton::Up: ui.up = true; break;
        case TouchButton::Down: ui.down = true; break;
        case TouchButton::Jump: ui.confirm = true; break;
        case TouchButton::Run:
        case TouchButton::Back: ui.cancel = true; break;
        case TouchButton::Start: (flags().startCancels ? ui.cancel : ui.confirm) = true; break;  // like the pad
        default: break;
    }
}

void AppContext::touchFinger(const SDL_Event& e) {
    const int64_t id = static_cast<int64_t>(e.tfinger.fingerId);
    touchEdges.clear();
    if (e.type == SDL_FINGERDOWN) touch.fingerDown(id, e.tfinger.x, e.tfinger.y, SDL_GetTicks(), touchEdges);
    else if (e.type == SDL_FINGERMOTION) touch.fingerMotion(id, e.tfinger.x, e.tfinger.y, touchEdges);
    else touch.fingerUp(id, touchEdges);
    for (const mvr::TouchEdge& t : touchEdges) onTouch(t);
    touchEdges.clear();
}

bool AppContext::pollEvents() {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT) return false;
#ifndef __ANDROID__
        // F11 or Alt+Enter: toggle full screen anywhere, saved like Options > Full screen (Anthony, 2026-11-29).
        if (e.type == SDL_KEYDOWN && !e.key.repeat &&
            (e.key.keysym.sym == SDLK_F11 ||
             ((e.key.keysym.sym == SDLK_RETURN || e.key.keysym.sym == SDLK_KP_ENTER) && (e.key.keysym.mod & KMOD_ALT)))) {
            config.fullscreen = !config.fullscreen;
            applyWindow();
            saveConfig();
            continue;
        }
#endif
        if (e.type == SDL_KEYDOWN && !e.key.repeat && e.key.keysym.sym == SDLK_F7 && !fx.blocksInput() && !workshop.active() &&
            flags().allowsDevOverlays) {  // UI kit demo (D1)
            if (kitDemo.active()) kitDemo.key(SDLK_F7);
            else kitDemo.open();
            continue;
        }
        if (e.type == SDL_KEYDOWN && !e.key.repeat && e.key.keysym.sym == SDLK_F8 && !fx.blocksInput() && !workshop.active() && !kitDemo.active() &&
            flags().allowsDevOverlays && !statsScreen.active()) {  // profile / stats screen (D3)
            openStats();
            continue;
        }
        if (statsScreen.active()) {
            if (e.type == SDL_KEYDOWN && !e.key.repeat) statsScreen.key(e.key.keysym.sym);
            if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) {
                SDL_Event h = e;
                window.toUi(h);
                const bool motion = e.type == SDL_MOUSEMOTION;
                statsScreen.pointer(motion ? h.motion.x : h.button.x, motion ? h.motion.y : h.button.y,
                                    e.type == SDL_MOUSEBUTTONDOWN, e.type == SDL_MOUSEBUTTONUP);
            }
            if (e.type == SDL_MOUSEWHEEL) statsScreen.wheel(e.wheel.y);
            if (e.type == SDL_CONTROLLERBUTTONDOWN) {
                switch (e.cbutton.button) {
                    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: statsScreen.key(SDLK_LEFT); break;
                    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: statsScreen.key(SDLK_RIGHT); break;
                    case SDL_CONTROLLER_BUTTON_DPAD_UP: statsScreen.key(SDLK_UP); break;
                    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: statsScreen.key(SDLK_DOWN); break;
                    case SDL_CONTROLLER_BUTTON_A: statsScreen.key(SDLK_RETURN); break;
                    case SDL_CONTROLLER_BUTTON_B: case SDL_CONTROLLER_BUTTON_BACK: statsScreen.key(SDLK_ESCAPE); break;
                    default: break;
                }
            }
            continue;
        }
        if (kitDemo.active()) {
            if (e.type == SDL_KEYDOWN && !e.key.repeat) kitDemo.key(e.key.keysym.sym);
            if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) {
                SDL_Event h = e;
                window.toUi(h);
                const bool motion = e.type == SDL_MOUSEMOTION;
                kitDemo.pointer(motion ? h.motion.x : h.button.x, motion ? h.motion.y : h.button.y,
                                e.type == SDL_MOUSEBUTTONDOWN, e.type == SDL_MOUSEBUTTONUP);
            }
            if (e.type == SDL_CONTROLLERBUTTONDOWN &&
                (e.cbutton.button == SDL_CONTROLLER_BUTTON_B || e.cbutton.button == SDL_CONTROLLER_BUTTON_BACK))
                kitDemo.key(SDLK_ESCAPE);
            continue;
        }
        if (AppScreen* s = screens.get(screen); s && s->earlyEvent(e)) continue;  // before F6 / the workshop (Options' text boxes)
        if (screen == ScreenId::Options && e.type == SDL_TEXTINPUT && options.typeText(e.text.text)) continue;
        if (screen == ScreenId::Options && e.type == SDL_KEYDOWN && !fx.blocksInput() &&
            options.typeKey(e.key.keysym.sym, (SDL_GetModState() & KMOD_CTRL) != 0))
            continue;
        if(e.type==SDL_KEYDOWN && !e.key.repeat && e.key.keysym.sym==SDLK_F6 && !fx.blocksInput()){
            if(workshop.active())workshop.key(SDLK_F6);
            else if(flags().allowsWorkshop)workshop.open();
            continue;
        }
        if(workshop.active()){
            if(e.type==SDL_KEYDOWN&&!e.key.repeat)workshop.key(e.key.keysym.sym);
            if(e.type==SDL_MOUSEMOTION||e.type==SDL_MOUSEBUTTONDOWN){SDL_Event h=e;window.toUi(h);const bool mo=e.type==SDL_MOUSEMOTION;workshop.pointer(mo?h.motion.x:h.button.x,mo?h.motion.y:h.button.y,!mo&&h.button.button==SDL_BUTTON_LEFT);}  // D13
            if(e.type==SDL_MOUSEWHEEL)workshop.wheel(e.wheel.y);
            // Keep controller events flowing through the existing pad mapper.
            if(e.type!=SDL_CONTROLLERBUTTONDOWN&&e.type!=SDL_CONTROLLERBUTTONUP&&e.type!=SDL_CONTROLLERAXISMOTION&&e.type!=SDL_CONTROLLERDEVICEADDED&&e.type!=SDL_CONTROLLERDEVICEREMOVED)continue;
        }
#ifdef __ANDROID__
        // TV remote: Back = Esc; OK (d-pad centre) = Enter in menus, Jump while playing; Menu / Play = Enter.
        if ((e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) && e.key.keysym.sym == SDLK_AC_BACK)
            e.key.keysym.sym = SDLK_ESCAPE, e.key.keysym.scancode = SDL_SCANCODE_ESCAPE;
        if ((e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) &&
            (e.key.keysym.sym == SDLK_SELECT || e.key.keysym.sym == SDLK_KP_ENTER)) {
            const bool playing = screen == ScreenId::Play || (screen == ScreenId::Editor && editor->playtesting());
            e.key.keysym.sym = playing ? defaultKeys[mvr::GameConfig::kJump] : SDLK_RETURN;
            e.key.keysym.scancode = SDL_GetScancodeFromKey(e.key.keysym.sym);
        }
        if ((e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) &&
            (e.key.keysym.sym == SDLK_MENU || e.key.keysym.sym == SDLK_AUDIOPLAY))
            e.key.keysym.sym = SDLK_RETURN, e.key.keysym.scancode = SDL_SCANCODE_RETURN;
#endif
#ifdef __3DS__
        // 3DS editor: the stylus on the bottom screen's copy of the top screen is the mouse (platform/3ds/N3dsSystem.h).
        if (screen == ScreenId::Editor && mvr::n3ds::stylusToMouse(e) && e.type == SDL_FIRSTEVENT) continue;
#endif
        // Touch: fingers drive the overlay. SDL's synthetic mouse events from a finger that is on a control are
        // dropped, so one press is not also a click (a tap elsewhere still clicks a menu row).
        if (e.type == SDL_FINGERDOWN || e.type == SDL_FINGERMOTION || e.type == SDL_FINGERUP) {
            if (flags().touchOverlay && !mvr::Window::hasBottomScreen()) touchFinger(e);  // 3DS: real buttons
            continue;
        }
        if ((e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP || e.type == SDL_MOUSEMOTION) &&
            e.button.which == SDL_TOUCH_MOUSEID && touch.controlFingers() > 0)
            continue;
        if (pads.handleEvent(e, padEvents)) {
            for (const mvr::PadEvent& p : padEvents) onPad(p);
            padEvents.clear();
            continue;
        }
        if (e.type == SDL_KEYDOWN || e.type == SDL_MOUSEBUTTONDOWN) mvr::PadPrompts::active = false;
        if (AppScreen* s = screens.get(screen); s && s->event(e)) continue;  // the screen's own input (game/screens/<Name>.cpp)
        if (screen == ScreenId::Editor && editorTip >= 0 && (e.type == SDL_KEYDOWN || e.type == SDL_MOUSEBUTTONDOWN)) {
            // First-time editor tips: any key or click shows the next one, Esc skips the rest.
            if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE) editorTip = -1;
            else if (++editorTip >= static_cast<int>(mvr::tutorial::editorTips().size())) editorTip = -1;
            mvr::playSE(mvr::MenuSound::Confirm);
            continue;
        }
        if (screen == ScreenId::Editor) {
            window.toUi(e);
            if (e.type == SDL_MOUSEMOTION) { padCursorX = e.motion.x; padCursorY = e.motion.y; }
            editor->handleEvent(e);
            continue;
        }
        if (screen == ScreenId::Levels) {  // mouse, typing and hot keys; the rest becomes menu input below
            SDL_Event h = e;
            window.toUi(h);
            if (levelsHub->handleEvent(h) || levelsHub->wantsText()) continue;
        }
        if ((screen == ScreenId::StagePack || screen == ScreenId::Challenge || screen == ScreenId::Planet || screen == ScreenId::Summary ||
             screen == ScreenId::Adventure || screen == ScreenId::Worlds || screen == ScreenId::Changelog || screen == ScreenId::Ask ||
             screen == ScreenId::Map || screen == ScreenId::PickIcon || screen == ScreenId::Name) &&
            (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEWHEEL)) {
            if (e.type == SDL_MOUSEWHEEL) {
                if (screen == ScreenId::StagePack) packScreen.wheel(e.wheel.y);
                else if (screen == ScreenId::Changelog) changelogScreen.wheel(e.wheel.y);
                continue;
            }
            SDL_Event h = e;  // run screens: hover focuses, left click activates
            window.toUi(h);
            const bool motion = e.type == SDL_MOUSEMOTION;
            const int mx = (motion ? h.motion.x : h.button.x) - mvr::screenLayout().menuX;
            const int my = (motion ? h.motion.y : h.button.y) - mvr::screenLayout().menuY;
            const bool click = !motion && h.button.button == SDL_BUTTON_LEFT;
            if (screen == ScreenId::StagePack) packScreen.pointer(mx, my, click);
            else if (screen == ScreenId::Challenge) challengeScreen.pointer(mx, my, click);
            else if (screen == ScreenId::Planet) planetScreen.pointer(mx, my, click);
            else if (screen == ScreenId::Adventure) slotScreen.pointer(mx, my, click);
            else if (screen == ScreenId::Worlds) worldScreen.pointer(mx, my, click);
            else if (screen == ScreenId::Changelog) changelogScreen.pointer(mx + mvr::screenLayout().menuX, my + mvr::screenLayout().menuY, click);
            else if (screen == ScreenId::Ask) ask.pointer(mx + mvr::screenLayout().menuX, my + mvr::screenLayout().menuY, click);
            else if (screen == ScreenId::Map) mapScreen.pointer(mx, my, click);
            else if (screen == ScreenId::PickIcon) avatarPick.pointer(mx, my, click);
            else if (screen == ScreenId::Name) namePrompt.pointer(mx, my, click);
            else if (click) summary.click();
            continue;
        }
        if (screen == ScreenId::Avatar && (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN ||
                                          e.type == SDL_MOUSEBUTTONUP)) {
            // The painter takes menu-area coordinates: the window offset is taken off here.
            SDL_Event h = e;
            window.toUi(h);
            const bool motion = e.type == SDL_MOUSEMOTION;
            const int mx = (motion ? h.motion.x : h.button.x) - mvr::screenLayout().menuX;
            const int my = (motion ? h.motion.y : h.button.y) - mvr::screenLayout().menuY;
            if (motion) { h.motion.x = mx; h.motion.y = my; }
            else { h.button.x = mx; h.button.y = my; }
            handleAvatar(h);
            continue;
        }
        if ((screen == ScreenId::Pause || screen == ScreenId::Confirm || screen == ScreenId::Options ||
             screen == ScreenId::Controls || screen == ScreenId::StageSelect || screen == ScreenId::Credits || screen == ScreenId::Server || screen == ScreenId::Profile || screen == ScreenId::Update) &&
            (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEWHEEL)) {
            if (e.type == SDL_MOUSEWHEEL) {
                if (screen == ScreenId::Options) options.wheel(e.wheel.y); else if (screen == ScreenId::Profile) profileScreen.wheel(e.wheel.y);
                else if (screen == ScreenId::StageSelect) stageSelect.wheel(e.wheel.y);
                else if (screen == ScreenId::Credits) credits.wheel(e.wheel.y);
                else if (screen == ScreenId::Update) updateScreen.wheel(e.wheel.y);
                continue;
            }
            SDL_Event h = e;
            window.toUi(h);
            const bool motion = e.type == SDL_MOUSEMOTION;
            const int mx = (motion ? h.motion.x : h.button.x) - mvr::screenLayout().menuX;
            const int my = (motion ? h.motion.y : h.button.y) - mvr::screenLayout().menuY;
            const bool click = !motion && h.button.button == SDL_BUTTON_LEFT;
            if (screen == ScreenId::Pause) pause.pointer(mx, my, click);
            else if (screen == ScreenId::Confirm) confirm.pointer(mx + mvr::screenLayout().menuX, my + mvr::screenLayout().menuY, click);
#ifdef __3DS__
            else if (screen == ScreenId::Options) options.pointer(motion ? e.motion.x : e.button.x, motion ? e.motion.y : e.button.y, click);  // touch screen pixels
#else
            else if (screen == ScreenId::Options) options.pointer(mx + mvr::screenLayout().menuX, my + mvr::screenLayout().menuY, click);
#endif
            else if (screen == ScreenId::Controls) controls.pointer(mx + mvr::screenLayout().menuX, my + mvr::screenLayout().menuY, click);
            else if (screen == ScreenId::Profile) profileScreen.pointer(mx, my, click);
            else if (screen == ScreenId::StageSelect) stageSelect.pointer(mx + mvr::screenLayout().menuX, my + mvr::screenLayout().menuY, click);
            else if (screen == ScreenId::Credits) credits.pointer(mx + mvr::screenLayout().menuX, my + mvr::screenLayout().menuY, click);
            else if (screen == ScreenId::Server) serverScreen.pointer(mx + mvr::screenLayout().menuX, my + mvr::screenLayout().menuY, click);
            else if (screen == ScreenId::Update) updateScreen.pointer(mx + mvr::screenLayout().menuX, my + mvr::screenLayout().menuY, click);
            continue;
        }
        if (screen == ScreenId::Title && e.type == SDL_MOUSEWHEEL) { title->wheel(e.wheel.y > 0 ? -1 : 1); continue; }  // D2: wheel steps the tiles
        if (screen == ScreenId::Title && (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN)) {
            SDL_Event h = e;  // title picture menu: hover focuses, left click activates
            window.toUi(h);
                                const bool motion = e.type == SDL_MOUSEMOTION;
            if (!motion && updateAvailable && h.button.button == SDL_BUTTON_LEFT && title->hitNotice(h.button.x, h.button.y)) { openUpdate(); continue; }
            title->pointer(motion ? h.motion.x : h.button.x, motion ? h.motion.y : h.button.y, !motion && h.button.button == SDL_BUTTON_LEFT);
            continue;
        }
        if (screen == ScreenId::Title && updateAvailable && e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_u) { openUpdate(); continue; }
        if (screen == ScreenId::Server && serverScreen.editing() && (e.type == SDL_TEXTINPUT || e.type == SDL_KEYDOWN || e.type == SDL_KEYUP)) {
            if (e.type == SDL_TEXTINPUT) serverScreen.typeText(e.text.text);
            else if (e.type == SDL_KEYDOWN) {
                const SDL_Keycode k = e.key.keysym.sym;
                if (k == SDLK_BACKSPACE) serverScreen.backspace();
                else if (k == SDLK_ESCAPE) serverScreen.cancelEdit();
                else if (k == SDLK_RETURN || k == SDLK_KP_ENTER) { if (serverScreen.submitEdit() == mvr::ServerScreen::Action::Use) useServer(serverScreen.chosen()); }
                else if (k == SDLK_v && (e.key.keysym.mod & KMOD_CTRL)) {
                    char* clip = SDL_GetClipboardText();
                    if (clip) { serverScreen.typeText(clip); SDL_free(clip); }
                }
            }
            continue;
        }
        if (screen == ScreenId::PickIcon && e.type == SDL_KEYDOWN && !e.key.repeat) avatarPick.key(e.key.keysym.sym);  // E / D / Del on a slot (C1b)
        if (screen == ScreenId::Avatar && e.type == SDL_KEYDOWN) { handleAvatar(e); continue; }
        if (screen == ScreenId::Name && e.type == SDL_KEYDOWN) {  // typing; arrows still move the on-screen keyboard
            const SDL_Keycode k = e.key.keysym.sym;
            if ((k >= SDLK_a && k <= SDLK_z) || (k >= SDLK_0 && k <= SDLK_9) || k == SDLK_SPACE || k == SDLK_BACKSPACE ||
                k == SDLK_MINUS || k == SDLK_PERIOD || k == SDLK_RETURN || k == SDLK_ESCAPE) {
                namePrompt.typeKey(k, (SDL_GetModState() & KMOD_SHIFT) != 0);  // Enter / Esc finish on the next update
                continue;
            }
        }
        if (screen == ScreenId::Profile && profileScreen.editingName() && e.type == SDL_KEYDOWN) {
            if (profileScreen.typeKey(e.key.keysym.sym, (SDL_GetModState() & KMOD_SHIFT) != 0) ==
                mvr::ProfileScreen::Action::Changed)
                saveConfig();
            continue;
        }
        if (e.type != SDL_KEYDOWN && e.type != SDL_KEYUP) continue;
        const SDL_Keycode sym = e.key.keysym.sym;
        const int action = config.actionForKey(sym);
        if (e.type == SDL_KEYDOWN && !e.key.repeat) {
            if (screen == ScreenId::Controls && controls.waiting()) {
                if (controls.capture(sym) == mvr::ControlsScreen::Action::Changed) {
                    config = controls.config;
                    saveConfig();
                }
                continue;
            }
            ui.any = true;
            if (sym == SDLK_UP || action == mvr::GameConfig::kUp) ui.up = true;
            if (sym == SDLK_DOWN || action == mvr::GameConfig::kDown) ui.down = true;
            if (sym == SDLK_LEFT || action == mvr::GameConfig::kLeft) ui.left = true;
            if (sym == SDLK_RIGHT || action == mvr::GameConfig::kRight) ui.right = true;
            if (sym == SDLK_RETURN || sym == SDLK_z || sym == SDLK_SPACE || action == mvr::GameConfig::kJump)
                ui.confirm = true;
            if (sym == SDLK_ESCAPE || sym == SDLK_x || sym == SDLK_BACKSPACE) ui.cancel = true;
            if (sym == SDLK_q || sym == SDLK_PAGEUP) ui.prevTab = true;  // tabbed screens (Options, D1)
            if (sym == SDLK_e || sym == SDLK_PAGEDOWN) ui.nextTab = true;
            if (screen == ScreenId::Play && (sym == SDLK_ESCAPE || action == mvr::GameConfig::kPause)) {
                openPause();
                continue;
            }
        }
        if (AppScreen* s = screens.get(screen)) { s->key(e, action); continue; }  // keys left after the menu input
        if (screen != ScreenId::Play) continue;
        // Key rebinding: the level code reads its default keys, so a bound key is passed on as the
        // default key of its action, and a default key that no action uses any more is dropped.
        if (action >= 0 && action != mvr::GameConfig::kPause) {
            e.key.keysym.sym = defaultKeys[action];
        } else if (std::find(defaultKeys.begin(), defaultKeys.end(), sym) != defaultKeys.end()) {
            continue;
        }
        viewer.handleEvent(e);
    }
    return !quit;
}

}  // namespace mvr
