#include "game/objects/SpeechPoint.h"
#include <algorithm>

namespace mvr {

SpeechPoint::SpeechPoint(float feetX, float feetY, int widthTiles, int heightTiles, std::string message, int speechType,
                         bool showHint, bool repeat, int delay, bool pauseGame)
    : x_(feetX), y_(feetY), w_(std::max(1, widthTiles)), h_(std::max(1, heightTiles)), type_(speechType), hint_(showHint),
      repeat_(repeat), pause_(pauseGame), delay_(std::max(1, delay)) {
    // The level text spells new lines as a backslash + n.
    for (size_t i = 0; i < message.size(); ++i) {
        if (message[i] == '\\' && i + 1 < message.size() && message[i + 1] == 'n') { text_ += '\n'; ++i; }
        else text_ += message[i];
    }
}

bool SpeechPoint::tick(bool touching, bool pressToTalk, bool pressed) {
    if (gone_) return false;
    bool started = false;
    touching_ = touching;
    // Press to talk (ours): wait for a press while touching; a PauseGame point (the level's cutscene) still starts on touch.
    if (touching && !active_ && (!pressToTalk || cutscene() || pressed)) {
        active_ = true;
        started = true;
        shown_ = 0;
        wait_ = delay_;
        doneTicks_ = 0;
        pausing_ = pause_ && !repeat_;
    }
    if (!active_) return false;
    if (!done() && --wait_ <= 0) {
        const char c = text_[shown_++];
        wait_ = delay_;
        switch (c) {
            case '\n': wait_ += 10; break;
            case '!': wait_ += 12; break;
            case ',': wait_ += 8; break;
            case '.': wait_ += 6; break;
            case '?': wait_ += 16; break;
            default: break;
        }
    }
    if (done() && pausing_ && ++doneTicks_ >= 90) pausing_ = false;
    if (!touching && !pausing_ && done()) {
        if (repeat_) active_ = false;
        else { active_ = false; gone_ = true; }
    }
    return started;
}

}  // namespace mvr
