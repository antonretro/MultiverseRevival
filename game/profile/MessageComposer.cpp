#include "game/profile/MessageComposer.h"
#include <algorithm>

namespace mvr::presets {

int Composer::slotCount() const {
    if (stampMode()) return 0;
    return static_cast<int>(phrases()[static_cast<size_t>(phrase_)].slots.size());
}

int Composer::slotWord(int slot) const { return slot >= 0 && slot < 4 ? words_[slot] : 0; }

void Composer::selectPhrase(int index) {
    phrase_ = std::clamp(index, 0, static_cast<int>(phrases().size()) - 1);
    stamp_ = -1;
    for (int& w : words_) w = 0;
}

void Composer::selectStamp(int index) { stamp_ = std::clamp(index, 0, static_cast<int>(stamps().size()) - 1); }

void Composer::cycleWord(int slot, int dir) {
    if (stampMode() || slot < 0 || slot >= slotCount()) return;
    const int n = static_cast<int>(wordsOf(phrases()[static_cast<size_t>(phrase_)].slots[static_cast<size_t>(slot)]).size());
    if (n <= 0) return;
    words_[slot] = ((words_[slot] + dir) % n + n) % n;
}

Message Composer::message() const {
    Message m;
    if (stampMode()) {
        m.stamp = stamps()[static_cast<size_t>(stamp_)].id;
        return m;
    }
    const Phrase& p = phrases()[static_cast<size_t>(phrase_)];
    m.phrase = p.id;
    for (size_t i = 0; i < p.slots.size(); ++i) m.words.push_back(wordsOf(p.slots[i])[static_cast<size_t>(words_[i])]->id);
    return m;
}

std::string Composer::preview() const { return render(message()); }

}  // namespace mvr::presets
