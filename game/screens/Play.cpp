// A stage being played (the level viewer), with the tutorial tips; pause, death, time up, game over and the goal.
// D1b: was the `Play` code of app/main.cpp (tick, frame, event loop).
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"
#include <algorithm>
#include "engine/platform/GamePad.h"
#include "engine/platform/TouchControls.h"
#include "engine/ui/Kit.h"
#include "game/screens/Display.h"
#include "game/ui/ButtonHints.h"

namespace mvr::screens {

using Fx = AppContext::Fx;
using Run = AppContext::Run;

void Play::key(SDL_Event& e, int action) {
    // A dialogue box waiting for you: Enter / Space press it (page / close), as Jump / A, a click and a tap do (D14).
    if (e.type == SDL_KEYDOWN && !e.key.repeat && a.viewer.dialogueBlocking() &&
        (e.key.keysym.sym == SDLK_RETURN || e.key.keysym.sym == SDLK_KP_ENTER || e.key.keysym.sym == SDLK_SPACE)) {
        a.viewer.advanceDialogue();
        return;
    }
    if (e.type == SDL_KEYDOWN && !e.key.repeat && (e.key.keysym.sym == SDLK_ESCAPE || action == mvr::GameConfig::kPause)) {
        a.openPause();
        return;
    }
    const SDL_Keycode sym = e.key.keysym.sym;
    // Key rebinding: the level code reads its default keys, so a bound key is passed on as the
    // default key of its action, and a default key that no action uses any more is dropped.
    if (action >= 0 && action != mvr::GameConfig::kPause) {
        e.key.keysym.sym = a.defaultKeys[action];
    } else if (std::find(a.defaultKeys.begin(), a.defaultKeys.end(), sym) != a.defaultKeys.end()) {
        return;
    }
    a.viewer.handleEvent(e);
}

bool Play::event(SDL_Event& e) {
    // A click or a tap (SDL turns taps into mouse events) presses a waiting dialogue box (D14).
    if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT && a.viewer.dialogueBlocking()) {
        a.viewer.advanceDialogue();
        return true;
    }
    // Press to talk: a click or a tap while a "Talk" prompt shows talks (as Up does).
    if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT && a.viewer.talkPrompt().on) {
        a.viewer.requestTalk();
        return true;
    }
    return false;
}

bool Play::pad(const PadEvent& p) {
    const int action = a.config.actionForPad(p.button);
    if (action == mvr::GameConfig::kPause) {
        if (p.down) a.openPause();
    } else if (action >= 0) {
        // Two buttons on one action (Run = X or B): letting go of one while the other is still down keeps the action held.
        if (!p.down)
            for (int other : a.config.pad[action])
                if (other >= 0 && other != p.button && a.pads.held(other)) return true;
        SDL_Event k = a.keyEvent(a.defaultKeys[action], p.down);
        a.viewer.handleEvent(k);
    }
    return true;
}

bool Play::touch(const TouchEdge& t) {
    using mvr::TouchButton;
    using mvr::GameConfig;
    switch (t.button) {
        case TouchButton::Left: a.viewer.handleEvent(a.keyEvent(a.defaultKeys[GameConfig::kLeft], t.down)); break;
        case TouchButton::Right: a.viewer.handleEvent(a.keyEvent(a.defaultKeys[GameConfig::kRight], t.down)); break;
        case TouchButton::Up: a.viewer.handleEvent(a.keyEvent(a.defaultKeys[GameConfig::kUp], t.down)); break;
        case TouchButton::Down: a.viewer.handleEvent(a.keyEvent(a.defaultKeys[GameConfig::kDown], t.down)); break;
        case TouchButton::Jump: a.viewer.handleEvent(a.keyEvent(a.defaultKeys[GameConfig::kJump], t.down)); break;
        case TouchButton::Run: a.viewer.handleEvent(a.keyEvent(a.defaultKeys[GameConfig::kRun], t.down)); break;
        case TouchButton::Item: a.viewer.handleEvent(a.keyEvent(a.defaultKeys[GameConfig::kItem], t.down)); break;  // the Item Box
        case TouchButton::Start:
        case TouchButton::Back: if (t.down) a.openPause(); break;
        default: break;
    }
    return true;
}

