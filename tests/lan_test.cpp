// From the repository root: build/mvr_lan_tests. No pack, second PC or network access required.
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include "game/lan/Session.h"
#include "engine/assets/LevelWriter.h"
#include "game/levels/ClearReplay.h"
#include "game/levels/LevelCode.h"
#include "game/states/LevelViewer.h"
#include "game/profile/Stats.h"
#include <cstdio>
#include <stdexcept>

using namespace mvr;
using namespace mvr::lan;

namespace {
void require(bool condition, const char* description) {
    if (!condition) throw std::runtime_error(description);
    std::printf("  PASS  %s\n", description);
}

void raceRules() {
    Royale race;
    Referee ref;
    race.markReady(1, 100);
    race.markReady(1, 200);
    require(!race.start && race.ready == 2, "one runner cannot start the countdown");
    race.markReady(0, 400);
    require(race.start == 3400 && !ref.report(race, 0, true, 3, 0, 3399),
            "no finishes before the three-second countdown");
    require(ref.report(race, 1, false, 2, 10, 3410) &&
            !ref.report(race, 1, false, 2, 12, 3412) && !ref.report(race, 1, false, 0, 13, 3413),
            "duplicate and skipped deaths do not remove lives");
    require(ref.report(race, 1, false, 1, 25, 3425) && !ref.settle(race, 3600) &&
            race.remaining[1] == 1 && race.remaining[0] == 3, "two deaths still leave one chance");
    require(ref.report(race, 1, false, 0, 500, 3900) && ref.settle(race, 4020) &&
            race.winner == 1 && !race.byGoal, "third death awards a knockout");
    require(!ref.report(race, 1, true, 0, 510, 4021), "a result cannot be overturned after settlement");
    race = {}; ref = {}; race.markReady(0, 1); race.markReady(1, 1);
    require(ref.report(race, 0, true, 3, 800, 3801) && ref.report(race, 1, true, 3, 793, 3821) &&
            ref.settle(race, 3950) && race.winner == 2 && race.byGoal,
            "a faster finish can beat an earlier network packet");
    race = {}; ref = {}; race.markReady(0, 1); race.markReady(1, 1);
    require(ref.report(race, 1, true, 3, 501, 3510) && ref.report(race, 0, true, 3, 501, 3510) &&
            ref.settle(race, 3650) && race.winner == 3, "equal times produce a draw");
}

void challengeRulesTest() {
    ChallengeRace race;
    race.join(0, "First");
    require(!race.ready(0, 10), "a Challenge cannot start solo");
    race.join(1, "Second");
    race.join(2, "Third");
    for (int n = 1; n <= 3; ++n) {
        const uint64_t t = 10000 * n;
        if (n > 1) race.prepare(false);
        race.ready(1, t);
        race.ready(2, t);
        require(!race.start && race.ready(0, t) && race.start == t + 3000 && race.planet == n &&
                !race.open() && !race.report(0, 3, true, t + 2999), "all runners ready before each timed start");
        if (n == 1) {
            require(!race.report(2, 1, false, t+3001) && race.report(2, 2, false, t+3002) &&
                    !race.report(2, 2, false, t+3003), "only single life losses count");
        }
        require(race.report(0, 3, true, t + (n == 1 ? 6000 : 4000)) &&
                !race.report(0, 3, true, t+6500) && race.report(1, 3, true, t+4800) &&
                !race.complete && race.report(2, 2, true, t+4805, 5) && race.complete,
                "goals lock once and everyone still racing gets to finish");
    }
    require(race.results && race.rank(0) == 1 && race.rank(1) == 2 && race.rank(2) == 2 &&
            race.players[0].total == 5000 && race.players[2].total == 5400 && race.players[2].lives == 2,
            "lowest combined time wins, equal times share a place and lives carry over");
    race.depart(1, 40000);
    require(race.rank(1) == 2 && race.count() == 2 && race.ready(0, 40000) && !race.allReady() &&
            race.ready(2, 40000) && race.allReady(), "departed finishers stay ranked and do not block replay");
    race.prepare(true);
    require(race.open() && race.count() == 2 && !race.players[2].total && race.players[2].lives == 3 &&
            !race.players[2].ready && !race.rank(1), "replay clears times, votes and restores lives");
    race.join(1, "New");
    race.prepare(false);
    race.ready(0, 50000);
    race.ready(1, 50000);
    race.depart(2, 50010);
    require(race.start == 53010, "a departure between planets cannot strand ready players");
    for (int n = 2; n >= 0; --n) race.report(0, n, false, 54000 + (2-n)*1000);
    require(race.results && race.survivor == 1 && race.rank(0) == 0 && race.rank(1) == 1,
            "knockout awards the last surviving runner");
}

void challengeSockets() {
    Session host(true), a(true), b(true), c(true), extra(true);
    auto until = [&](auto condition, uint64_t timeout = 2500) {
        const auto start = SDL_GetTicks64();
        do {
            for (auto* peer : {&host, &a, &b, &c, &extra}) peer->poll();
            if (condition()) return true;
            SDL_Delay(2);
        } while (SDL_GetTicks64() - start < timeout);
        return false;
    };
    Stage stage{"Tutorial", "Hard", {}};
    std::string error;
    require(levelFileToCode("data/ours/Tutorial/Tutorial.map", stage.code, error, 1) &&
            host.hostChallenge("Race", 2, 2, 75) && a.browse(), "open a hard Challenge");
    host.publish(stage);
    require(until([&] { return !a.rooms().empty(); }) && a.rooms().front().challenge &&
            a.rooms().front().players == 1, "advertise a joinable Challenge");
    const Room room = a.rooms().front();
    require(a.join(room,"A") && until([&] { return a.playing(); }) &&
            b.join(room,"B") && until([&] { return b.playing(); }) &&
            c.join(room,"C") && until([&] { return c.playing() && a.series().count()==4 && b.series().count()==4; }) &&
            c.series().me == 3 && c.series().players[1].name == "A" && b.series().timePercent == 75 &&
            a.series().lives == 2 && a.stage().code == c.stage().code, "transfer one route and four stable slots");
    require(extra.join(room,"Extra") && until([&] { return !extra.joining(); }) && host.series().count() == 4,
            "reject a fifth player using a stale listing");
    Presence pose{};
    pose.x = 180; pose.visible = true;
    b.updatePresence(pose, false);
    require(until([&] { return a.runnerPose(2).visible && c.runnerPose(2).x == 180; }),
            "guest movement reaches other guests through the host");
    host.challengeReady(); a.challengeReady(); c.challengeReady();
    require(until([&] { return host.series().players[3].ready; }) && !host.series().start,
            "three of four votes cannot start the race");
    b.challengeReady();
    require(until([&] { return b.series().running(SDL_GetTicks64()) && c.series().running(SDL_GetTicks64()) &&
                               a.series().running(SDL_GetTicks64()); }, 4500), "four countdowns reach GO");
    c.close();
    require(until([&] { return a.series().count() == 3; }) && !host.series().open() &&
            extra.join(room,"Late") && until([&] { return !extra.joining(); }), "no replacements after GO");
    a.challengeReport(1, false);
    a.challengeReport(1, true);
    b.challengeReport(2, true);
    host.challengeReport(2, true);
    require(until([&] { return host.series().complete && b.series().players[1].split; }) &&
            !host.series().results, "surviving players finish a shared planet");
    host.challengeAdvance(stage, false);
    require(until([&] { return a.series().planet == 2 && b.series().planet == 2; }) && a.downloads() == 1 &&
            a.series().players[1].lives == 1 && !a.series().players[1].ready && !a.series().start,
            "second planet reuses cached stage bytes and requires a fresh ready check");
    host.close();
    require(until([&] { return !a.joining() && !b.joining(); }), "closing a Challenge releases every guest");
}

void simulate(SDL_Renderer* renderer) {
    LevelViewer host(renderer, {"data/ours"}), guest(renderer, {"data/ours"});
    std::string playable, error;
    require(levelFileToCode("data/ours/Resources/Map/StickmanMeadow.map", playable, error, 1),
            "encode the built-in style without the optional pack");
    const auto file = decodeLevelCode(playable).file;
    require(host.openLanLevel(file) && guest.openLanLevel(file) && guest.currentFile().empty(),
            "play the transferred level directly from memory");
    // Simulate an older course that uses an external map for its entrance.
    const auto root = host.addLevelFile("data/ours/Resources/Map/StickmanMeadow.map");
    host.addLevelFile("data/ours/Resources/Map/StickmanCave.map");
    require(host.openLevel(root), "open the source course");
    host.levelData()["SkyStageName"] = "StickmanCave";
    auto course = host.lanDocument();
    auto& bundle = course.at("MVRLanAreas");
    require(bundle.at("maps").size() == 1 && bundle["maps"][0]["name"] == "StickmanCave",
            "include only linked maps in a course");
    course["EntranceType"] = 1;
    bundle["classic"] = true;
    bundle["maps"][0]["name"] = "../other";
    require(!guest.openLanLevel(encodeBJson(course)), "reject a path in a LAN area alias");
    bundle["maps"][0]["name"] = "CommonEntrance";
    const auto decoded = decodeLevelCode(encodeLevelCode(encodeBJson(course), 1));
    require(decoded.ok && guest.openLanLevel(decoded.file), "load a multi-file course from its wire format");
    const auto generation = guest.levelGeneration();
    guest.setLanRound(true);
    guest.tick();
    require(guest.inEntranceStage() && guest.worldName() == "CommonEntrance" &&
            guest.player().classicPack() && guest.lanArea() != host.lanArea() &&
            guest.levelGeneration() == generation, "only the guest enters the linked area with classic physics");
    guest.replayLan();
    require(guest.worldName() == "StickmanMeadow" && guest.lanArea() == host.lanArea(),
            "replay returns from a linked area to the original course");
    guest.setLanRound(false);
    host.newLevel("Long run", false);
    guest.newLevel("Long run", false);
    host.startPlaytest(120, 208);
    guest.startPlaytest(120, 208);
    host.setLanRound(true);
    guest.setLanRound(true);
    PlayerInput right{};
    right.right = true;
    guest.setTestInput(right);
    const float start = host.playerX();
    for (int i = 0; i < 225; ++i) {
        guest.tick();
        host.setRemote(guest.presence());
        host.tick();
    }
    require(host.playerX() == start && guest.playerX() > start + 200 &&
            guest.cameraX() > host.cameraX(), "guest can scroll past an idle host");

    host.newLevel("Pickups", false);
    guest.newLevel("Pickups", false);
    host.startPlaytest(120, 208);
    guest.setItemAt(8, 12, 2002);
    guest.startPlaytest(120, 208);
    guest.setTestInput(right);
    for (int i = 0; i < 100 && !guest.player().big(); ++i) guest.tick();
    host.setRemote(guest.presence());
    require(guest.player().big() && !host.player().big(), "a guest mushroom cannot grow the host");
    const int lives = host.lives(), guestLives = guest.lives();
    guest.giveUpLife();
    for (int i = 0; i < 300 && guest.takeEvent() == LevelViewer::Event::None; ++i) guest.tick();
    guest.continueAfterDeath();
    require(guest.lives() == guestLives - 1 && host.lives() == lives, "only the guest loses a life");

    guest.newLevel("Doors", false);
    guest.levelData()["EventObject"] = nlohmann::json::array({
        {{"Type", 6023}, {"X", 100.0}, {"Y", 208.0}, {"PairIndex", 1}},
        {{"Type", 6023}, {"X", 300.0}, {"Y", 208.0}, {"PairIndex", 1}}});
    guest.objectsChanged();
    guest.startPlaytest(100, 208);
    guest.setTestInput({});
    guest.tick();
    PlayerInput up{};
    up.up = true;
    guest.setTestInput(up);
    guest.tick();
    guest.tick();
    host.setRemote(guest.presence());
    require(guest.playerX() == 300 && host.playerX() == 120, "a door moves the guest alone");
    guest.setLanRound(false);
    host.setLanRound(false);
    require(!host.remote().visible, "leaving removes remote avatar");

    guest.newLevel("Timed race", false);
    guest.levelData()["Time"] = 1;
    guest.levelData()["InitialLifeCount"] = -1;
    guest.startRoyale();
    guest.setRunStats(99, 100, 1000);
    require(guest.lives() == 3 && !guest.infiniteLives(), "Royale overrides stage and bonus lives");
    for (int life = 2; life >= 0; --life) {
        for (int t = 0; t < 360 && guest.lives() > life; ++t) guest.tick();
        require(guest.lives() == life, "a timeout costs exactly one life");
        for (int t = 0; t < 250 && !guest.royaleDeathComplete(); ++t) guest.tick();
        require(guest.takeEvent() == LevelViewer::Event::None && guest.royaleDeathComplete() == (life > 0),
                "only the first two timeouts allow a respawn");
        if (life) guest.continueAfterDeath();
    }
    guest.startRoyale();
    require(guest.lives() == 3 && !guest.royaleDeathComplete(), "rematch restores three lives");
    guest.setLanRound(false);
}

void exercise(SDL_Renderer* renderer) {
    Session host(true), guest(true), third(true);
    auto until = [&](auto condition, int timeout = 2500) {
        const uint64_t start = SDL_GetTicks64();
        do {
            guest.poll();
            host.poll();
            third.poll();
            if (condition()) return true;
            SDL_Delay(2);
        } while (SDL_GetTicks64() - start < uint64_t(timeout));
        return false;
    };
    require(host.host("Sam") && guest.browse(), "start isolated local host and browser");
    require(until([&] { return !guest.rooms().empty(); }) && guest.rooms().front().title == "Lobby",
            "discover an open room while the host chooses a level");
    require(guest.join(guest.rooms().front(), "Guest") && until([&] { return guest.connected(); }) &&
            !guest.playing(), "join the lobby without loading a level");
    guest.kick();
    require(until([&] { return !host.connected(); }), "leave a waiting room");
    std::string code, error;
    const char* path = "data/ours/Tutorial/Tutorial.map";
    require(levelFileToCode(path, code, error, 1), "encode real tutorial level");
    host.publish({"Tutorial", "SMB / Overworld", code});
    host.pause(true);
    require(until([&] { return guest.rooms().size() == 1 && guest.rooms()[0].title == "Tutorial"; }),
            "discover a paused stage via UDP");
    Room room = guest.rooms().front();
    require(room.host == "Sam" && room.title == "Tutorial" && room.details.find("Paused") == 0 &&
            !room.full && room.address == "127.0.0.1", "listing carries level and host details");
    Room invalid = room;
    invalid.address = "203.0.113.1";
    require(!guest.join(invalid, "Sam"), "reject nonlocal endpoints");
    require(!guest.findAddress(invalid.address) && !guest.findAddress("localhost") && guest.findAddress("127.0.0.1"),
            "direct room lookup accepts only on-link IPv4 addresses");
    require(guest.join(room, "Sam") && until([&] { return guest.playing() && host.playing(); }),
            "two players with the same name can join while paused");
    require(guest.stage().code == code && guest.downloads() == 1 && guest.peerName() == host.peerName(),
            "validated level arrives in memory");
    require(third.browse() && until([&] { return !third.rooms().empty() && third.rooms()[0].full; }) &&
            !third.join(third.rooms()[0], "Third"), "third player sees full room");
    require(third.join(room, "Third") && until([&] { return !third.joining(); }) && host.playing(),
            "stale listing cannot displace the guest");
    simulate(renderer);
    Presence pose{212.25f, 108.5f, 1, 1, 0, 3, 24, true, true, true, false};
    guest.updatePresence(pose, false);
    require(until([&] { return host.peerPose().visible; }) && host.peerPose().x == pose.x &&
            host.peerPose().character == 1 && host.peerPose().stage == 1 && host.peerPose().big,
            "guest position, form, room and character are visible without controlling the host");
    require(!host.wantsFrame() && !guest.wantsFrame(), "ordinary play never streams the screen");
    guest.finish();
    require(until([&] { return guest.finished() == 2; }), "guest finishes independently");
    guest.updatePresence({}, true);
    Frame src{320, 180, {}}, dst;
    for (int i = 0; i < src.w * src.h; ++i) src.pixels.push_back(uint16_t(i * 421));
    require(until([&] { return host.wantsFrame(); }), "ready to stream");
    host.sendFrame(src);
    require(until([&] { return guest.takeFrame(dst); }) && dst.pixels == src.pixels &&
            dst.w == src.w && dst.h == src.h, "gameplay pixels survive compressed TCP transfer");
    const std::string pcm(4096, char(45));
    host.sendAudio(pcm);
    require(until([&] { return guest.takeAudio() == pcm; }), "send game audio");
    host.pause(false);
    guest.replay();
    host.replay();
    require(!host.replayReady() && !host.votes(), "no replay during play");
    host.finish();
    require(until([&] { return guest.finished() == 3; }), "publish results");
    guest.replay();
    guest.replay();
    require(until([&] { return guest.votes() == 2; }) && !host.replayReady(), "one player cannot vote twice");
    host.replay();
    require(host.replayReady(), "both votes required");
    host.restart();
    require(until([&] { return !guest.finished() && !guest.votes(); }) && !host.replayReady(), "replay resets votes");
    host.finish();
    require(until([&] { return guest.finished() == 1; }), "host finishes independently");
    host.updatePresence({}, true);
    require(until([&] { return guest.wantsFrame(); }), "host can spectate a guest");
    guest.sendFrame(src);
    require(until([&] { return host.takeFrame(dst); }) && dst.pixels == src.pixels, "guest sends spectating frames");
    host.lobby();
    require(until([&] { return guest.connected() && !guest.playing(); }), "room stays open between stages");
    require(levelFileToCode(path, code, error, 1, "Second author"), "encode changed stage");
    host.publish({"Next stage", "Updated", code});
    require(until([&] { return guest.playing() && guest.stage().title == "Next stage"; }) &&
            guest.stage().code == code && guest.downloads() == 2, "level change keeps the connection");
    guest.kick();
    require(until([&] { return !host.connected(); }) && !host.peerPose().visible, "guest leave clears presence");
    require(guest.join(room, "Guest") && until([&] { return guest.playing(); }) && guest.downloads() == 2,
            "rejoin reuses the matching level");
    host.kick();
    require(until([&] { return !guest.joining(); }), "host can disconnect the guest");
    host.publish({"Bad", "Invalid level", "MVR1-not-a-level"});
    require(guest.join(room, "Guest") && until([&] { return !guest.joining(); }) &&
            guest.downloads() == 2 && guest.stage().code == code, "bad download cannot replace a valid level");
    require(until([&] { return !guest.rooms().empty(); }), "rediscover after disconnect");
    host.close();
    require(until([&] { return guest.rooms().empty(); }, 5200), "closed host expires from the browser");

    require(host.host("Gold", true) && until([&] { return !guest.rooms().empty() && guest.rooms()[0].royale; }),
            "Royale is advertised as a separate game mode");
    const auto challenge = guest.rooms()[0];
    require(guest.join(challenge, "Blue") && until([&] { return guest.connected(); }) &&
            guest.royale() && !guest.playing(), "runners can join a Royale lobby before a level is chosen");
    host.publish({"Sprint", "3 lives", code});
    require(until([&] { return guest.playing(); }), "load a Royale course on both devices");
    guest.readyToRace();
    require(until([&] { return host.race().ready == 2; }) && !host.race().start,
            "the host must also be ready");
    host.readyToRace();
    guest.finish();
    require(until([&] { return guest.race().running(SDL_GetTicks64()); }, 4200) && !host.finished(),
            "both clients count down before play");
    host.loseLife(2);
    guest.loseLife(2);
    require(until([&] { return guest.race().remaining[0] == 2 && host.race().remaining[1] == 2; }),
            "crossing life reports update both screens");
    host.loseLife(1);
    host.loseLife(0);
    require(until([&] { return guest.finished() == 3; }) && guest.race().winner == 2 &&
            !guest.race().byGoal && guest.race().remaining[0] == 0, "guest wins a knockout on the host's last life");
    guest.replay();
    require(until([&] { return host.votes() == 2; }) && !host.replayReady(), "one runner cannot force a rematch");
    host.replay();
    host.restart();
    require(until([&] { return !guest.finished(); }) && !guest.race().winner && !guest.race().ready &&
            guest.race().remaining[0] == 3 && guest.race().remaining[1] == 3, "rematch clears the verdict and life counts");
    host.close();
    require(until([&] { return !guest.joining(); }), "Royale host exit releases the guest");
}
} // namespace

int main() {
    SDL_SetMainReady();
    SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER)) return 1;
    SDL_Window* w = SDL_CreateWindow("LAN", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = w ? SDL_CreateRenderer(w, -1, SDL_RENDERER_SOFTWARE) : nullptr;
    int result = 0;
    try {
        require(r != nullptr, "initialize headless game renderer");
        raceRules();
        exercise(r);
        challengeRulesTest();
        challengeSockets();
    } catch (const std::exception& e) {
        std::fprintf(stderr, "FAIL  %s\n", e.what());
        result = 1;
    }
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(w);
    SDL_Quit();
    return result;
}
