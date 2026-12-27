#pragma once
#include "game/lan/Presence.h"
#include "game/lan/Royale.h"
#include "game/lan/ChallengeRace.h"

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace mvr::lan {

// One trusted, on-link peer. No relay or account. The host owns stage selection and round transitions.
// Every socket is nonblocking. poll() is called even if the stage is paused.
struct Room {
    std::string address, host, title, details, id;
    bool full = false, royale = false;
    uint64_t seen = 0;
    bool challenge = false, racing = false;
    int players = 1;
};

struct Frame {
    int w = 0, h = 0;
    std::vector<uint16_t> pixels; // RGB565, game viewport only
};

struct Stage {
    std::string title, details, code; // MVR1, including sub-stages and embedded images
};

class Session {
public:
    static constexpr int port = 41761;
    explicit Session(bool loopbackOnly = false);
    ~Session();
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    bool host(std::string name, bool royale = false);
    bool hostChallenge(std::string name, int difficulty, int lives, int timePercent);
    bool challenge() const;
    const ChallengeRace& series() const;
    Presence runnerPose(int slot) const;
    void challengeReady();
    void challengeReport(int lives, bool goal);
    void challengeAdvance(Stage stage, bool replay);
    bool royale() const;
    const Royale& race() const;
    void readyToRace();
    void loseLife(int remaining);
    bool browse();
    bool findAddress(const std::string& ip);
    std::string localAddresses() const;
    bool oldVersionSeen() const;
    bool join(const Room& room, std::string name);
    void close();
    void kick();
    void poll();
    void publish(Stage stage);
    void lobby();
    void pause(bool paused); // host status only, never closes the room
    void updatePresence(Presence pose, bool watching);
    Presence peerPose() const;
    uint32_t round() const;
    void finish();
    void restart();
    bool streaming() const;
    bool watching() const;
    uint8_t finished() const;
    uint8_t votes() const;
    void replay();
    bool replayReady() const;
    bool wantsFrame() const;
    void sendFrame(const Frame& frame);
    bool takeFrame(Frame& frame);
    void sendAudio(std::string_view pcm);
    std::string takeAudio();

    bool hosting() const;
    bool connected() const;
    bool joining() const;
    bool playing() const;
    const std::vector<Room>& rooms() const;
    const std::string& peerName() const;
    const std::string& status() const;
    const Stage& stage() const;
    uint64_t downloads() const;

private:
    const bool loopbackOnly;
    struct State;
    std::unique_ptr<State> s;
};

} // namespace mvr::lan
