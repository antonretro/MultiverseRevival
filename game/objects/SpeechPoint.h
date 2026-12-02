#pragma once
#include <string>

namespace mvr {

// 6043 Speech Point: touching it types a message out in a speech bubble.
// Original: SpeechPoint (v7.8 class name; props vf2 @ 0x00461600, runtime vf38 @ 0x004619e0, draw vf48 @ 0x00461d00,
// bubble FUN_00462350 / FUN_00462580 / FUN_004627b0, panel FUN_00575e60) and GameStateSpeech (0x21) @ 0x006385c0 /
// 0x006386a0. Demo 2.1: event factory case 0x179b.
//   properties   Width, Height (tiles), Message ("\n" = new line), SpeechType 0/1/2, ShowHint, Repeat,
//                DelayForEachCharacter (min 1), PauseGame                                               (confirmed)
//   defaults     Width 1, Height 1, ShowHint on, Repeat off, Delay 4, PauseGame off                     (inferred)
//   area         x ± Width * 8, y - Height * 16 .. y                                                   (confirmed)
//   trigger      touch only (no button)                                                                (confirmed)
//   typing       one character per Delay ticks; after a character extra ticks: new line +10, '!' +12,
//                ',' +8, '.' +6, '?' +16                                                               (confirmed)
//   PauseGame    (and not Repeat): GameStateSpeech freezes the world; it ends 90 ticks after the text
//                is fully shown                                                                        (confirmed)
//   leaving      once done and Mario is no longer touching it: removed unless Repeat                    (confirmed)
//   bubble       Etc.sprite 9-slice frames 0x25..0x2d, tail 0x2f (type 0) / 0x2e (types 1, 2), type 2 at
//                scale 2; hint icon Etc 0x30; text wraps at 200 px, colour 0xFF2E2E4B                    (confirmed)
class SpeechPoint {
public:
    SpeechPoint(float feetX, float feetY, int widthTiles, int heightTiles, std::string message, int speechType = 0,
                bool showHint = true, bool repeat = false, int delay = 4, bool pauseGame = false);

    bool contains(float x, float y) const { return x >= x_ - w_ * 8.0f && x <= x_ + w_ * 8.0f && y >= y_ - h_ * 16.0f && y <= y_; }
    // One stage tick with whether Mario touches the area. Returns true on the tick it starts talking.
    // pressToTalk (Options > Game > Dialogue, ours): it starts only on `pressed` (a fresh Up / a tap), except a cutscene.
    bool tick(bool touching, bool pressToTalk = false, bool pressed = false);
    // PauseGame without Repeat: the level's own cutscene (GameStateSpeech), always automatic.
    bool cutscene() const { return pause_ && !repeat_; }
    // Waiting for the press-to-talk press: Mario touches it, nothing shown yet (the talk prompt shows over it).
    bool waitingForPress() const { return touching_ && !active_ && !gone_ && !cutscene(); }

    bool active() const { return active_; }        // bubble shown
    bool done() const { return shown_ >= text_.size(); }
    bool gone() const { return gone_; }
    // Whole-world pause (GameStateSpeech): true while talking with PauseGame and not Repeat, until 90 ticks after done.
    bool pausing() const { return pausing_; }
    std::string visibleText() const { return text_.substr(0, shown_); }
    const std::string& text() const { return text_; }
    int speechType() const { return type_; }
    bool showHint() const { return hint_; }
    float x() const { return x_; }
    float y() const { return y_; }
    float top() const { return y_ - h_ * 16.0f; }

private:
    float x_, y_;
    int w_, h_;
    std::string text_;
    int type_;
    bool hint_, repeat_, pause_;
    int delay_;
    bool active_ = false, gone_ = false, pausing_ = false, touching_ = false;
    size_t shown_ = 0;
    int wait_ = 0, doneTicks_ = 0;
};

}  // namespace mvr
