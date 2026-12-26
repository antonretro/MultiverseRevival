#pragma once
#include <algorithm>
#include <vector>

namespace mvr {

// 6014 Loop Handler and 6015 Loop Flag (LoopFlag.h): the "wrong way" maze of the castles (SMB 4-4). Walk through a Loop
// Handler without having touched enough Loop Flags and the level loops: the content after the handler becomes the content
// of page NextPage.
// Original: LoopHandler (EventFactory 0x177e = 6014) ctor @ 0x00599840, properties vf2 @ 0x00599950, box vf232 @ 0x00599a70,
// touch step vf32 @ 0x00599aa0, editor draw vf42 @ 0x00599bf0; LoopFlag (0x177f = 6015) ctor @ 0x0059b2b0, find handler
// vf49 @ 0x0059b370, touch step vf32 @ 0x0059b4b0, FUN_00599e10 adds a flag to a handler's list; the page cut is stage
// FUN_0049bb70 (v5.22). Status: confirmed unless marked.
//   properties   NextPage (default -1 = the handler does nothing), RequiredCorrectWayCount (default 0); Index: the
//                Loop Flags with that GateIndex belong to it                                                         (Demo 2.1)
//   box          48 x 48, anchored bottom-centre                                                                      (size confirmed, anchor [I])
//   touch        when Mario's box overlaps it and its 36-tick cooldown is 0:                                          (confirmed)
//                  needs >= 1 and it holds >= needs flags   -> he passes, cooldown 36
//                  needs 0, or too few flags                -> the loop, cooldown 36, flag list emptied
//                  needs < 0                                -> never loops
//   loop         the stage cuts pages: everything after the handler's page (x / 256) is replaced by the content from
//                NextPage on, a shift of (NextPage - (page + 1)) * 256 px. We move Mario by that and leave the world as it
//                is (identical when the maze repeats)                                                     (cut confirmed, the move is ours)
class LoopHandler {
public:
    LoopHandler(float x, float y, int nextPage, int required, int index = 0) : x_(x), y_(y), nextPage_(nextPage), required_(required), index_(index) {}
    int index() const { return index_; }

    // One tick. touching: Mario overlaps the box. Returns true on the tick the level loops.
    bool tick(bool touching) {
        bool loop = false;
        if (touching && cooldown_ == 0 && nextPage_ != -1) {
            cooldown_ = kCooldown;
            if (required_ >= 1 && static_cast<int>(flags_.size()) >= required_) {
                // the right way: he passes
            } else if (required_ >= 0) {
                loop = true;
                flags_.clear();
            }
        }
        if (cooldown_ > 0) --cooldown_;
        return loop;
    }
    // Pixels Mario moves when it loops.
    float shift() const { return static_cast<float>(nextPage_ - (page() + 1)) * 256.0f; }
    int page() const { return static_cast<int>(x_ / 256.0f); }
    bool addFlag(int flagId) {
        if (std::find(flags_.begin(), flags_.end(), flagId) != flags_.end()) return false;
        flags_.push_back(flagId);
        return true;
    }
    void clearFlags() { flags_.clear(); }  // 6060 LoopResetter (LoopResetter.h)
    int flagCount() const { return static_cast<int>(flags_.size()); }
    int required() const { return required_; }
    int nextPage() const { return nextPage_; }
    float x() const { return x_; }
    float y() const { return y_; }
    bool touches(float l, float t, float r, float b) const { return l <= x_ + 24 && x_ - 24 <= r && t <= y_ && y_ - 48 <= b; }
    static constexpr int kCooldown = 0x24;

private:
    float x_, y_;
    int nextPage_, required_, index_ = 0;
    int cooldown_ = 0;
    std::vector<int> flags_;
};

}  // namespace mvr
