#pragma once
// The message composer's state (Messages screen, ours): you build a message from pick-lists, never by typing (docs/server_protocol.md
// section 6 "No free text between players"). Pick a phrase, fill its slots from the word lists, or pick a stamp; message() is what would
// be sent, as ids. Logic only, so tests need no window.
#include <string>
#include <vector>
#include "game/profile/Presets.h"

namespace mvr::presets {

class Composer {
public:
    Composer() { selectPhrase(0); }
    int phraseIndex() const { return phrase_; }  // index into phrases()
    int slotCount() const;                       // slots of the chosen phrase (0 for a stamp)
    int slotWord(int slot) const;                // the chosen word's index in wordsOf(list of that slot)
    int stamp() const { return stamp_; }         // index into stamps(), or -1 when a phrase is chosen
    bool stampMode() const { return stamp_ >= 0; }

    void selectPhrase(int index);  // clamps; words start at the first of each list
    void selectStamp(int index);
    void cycleWord(int slot, int dir);  // dir +1 / -1, wraps

    Message message() const;     // what would be sent (valid by construction)
    std::string preview() const;  // the text the other player sees

private:
    int phrase_ = 0, stamp_ = -1;
    int words_[4] = {0, 0, 0, 0};
};

}  // namespace mvr::presets