void Play::update([[maybe_unused]] const UiInput& in) {
    a.viewer.tick();
    if (a.viewer.loadFailed()) {  // b6-loadfix review: a stage hop (pipe, sky, entrance stage) whose set-up failed (out of memory):
        // the viewer holds an empty stage, so a toast and back where the run came from, never a blank screen
        a.gameToasts.push(a.viewer.loadError() == mvr::LevelViewer::kOutOfMemoryError ? a.viewer.loadError()
                                                                                        : std::string("This stage could not be opened"),
                          true);
        a.backFromFailedLoad();
        return;
    }
    ++a.stageFrames;  // the STAGE CLEAR card's CLEAR TIME (60 ticks a second)
    if (a.stageFrames == 1 || hintForm_ != a.viewer.playerForm() || hintMode_ != a.config.buttonHints ||
        hintFlags_ != a.viewer.abilityFlags()) {
        hintStart_ = a.stageFrames;
        hintForm_ = a.viewer.playerForm();
        hintMode_ = a.config.buttonHints;
        hintFlags_ = a.viewer.abilityFlags();
    }
    if (a.run == Run::Adventure) ++a.advFrames;
    if (a.run == Run::Tutorial)  // tip boxes by Mario's column, main stage only (the pipe room has none)
        a.tutTip = a.viewer.stage() == 0 ? a.tutTracker.update(a.tutScript, static_cast<int>(a.viewer.playerX()) / 16) : -1;
    switch (a.clearCheck ? a.clearCheckEvent(a.viewer.takeEvent()) : a.viewer.takeEvent()) {
        case mvr::LevelViewer::Event::Died:  // GameStateDie: 20-frame fade out (confirmed)
            a.transition(Fx::FadeOut, 20, [&] { a.viewer.continueAfterDeath(); a.showIntro(true); });
            break;
        case mvr::LevelViewer::Event::TimeUp:
            a.result.open(mvr::ResultBanner::Kind::TimeUp);
            a.screen = ScreenId::Result;
            break;
        case mvr::LevelViewer::Event::GameOver:
            a.result.open(mvr::ResultBanner::Kind::GameOver, a.gameOverExit(), a.gameOverMenu());  // Continue / exit (/ Main menu)
            a.screen = ScreenId::Result;
            break;
        case mvr::LevelViewer::Event::Cleared:
            if(a.workshop.cleared()){a.viewer.setPlaying(false);a.screen=ScreenId::Title;a.title->showMenu();break;}
            if (a.run == Run::Pack && a.packIndex < a.packs.size()) {
                const std::string next = mvr::nextStage(a.packs[a.packIndex], a.runStage, a.viewer.clearedNext());
                if (next.empty()) {
                    a.transition(Fx::FadeOut, 30, [&] {
                        const mvr::StagePackInfo& p = a.packs[a.packIndex];
                        a.summary.open("STAGE PACK CLEAR!", {p.name, "Score " + std::to_string(a.viewer.score()),
                                                           "Coins " + std::to_string(a.viewer.coins()) + "   Lives " + std::to_string(a.viewer.lives())});
                        a.screen = ScreenId::Summary;
                    });
                } else {
                    a.transition(Fx::FadeOut, 20, [&, next] { a.openRunStage(next, true); });
                }
            } else if (a.run == Run::Adventure && a.advSlot >= 0) {
                // Autosave after each cleared course; the map's event reveals the paths it opens.
                mvr::adventure::Slot& slot = a.saves.slot(a.advSlot);
                mvr::mapshop::bankCoins(slot, a.viewer.courseCoins());  // the coins of a cleared course go to the Shop's bank
                mvr::adventure::clearCourse(slot, a.advPath, a.advCourse);
                std::vector<std::string> opened;
                bool castle = false;
                if (int area = 0, node = 0; a.advCourse >= 0 &&
                    a.worldMap.findCourse(a.advPath.courses[static_cast<size_t>(a.advCourse)].stem, area, node)) {
                    const mvr::worldmap::Node& n = a.worldMap.areas[static_cast<size_t>(area)].nodes[static_cast<size_t>(node)];
                    // A secret exit: the goal's NextStageName is not the course after this one (ours).
                    const std::string natural = a.advCourse + 1 < static_cast<int>(a.advPath.courses.size())
                                                    ? a.advPath.courses[static_cast<size_t>(a.advCourse) + 1].stem : std::string();
                    const bool secret = n.secret && !a.viewer.clearedNext().empty() && a.viewer.clearedNext() != natural;
                    slot.map.area = area;
                    slot.map.node = n.id;
                    opened = mvr::worldmap::clearNode(a.worldMap, area, n.id, secret ? "Secret" : "Normal", slot.map);
                    castle = n.type == mvr::worldmap::NodeType::Castle;
                }
                a.saveAdventure(true);
                const int next = a.advCourse + 1;
                if (!a.worldMap.areas.empty() && next < static_cast<int>(a.advPath.courses.size())) {
                    a.transition(Fx::FadeOut, 30, [&, opened, castle] {
                        a.endRun();
                        a.openAttract();
                        a.openMap();
                        a.mapScreen.reveal(opened);
                        a.castlePrompt = castle;
                        a.fx.start(Fx::FadeIn, 30);
                    });
                } else if (next >= static_cast<int>(a.advPath.courses.size())) {
                    a.transition(Fx::FadeOut, 30, [&] {
                        const mvr::adventure::Slot& s = a.saves.slot(a.advSlot);
                        a.summary.open("ADVENTURE CLEAR!", {a.advPath.packName + " is cleared. Well done, " + s.name + "!",
                                                          "Score " + std::to_string(s.score) + "   Lives " + std::to_string(s.lives),
                                                          "Time " + mvr::adventure::formatPlayTime(s.playSeconds)});
                        a.screen = ScreenId::Summary;
                    });
                } else {
                    a.advCourse = next;
                    const std::string path = a.advPath.courses[static_cast<size_t>(next)].path;
                    a.transition(Fx::FadeOut, 20, [&, path] { a.openRunStage(path, true); });
                }
            } else if (a.run == Run::Tutorial) {
                a.transition(Fx::FadeOut, 30, [&] {
                    a.tutTip = -1;
                    a.summary.open("TUTORIAL CLEAR!", {"You know the basics now.", "Walk, run, jump, stomp, blocks,",
                                                     "power-ups, pipes and the flag.", "Have fun!"});
                    a.screen = ScreenId::Summary;
                });
            } else if (a.run == Run::Challenge) {
                a.challenge.cleared();
                mvr::playSE("ClapLong");  // GameStateChallengeMode (name confirmed; when it plays: inferred)
                a.transition(Fx::FadeOut, 30, [&] {
                    if (a.challenge.finished()) { a.finishChallenge("To be continued..."); return; }
                    a.openAttract();
                    a.openPlanet();
                });
            } else if (a.run == Run::None) {
                // Free play (Levels hub, My Levels, Stage Select, editor "In game"): the STAGE CLEAR card over the stopped stage,
                // with CLEAR TIME / BEST TIME / BEST SCORE (7.8 GameStateSingleStageClear [C]); it leaves from there.
                a.openStageClear();
            } else {
                // A run whose list is gone: the stage is cleared. Fade out and go
                // back where it was opened from; Mario never stands in the finished stage (castle soft-lock fix). Stop-gap for the
                // SingleStageClear result screen (docs/gameflow_parity.md, batch 2), which replaces this hop.
                a.transition(Fx::FadeOut, 30, [&] {
                    const Run was = a.run;
                    a.viewer.setStopAtGoal(false);
                    a.toTitle(false);
                    if (a.fromHub) { a.levelsHub->resume(); a.screen = ScreenId::Levels; }  // a LEVELS stage goes back there
                    else if (was != Run::None) a.runToPicker();
                });
            }
            break;
        default: break;
    }
}

