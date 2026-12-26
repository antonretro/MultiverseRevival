#pragma once
// The card game: three rows with a third of a picture each slide past, a jump press stops the next row, and three thirds of the same
// picture win lives: Mushroom 2, Fire Flower 3, Star 5 (Super Mario Bros. 3's Spade Panel).
// The original has the screen (GameStateMiniGame, state 0x3b), the art (MiniGame1.png / .sprite) and the sounds (LineUpStop,
// NotCorrect), but the game inside was never written, so the timing and speeds here are ours [ours]. A character offers it
// ("MVRCardGame", NonPlayerCharacter.h); the stage waits meanwhile.
#include <array>
#include <cstdint>
#include <cstdlib>

namespace mvr {

class PictureMatch {
public:
    enum Picture { Mushroom = 0, Flower = 1, Star = 2 };
    enum class Event { None, RowStopped, Won, Lost, Closed };
    static constexpr int kStep = 117;            // px between two pictures in a row
    static constexpr int kLoop = kStep * 3;
    static constexpr int kPanelW = 234, kPanelH = 162, kEdge = 5;       // frame 0 of MiniGame1.sprite and its border
    static constexpr std::array<int, 3> kRowTop{21, 60, 113}, kRowH{39, 53, 20};  // the rows on the panel, from the sheet's own guide
    static constexpr std::array<int, 3> kSpeed{4, -5, 6};
    static constexpr int kOpenTicks = 12, kJudgeTicks = 24, kResultTicks = 100;

    void start(uint32_t seed) {
        on_ = true;
        clock_ = result_ = 0;
        row_ = 0;
        stopping_ = false;
        lives_ = 0;
        held_ = true;  // the press that closed the talk does not count
        for (int i = 0; i < 3; ++i) {
            seed = seed * 1664525u + 1013904223u;
            pos_[static_cast<size_t>(i)] = static_cast<int>((seed >> 16) % static_cast<uint32_t>(kLoop));
        }
    }
    void close() { on_ = false; }
    bool on() const { return on_; }
    int row() const { return row_; }           // the row the next press stops; 3 = all stand
    int lives() const { return lives_; }       // won; 0 = none
    bool judged() const { return result_ > kJudgeTicks; }
    float open() const { return clock_ >= kOpenTicks ? 1.0f : static_cast<float>(clock_) / kOpenTicks; }
    static int livesFor(int picture) { return picture == Mushroom ? 2 : picture == Flower ? 3 : 5; }

    Event tick(bool jump) {
        if (!on_) return Event::None;
        const bool press = jump && !held_;
        held_ = jump;
        ++clock_;
        Event out = Event::None;
        for (int i = row_; i < 3; ++i) {
            int& p = pos_[static_cast<size_t>(i)];
            const int v = kSpeed[static_cast<size_t>(i)];
            if (i == row_ && stopping_) {  // on to the next picture, then it stands
                const int rest = v > 0 ? (kStep - p % kStep) % kStep : p % kStep;
                if (rest <= std::abs(v)) {
                    p = wrap(p + (v > 0 ? rest : -rest));
                    stopping_ = false;
                    ++row_;
                    out = Event::RowStopped;
                    break;  // the others move on next tick
                }
            }
            p = wrap(p + v);
        }
        if (row_ < 3) {
            if (press && clock_ > kOpenTicks && !stopping_ && out == Event::None) stopping_ = true;
            return out;
        }
        ++result_;
        if (result_ == kJudgeTicks + 1) {
            if (picture(0) == picture(1) && picture(1) == picture(2)) lives_ = livesFor(picture(0));
            return lives_ > 0 ? Event::Won : Event::Lost;
        }
        if (result_ > kJudgeTicks + 20 && (press || result_ > kJudgeTicks + kResultTicks)) {
            on_ = false;
            return Event::Closed;
        }
        return out;
    }
    // The picture nearest the middle of a row.
    int picture(int row) const { return (pos_[static_cast<size_t>(row)] + kStep / 2) / kStep % 3; }
    // Where a picture's middle is, in px from the panel's middle (-kLoop / 2 .. kLoop / 2).
    int offset(int row, int pic) const {
        int d = pic * kStep - pos_[static_cast<size_t>(row)];
        while (d > kLoop / 2) d -= kLoop;
        while (d < -kLoop / 2) d += kLoop;
        return d;
    }

private:
    static int wrap(int p) { return (p % kLoop + kLoop) % kLoop; }
    bool on_ = false, stopping_ = false, held_ = false;
    int clock_ = 0, result_ = 0, row_ = 0, lives_ = 0;
    std::array<int, 3> pos_{};
};

}  // namespace mvr
