#include "game/lan/Platform.h"
#if MVR_LAN
#include "game/lan/Coop.h"
#include "game/states/GameConfig.h"
#include "game/profile/Stats.h"
#include "game/states/LevelViewer.h"
#include "game/player/Character.h"
#include "game/levels/LevelCode.h"
#include "game/levels/LevelLibrary.h"
#include "game/levels/PlayModes.h"
#include "engine/assets/LevelWriter.h"
#include "engine/assets/Codec.h"
#include "engine/platform/GamePad.h"
#include "engine/platform/Screen.h"
#include "engine/ui/Kit.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>

namespace mvr::lan {
namespace {
using namespace kit;
constexpr Argb white = 0xfff6f9ff, muted = 0xffb5c7df, gold = 0xffffd659, blue = 0xff72dcff;
constexpr Argb team[] = {gold, blue, 0xff7df5b4, 0xffff9abd};
std::string raceTime(uint64_t ms) {
    char clock[32];
    std::snprintf(clock, sizeof clock, "%02u:%02u.%03u", unsigned(ms/60000), unsigned(ms/1000%60), unsigned(ms%1000));
    return clock;
}
void line(SDL_Renderer* r, const std::string& s, float x, float top, float w, float size,
          Argb ink, Weight weight = Weight::Regular) {
    text(r, fit(s, size, std::max(w, 1.f), weight), x, top, size, ink, Align::Left, weight);
}
}

void Coop::resetDisplay() {
    if (image) SDL_DestroyTexture(image);
    image = nullptr;
    imageW = imageH = 0;
}
void Coop::shutdown() {
    audio.stop();
    resetDisplay();
    net.close();
}
void Coop::notify(std::string value) {
    notice = std::move(value);
    hintUntil = SDL_GetTicks64() + 3500;
}
void Coop::open(std::string name, bool canJoin, std::string characterName) {
    if (active()) return;
    challengeMenu = false;
    wasPlaying = net.connected();
    localName = std::move(name);
    choice = character::normalize(characterName);
    editingAddress = false;
    canBrowse = canJoin;
    menu = true;
    selected = first = 0;
    hits = {};
    notice.clear();
    if (!hosting() && canBrowse && !net.browse()) notify(net.status());
}
void Coop::openChallenge(std::string name, std::string character, int diff, bool single) {
    open(std::move(name), true, std::move(character));
    challengeMenu = true;
    difficulty = diff;
    oneLife = single;
    myLevels = false;
    if (hosting()) notify("Stop hosting the other room first.");
}
void Coop::show(Panel page) {
    panel = page;
    selected = first = 0;
    hits = {};
    notice.clear();
}
// Keep two --pad-script walks in sync even when the two renderers run at different speeds.
const char* Coop::scriptScreen() const {
    if (net.challenge() && net.playing()) {
        const auto& game = net.series();
        if (panel == Panel::Pause) return "LanPause";
        if (game.results) return game.players[game.me].ready ? "ChallengeVoted" : "ChallengeResults";
        if (game.start && !game.running(SDL_GetTicks64())) return "ChallengeCountdown";
        if (panel == Panel::Finish) return "ChallengeFinished";
        if (panel == Panel::Grid) return game.count() == 4 ? "ChallengeFour" : game.count() == 3 ? "ChallengeThree" :
                                        game.count() == 2 ? "ChallengeTwo" : "ChallengeLobby";
        if (preparedRound == net.round()) return "ChallengePlay";
    }
    if (royale() && panel == Panel::Grid) {
        if (!net.playing()) return "RaceWaiting";
        if (net.race().start) return "RaceCountdown";
        return net.race().ready & (hosting() ? 1 : 2) ? "RaceReady" : "RaceGrid";
    }
    if (royale() && panel == Panel::Results && !net.votes()) {
        if (net.race().winner == 3) return "RaceDraw";
        return net.race().winner == (hosting() ? 1 : 2) ? "RaceWin" : "RaceLoss";
    }
    if (royale() && net.playing() && panel == Panel::None && !menu && preparedRound == net.round()) {
        const auto lives = net.race().remaining[hosting() ? 0 : 1];
        return lives == 3 ? "RacePlay" : lives == 2 ? "RaceTwo" : "RaceLast";
    }
    if (panel == Panel::Pause) return net.finished() ? "LanPausedRunner" : "LanPause";
    if (panel == Panel::Finish) return "LanFinish";
    if (panel == Panel::Results) return net.votes() ? "LanVoted" : "LanResults";
    if (spectating) return "LanSpectate";
    if (menu && hosting() && net.connected()) return "LanGuest";
    if (menu) return net.rooms().empty() ? "LanMenu" : "LanRooms";
    if (net.playing() && (hosting() || guestReady)) return net.finished() ? "LanRunner" : "LanPlay";
    if (net.connected()) return "LanLobby";
    return "";
}
void Coop::pause() {
    show(Panel::Pause);
}
void Coop::leaveGame() {
    if (net.challenge()) {
        net.close();
        course = {};
        preparedRound = 0;
        menu = guestReturn = canBrowse = true;
        challengeMenu = buildCourse = guestReady = wasJoined = wasPlaying = published = false;
        saveCopy = leave = false;
        show(Panel::None);
        net.browse();
        notify("Left the challenge");
        return;
    }
    const bool results = panel == Panel::Results && !net.royale();
    show(Panel::None);
    spectating = false;
    seenFinish = 0;
    audio.stop();
    if (hosting()) {
        net.close();
        published = false;
        // At results, release the game's pending clear instead of forfeiting it.
        leave = !results;
        notify("LAN game closed");
    } else {
        net.kick();
        guestReturn = guestReady;
        guestReady = false;
        resetDisplay();
        menu = true;
        wasJoined = false;
        notify("Left the game");
    }
}
void Coop::back() {
    if (editingAddress) { editingAddress = false; return; }
    if (net.challenge() && panel != Panel::Pause) {
        if (waiting()) leaveGame();
        else selected = 1;
        return;
    }
    if (panel == Panel::Grid) {
        if (!net.connected()) leaveGame();
        else if (!net.race().start) selected = 1;
        return;
    }
    if (panel == Panel::Results) return; // require an explicit Replay or Leave
    if (panel == Panel::Pause || panel == Panel::Finish) { select(0); return; }
    if (spectating) { show(Panel::Finish); return; }
    if (net.joining()) {
        if (net.connected() && guestReady) pause();
        else leaveGame();
        return;
    }
    notice.clear();
    menu = false;
    if (!hosting()) net.close();
}
void Coop::select(int index) {
    if (net.challenge() && panel != Panel::None && panel != Panel::Pause) {
        if (index == 1) leaveGame();
        else if (index == 0 && panel != Panel::Finish) net.challengeReady();
        return;
    }
    if (panel == Panel::Grid) {
        if (net.race().start) return;
        if (index == 1 || (!net.connected() && index == 0)) leaveGame();
        else if (index == 0) net.readyToRace();
        return;
    }
    if (panel != Panel::None) {
        if (index == 1) leaveGame();
        else if (index == 0) {
            if (panel == Panel::Results) net.replay();
            else {
                spectating = panel == Panel::Finish;
                show(Panel::None);
            }
        }
        return;
    }
    if (net.joining() || spectating) return;
    if ((index == -5 || index == -6) && !hosting()) {
        if (challengeMenu) myLevels = index == -6;
        else hostRoyale = index == -6;
        selected = first = 0;
        return;
    }
    if (index == -2) { cycleCharacter(1); return; }
    if (index == -3) { findByAddress(); return; }
    if (index == -4) { net.browse(); notify("Refreshing nearby rooms..."); return; }
    if (index == -1) { back(); return; }
    if (index == 0) {
        if (hosting()) {
            net.close();
            published = false;
            if (canBrowse) net.browse();
            notify("Hosting stopped");
        } else if (challengeMenu) {
            buildCourse = true;
        } else {
            if (!net.host(localName, hostRoyale)) { notify(net.status()); return; }
            published = false;
            notify(canBrowse ? "Room open. Choose a level to play." : "Room open. Guests can join now.");
            menu = false;
        }
    } else if (hosting()) {
        if (net.connected()) net.kick();
    } else if (canBrowse && index <= int(net.rooms().size())) {
        Room room = net.rooms()[index - 1];
        if (room.full) { notify(room.racing ? "Race already underway" : "Room full"); return; }
        if (net.join(room, localName)) {
            menu = false;
            wasJoined = true;
            resetDisplay();
            notice.clear();
        } else notify("Cannot join this game");
    }
}
void Coop::navigate(int delta) {
    int last = panel != Panel::None ? 1 : hosting() ? int(net.connected()) : int(net.rooms().size());
    selected = std::clamp(selected + delta, 0, last);
    first = std::clamp(first, std::max(0, selected - 3), std::max(0, selected - 1));
}
void Coop::findByAddress() {
    if (!menu || !canBrowse || hosting()) return;
    if (!editingAddress) {
        editingAddress = true;
        address.clear();
        notice.clear();
    } else if (net.findAddress(address)) {
        editingAddress = false;
        notify("Looking for " + address);
    } else notify("Enter an IPv4 address on your own network.");
}

void Coop::cycleCharacter(int delta) {
    int i = 0;
    while (i < character::kCount && choice != character::kNames[i]) ++i;
    choice = character::kNames[(i + delta + character::kCount) % character::kCount];
    characterChanged = true;
}

void Coop::pad(int, bool down, int b) {
    using namespace mvr::PadButton;
    if (!down) return;
    if (b == B || b == Back || b == Start) { back(); return; }
    if (!menu && panel == Panel::None) return;
    if (editingAddress) { if (b == A) findByAddress(); return; }
    if (menu && !hosting() && b == X) { select((challengeMenu ? myLevels : hostRoyale) ? -5 : -6); return; }
    if (menu && !hosting() && !selected && (b == DpadLeft || b == DpadRight)) {
        select(b == DpadLeft ? -5 : -6);
        return;
    }
    if (menu && b == Y) { cycleCharacter(1); return; }
    if (b == DpadUp || b == DpadLeft) navigate(-1);
    if (b == DpadDown || b == DpadRight) navigate(1);
    if (b == A) select(selected);
}

void Coop::event(const SDL_Event& e, const GameConfig&) {
    if (e.type == SDL_KEYDOWN) {
        SDL_Keycode k = e.key.keysym.sym;
        if (!e.key.repeat && (k == SDLK_ESCAPE || k == SDLK_F9)) { back(); return; }
        if (net.joining() && k == SDLK_F6 && !e.key.repeat) { saveCopy = true; return; }
        if (editingAddress) {
            if (k == SDLK_BACKSPACE && !address.empty()) address.pop_back();
            else if ((k == SDLK_RETURN || k == SDLK_KP_ENTER) && !e.key.repeat) findByAddress();
            else if (address.size() < 15 && !e.key.repeat) {
                if (k >= SDLK_0 && k <= SDLK_9) address += char(k);
                else if (k >= SDLK_KP_1 && k <= SDLK_KP_9) address += char('1' + k - SDLK_KP_1);
                else if (k == SDLK_KP_0) address += '0';
                else if (k == SDLK_PERIOD || k == SDLK_KP_PERIOD) address += '.';
            }
            return;
        }
        if (menu && !hosting() && !e.key.repeat) {
            if (k == SDLK_m) { select((challengeMenu ? myLevels : hostRoyale) ? -5 : -6); return; }
            if (!selected && (k == SDLK_LEFT || k == SDLK_RIGHT)) {
                select(k == SDLK_LEFT ? -5 : -6);
                return;
            }
        }
        if (menu && k == SDLK_i && !e.key.repeat) { findByAddress(); return; }
        if (menu && !hosting() && canBrowse && k == SDLK_r && !e.key.repeat) { select(-4); return; }
        if (menu && k == SDLK_c && !e.key.repeat) { cycleCharacter(1); return; }
        if (menu || panel != Panel::None) {
            if (k == SDLK_UP || k == SDLK_LEFT) navigate(-1);
            if (k == SDLK_DOWN || k == SDLK_RIGHT) navigate(1);
            if (!e.key.repeat && (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE)) select(selected);
        }
    }
    if (!menu && panel == Panel::None && !waiting()) return;
    if (e.type == SDL_MOUSEWHEEL) navigate(e.wheel.y > 0 ? -1 : 1);
    if (e.type != SDL_MOUSEBUTTONDOWN && e.type != SDL_MOUSEMOTION) return;
    bool click = e.type == SDL_MOUSEBUTTONDOWN;
    if (click && e.button.button != SDL_BUTTON_LEFT) return;
    SDL_FPoint point{(click ? e.button.x : e.motion.x) / scale, (click ? e.button.y : e.motion.y) / scale};
    for (int i = 0; i < int(hits.size()); ++i) {
        if (!SDL_PointInFRect(&point, &hits[i])) continue;
        int index = i >= 4 ? 3 - i : i == 0 ? 0 : i + first;
        if (editingAddress && index != -3 && index != -1) break;
        if (index >= 0) selected = index;
        if (click) { if (waiting()) back(); else select(index); }
        break;
    }
}

void Coop::failedLoad() {
    leaveGame();
    notify("Could not open this level. Check your graphics pack.");
}

bool Coop::makeCourse(LevelViewer& v, const std::string& saveDir) {
    // Never add personal or downloaded levels to the default shared pool.
    std::vector<std::string> pool;
    for (const auto& level : myLevels ? scanMyLevels(saveDir) : scanGameLevels(v.dataDirs()))
        if (myLevels || level.group.ends_with("Single stages")) pool.push_back(level.path);
    if (pool.size() < course.size()) return false;
    const auto diff = static_cast<ChallengeDifficulty>(difficulty);
    const auto mode = oneLife ? ChallengeLifeMode::OneLife : ChallengeLifeMode::Lives;
    ChallengeRun route;
    route.start(std::move(pool), diff, mode, std::random_device{}());
    const auto rules = route.rules();
    const int lives = std::max(1, rules.startLives);
    size_t n = 0;
    course = {};
    v.setLanRound(false);
    v.setDemo(false);
    v.setInputRecorder(nullptr);
    v.setPlaceholderDrawer(nullptr);
    while (!route.finished() && n < course.size()) {
        const auto file = route.current();
        route.cleared();
        try {
            v.newGame();
            if (!v.openLevel(v.addLevelFile(file))) continue;
            Stage stage;
            stage.title = v.worldTitle();
            if (stage.title.empty()) stage.title = "Untitled level";
            stage.details = std::string(challengeDifficultyName(diff)) + " / " + std::to_string(lives) +
                            (lives == 1 ? " life" : " lives") + " / " + v.styleName();
            stage.code = encodeLevelCode(encodeBJson(v.lanDocument()), 1);
            if (!stage.code.starts_with("MVR1-") || stage.code.size() > kMaxLevelCodeChars) continue;
            course[n++] = std::move(stage);
        } catch (const std::exception&) { continue; }
    }
    if (n != course.size()) { course = {}; return false; }
    if (!net.hostChallenge(localName, difficulty, lives, rules.timePercent)) return false;
    net.publish(course[0]);
    menu = false;
    preparedRound = 0;
    return true;
}

Coop::Change Coop::tickChallenge(LevelViewer& v, GameConfig& config) {
    saveCopy = false;
    const auto& game = net.series();
    if (net.playing() && preparedRound == net.round() && game.running(SDL_GetTicks64())) {
        const auto& me = game.players[game.me];
        if (me.lives && !me.split && panel != Panel::Finish) {
            if (v.lives() < me.lives) net.challengeReport(v.lives(), false);
            if (v.royaleGoal()) {
                net.challengeReport(v.lives(), true);
                show(Panel::Finish);
            } else if (v.royaleDeathComplete()) {
                v.releaseInput();
                v.continueAfterDeath();
            }
            auto pose = v.presence();
            pose.paused = panel == Panel::Pause;
            net.updatePresence(pose, false);
        }
    }
    net.poll();
    if (!net.challenge()) {
        v.setLanRound(false);
        guestReady = wasJoined = challengeMenu = false;
        preparedRound = 0;
        show(Panel::None);
        menu = true;
        net.browse();
        notify("Host left or connection lost");
        return Change::GuestReturn;
    }
    if (hosting() && game.complete) {
        if (!game.results) net.challengeAdvance(course[game.planet], false);
        else if (game.allReady()) net.challengeAdvance(course[0], true);
    }
    if (!net.playing()) {
        // A level can arrive one tick before its standings and countdown.
        guestReady = false;
        return Change::None;
    }
    if (preparedRound != net.round()) {
        v.setLanRound(false);
        v.setInputRecorder(nullptr);
        v.setPlaceholderDrawer(nullptr);
        v.setCharacter(config.character);
        v.setStopAtGoal(true);
        const auto decoded = decodeLevelCode(net.stage().code);
        if (!decoded.ok || !v.openLanLevel(decoded.file)) {
            failedLoad();
            guestReturn = false;
            return Change::GuestReturn;
        }
        v.startRoyale(game.players[game.me].lives, game.timePercent);
        preparedRound = net.round();
        guestReady = guest();
        show(Panel::Grid);
        return Change::GuestPlay;
    }
    int index = 0;
    for (int i = 0; i < game.capacity; ++i)
        if (i != game.me) v.setRemote(net.runnerPose(i), index++);
    const auto& me = game.players[game.me];
    if (game.results && panel != Panel::Results) {
        v.releaseInput();
        show(Panel::Results);
    } else if (!game.results && (me.split || !me.lives) && panel != Panel::Finish) {
        v.releaseInput();
        show(Panel::Finish);
    } else if (panel == Panel::Grid && game.running(SDL_GetTicks64())) {
        v.releaseInput();
        show(Panel::None);
    }
    return Change::None;
}

Coop::Change Coop::tick(LevelViewer& v, bool stage, bool live, GameConfig& config, const std::string& saveDir) {
    Change change = Change::None;
    if (characterChanged) {
        characterChanged = false;
        config.character = choice;
        v.setCharacter(choice);
        if (stage && v.character() != choice) notify(std::string("This level uses ") + character::displayName(v.character()));
    }
    if (buildCourse) {
        buildCourse = false;
        if (!makeCourse(v, saveDir)) {
            notify(net.status().starts_with("Cannot") ? net.status() : "Need three playable levels in this pool.");
            net.browse();
        }
    }
    if (net.challenge()) return tickChallenge(v, config);
    if (hosting()) {
        if (stage) {
            if (!published || generation != v.levelGeneration()) {
                generation = v.levelGeneration();
                published = true;
                Stage level;
                level.title = v.worldTitle();
                if (level.title.empty()) level.title = "Untitled level";
                const auto& main = v.mainStageView();
                level.details = main.gameTheme + " / " + main.theme + " / " +
                                std::to_string(main.widthTiles) + " x " + std::to_string(main.heightTiles);
                try { level.code = encodeLevelCode(encodeBJson(v.lanDocument()), 1); }
                catch (const std::exception&) { level.code.clear(); }
                if (level.code.empty() || level.code.size() > kMaxLevelCodeChars) {
                    notify("Cannot share this level. Hosting stopped.");
                    net.close();
                    published = false;
                } else {
                    v.setLanRound(false);
                    net.publish(std::move(level));
                }
            }
        } else {
            published = false;
            net.lobby();
        }
        net.pause(!live || menu || (panel == Panel::Pause && !net.royale()));
    }
    if (net.playing() && (hosting() || guestReady)) {
        auto pose = v.presence();
        pose.paused = !live || menu || (panel == Panel::Pause && !net.royale());
        net.updatePresence(pose, spectating);
        if (!net.royale()) {
            if (v.lanCleared()) net.finish();
        } else if (preparedRound == net.round() && net.race().running(SDL_GetTicks64())) {
            // A pit reports death immediately. An enemy may spend many ticks
            // animating the same death. Charge it once, at the lethal hit.
            const int remaining = net.race().remaining[hosting() ? 0 : 1];
            if (v.lives() < remaining) net.loseLife(remaining - 1);
            if (v.royaleGoal()) net.finish();
            if (v.royaleDeathComplete()) {
                v.releaseInput();
                v.continueAfterDeath();
            }
        }
    }
    net.poll();
    if (hosting()) {
        if (net.connected() != wasPlaying) {
            notify(net.connected() ? net.peerName() + " joined" : "Guest left");
            wasPlaying = net.connected();
        }
        if (net.replayReady()) {
            if (!net.royale()) {
                v.replayLan();
                generation = v.levelGeneration();
            }
            net.restart();
            notify("Both players chose Replay");
        }
    } else if (net.joining()) {
        if (net.playing() && (!guestReady || guestRound != net.round())) {
            v.setLanRound(false);
            v.setInputRecorder(nullptr);
            v.setPlaceholderDrawer(nullptr);
            v.setCharacter(config.character);
            v.setStopAtGoal(true);
            v.setTimePercent(100);
            const auto decoded = decodeLevelCode(net.stage().code);
            guestReady = true; // also restore the user's title screen if loading fails
            if (!decoded.ok || !v.openLanLevel(decoded.file)) {
                failedLoad();
            } else {
                guestRound = net.round();
                change = Change::GuestPlay;
                notify("Joined " + net.peerName() + " as " + character::displayName(v.character()));
            }
        } else if (!net.playing() && guestReady) {
            guestReady = false;
            change = Change::GuestReturn;
        }
    } else if (wasJoined) {
        guestReturn = guestReady;
        guestReady = wasJoined = false;
        menu = true;
        selected = first = 0;
        resetDisplay();
        notify("Host left or connection lost");
    }
    if (guestReturn) { guestReturn = false; change = Change::GuestReturn; }
    if (leave) { leave = false; change = Change::HostLeave; }
    v.setLanRound(net.playing());
    if (net.playing()) v.setRemote(net.peerPose());
    const uint8_t finished = net.connected() ? net.finished() : 0;
    if (finished != seenFinish || (!net.connected() && panel != Panel::None && panel != Panel::Grid)) {
        seenFinish = finished;
        spectating = false;
        resetDisplay();
        if (seenFinish & (hosting() ? 1 : 2)) v.releaseInput();
        if (seenFinish == 3) show(Panel::Results);
        else if (seenFinish == (hosting() ? 1 : 2)) show(Panel::Finish);
        else if (panel != Panel::Pause || !net.connected()) {
            panel = Panel::None;
            hits = {};
            if (seenFinish) notify(net.peerName() + " finished");
        }
    }
    raceTick(v, live);
    audio.tick(net, std::max(config.volumeBGM, config.volumeSE));
    if (saveCopy) {
        saveCopy = false;
        if (net.playing() && !hosting()) {
            // F6 only exports a standalone level. Never install other files or
            // keep transfer metadata in the user's editor document.
            auto copy = decodeLevelCode(net.stage().code);
            if (copy.ok) {
                try {
                    auto doc = nlohmann::json::from_msgpack(codec::bJsonPayload(copy.file));
                    if (doc.erase("MVRLanAreas")) copy.file = encodeBJson(doc);
                } catch (const std::exception&) { copy.ok = false; }
            }
            const auto result = saveDecodedLevel(copy, saveDir);
            notify(result.ok ? "Saved a copy in My levels" : result.error);
        }
    }
    if (menu) navigate(0);
    return change;
}

void Coop::raceTick(LevelViewer& v, bool live) {
    if (!royale() || (hosting() ? !published : !guestReady)) {
        preparedRound = 0;
        if (panel == Panel::Grid) show(Panel::None);
        return;
    }
    if (menu || (hosting() && !live)) return;
    if (!net.playing()) {
        preparedRound = 0;
        if (panel != Panel::Grid) {
            v.releaseInput();
            show(Panel::Grid);
        }
        return;
    }
    if (preparedRound != net.round()) {
        const bool rematch = preparedRound != 0;
        preparedRound = net.round();
        // Reset checkpoint, power, score and time for both runners. A host
        // enabling Royale mid-level never gets to keep their head start.
        v.startRoyale();
        generation = v.levelGeneration();
        show(Panel::Grid);
        if (rematch) net.readyToRace();
    }
    if (panel == Panel::Grid && net.race().running(SDL_GetTicks64())) {
        v.releaseInput();
        show(Panel::None);
    }
}

void Coop::capture(SDL_Renderer* r, const LevelViewer& v) {
    using namespace kit;
    if (!net.playing() || active()) return;
    const auto& view = screenLayout();
    int w, h;
    if (SDL_GetRendererOutputSize(r, &w, &h) || view.worldW <= 0 || view.worldH <= 0) return;
    // Only the game's stage rectangle, before pause screens, notifications or other overlays.
    SDL_Rect rect{view.worldX, view.worldY, view.screenW, view.screenH};
    if (rect.w < 1 || rect.h < 1 || rect.x < 0 || rect.y < 0 || rect.x + rect.w > w || rect.y + rect.h > h) return;
    loadFonts(r);
    const auto cv = begin(r);
    auto tag = [&](float px, float py, std::string who, Argb ink, int lift) {
        float x = (rect.x + (px - v.cameraX()) * rect.w / view.worldW) / cv.scale;
        float y = (rect.y + (py - v.cameraY()) * rect.h / view.worldH) / cv.scale - 15;
        y -= 13 * lift;
        who = fit(who, 6.6f, 100, Weight::Bold);
        float width = textW(who, 6.6f, Weight::Bold) + 10;
        x = std::clamp(x, width / 2, std::max(width / 2, cv.w - width / 2));
        y = std::clamp(y, 2.f, cv.h - 15);
        roundFill(r, {x - width / 2, y, width, 12}, 4, 0xec0d182a);
        roundFrame(r, {x - width / 2, y, width, 12}, 4, .65f, ink);
        textMid(r, who, x, y, 12, 6.6f, ink, Align::Center, Weight::Bold);
    };
    const auto& p = v.player();
    if (net.challenge()) {
        const auto& game = net.series();
        std::array<Presence, ChallengeRace::capacity> tagged{};
        int count = 0;
        for (int i = 0; i < game.capacity; ++i) {
            auto pose = net.runnerPose(i);
            if (!pose.visible || pose.stage != v.lanArea() || pose.x < v.cameraX() || pose.x >= v.cameraX()+view.worldW ||
                pose.y < v.cameraY() || pose.y >= v.cameraY()+view.worldH+pose.height) continue;
            int lift = 0;
            for (int j = 0; j < count; ++j)
                if (std::abs(tagged[j].x-pose.x) < 76 && std::abs(tagged[j].y-pose.y) < 26) ++lift;
            tagged[count++] = pose;
            tag(pose.x, pose.y-pose.height, std::to_string(i+1)+"  "+game.players[i].name, team[i], lift);
        }
        end(r);
        return;
    }
    const auto& other = v.remote();
    tag(p.x(), p.y()-p.height(), (hosting() ? "1  " : "2  ") + localName, hosting() ? gold : blue, false);
    if (other.visible && other.stage == v.lanArea() && other.x >= v.cameraX() &&
        other.x < v.cameraX() + view.worldW && other.y >= v.cameraY() && other.y < v.cameraY() + view.worldH + other.height) {
        tag(other.x, other.y-other.height, (hosting() ? "2  " : "1  ") + net.peerName() + (other.paused ? "  II" : ""),
            hosting() ? blue : gold, std::abs(other.x - p.x()) < 78 && std::abs(other.y - p.y()) < 22);
    }
    if (other.visible && !net.finished() && !other.paused) {
        const bool same = other.stage == v.lanArea();
        const bool left = other.x < v.cameraX();
        if (!same || left || other.x >= v.cameraX() + view.worldW) {
            const std::string label = !same ? net.peerName() + (other.stage ? " / Room " + std::to_string(other.stage) : " / Main")
                                          : left ? "<  " + net.peerName() : net.peerName() + "  >";
            const auto text = fit(label, 6.5f, 105, Weight::Bold);
            const float w = textW(text, 6.5f, Weight::Bold) + 12;
            const float x = left && same ? 4 : cv.w - w - 4;
            roundFill(r, {x, 38, w, 13}, 5, 0xdc0d182a);
            textMid(r, text, x+w/2, 38, 13, 6.5f, hosting() ? blue : gold, Align::Center, Weight::Bold);
        }
    }
    end(r);
    if (!net.wantsFrame() || int64_t(rect.w) * rect.h > 16777216) return;
    source.resize(size_t(rect.w) * rect.h);
    if (SDL_RenderReadPixels(r, &rect, SDL_PIXELFORMAT_ARGB8888, source.data(), rect.w * 4) != 0) return;
    const double ratio = std::min({1., 640. / rect.w, 360. / rect.h});
    frame.w = std::max(1, int(std::round(rect.w * ratio)));
    frame.h = std::max(1, int(std::round(rect.h * ratio)));
    frame.pixels.resize(frame.w * frame.h);
    for (int y = 0; y < frame.h; ++y) {
        const uint32_t* row = source.data() + ((2 * y + 1) * rect.h / (2 * frame.h)) * rect.w;
        for (int x = 0; x < frame.w; ++x) {
            const uint32_t c = row[(2 * x + 1) * rect.w / (2 * frame.w)];
            frame.pixels[y * frame.w + x] = uint16_t(((c >> 8) & 0xf800) | ((c >> 5) & 0x7e0) | ((c >> 3) & 31));
        }
    }
    net.sendFrame(frame);
}

namespace {
void lifePips(SDL_Renderer* r, float x, float y, int count, Argb color) {
    for (int i = 0; i < Royale::lives; ++i, x += 10) {
        const auto tint = i < count ? color : 0xff415471;
        fill(r, {x+1,y,2,1}, tint);
        fill(r, {x+4,y,2,1}, tint);
        fill(r, {x,y+1,7,2}, tint);
        for (int j = 1; j <= 3; ++j) fill(r, {x+j,y+2+j,7.f-2*j,1}, tint);
    }
}
}

void Coop::drawGrid(SDL_Renderer* r, float mid, float center, float width) {
    using namespace kit;
    hits = {};
    const auto& race = net.race();
    const bool ready = race.ready & (hosting() ? 1 : 2);
    const float w = std::min(320.f, width-18), x = mid-w/2, y = center-78;
    roundFill(r, {x,y,w,156}, 10, 0xff132039);
    roundFrame(r, {x,y,w,156}, 10, 1, 0xff435b7f);
    textMid(r, "ROYALE", mid, y+5, 17, 12, gold, Align::Center, Weight::Heavy);
    textMid(r, fit(net.stage().title, 7.5f, w-18), mid, y+23, 12, 7.5f, white, Align::Center);
    for (int i = 0; i < 2; ++i) {
        const bool you = (i == 0) == hosting();
        const bool present = you || net.connected();
        const float bw = (w-42)/2, left = x+10+i*(bw+22), cx = left+bw/2;
        const Argb color = i ? blue : gold;
        roundFill(r, {left,y+40,bw,46}, 6, 0xff203352);
        const std::string name = !present ? "Open slot" : you ? localName : net.peerName();
        textMid(r, fit(name, 8, bw-9, Weight::Bold), cx, y+42, 13, 8, present ? color : muted,
                Align::Center, Weight::Bold);
        lifePips(r, cx-13.5f, y+58, present ? Royale::lives : 0, color);
        std::string status = !present ? "Waiting..." : you ? "You" : "Rival";
        const bool armed = race.ready & (1 << i);
        if (present) status += armed ? "  /  Ready" : "  /  Getting ready";
        textMid(r, fit(status, 6.5f, bw-6), cx, y+68, 13, 6.5f, armed ? 0xff82f0bc : muted, Align::Center);
    }
    textMid(r, "VS", mid, y+40, 46, 8, white, Align::Center, Weight::Heavy);
    if (race.start) {
        const int seconds = (race.countdown(SDL_GetTicks64()) + 999) / 1000;
        textMid(r, seconds ? std::to_string(seconds) : "GO!", mid, y+91, 41, 27, gold, Align::Center, Weight::Heavy);
        textMid(r, "Get ready to run!", mid, y+133, 12, 7, white, Align::Center);
        return;
    }
    const auto ip = net.connected() ? std::string() : net.localAddresses();
    const std::string hint = !net.connected() ? (ip.empty() ? "Waiting for a rival..." : "Host IP   " + ip)
                            : ready ? "Waiting for your rival..." : "Ready up to start the countdown";
    textMid(r, fit(hint, 7.5f, w-15), mid, y+90, 13, 7.5f, blue, Align::Center);
    for (int i = 0; i < 2; ++i) {
        if (!net.connected() && i) continue;
        const float bw = (w-32)/2;
        FRect b{net.connected() ? x+12+i*(bw+8) : mid-bw/2, y+106, bw, 24};
        hits[i] = {b.x,b.y,b.w,b.h};
        const bool focus = selected == i || !net.connected();
        roundFill(r, b, 5, focus ? 0xff215579 : 0xff293c58);
        if (focus) roundFrame(r, b, 5, 1, blue);
        const char* label = !net.connected() || i ? "Leave room" : ready ? "Ready!" : "Ready";
        textMid(r, label, b.cx(), b.y, b.h, 8.5f, white, Align::Center, Weight::Bold);
    }
    textMid(r, fit("3 lives each. Finish first or be the last standing.", 7, w-18),
            mid, y+134, 13, 7, muted, Align::Center);
}

void Coop::drawRaceHud(SDL_Renderer* r, float mid, float bottom) {
    using namespace kit;
    const auto& race = net.race();
    const float w = std::min(mid*2 - 10, 266.f), y = bottom-19;
    roundFill(r, {mid-w/2,y,w,16}, 6, 0xf0111d34);
    const auto now = SDL_GetTicks64();
    const bool go = race.running(now) && now - race.start < 950;
    textMid(r, go ? "GO!" : "ROYALE", mid, y, 16, go ? 10 : 7, gold, Align::Center, Weight::Heavy);
    for (int i = 0; i < 2; ++i) {
        const bool you = (i == 0) == hosting();
        const auto color = i ? blue : gold;
        const float x = mid + (i ? 1 : -1) * (w/2-7);
        lifePips(r, i ? mid+26 : mid-53, y+5, race.remaining[i], color);
        const std::string label = std::to_string(i+1) + "  " + (you ? localName : net.peerName());
        textMid(r, fit(label, 6.8f, w/2-65, Weight::Bold), x, y, 16, 6.8f, color,
                i ? Align::Right : Align::Left, Weight::Bold);
    }
}

void Coop::drawChallenge(SDL_Renderer* r, float mid, float center) {
    using namespace kit;
    const auto& game = net.series();
    const auto& me = game.players[game.me];
    const auto now = SDL_GetTicks64();
    const bool counting = game.start > now && !game.results;
    const std::string planet = "Planet " + std::to_string(game.planet) + " / 3";
    hits = {};
    if (panel == Panel::None) {
        const float w = std::min(300.f, mid*2-8), y = center*2-21;
        roundFill(r, {mid-w/2,y,w,18}, 6, 0xf0101e35);
        const auto elapsed = game.running(now) ? now-game.start : 0;
        line(r, elapsed < 850 ? "GO!" : planet, mid-w/2+7, y+4, w*.28f, 7, gold, Weight::Heavy);
        textMid(r, raceTime(me.total+elapsed), mid, y, 18, 9, white, Align::Center, Weight::Heavy);
        const float dx = (w*.29f)/game.capacity;
        for (int i=0; i<game.capacity; ++i) {
            const auto& p = game.players[i];
            if (!p.present()) continue;
            const float x = mid+w/2-5-dx*(game.capacity-i);
            icon(r, p.split ? Icon::Check : Icon::Heart, x+3, y+9, 6, p.lives ? team[i] : muted, true);
            textMid(r, std::to_string(p.lives), x+8, y, 18, 6.5f, team[i], Align::Left, Weight::Bold);
        }
        return;
    }
    const float w = std::min(360.f, mid*2-14), x = mid-w/2, y = center-101;
    fill(r, {0,0,mid*2,center*2}, 0xa0091120);
    roundFill(r, {x,y,w,202}, 10, 0xff132039);
    roundFrame(r, {x,y,w,202}, 10, 1, 0xff435b7f);
    std::string head = "Challenge race";
    if (game.results) {
        int winner = -1, winners = 0;
        for (int i=0; i<game.capacity; ++i) if (game.rank(i)==1) { ++winners; winner=i; }
        head = winners > 1 ? "Dead heat!" : winner < 0 ? "No finishers" :
            "P"+std::to_string(winner+1)+"  "+game.players[winner].name+" wins!";
    } else if (panel == Panel::Finish) head = me.lives ? "Planet cleared" : "Knocked out";
    textMid(r, fit(head, 11, w-26, Weight::Heavy), mid,y+4,18,11,gold,Align::Center,Weight::Heavy);
    line(r, planet + "    " + net.stage().title, x+13,y+24,w-26,7.5f,white,Weight::Bold);
    const auto info = std::string(challengeDifficultyName(ChallengeDifficulty(game.difficulty))) +
        "   /   " + std::to_string(game.timePercent)+"% time   /   "+std::to_string(game.count())+" of 4 racers";
    line(r, info, x+13,y+36,w-26,6.4f,blue);
    const float a = x+w*.47f, b = x+w*.66f, c = x+w-15;
    line(r, "RACER", x+15,y+51,60,6.2f,muted,Weight::Bold);
    textMid(r,"LIVES",a,y+48,12,6.2f,muted,Align::Center,Weight::Bold);
    textMid(r,"TOTAL",b,y+48,12,6.2f,muted,Align::Center,Weight::Bold);
    textMid(r,game.results ? "PLACE" : "STATUS",c,y+48,12,6.2f,muted,Align::Right,Weight::Bold);
    std::array<int,4> order{0,1,2,3};
    if (game.results) std::stable_sort(order.begin(),order.end(),[&](int l,int r) {
        auto rank = [&](int i){ const int n = game.rank(i); return n ? n : !game.players[i].name.empty() ? 5 : 6; };
        return rank(l)<rank(r);
    });
    for (int row=0; row<game.capacity; ++row) {
        const int i=order[row];
        const auto& p = game.players[i];
        const float top = y+61+row*19;
        const bool you = i==game.me;
        roundFill(r,{x+10,top,w-20,17},4,you ? 0xff225079 : 0xff203352);
        if (p.name.empty()) {
            line(r,game.open() ? "Open slot" : "-",x+16,top+3,w-32,7,muted);
            continue;
        }
        line(r,"P"+std::to_string(i+1)+"  "+(you ? "You / " : p.left ? "Left / " : "")+p.name,x+16,top+3,w*.41f-14,7.2f,team[i],Weight::Bold);
        textMid(r,std::to_string(p.lives),a,top,17,7.3f,team[i],Align::Center,Weight::Bold);
        const auto elapsed = p.lives && !p.split && game.running(now) ? now-game.start : 0;
        textMid(r,raceTime(p.total+elapsed),b,top,17,7.1f,white,Align::Center,Weight::Bold);
        std::string status;
        if (game.results) status = p.lives ? "#"+std::to_string(game.rank(i)) : "Out";
        else status = !p.lives ? "Out" : p.split ? "Clear" : game.running(now) ? "Racing" : p.ready ? "Ready" : "Waiting";
        textMid(r,status,c,top,17,6.7f,p.lives ? team[i] : muted,Align::Right,Weight::Bold);
    }
    std::string hint;
    if (game.results) {
        int votes = 0;
        for (const auto& p : game.players) if (p.ready) ++votes;
        hint = (game.survivor >= 0 ? "Last standing" : "Fastest total") + std::string("    /    Replay  ") +
               std::to_string(votes)+" of "+std::to_string(game.count());
    } else if (panel == Panel::Finish) hint = "Live times   /   Waiting for racers";
    else if (hosting() && game.open()) hint = "Ready after friends join    " + net.localAddresses();
    else hint = "Fastest total wins. Lives carry over.";
    textMid(r,fit(hint,6.8f,w-24),mid,y+138,13,6.8f,muted,Align::Center);
    if (counting) {
        textMid(r,std::to_string((game.start-now+999)/1000),mid,y+150,43,26,gold,Align::Center,Weight::Heavy);
        return;
    }
    const bool blocked = panel == Panel::Finish || (hosting() && game.count() < 2) || me.ready;
    for (int i=0; i<2; ++i) {
        const float bw = (w-32)/2;
        FRect box{x+12+i*(bw+8),y+155,bw,24};
        hits[i] = {box.x,box.y,box.w,box.h};
        const bool focus = selected == i;
        const auto label = i ? "Leave room" : panel == Panel::Finish ? "Waiting..." : me.ready ? "Voted!" :
                           game.results ? "Replay" : hosting() && game.count()<2 ? "Waiting..." : "Ready";
        roundFill(r,box,5,focus ? 0xff215579 : 0xff293c58);
        if (focus) roundFrame(r,box,5,1,blue);
        textMid(r,!i && me.ready && !game.results ? "Ready!" : label,box.cx(),box.y,box.h,8.5f,
                !i && blocked ? muted : white,Align::Center,Weight::Bold);
    }
    textMid(r, "Left / Right   Select      Enter   Confirm",mid,y+182,13,6.4f,blue,Align::Center);
}

void Coop::draw(SDL_Renderer* r) {
    using namespace kit;
    const bool toast = !notice.empty() && SDL_GetTicks64() < hintUntil;
    if (!active() && !toast && !net.playing() && !hosting()) return;
    loadFonts(r);
    if (spectating || waiting()) {
        SDL_SetRenderDrawColor(r, 8, 15, 30, 255);
        SDL_RenderClear(r);
        if (net.takeFrame(frame)) {
            if (imageW != frame.w || imageH != frame.h) {
                resetDisplay();
                image = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, frame.w, frame.h);
                if (image) { imageW = frame.w; imageH = frame.h; }
            }
            if (image) SDL_UpdateTexture(image, nullptr, frame.pixels.data(), frame.w * 2);
        }
        if (image && spectating) {
            int w, h;
            SDL_GetRendererOutputSize(r, &w, &h);
            const double ratio = std::min(double(w) / imageW, double(h) / imageH);
            SDL_Rect dst{0, 0, int(imageW * ratio), int(imageH * ratio)};
            dst.x = (w - dst.w) / 2;
            dst.y = (h - dst.h) / 2;
            SDL_RenderCopy(r, image, nullptr, &dst);
        }
    }
    Canvas cv = begin(r);
    scale = cv.scale / screenLayout().uiScale; // input passed through Window::toUi, including Retina displays
    const float mid = cv.w / 2, center = cv.h / 2;
    if (net.challenge() && net.playing() && panel != Panel::Pause) {
        drawChallenge(r, mid, center);
    } else if (panel == Panel::Grid) {
        fill(r, {0,0,cv.w,cv.h}, 0x9a091223);
        drawGrid(r, mid, center, cv.w);
    } else if (panel != Panel::None) {
        hits = {};
        const bool results = panel == Panel::Results;
        const bool paused = panel == Panel::Pause;
        const float w = std::min(304.f, cv.w - 16), x = mid - w/2, y = center - 55;
        const bool voted = (net.votes() & (hosting() ? 1 : 2)) != 0;
        const int votes = (net.votes() & 1) + ((net.votes() >> 1) & 1);
        std::string title = paused ? "Paused on this device" : results ? "Level complete!" : "You finished!";
        std::string sub = paused ? (hosting() ? "Your guest can keep playing." : "Your host can keep playing.") :
            results ? std::to_string(votes) + " / 2 voted to replay" : net.peerName() + " is still playing.";
        const bool race = net.royale();
        if (race && results) {
            const auto& match = net.race();
            const bool won = match.winner == (hosting() ? 1 : 2);
            const bool draw = match.winner == 3;
            title = draw ? "Draw!" : won ? "Victory!" : match.byGoal ? "Race lost" : "Knocked out";
            sub = draw ? "A dead heat. Try a rematch!" :
                (won ? std::string("You") : std::to_string(match.winner) + "  " + net.peerName()) +
                (match.byGoal ? " finished first" : " won by knockout");
        } else if ((race || net.challenge()) && paused) {
            title = "Race in progress";
            sub = "The race continues while this menu is open.";
        }
        fill(r, {0, 0, cv.w, cv.h}, 0x86030918);
        roundFill(r, {x, y, w, 110}, 9, 0xff16263e);
        roundFrame(r, {x, y, w, 110}, 9, .8f, 0xff455a77);
        textMid(r, title, mid, y+8, 19, 12, gold, Align::Center, Weight::Heavy);
        textMid(r, fit(sub, 8, w-16), mid, y+29, 14, 8, white, Align::Center);
        for (int i = 0; i < 2; ++i) {
            const bool lit = selected == i;
            const float bw = (w-32)/2;
            FRect b{x+12+i*(bw+8), y+53, bw, 28};
            hits[i] = {b.x, b.y, b.w, b.h};
            roundFill(r, b, 5, lit ? 0xff215579 : 0xff293c58);
            if (lit) roundFrame(r, b, 5, 1, blue);
            const char* label = i ? "Leave LAN game" : paused ? "Resume" : results ? (voted ? "Voted" : "Replay") : "Spectate";
            textMid(r, label, b.cx(), b.y, b.h, 8.3f, white, Align::Center, Weight::Bold);
        }
        const std::string tip = race && results ? std::to_string(votes) + " / 2 voted for a rematch" :
            results ? "Replay starts when both players agree." :
            paused && hosting() ? "Leaving closes the room for both players." :
            hosting() ? "Leaving sends your guest back to LAN games." : "F6   Save a copy of this level";
        if (race && results) {
            lifePips(r, x+15, y+15, net.race().remaining[0], gold);
            lifePips(r, x+w-42, y+15, net.race().remaining[1], blue);
        }
        textMid(r, fit(tip, 7, w-16), mid, y+87, 12, 7, muted, Align::Center);
    } else if (menu) {
        hits = {};
        fill(r, {0, 0, cv.w, cv.h}, 0xef091223);
        const float w = std::min(418.f, cv.w - 16), x = mid - w / 2, y = center - 112;
        roundFill(r, {x, y, w, 224}, 9, 0xff16263e);
        roundFrame(r, {x, y, w, 224}, 9, .8f, 0xff455a77);
        line(r, challengeMenu ? "LAN challenge" : "LAN games", x + 12, y + 7, w - 217, 12, white, Weight::Heavy);
        const std::string hero = character::displayName(choice);
        const float chipW = std::min(127.f, w * .36f);
        hits[5] = {x+w-68-chipW, y+7, chipW, 18};
        roundFill(r, {x+w-68-chipW, y+7, chipW, 18}, 5, 0xff17516a);
        textMid(r, fit("C  " + hero + "  >", 7, chipW-8, Weight::Bold), x+w-68-chipW/2,
                y+7, 18, 7, blue, Align::Center, Weight::Bold);
        hits[4] = {x + w - 62, y + 7, 52, 17};
        roundFill(r, {x+w-62, y+7, 52, 17}, 6, 0xff314561);
        textMid(r, "Back", x + w - 36, y+7, 17, 7, white, Align::Center, Weight::Bold);
        const char* mode = hosting() ? (net.royale() ? "Royale   /   3 lives each" : "Co-op   /   Separate cameras")
                                     : "Choose a mode to host   (M / X)";
        const auto rules = challengeRules(ChallengeDifficulty(difficulty), oneLife ? ChallengeLifeMode::OneLife : ChallengeLifeMode::Lives);
        const auto challengeInfo = std::string(challengeDifficultyName(ChallengeDifficulty(difficulty)))+"  /  "+
            (rules.startLives <= 1 ? "1 life" : std::to_string(rules.startLives)+" lives")+"  /  3 planets  /  2-4 players";
        line(r, challengeMenu && !hosting() ? challengeInfo : localName + "    /    " + mode, x + 12, y+26, w-24, 6.2f, muted);
        auto row = [&](int i, float top, const std::string& title, const std::string& sub,
                       const std::string& label, bool lit) {
            float width = w - 20;
            FRect b{x + 10, top, width, 32};
            hits[i] = {b.x, b.y, b.w, b.h};
            roundFill(r, b, 5, lit ? 0xff214e76 : 0xff22354f);
            if (lit) roundFrame(r, b, 5, 1, blue);
            const float space = width - textW(label, 7.2f, Weight::Bold) - 28;
            line(r, title, b.x + 8, top + 4, space, 8, white, Weight::Bold);
            line(r, sub, b.x + 8, top + 17, space, 6.4f, muted);
            textMid(r, label, b.r()-8, top, 32, 7.2f, lit ? gold : blue, Align::Right, Weight::Bold);
        };
        const bool lobby = net.stage().code.empty();
        if (hosting()) {
            row(0, y+38, lobby ? "Lobby open" : net.stage().title,
                lobby ? "Pick a level when ready" : "Visible even while paused", "Stop hosting", selected == 0);
        } else {
            const float bw = (w-32)/3;
            for (int i = 0; i < 3; ++i) {
                FRect b{x+10+i*(bw+6),y+37,bw,21};
                const bool host = i == 2, chosen = host ? selected == 0 : i == int(challengeMenu ? myLevels : hostRoyale);
                hits[host ? 0 : 8+i] = {b.x,b.y,b.w,b.h};
                const Argb color = i == 1 ? gold : blue;
                roundFill(r, b, 5, !chosen ? 0xff243957 : i == 1 ? 0xff5e4124 : 0xff175371);
                if (chosen) roundFrame(r, b, 5, 1, color);
                const char* label = challengeMenu ? (host ? "Host race" : i ? "My levels" : "Game levels") :
                                    host ? "Host game" : i ? "Royale" : "Co-op";
                textMid(r, label, b.cx(), b.y, b.h, 8, chosen ? color : muted, Align::Center, Weight::Bold);
            }
            if (challengeMenu) line(r, myLevels ? "Share 3 random personal maps. M / X to switch." :
                "Fastest total wins. M / X to switch maps.", x+12,y+61,w-24,6.6f,myLevels ? gold : blue);
            else line(r, hostRoyale ? "3 lives each. Finish first or be the last standing." :
                 "Play together with separate cameras and pickups.", x+12, y+61, w-24, 6.6f, hostRoyale ? gold : muted);
        }
        line(r, hosting() ? "YOUR ROOM" : "NEARBY GAMES", x+12, y+76, w-24, 6.6f, blue, Weight::Bold);
        if (canBrowse && !hosting()) {
            auto chip = [&](int id, float left, float width, const std::string& label) {
                hits[id] = {left, y+72, width, 14};
                roundFill(r, {left, y+72, width, 14}, 4, 0xff25435e);
                textMid(r, fit(label, 6.2f, width-5, Weight::Bold), left+width/2, y+72, 14, 6.2f, blue, Align::Center, Weight::Bold);
            };
            chip(6, x+w-89, 78, editingAddress ? "Find" : "Find by IP");
            if (!editingAddress) chip(7, x+w-155, 62, "Refresh");
        }
        if (editingAddress) {
            textMid(r, "Host IPv4 address", mid, y+95, 18, 8, white, Align::Center, Weight::Bold);
            roundFill(r, {mid-92, y+119, 184, 24}, 5, 0xff0d192c);
            textMid(r, address + "_", mid, y+119, 24, 9, gold, Align::Center, Weight::Bold);
            textMid(r, "Enter  Find     Esc  Cancel", mid, y+152, 13, 7, muted, Align::Center);
        } else if (hosting() && net.connected()) {
            row(1, y+89, net.peerName(), lobby ? "Waiting for a level" : net.peerPose().paused ? "Paused" : "Playing", "Disconnect", selected == 1);
        } else if (hosting() || !canBrowse || net.rooms().empty()) {
            const char* prompt = hosting() ? "Ready for a guest" : canBrowse ? "Looking for games..." : "Join from the main menu";
            const char* tip = hosting() ? "Your guest can join now." :
                canBrowse ? "Use the same Wi-Fi and game version." : "You can host this level now.";
            textMid(r, fit(prompt, 10, w-26, Weight::Bold), mid, y+104, 16, 10, white, Align::Center, Weight::Bold);
            textMid(r, fit(tip, 7, w-28), mid, y+124, 13, 7, muted, Align::Center);
            if (canBrowse && !hosting())
                textMid(r, net.oldVersionSeen() ? "Older LAN host detected" : "Auto-refresh on", mid, y+146, 12, 6.4f, blue, Align::Center);
        } else {
            for (int i = 0; i < 3 && first+i < int(net.rooms().size()); ++i) {
                const auto& room = net.rooms()[first+i];
                const auto slots = room.challenge ? (room.racing ? "Racing" : (room.full ? "Full  " : "Join  ") + std::to_string(room.players)+"/4")
                                                  : room.full ? "Full  2/2" : "Join  1/2";
                row(i+1, y+88+i*35, std::string(room.challenge ? "CHALLENGE   /   " : room.royale ? "ROYALE   /   " : "CO-OP   /   ") + room.host + "  /  " + room.title,
                    (room.royale ? "3 lives   /   " : "") + room.address + "  /  " + room.details,
                    slots, selected == first+i+1);
            }
        }
        const std::string ips = hosting() ? net.localAddresses() : "";
        line(r, toast ? notice : !ips.empty() ? "Host IP   " + ips : "Trusted Wi-Fi only. Share name and level.", x+12, y+195, w-24, 6.3f, toast ? gold : muted);
        line(r, "Enter  Select    C / Y  Character    Esc  Back", x+12, y+208, w-24, 6.1f, blue);
    } else {
        if (waiting() || (spectating && (!image || net.peerPose().paused))) {
            hits = {};
            const std::string state = spectating ? (net.peerPose().paused ? "Player paused" : "Connecting to player...") :
                !net.connected() ? "Joining..." : "Waiting for a level";
            textMid(r, fit(state, 11, cv.w-26, Weight::Bold), mid, center-24, 24, 11, white, Align::Center, Weight::Bold);
            if (waiting()) {
                if (net.connected()) textMid(r, fit(net.peerName() + " is choosing a level", 7, cv.w-24), mid,
                                             center+2, 14, 7, muted, Align::Center);
                hits[4] = {mid-55, center+28, 110, 22};
                roundFill(r, {mid-55, center+28, 110, 22}, 5, 0xff314561);
                textMid(r, "Leave room", mid, center+28, 22, 7, white, Align::Center, Weight::Bold);
            }
        }
        if (royale() && net.playing() && !toast) {
            drawRaceHud(r, mid, cv.h);
        } else if (toast || spectating || hosting() || net.playing()) {
            std::string tip;
            if (toast) tip = notice;
            else if (spectating) tip = "Watching " + net.peerName() + "  /  Esc  Options";
            else if (!net.playing() && royale()) tip = net.connected() ? "Royale  /  " + net.peerName() + " waiting" : "Royale  /  Pick a level";
            else if (!net.playing()) tip = net.connected() ? "LAN  /  " + net.peerName() + " waiting" : "Hosting  /  F9  LAN games";
            else if (net.peerPose().paused) tip = net.peerName() + " paused";
            else if (net.finished()) tip = net.peerName() + " finished";
            else tip = hosting() ? "LAN  /  F9  Room" : "LAN  /  F6  Save  /  Esc  Pause";
            const float w = std::min(textW(tip, 6.5f, Weight::Bold) + 15, cv.w - 8);
            roundFill(r, {mid-w/2, cv.h-17, w, 13}, 5, 0xde0b1b32);
            textMid(r, fit(tip, 6.5f, w-6, Weight::Bold), mid, cv.h-17, 13, 6.5f, white, Align::Center, Weight::Bold);
        }
    }
    end(r);
}
} // namespace mvr::lan
#endif