static void drawButtonHints(SDL_Renderer* r, AppContext& a, int age) {
    if (!a.config.buttonHints || a.run == Run::Tutorial || a.viewer.goalSequenceRunning() ||
        a.viewer.dialogueBlocking() || a.viewer.talkPrompt().on || a.viewer.dyingTicksForTests()) return;
    const bool touch = Display(a).touchVisible();
    const auto& gear = a.viewer.batch3();
    const int worn = gear.helmetWorn;
    const bool rotor = worn >= 0 && worn < static_cast<int>(gear.helmets.size()) &&
                       gear.helmets[worn].kind() == ShellHelmet::Kind::Propeller;
    const auto list = hints::collect(a.config, a.viewer.abilityFlags(), static_cast<powerup::Form>(a.viewer.playerForm()),
                                     a.viewer.holding(), a.viewer.alwaysRunActive(), a.viewer.yoshiMounted(),
                                     a.viewer.player().inWater(), touch, rotor);
    if (!list.count) return;
    const bool pad = PadPrompts::active && a.config.usePad;
    // One small prompt at a time, clear of the HUD, reserve box and goal counters.
    const int first = std::max(0, age) / 270 % list.count;
    for (int n = 0; n < list.count; ++n) {
        const auto& h = list.entries[(first + n) % list.count];
        const std::string key = hints::keys(h, a.config, pad, touch);
        if (key.empty()) continue;
        kit::setPixelFont(&a.skin);
        const auto cv = kit::begin(r);
        const auto& L = kit::look();
        const float size = cv.pixel ? 8.f : 7.f;
        const float width = touch ? cv.w * .35f : cv.w - 18;
        const float labelW = kit::textW(h.label, size, kit::Weight::Bold);
        const auto k = kit::fit(key, size, std::max(16.f, width - labelW - 26), kit::Weight::Bold);
        const float keyW = kit::textW(k, size, kit::Weight::Bold) + 12;
        const float w = keyW + labelW + 14;
        const bool abovePad = a.config.showInputs && a.config.showInputsPosition == 3;
        kit::FRect bar{(cv.w - w) / 2, cv.h - (abovePad ? 56.f : 22.f), w, 18};
        kit::roundFill(r, bar, 9, kit::argb(0x101217, 230));
        kit::roundFill(r, {bar.x + 2, bar.y + 2, keyW, 14}, 7, L.accent);
        kit::textMid(r, k, bar.x + 8, bar.y, bar.h, size, L.accentText, kit::Align::Left, kit::Weight::Bold);
        kit::textMid(r, h.label, bar.x + keyW + 7, bar.y, bar.h, size, kit::argb(0xFFFFFF), kit::Align::Left, kit::Weight::Bold);
        kit::end(r);
        break;
    }
}

