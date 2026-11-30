// The tick and the frame (D1b: were main()'s loop.run tick / render).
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

void AppContext::tick() {
    if(int launch=workshop.takeLaunch();launch>=0){
        endRun();run=Run::None;fromHub=false;viewer.newGame();viewer.openLevel((size_t)launch);workshop.started();viewer.setStopAtGoal(true);viewer.setPlaying(true);viewer.releaseInput();screen=ScreenId::Play;ui={};return;
    }
    if(workshop.active()){ui={};return;}

    const mvr::UiInput in = ui;
    const ScreenId ticked = screen;  // the screen that gets this frame's update (its sound cue is read below)
    ui = {};
    if (fx.blocksInput() && fx.finished()) {  // covered: switch screens (no fade in follows unless asked)
        auto then = std::move(afterFx);
        afterFx = nullptr;
        fx.clear();
        if (then) then();
    }
    fx.tick();
    if (fx.blocksInput()) return;
    const bool overTitle = screen == ScreenId::Title || screen == ScreenId::StageSelect || screen == ScreenId::Levels ||
                           screen == ScreenId::Credits || screen == ScreenId::Update || screen == ScreenId::StagePack || screen == ScreenId::Challenge ||
                           screen == ScreenId::Planet || (screen == ScreenId::Summary && !viewer.playing()) ||
                           ((screen == ScreenId::Options || screen == ScreenId::Controls || screen == ScreenId::Profile || screen == ScreenId::Avatar) && optionsReturn == ScreenId::Title) ||
                           screen == ScreenId::Adventure || screen == ScreenId::Worlds || screen == ScreenId::Ask ||
                           screen == ScreenId::PickIcon || screen == ScreenId::Name ||  // the demo keeps playing behind them
                           (screen == ScreenId::Changelog && (changelogReturn == ScreenId::Title || optionsReturn == ScreenId::Title));
    if (!overTitle && viewer.demo()) {  // a real stage / the editor took the viewer over: drop the demo's held keys
        viewer.setDemo(false);
        viewer.releaseInput();
    }
    if (overTitle) tickAttract();
    if (mvr::update::Info found; updateChecker.poll(found)) {  // a newer version exists: say so on the title
        updateInfo = found;
        updateAvailable = true;
        title->setUpdateNotice("Update available: " + found.version + "  (U / tap)");
    }
    switch (screen) {
        case ScreenId::Title:
            switch (title->update(in)) {
                case mvr::TitleScreen::Action::NewGame:  // Classic Adventure (1.0 Beta 4): save slots over the Classic pack
                    endRun();
                    fromHub = false;
                    irisThrough([&] { offerTutorial([&] { openSlots(); }); });
                    break;
                case mvr::TitleScreen::Action::StagePack: endRun(); irisThrough([&] { openPackPicker(); }); break;
                case mvr::TitleScreen::Action::Challenge: endRun(); irisThrough([&] { openChallenge(); }); break;
                case mvr::TitleScreen::Action::StageSelect:  // the "LEVELS" row
                    endRun();
                    irisThrough([&] { offerTutorial([&] { levelsHub->open(); screen = ScreenId::Levels; }); });
                    break;
                case mvr::TitleScreen::Action::Options: openOptions(ScreenId::Title); break;
                case mvr::TitleScreen::Action::Profile:  // the chip: Options > Profile (name, icon, flag)
                    openOptions(ScreenId::Title);
                    profileNav.enter(ScreenId::Title);  // Back returns to the title, not to Options
                    profileScreen.open();
                    screen = ScreenId::Profile;
                    break;
                case mvr::TitleScreen::Action::Credits: credits.open(); screen = ScreenId::Credits; break;
                case mvr::TitleScreen::Action::Editor:
                    fadeThrough([&] {
                        endRun();
                        fromHub = false;
                        editor->open();
                        screen = ScreenId::Editor;
                        if (!config.reduceMotion) {
                            editor->setZoom(kEditorZoomFrom, false);
                            editorZoomIn = kEditorZoomFrames;
                        }
                    });
                    break;
                case mvr::TitleScreen::Action::Quit: quit = true; break;
                default: break;
            }
            break;
        case ScreenId::StagePack:
            switch (packScreen.update(in)) {
                case mvr::StagePackScreen::Action::Back: title->showMenu(); screen = ScreenId::Title; break;
                case mvr::StagePackScreen::Action::Play: startPack(static_cast<size_t>(packScreen.selected())); break;
                default: break;
            }
            break;
        case ScreenId::Challenge:
            switch (challengeScreen.update(in)) {
                case mvr::ChallengeScreen::Action::Back: title->showMenu(); screen = ScreenId::Title; break;
                case mvr::ChallengeScreen::Action::Start: {
                    // Planets: the single stages of every data folder (files straight in Map/) and MY LEVELS
                    // (ours: the original drew rated Stage World uploads).
                    std::vector<std::string> pool;
                    for (const mvr::LevelInfo& lv : mvr::scanGameLevels(args.dataDirs))
                        if (lv.group.size() >= 13 && lv.group.compare(lv.group.size() - 13, 13, "Single stages") == 0) pool.push_back(lv.path);
                    for (const mvr::LevelInfo& lv : mvr::scanMyLevels(saveDir)) pool.push_back(lv.path);
                    if (pool.empty()) break;
                    challenge.start(std::move(pool), challengeScreen.difficulty(), challengeScreen.lifeMode(), SDL_GetTicks() ^ static_cast<uint32_t>(std::time(nullptr)));
                    const mvr::ChallengeRules rules = challenge.rules();
                    run = Run::Challenge;
                    fromHub = false;
                    viewer.newGame();
                    viewer.setRunStats(rules.startLives, 0, 0);
                    viewer.setTimePercent(rules.timePercent);
                    openPlanet();
                    break;
                }
                default: break;
            }
            break;
        case ScreenId::Planet:
            switch (planetScreen.update(in)) {
                case mvr::ChallengePlanetScreen::Action::Go: {
                    const std::string path = challenge.current();
                    const bool keep = challenge.rules().keepPower;
                    transition(Fx::CircleClose, 30, [&, path, keep] { openRunStage(path, keep); });
                    break;
                }
                case mvr::ChallengePlanetScreen::Action::Skip:
                    if (challenge.skip()) {
                        if (challenge.finished()) finishChallenge("To be continued...");
                        else openPlanet();
                    }
                    break;
                case mvr::ChallengePlanetScreen::Action::Quit: endRun(); challenge.end(); openChallenge(); break;
                default: break;
            }
            break;
        case ScreenId::Summary:
            if (summary.update(in) == mvr::RunSummaryScreen::Action::Done) runToPicker();
            break;
        case ScreenId::Levels:
            switch (levelsHub->update(in)) {
                case mvr::LevelsHub::Action::Back: title->showMenu(); screen = ScreenId::Title; break;
                case mvr::LevelsHub::Action::ClearCheck:
                    fromHub = true;
                    clearCheck = true;
                    clearCheckFile = fs::path(levelsHub->chosenPath()).string();
                    startFromTitle(viewer.addLevelFile(levelsHub->chosenPath()));
                    break;
                case mvr::LevelsHub::Action::Play:
                    fromHub = true;
                    clearCheck = false;
                    startFromTitle(viewer.addLevelFile(levelsHub->chosenPath()));
                    break;
                case mvr::LevelsHub::Action::Edit:
                    fadeThrough([&] {
                        fromHub = true;
                        viewer.openLevel(viewer.addLevelFile(levelsHub->chosenPath()));
                        editor->open();
                        screen = ScreenId::Editor;
                    });
                    break;
                case mvr::LevelsHub::Action::NewLevel:
                    fadeThrough([&] {
                        fromHub = true;
                        viewer.newLevel(levelsHub->newLevelName());
                        editor->open();
                        screen = ScreenId::Editor;
                    });
                    break;
                default: break;
            }
            break;
        case ScreenId::StageSelect:
            switch (stageSelect.update(in)) {
                case mvr::StageSelectScreen::Action::Play:
                    startFromTitle(static_cast<size_t>(stageSelect.selected()));
                    break;
                case mvr::StageSelectScreen::Action::Back: title->showMenu(); screen = ScreenId::Title; break;
                default: break;
            }
            break;
        case ScreenId::Options:
            if (mvr::ProbeResult probe; onlineProbe.poll(probe))
                options.setOnlineStatus(probe.ok ? "OK " + std::to_string(probe.ms) + " ms" : probe.status ? "not ready" : "offline", probe.detail);
            switch (options.update(in)) {
                case mvr::OptionsScreen::Action::TestOnline: openServerScreen(); break;  // the screen has the list, the address box and the test
                case mvr::OptionsScreen::Action::Changed:
                    config = options.config;
                    saveConfig();
                    applyWindow();
                    audio.setVolumes(config.volumeBGM, config.volumeSE);
                    break;
                case mvr::OptionsScreen::Action::Profile:
                    profileNav.enter(ScreenId::Options);
                    profileScreen.open();
                    screen = ScreenId::Profile;
                    break;
                case mvr::OptionsScreen::Action::Controls:
                    controls.config = config;
                    controls.open();
                    screen = ScreenId::Controls;
                    break;
                case mvr::OptionsScreen::Action::WhatsNew:
                    changelogScreen.open(mvr::ChangelogScreen::Mode::History, MVR_VERSION, changes);
                    changelogReturn = ScreenId::Options;
                    screen = ScreenId::Changelog;
                    break;
                case mvr::OptionsScreen::Action::Tutorial:
                    if (optionsReturn == ScreenId::Title) startTutorial(nullptr);  // not from the pause menu (a stage is open)
                    break;
                case mvr::OptionsScreen::Action::Back:
                    screen = optionsReturn;
                    if (screen == ScreenId::Title) title->showMenu();
                    else pause.resume();
                    break;
                default: break;
            }
            break;
        case ScreenId::Profile:
            switch (profileScreen.update(in)) {
                case mvr::ProfileScreen::Action::Changed: saveConfig(); break;
                case mvr::ProfileScreen::Action::PaintAvatar:  // the icon grid; "Paint my own" opens the painter
                    avatarPick.open(avatarIcons, mvr::profile::current().avatar, mvr::profile::current().slots, mvr::profile::current().activeSlot);
                    screen = ScreenId::PickIcon;
                    break;
                case mvr::ProfileScreen::Action::EditName:
                    namePrompt.open(mvr::profile::current().name, false);
                    screen = ScreenId::Name;
                    break;
                case mvr::ProfileScreen::Action::Back:
                    if (profileNav.leave() == ScreenId::Title) {  // opened from the title's chip: back to the title
                        screen = ScreenId::Title;
                        title->showMenu();
                    } else {
                        options.config = config;
                        options.resume();
                        screen = ScreenId::Options;
                    }
                    break;
                default: break;
            }
            break;
        case ScreenId::Avatar: break;  // the painter takes its events from the event loop
        case ScreenId::Controls:
            switch (controls.update(in)) {
                case mvr::ControlsScreen::Action::Changed: config = controls.config; saveConfig(); break;
                case mvr::ControlsScreen::Action::Back:
                    options.config = config;
                    options.resume();
                    screen = ScreenId::Options;
                    break;
                default: break;
            }
            break;
        case ScreenId::Update:
            switch (updateScreen.update(in)) {
                case mvr::UpdateScreen::Action::OpenLink:
                    if (mvr::update::allowedUrl(updateScreen.link())) SDL_OpenURL(updateScreen.link().c_str());  // https, allow-listed hosts only
                    break;
                case mvr::UpdateScreen::Action::TurnOff:
                    config.checkUpdates = false;
                    options.config.checkUpdates = false;
                    saveConfig();
                    updateAvailable = false;
                    title->setUpdateNotice("");
                    title->showMenu();
                    screen = ScreenId::Title;
                    break;
                case mvr::UpdateScreen::Action::Back: title->showMenu(); screen = ScreenId::Title; break;
                default: break;
            }
            break;
        case ScreenId::Server:
            if (mvr::ProbeResult probe; onlineProbe.poll(probe)) {
                const std::string why = probe.ok ? std::string() : mvr::tlsProblemMessage(probe.detail);
                serverScreen.setStatus(probe.ok ? "OK: the server answered in " + std::to_string(probe.ms) + " ms." : why.empty() ? probe.detail : why);
                options.setOnlineStatus(probe.ok ? "OK " + std::to_string(probe.ms) + " ms" : probe.status ? "not ready" : "offline", probe.detail);
            }
            switch (serverScreen.update(in)) {
                case mvr::ServerScreen::Action::Use: useServer(serverScreen.chosen()); break;
                case mvr::ServerScreen::Action::Test:
                    if (onlineProbe.start(onlineCfg.onlineServer)) serverScreen.setStatus("Asking " + mvr::serverHost(onlineCfg.onlineServer) + " ...");
                    break;
                case mvr::ServerScreen::Action::Back: screen = ScreenId::Options; break;
                default: break;
            }
            break;
        case ScreenId::Credits:
            if (credits.update(in) == mvr::CreditsScreen::Action::Back) {
                title->showMenu();
                screen = ScreenId::Title;
            }
            break;
        case ScreenId::Intro:
            // StageIntro -> Play: 30-frame fade out, then a cut (FUN_004EDBE0, confirmed).
            if (intro.update(in) == mvr::StageIntroCard::Action::Done)
                transition(Fx::FadeOut, mvr::StageIntroCard::kTransitionFrames, [&] { screen = ScreenId::Play; });
            break;
        case ScreenId::Play:
            viewer.tick();
            if (run == Run::Adventure) ++advFrames;
            if (run == Run::Tutorial)  // tip boxes by Mario's column, main stage only (the pipe room has none)
                tutTip = viewer.stage() == 0 ? tutTracker.update(tutScript, static_cast<int>(viewer.playerX()) / 16) : -1;
            switch (clearCheck ? clearCheckEvent(viewer.takeEvent()) : viewer.takeEvent()) {
                case mvr::LevelViewer::Event::Died:  // GameStateDie: 20-frame fade out (confirmed)
                    transition(Fx::FadeOut, 20, [&] { viewer.continueAfterDeath(); showIntro(); });
                    break;
                case mvr::LevelViewer::Event::TimeUp:
                    result.open(mvr::ResultBanner::Kind::TimeUp);
                    screen = ScreenId::Result;
                    break;
                case mvr::LevelViewer::Event::GameOver:
                    result.open(mvr::ResultBanner::Kind::GameOver);
                    screen = ScreenId::Result;
                    break;
                case mvr::LevelViewer::Event::Cleared:
                    if(workshop.cleared()){viewer.setPlaying(false);screen=ScreenId::Title;title->showMenu();break;}
                    if (run == Run::Pack && packIndex < packs.size()) {
                        const std::string next = mvr::nextStage(packs[packIndex], runStage, viewer.clearedNext());
                        if (next.empty()) {
                            transition(Fx::FadeOut, 30, [&] {
                                const mvr::StagePackInfo& p = packs[packIndex];
                                summary.open("STAGE PACK CLEAR!", {p.name, "Score " + std::to_string(viewer.score()),
                                                                   "Coins " + std::to_string(viewer.coins()) + "   Lives " + std::to_string(viewer.lives())});
                                screen = ScreenId::Summary;
                            });
                        } else {
                            transition(Fx::FadeOut, 20, [&, next] { openRunStage(next, true); });
                        }
                    } else if (run == Run::Adventure && advSlot >= 0) {
                        // Autosave after each cleared course; the map's event reveals the paths it opens.
                        mvr::adventure::Slot& slot = saves.slot(advSlot);
                        mvr::adventure::clearCourse(slot, advPath, advCourse);
                        std::vector<std::string> opened;
                        bool castle = false;
                        if (int area = 0, node = 0; advCourse >= 0 &&
                            worldMap.findCourse(advPath.courses[static_cast<size_t>(advCourse)].stem, area, node)) {
                            const mvr::worldmap::Node& n = worldMap.areas[static_cast<size_t>(area)].nodes[static_cast<size_t>(node)];
                            // A secret exit: the goal's NextStageName is not the course after this one (ours).
                            const std::string natural = advCourse + 1 < static_cast<int>(advPath.courses.size())
                                                            ? advPath.courses[static_cast<size_t>(advCourse) + 1].stem : std::string();
                            const bool secret = n.secret && !viewer.clearedNext().empty() && viewer.clearedNext() != natural;
                            slot.map.area = area;
                            slot.map.node = n.id;
                            opened = mvr::worldmap::clearNode(worldMap, area, n.id, secret ? "Secret" : "Normal", slot.map);
                            castle = n.type == mvr::worldmap::NodeType::Castle;
                        }
                        saveAdventure(true);
                        const int next = advCourse + 1;
                        if (!worldMap.areas.empty() && next < static_cast<int>(advPath.courses.size())) {
                            transition(Fx::FadeOut, 30, [&, opened, castle] {
                                endRun();
                                openAttract();
                                openMap();
                                mapScreen.reveal(opened);
                                castlePrompt = castle;
                                fx.start(Fx::FadeIn, 30);
                            });
                        } else if (next >= static_cast<int>(advPath.courses.size())) {
                            transition(Fx::FadeOut, 30, [&] {
                                const mvr::adventure::Slot& s = saves.slot(advSlot);
                                summary.open("ADVENTURE CLEAR!", {advPath.packName + " is cleared. Well done, " + s.name + "!",
                                                                  "Score " + std::to_string(s.score) + "   Lives " + std::to_string(s.lives),
                                                                  "Time " + mvr::adventure::formatPlayTime(s.playSeconds)});
                                screen = ScreenId::Summary;
                            });
                        } else {
                            advCourse = next;
                            const std::string path = advPath.courses[static_cast<size_t>(next)].path;
                            transition(Fx::FadeOut, 20, [&, path] { openRunStage(path, true); });
                        }
                    } else if (run == Run::Tutorial) {
                        transition(Fx::FadeOut, 30, [&] {
                            tutTip = -1;
                            summary.open("TUTORIAL CLEAR!", {"You know the basics now.", "Walk, run, jump, stomp, blocks,",
                                                             "power-ups, pipes and the flag.", "Have fun!"});
                            screen = ScreenId::Summary;
                        });
                    } else if (run == Run::Challenge) {
                        challenge.cleared();
                        mvr::playSE("ClapLong");  // GameStateChallengeMode (name confirmed; when it plays: inferred)
                        transition(Fx::FadeOut, 30, [&] {
                            if (challenge.finished()) { finishChallenge("To be continued..."); return; }
                            openAttract();
                            openPlanet();
                        });
                    }
                    break;
                default: break;
            }
            break;
        case ScreenId::Result:
            if (result.update(in) == mvr::ResultBanner::Action::Done) {
                if (result.kind() == mvr::ResultBanner::Kind::TimeUp && viewer.lives() < 0) {
                    result.open(mvr::ResultBanner::Kind::GameOver);  // GameStateTimeUp -> GameOver
                } else if (result.kind() == mvr::ResultBanner::Kind::TimeUp) {
                    viewer.continueAfterDeath();  // GameStateTimeUp -> StageIntro
                    showIntro();
                } else if (run == Run::Adventure) {
                    // Game over: the slot keeps its course and score; lives back to the start, power-up gone (ours).
                    if (advSlot >= 0) {
                        mvr::adventure::Slot& s = saves.slot(advSlot);
                        s.lives = mvr::adventure::kStartLives;
                        s.big = false;
                        s.form = 0;
                        saveAdventure(false);
                    }
                    viewer.newGame();
                    runToPicker();
                } else if (run == Run::Tutorial) {
                    viewer.newGame();
                    runToPicker();
                } else if (run == Run::Pack) {
                    viewer.newGame();  // a pack's game over goes back to the pack list (inferred)
                    runToPicker();
                } else if (run == Run::Challenge) {
                    openAttract();
                    finishChallenge("Challenge over");  // GameStateChallengeSummary
                } else {
                    viewer.newGame();  // GameStateGameOver -> Title
                    toTitle(true);
                }
            }
            break;
        case ScreenId::Editor:
            if (editorZoomIn > 0) {  // the title -> editor zoom-in (ease-out)
                --editorZoomIn;
                const double t = 1.0 - static_cast<double>(editorZoomIn) / kEditorZoomFrames, e = 1.0 - (1.0 - t) * (1.0 - t);
                editor->setZoom(static_cast<int>(std::lround(kEditorZoomFrom + (editor->comfortZoom() - kEditorZoomFrom) * e)), false);
            }
            if (!config.editorTipsShown && editor->editing()) {  // the first time the editor opens: its tips (ours)
                config.editorTipsShown = true;
                saveConfig();
                editorTip = 0;
            }
            if (std::string upMsg, upCode; uploader->poll(upMsg, &upCode)) {
                if (!upCode.empty()) { SDL_SetClipboardText(upCode.c_str()); upMsg += " (code copied)"; }
                editor->showMessage(upMsg);
            }  // "Upload level online" finished
            tickEditorPad();
            if (const auto act = editor->tick(); act == mvr::Editor::Action::PlayInGame) {
                // Editor "In game": the saved level in the normal game flow (stage intro, HUD, lives).
                const size_t idx = editor->playLevelIndex();
                transition(Fx::CircleClose, 30, [&, idx] { viewer.newGame(); startLevel(idx); });
            } else if (act == mvr::Editor::Action::Exit && fromHub) {  // back to LEVELS, attract stage behind it
                fadeThrough([&] {
                    openAttract();
                    levelsHub->resume();
                    screen = ScreenId::Levels;
                });
            } else if (act == mvr::Editor::Action::Exit) {
                fadeThrough([&] {
                    viewer.setPlaying(false);
                    attractX = viewer.cameraX();  // the attract scroll carries on from where the editor was
                    viewer.setPlaceholderDrawer([](const mvr::PlacedObject&, int, int) { return true; });
                    title->showMenu();
                    screen = ScreenId::Title;
                });
            }
            break;
        case ScreenId::Pause:
            switch (pause.update(in)) {
                case mvr::PauseMenu::Action::Continue: screen = ScreenId::Play; break;
                case mvr::PauseMenu::Action::Restart:
                    confirm.open("ARE YOU SURE TO RESTART ?!?");
                    screen = ScreenId::Confirm;
                    break;
                case mvr::PauseMenu::Action::GiveUp: viewer.giveUpLife(); screen = ScreenId::Play; break;
                case mvr::PauseMenu::Action::SoundSettings: openOptions(ScreenId::Pause); break;
                case mvr::PauseMenu::Action::GoToTitle:
                    transition(Fx::FadeOut, 30, [&] {  // ours
                        toTitle(false);
                        if (fromHub) { levelsHub->resume(); screen = ScreenId::Levels; }  // a LEVELS stage goes back there
                        else if (run != Run::None) runToPicker();  // a run goes back to its list (progress lost)
                    });
                    break;
                default: break;
            }
            break;
        case ScreenId::Map:
            ++advFrames;
            if (castlePrompt && !mapScreen.revealing()) {  // SMW: a save prompt after a castle
                castlePrompt = false;
                askOverMap = true;
                askYesNo("Castle cleared! Save your game?", "Not now", "Yes, save", [&](bool yes) {
                    askOverMap = false;
                    if (yes) { saveAdventure(false); mvr::playSE(mvr::MenuSound::Confirm); }
                    screen = ScreenId::Map;
                });
                break;
            }
            switch (mapScreen.update(in)) {
                case mvr::WorldMapScreen::Action::Play: {
                    const int i = advPath.indexOf(mapScreen.course());
                    if (i >= 0) playCourse(i);
                    break;
                }
                case mvr::WorldMapScreen::Action::Warp:
                    saveAdventure(false);
                    fadeThrough([&] { openMap(); });
                    break;
                case mvr::WorldMapScreen::Action::ToadHouse: {  // ours: a free 1UP, once
                    mvr::adventure::Slot& s = saves.slot(advSlot);
                    s.lives = std::min(99, s.lives + 1);
                    mvr::worldmap::clearNode(worldMap, s.map.area, s.map.node, "Normal", s.map);
                    saveAdventure(false);
                    mapScreen.setHud({"MARIO", s.lives, s.coins, s.score});
                    mvr::playSE("1UP");
                    break;
                }
                case mvr::WorldMapScreen::Action::Save:
                    saveAdventure(false);
                    mvr::playSE(mvr::MenuSound::Confirm);
                    break;
                case mvr::WorldMapScreen::Action::Quit:
                    saveAdventure(false);
                    openSlots();
                    break;
                default: break;
            }
            break;
        case ScreenId::Adventure:
            switch (slotScreen.update(in)) {
                case mvr::AdventureSlotScreen::Action::Back: title->showMenu(); screen = ScreenId::Title; break;
                case mvr::AdventureSlotScreen::Action::Continue:
                    advSlot = slotScreen.slot();
                    advFrames = 0;
                    fadeThrough([&] { openMap(); });
                    break;
                case mvr::AdventureSlotScreen::Action::NewGame:
                    advSlot = slotScreen.slot();
                    saves.slot(advSlot) = mvr::adventure::newSlot(mvr::profile::current(), advPath);
                    advFrames = 0;
                    saveAdventure(false);
                    fadeThrough([&] { openMap(); });
                    break;
                case mvr::AdventureSlotScreen::Action::Worlds:
                    advSlot = slotScreen.slot();
                    worldScreen.open(saves.slot(advSlot), advPath);
                    screen = ScreenId::Worlds;
                    break;
                case mvr::AdventureSlotScreen::Action::Delete: {
                    const int i = slotScreen.slot();
                    askYesNo("Delete save " + std::to_string(i + 1) + " (" + saves.slot(i).name + ")? It can't be undone.",
                             "No, keep it", "Yes, delete it", [&, i](bool yes) {
                                 if (yes && !saves.erase(i)) SDL_Log("Could not save %s", saves.file().c_str());
                                 slotScreen.open(saves, advPath, i);
                                 screen = ScreenId::Adventure;
                             });
                    break;
                }
                default: break;
            }
            break;
        case ScreenId::Worlds:
            switch (worldScreen.update(in)) {
                case mvr::WorldSelectScreen::Action::Back: slotScreen.open(saves, advPath, advSlot); screen = ScreenId::Adventure; break;
                case mvr::WorldSelectScreen::Action::Play: {
                    // Onto the map at the chosen world's island (its start); without a map, play its course.
                    int area = 0, node = 0;
                    const int c = worldScreen.course();
                    if (advSlot >= 0 && c >= 0 && c < static_cast<int>(advPath.courses.size()) &&
                        worldMap.findCourse(advPath.courses[static_cast<size_t>(c)].stem, area, node)) {
                        mvr::adventure::Slot& s = saves.slot(advSlot);
                        s.map.area = area;
                        s.map.node = worldMap.areas[static_cast<size_t>(area)].nodes[static_cast<size_t>(node)].id;
                        fadeThrough([&] { openMap(); });
                    } else {
                        playCourse(c);
                    }
                    break;
                }
                default: break;
            }
            break;
        case ScreenId::Changelog:
            if (changelogScreen.update(in) == mvr::ChangelogScreen::Action::Done) {
                if (changelogReturn == ScreenId::Options) { options.resume(); screen = ScreenId::Options; }
                else if (changelogScreen.mode() == mvr::ChangelogScreen::Mode::Welcome) {  // first launch: name, then icon
                    firstRunSetup = true;
                    namePrompt.open(mvr::profile::current().name, true);
                    screen = ScreenId::Name;
                } else screen = ScreenId::Title;
            }
            break;
        case ScreenId::Name:
            if (const auto a = namePrompt.update(in); a != mvr::NamePromptScreen::Action::None) {
                if (a == mvr::NamePromptScreen::Action::Done && !namePrompt.name().empty()) {
                    mvr::profile::Profile p = mvr::profile::current();
                    p.name = mvr::profile::cleanName(namePrompt.name());
                    mvr::profile::setCurrent(p);
                    saveConfig();
                }
                if (firstRunSetup) {
                    avatarPick.open(avatarIcons, mvr::profile::current().avatar, mvr::profile::current().slots, mvr::profile::current().activeSlot);
                    screen = ScreenId::PickIcon;
                } else {
                    profileScreen.open();
                    screen = ScreenId::Profile;
                }
            }
            break;
        case ScreenId::PickIcon:
            switch (const auto act = avatarPick.update(in); act) {
                case mvr::AvatarPickScreen::Action::Pick: {
                    mvr::profile::Profile p = mvr::profile::current();
                    p.avatar = avatarPick.picked();
                    p.activeSlot = -1;  // a built-in icon, not one of the slots
                    mvr::profile::setCurrent(p);
                    saveConfig();
                    if (firstRunSetup) { firstRunSetup = false; screen = ScreenId::Title; }
                    else { profileScreen.open(); screen = ScreenId::Profile; }
                    break;
                }
                case mvr::AvatarPickScreen::Action::PickSlot: {  // C1b: a saved avatar becomes the current one
                    mvr::profile::Profile p = mvr::profile::current();
                    mvr::profile::useSlot(p, avatarPick.slot());
                    mvr::profile::setCurrent(p);
                    saveConfig();
                    if (firstRunSetup) { firstRunSetup = false; screen = ScreenId::Title; }
                    else { profileScreen.open(); screen = ScreenId::Profile; }
                    break;
                }
                case mvr::AvatarPickScreen::Action::Paint: firstRunSetup = false; openPaint(-1); break;
                case mvr::AvatarPickScreen::Action::EditSlot: openPaint(avatarPick.slot()); break;
                case mvr::AvatarPickScreen::Action::DuplicateSlot:
                case mvr::AvatarPickScreen::Action::DeleteSlot: {
                    mvr::profile::Profile p = mvr::profile::current();
                    if (avatarPick.slot() >= 0) {
                        if (act == mvr::AvatarPickScreen::Action::DuplicateSlot) mvr::profile::duplicateSlot(p, avatarPick.slot());
                        else mvr::profile::deleteSlot(p, avatarPick.slot());
                    }
                    mvr::profile::setCurrent(p);
                    saveConfig();
                    avatarPick.setSlots(mvr::profile::current().slots, mvr::profile::current().activeSlot);
                    break;
                }
                case mvr::AvatarPickScreen::Action::Back:
                    if (firstRunSetup) { firstRunSetup = false; screen = ScreenId::Title; }
                    else { profileScreen.open(); screen = ScreenId::Profile; }
                    break;
                default: break;
            }
            break;
        case ScreenId::Ask:
            if (const auto a = ask.update(in); a != mvr::ConfirmDialog::Action::None) {
                auto then = std::move(askThen);
                askThen = nullptr;
                if (then) then(a == mvr::ConfirmDialog::Action::Yes);
            }
            break;
        case ScreenId::Confirm:
            switch (confirm.update(in)) {
                case mvr::ConfirmDialog::Action::Yes:
                    transition(Fx::FadeOut, 20, [&] { startLevel(viewer.currentLevel()); });  // stage intro fades in
                    break;
                case mvr::ConfirmDialog::Action::No: pause.resume(); screen = ScreenId::Pause; break;
                default: break;
            }
            break;
    }
    // Menu sound cues: the screen updated this frame says which (MenuTok / MenuTak / ...).
    const mvr::MenuScreenBase* menu = nullptr;
    switch (ticked) {
        case ScreenId::Title: menu = title.get(); break;
        case ScreenId::StageSelect: menu = &stageSelect; break;
        case ScreenId::Levels: menu = levelsHub.get(); break;
        case ScreenId::Options: menu = &options; break;
        case ScreenId::Controls: menu = &controls; break;
        case ScreenId::Profile: menu = &profileScreen; break;
        case ScreenId::Credits: menu = &credits; break;
        case ScreenId::Server: menu = &serverScreen; break;
        case ScreenId::Update: menu = &updateScreen; break;
        case ScreenId::Intro: menu = &intro; break;
        case ScreenId::Pause: menu = &pause; break;
        case ScreenId::Confirm: menu = &confirm; break;
        case ScreenId::Result: menu = &result; break;
        case ScreenId::StagePack: menu = &packScreen; break;
        case ScreenId::Challenge: menu = &challengeScreen; break;
        case ScreenId::Planet: menu = &planetScreen; break;
        case ScreenId::Summary: menu = &summary; break;
        case ScreenId::Adventure: menu = &slotScreen; break;
        case ScreenId::Worlds: menu = &worldScreen; break;
        case ScreenId::Changelog: menu = &changelogScreen; break;
        case ScreenId::Ask: menu = &ask; break;
        case ScreenId::Map: menu = &mapScreen; break;
        case ScreenId::PickIcon: menu = &avatarPick; break;
        case ScreenId::Name: menu = &namePrompt; break;
        default: break;
    }
    if (menu && !menu->sound().empty()) mvr::playSE(menu->sound());
    // Menu music (the play state picks its own in LevelViewer::updateMusic). Names confirmed from the v7.8
    // states: GameStateTitle "Title", GameStateWorldStage "StageList", GameStateCredits "CreditsMenu",
    // GameStateGameOver "GameOver". The stage intro card is silent (inferred).
    const bool inOptions = screen == ScreenId::Options || screen == ScreenId::Controls || screen == ScreenId::Profile || screen == ScreenId::Avatar ||
                           (screen == ScreenId::Changelog && changelogReturn == ScreenId::Options);
    if (screen == ScreenId::Title || screen == ScreenId::Update || (screen == ScreenId::Ask && !askOverMap) || (screen == ScreenId::Changelog && changelogReturn == ScreenId::Title) ||
        (inOptions && optionsReturn == ScreenId::Title))
        audio.playBGM(mvr::TitleScreen::kBgm);
    else if (screen == ScreenId::StageSelect || screen == ScreenId::Levels || screen == ScreenId::StagePack || screen == ScreenId::Adventure ||
             screen == ScreenId::Worlds || screen == ScreenId::Map || (screen == ScreenId::Ask && askOverMap))
        audio.playBGM(mvr::LevelsHub::kBgm);
    else if (screen == ScreenId::Challenge) audio.playBGM("Challenge");  // GameStateChallengeMode menu BGM (confirmed)
    else if (screen == ScreenId::Planet) audio.playBGM(mvr::challengeBgm(challenge.difficulty()));  // confirmed names
    else if (screen == ScreenId::Credits) audio.playBGM("CreditsMenu");
    else if (screen == ScreenId::Intro) audio.stopBGM();
    else if (screen == ScreenId::Result && result.kind() == mvr::ResultBanner::Kind::GameOver) audio.playBGM("GameOver", false);
    else if (screen == ScreenId::Editor && !viewer.playing()) audio.stopBGM();  // music only while play-testing
    // Pause holds the stage music where it is (FMOD Channel::setPaused, confirmed).
    audio.pauseBGM(screen == ScreenId::Pause || screen == ScreenId::Confirm || (inOptions && optionsReturn == ScreenId::Pause));
}

