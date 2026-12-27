#pragma once
#include "game/lan/Platform.h"
#if MVR_LAN
#include "game/lan/Session.h"
#include "game/lan/AudioLink.h"
#include <SDL.h>
#include <array>

namespace mvr {
class LevelViewer;
struct GameConfig;
namespace lan {

// Coordinates two local play sessions. The host chooses the level and owns the replay ballot.
class Coop {
public:
    void open(std::string name, bool canJoin, std::string character);
    void openChallenge(std::string name, std::string character, int difficulty, bool oneLife);
    bool waiting() const { return net.joining() && !guestReady; }
    bool active() const { return menu || waiting() || panel != Panel::None || spectating; }
    bool suspended() const { return active() && !(royale() && panel == Panel::Pause); }
    bool royale() const { return (net.royale() || net.challenge()) && (hosting() || guest()); }
    bool guest() const { return net.joining(); }
    bool inRound() const { return net.playing(); }
    void saveLevel() { saveCopy = true; }
    void failedLoad();
    enum class Change { None, GuestPlay, GuestReturn, HostLeave };
    bool connected() const { return net.connected(); }
    void pause();
    const char* scriptScreen() const;
    bool hosting() const { return net.hosting(); }
    Change tick(LevelViewer& viewer, bool stage, bool live, GameConfig& config, const std::string& saveDir);
    void event(const SDL_Event& e, const GameConfig& config);
    void pad(int action, bool down, int button);
    void draw(SDL_Renderer* r);
    void capture(SDL_Renderer* r, const LevelViewer& viewer);
    void resetDisplay();
    void shutdown();

private:
    enum class Panel { None, Pause, Finish, Results, Grid };
    bool hostRoyale = false;
    bool challengeMenu = false, buildCourse = false, oneLife = false, myLevels = false;
    int difficulty = 1;
    std::array<Stage, ChallengeRace::planets> course;
    Change tickChallenge(LevelViewer& viewer, GameConfig& config);
    bool makeCourse(LevelViewer& viewer, const std::string& saveDir);
    void drawChallenge(SDL_Renderer* r, float mid, float center);
    uint32_t preparedRound = 0;
    void raceTick(LevelViewer& viewer, bool live);
    void drawGrid(SDL_Renderer* r, float mid, float center, float width);
    void drawRaceHud(SDL_Renderer* r, float mid, float bottom);
    Panel panel = Panel::None;
    bool spectating = false, leave = false;
    uint8_t seenFinish = 0;
    void show(Panel page);
    void leaveGame();
    Session net;
    AudioLink audio;
    std::string localName, notice, choice, address;
    bool editingAddress = false;
    void findByAddress();
    bool guestReady = false, characterChanged = false, guestReturn = false;
    uint32_t guestRound = 0;
    void cycleCharacter(int delta);
    uint64_t generation = 0, hintUntil = 0;
    bool menu = false, canBrowse = true, wasJoined = false, saveCopy = false, published = false;
    bool wasPlaying = false;
    int selected = 0, first = 0;
    std::array<SDL_FRect, 10> hits{};
    float scale = 1;
    SDL_Texture* image = nullptr;
    int imageW = 0, imageH = 0;
    Frame frame;
    std::vector<uint32_t> source;
    void back();
    void select(int index);
    void navigate(int delta);
    void notify(std::string text);
};
} // namespace lan
} // namespace mvr
#endif