void Play::drawUi(SDL_Renderer* r, [[maybe_unused]] int uw, [[maybe_unused]] int uh) {
    if (!mvr::Window::hasBottomScreen()) a.viewer.renderHud();  // 3DS: on the bottom screen
    drawButtonHints(r, a, a.stageFrames - hintStart_);
    if (const mvr::LevelViewer::TalkPrompt tp = a.viewer.talkPrompt(); tp.on) {  // Press to talk: "Talk" + the button
#if defined(__ANDROID__)
        const std::string key = mvr::PadPrompts::active ? std::string("Up") : std::string("Tap");
#else
        const std::string key = mvr::PadPrompts::active ? std::string("Up")
                                                         : std::string(SDL_GetKeyName(a.config.keys[mvr::GameConfig::kUp]));
#endif
        mvr::drawTalkPrompt(r, a.skin, tp.screenX, tp.screenY, key, static_cast<int>(SDL_GetTicks() / 16), a.config.reduceMotion, tp.alpha);
    }
    if (a.viewer.dialogue().on)  // the dialogue box (D14, kit), above the HUD; it reports its pages back to the level
        a.viewer.setDialogueLayout(mvr::drawDialogue(r, a.skin, a.viewer.dialogue(), a.config.reduceMotion));
    mvr::drawClassicDialogueText(r, a.skin, a.viewer.classicDialogueText());  // the Classic box's text, smooth (Beta 6 #29)
    if (a.run == Run::Tutorial && a.tutTip >= 0 && a.tutTip < static_cast<int>(a.tutScript.tips.size())) {
        const mvr::tutorial::Tip& tip = a.tutScript.tips[static_cast<size_t>(a.tutTip)];
        const std::string text = mvr::tutorial::fillKeys(tip.text, [&](const std::string& act) {
            for (int i = 0; i < mvr::GameConfig::kActionCount; ++i)
                if (act == mvr::GameConfig::actionName(i)) return std::string(SDL_GetKeyName(a.config.keys[static_cast<size_t>(i)]));
            return std::string();
        });
        a.menuArea([&] { mvr::drawTipBox(r, a.skin, tip.title, text, "Tutorial " + std::to_string(a.tutTip + 1) + "/" + std::to_string(a.tutScript.tips.size()), 34); });
    }
}

}  // namespace mvr::screens