// A frame: the world at 416x240 (scaled up whole-number sharp), then HUD / menus / editor on the UI canvas
// (engine/platform/Screen.h). Menus are laid out for 416x240 and drawn in the centred menu area; dims cover
// the whole canvas.
void AppContext::render(double alpha) {
    SDL_Renderer* r = window.renderer();
    {  // the UI motion clock (engine/ui/Anim.h): once per drawn frame, frame-rate independent
        static uint64_t lastCount = SDL_GetPerformanceCounter();
        const uint64_t count = SDL_GetPerformanceCounter();
        mvr::anim::tick(static_cast<float>(static_cast<double>(count - lastCount) / SDL_GetPerformanceFrequency()));
        lastCount = count;
    }
#ifdef __3DS__
    mvr::n3ds::mark(0);
#endif
    if ((screen == ScreenId::Levels || (screen == ScreenId::Editor && editor->picking())) && thumbs->busy()) {  // one level picture per frame, before the world pass
        if (!thumbViewer) thumbViewer = std::make_unique<mvr::LevelViewer>(r, args.dataDirs);
        thumbs->work(*thumbViewer, 1);
    }
    window.beginWorld();
    switch (screen) {
        case ScreenId::Intro: case ScreenId::Result: break;  // black
        case ScreenId::Editor: editor->renderWorld(alpha); break;
        default: viewer.render(alpha); break;
    }
    if (screen == ScreenId::Title || screen == ScreenId::StageSelect || screen == ScreenId::Levels ||
        screen == ScreenId::Credits || screen == ScreenId::Options || screen == ScreenId::Controls || screen == ScreenId::Profile || screen == ScreenId::Avatar ||
        screen == ScreenId::StagePack || screen == ScreenId::Challenge || screen == ScreenId::Planet || screen == ScreenId::Adventure ||
        screen == ScreenId::Worlds || screen == ScreenId::Changelog || screen == ScreenId::Ask)
        attractFx.draw(r, mvr::screenLayout().worldW, mvr::screenLayout().worldH);  // attract loop fade (world only)
    window.endWorld();
#ifdef __3DS__
    mvr::n3ds::mark(1);
#endif

    window.beginUi();
    const int uw = mvr::screenLayout().uiW, uh = mvr::screenLayout().uiH;
    if (screen == ScreenId::StageSelect || screen == ScreenId::Credits || screen == ScreenId::Controls || screen == ScreenId::Confirm || screen == ScreenId::Ask ||
        screen == ScreenId::Server || screen == ScreenId::Update || screen == ScreenId::Changelog)
        mvr::kit::setStyle(viewer.styleName(), 0, config.uiAccent);  // D13 kit screens: the accent follows the stage behind
    switch (screen) {
        case ScreenId::Title:
            if (avatarFaceOf != config.character) {  // the default face follows Options > Character
                avatarFaceOf = config.character;
                avatarFace = mvr::profile::characterFace(avatarDirs, config.character);
                profileScreen.setFallbackAvatar(avatarFace);
                slotScreen.setFallbackAvatar(avatarFace);
            }
            title->setProfile(mvr::profile::current().name, mvr::profile::shownAvatar(mvr::profile::current().avatar, avatarFace),
                              mvr::profile::current().flag, mvr::profile::current().avatarBg);
            mvr::kit::setStyle(viewer.styleName(), 0, config.uiAccent);  // the accent follows the stage behind
            title->draw(r, skin);  // D2: the kit home screen over the whole UI canvas (top bar, tiles, footer)
            break;
        case ScreenId::StageSelect: stageSelect.draw(r, skin); break;  // D13: the kit windows draw their own scrim
        case ScreenId::Levels:
            levelsHub->drawBackground(r, skin, uw, uh);
            menuArea([&] { levelsHub->draw(r, skin); });
            break;
        case ScreenId::Credits: credits.draw(r, skin); break;
        case ScreenId::Server: serverScreen.draw(r, skin); break;
        case ScreenId::Update: updateScreen.draw(r, skin); break;
        case ScreenId::Options:  // the kit window over the live game (D1); it draws its own 35% scrim
            mvr::kit::setStyle(viewer.styleName(), 0, config.uiAccent);
            if (mvr::Window::hasBottomScreen()) {  // New 3DS (D17): the real game + HUD + the row's card up here
                viewer.renderHudPreview(uw);
                options.drawTopInfo(r, skin);
            } else {
                options.draw(r, skin);
            }
            break;
        case ScreenId::Controls:
            controls.draw(r, skin);
            break;
        case ScreenId::Profile:
            skin.dim(r, uw, uh);
            menuArea([&] { profileScreen.draw(r, skin); });
            break;
        case ScreenId::Avatar:
            skin.dim(r, uw, uh);
            menuArea([&] { avatarPaint.draw(r, skin); });
            break;
        case ScreenId::Intro: menuArea([&] { intro.draw(r, skin); }); break;
        case ScreenId::Play:
            if (!mvr::Window::hasBottomScreen()) viewer.renderHud();  // 3DS: on the bottom screen
            if (run == Run::Tutorial && tutTip >= 0 && tutTip < static_cast<int>(tutScript.tips.size())) {
                const mvr::tutorial::Tip& tip = tutScript.tips[static_cast<size_t>(tutTip)];
                const std::string text = mvr::tutorial::fillKeys(tip.text, [&](const std::string& a) {
                    for (int i = 0; i < mvr::GameConfig::kActionCount; ++i)
                        if (a == mvr::GameConfig::actionName(i)) return std::string(SDL_GetKeyName(config.keys[static_cast<size_t>(i)]));
                    return std::string();
                });
                menuArea([&] { mvr::drawTipBox(r, skin, tip.title, text, "Tutorial " + std::to_string(tutTip + 1) + "/" + std::to_string(tutScript.tips.size()), 34); });
            }
            break;
        case ScreenId::Editor:
            editor->renderUi();
            if (editorTip >= 0 && editorTip < static_cast<int>(mvr::tutorial::editorTips().size())) {  // first-time tips (ours)
                const auto& tip = mvr::tutorial::editorTips()[static_cast<size_t>(editorTip)];
                menuArea([&] {
                    mvr::drawTipBox(r, skin, tip.title, tip.text, "Tip " + std::to_string(editorTip + 1) + "/" +
                                    std::to_string(mvr::tutorial::editorTips().size()) + "   any key: next   Esc: skip", 70);
                });
            }
            if (mvr::PadPrompts::active && editor->editing()) {  // pad cursor: a small white cross, dark outline
                const int cx = static_cast<int>(padCursorX), cy = static_cast<int>(padCursorY);
                SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
                SDL_Rect o1{cx - 4, cy - 1, 9, 3}, o2{cx - 1, cy - 4, 3, 9};
                SDL_RenderFillRect(r, &o1);
                SDL_RenderFillRect(r, &o2);
                SDL_SetRenderDrawColor(r, 255, 255, 255, 255);
                SDL_RenderDrawLine(r, cx - 3, cy, cx + 3, cy);
                SDL_RenderDrawLine(r, cx, cy - 3, cx, cy + 3);
            }
            break;
        case ScreenId::Pause: if (!mvr::Window::hasBottomScreen()) viewer.renderHud(); menuArea([&] { pause.draw(r, skin); }); break;
        case ScreenId::Confirm:
            if (!mvr::Window::hasBottomScreen()) viewer.renderHud();
            menuArea([&] { pause.draw(r, skin); });
            confirm.draw(r, skin);
            break;
        case ScreenId::Result: menuArea([&] { result.draw(r, skin, hud); }); break;
        case ScreenId::StagePack: mvr::kit::setStyle(viewer.styleName(), 0, config.uiAccent); packScreen.draw(r, skin); break;  // D13: kit screen
        case ScreenId::Challenge: mvr::kit::setStyle(viewer.styleName(), 0, config.uiAccent); challengeScreen.draw(r, skin); break;  // D13: kit screen
        case ScreenId::Planet: mvr::kit::setStyle(viewer.styleName(), 0, config.uiAccent); planetScreen.draw(r, skin); break;  // D13: kit screen
        case ScreenId::Summary: mvr::kit::setStyle(viewer.styleName(), 0, config.uiAccent); summary.draw(r, skin); break;  // D13: kit screen
        case ScreenId::Adventure: skin.dim(r, uw, uh); menuArea([&] { slotScreen.draw(r, skin); }); break;
        case ScreenId::Worlds: skin.dim(r, uw, uh); menuArea([&] { worldScreen.draw(r, skin); }); break;
        case ScreenId::Changelog: changelogScreen.draw(r, skin); break;
        case ScreenId::Ask:
            if (askOverMap) {
                mapScreen.drawSea(r, uw, uh, mvr::screenLayout().menuX, mvr::screenLayout().menuY);
                menuArea([&] { mapScreen.draw(r, skin); });
            }
            ask.draw(r, skin);
            break;
        case ScreenId::PickIcon: skin.dim(r, uw, uh); menuArea([&] { avatarPick.draw(r, skin); }); break;
        case ScreenId::Name: skin.dim(r, uw, uh); menuArea([&] { namePrompt.draw(r, skin); }); break;
        case ScreenId::Map:
            mapScreen.drawSea(r, uw, uh, mvr::screenLayout().menuX, mvr::screenLayout().menuY);  // the sea on wide screens
            menuArea([&] { mapScreen.draw(r, skin); });
            break;
    }
    fx.draw(r, uw, uh);  // transitions cover the whole canvas, menus included
    if(workshop.active()){mvr::kit::setStyle(viewer.styleName(),0,config.uiAccent);workshop.draw(r,skin);}  // D13: kit screen
    if (kitDemo.active()) kitDemo.draw(r, skin);
    if (statsScreen.active()) {
        mvr::kit::setStyle(args.profileStyle.empty() ? viewer.styleName() : args.profileStyle, 0, config.uiAccent);
        if (mvr::Window::hasBottomScreen()) statsScreen.drawTop(r, skin);  // 3DS: the bottom screen is drawn below
        else statsScreen.draw(r, skin);
    }
    if (screen != ScreenId::Play && mvr::stats::takeDirty()) saveConfig();  // the counters are saved between stages (D3)
    window.endUi();
#ifdef __3DS__
    mvr::n3ds::mark(2);
#endif
    if (screen != ScreenId::Editor && !mvr::Window::hasBottomScreen()) {  // touch overlay, on the window's pixels (endUi reset the scale)
        int ow = 0, oh = 0;
        SDL_GetRendererOutputSize(r, &ow, &oh);
#ifdef __ANDROID__
        constexpr bool android = true;
#else
        constexpr bool android = false;
#endif
        if (mvr::touchOverlayVisible(android, config.touchControls, touch.hasTouched(), touch.lastTouchMs(), SDL_GetTicks()))
            mvr::drawTouchOverlay(r, touch, ow, oh, [&](int cx, int cy, const char* text) {
                skin.text(r, text, cx - static_cast<int>(std::string_view(text).size()) * 4, cy - 4);
            });
    }
#ifdef __3DS__
    {  // 3DS bottom screen (ours): the HUD (the console has real buttons); in the editor a touch copy of the top screen at 80%
        const bool inPlay = screen == ScreenId::Play || screen == ScreenId::Pause || screen == ScreenId::Confirm;
        mvr::n3ds::frameTick(inPlay ? viewer.currentFile() + " " + viewer.styleName() + "/" + viewer.themeName() : std::string());
        SDL_N3DS_SetStereo(config.stereo3d, config.stereoDepth / 5.0f);  // Options > 3D effect / 3D depth
        window.beginBottom();
        SDL_SetRenderDrawColor(r, 20, 24, 48, 255);
        SDL_RenderClear(r);
        mvr::ScreenLayout& lay = mvr::screenLayout();
        const mvr::ScreenLayout saved = lay;
        if (screen == ScreenId::Editor) {
            const float k = mvr::n3ds::kMirrorScale;
            SDL_RenderSetScale(r, k, k);
            SDL_Rect top{0, 0, 400, 240};
            SDL_RenderSetViewport(r, &top);
            SDL_Rect dst{lay.worldX, lay.worldY, lay.screenW, lay.screenH};
            SDL_RenderCopy(r, window.worldTarget(), nullptr, &dst);
            editor->renderUi();
            SDL_RenderSetViewport(r, nullptr);
            SDL_RenderSetScale(r, 1, 1);
            skin.text(r, "STYLUS = MOUSE  (TOUCH THE PICTURE)", 8, mvr::n3ds::kMirrorH + 8);
        } else if (screen == ScreenId::Options) {  // D17: the Options panel on the touch screen
            options.setBottomScreen(320, 240);
            options.draw(r, skin);
        } else if (statsScreen.active()) {  // D3 / D17: the tappable card grid and Back
            lay.uiW = 320, lay.uiH = 240, lay.uiScale = 1;
            statsScreen.drawBottom(r, skin);
            lay = saved;
        } else if (inPlay) {
            lay.uiW = 320, lay.uiH = 220, lay.uiScale = 1;
            viewer.renderHud();
            lay = saved;
        } else {
            skin.text(r, "MULTIVERSE REVIVAL", 160 - 18 * 4, 108);
        }
        skin.text(r, mvr::n3ds::statsLine(), 2, 226);
        window.endBottom();
        SDL_RenderFlush(r);
        mvr::n3ds::mark(3);
    }
#endif
    window.present();
}

}  // namespace mvr
