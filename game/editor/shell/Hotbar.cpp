#include "game/editor/shell/Hotbar.h"
#include <algorithm>

namespace mvr {

using nlohmann::json;

Hotbar::Hotbar() {
    // A new player's first bar (the mockup's): Ground, Brick, ? Block, Coin, Super Mushroom, Goomba, Koopa, Pipe, then Recent.
    const int defaults[] = {121, 1, 2, 2001, 2002, 3001, 3002, 1001};
    for (size_t i = 0; i < std::size(defaults); ++i) bars_[0][i] = {defaults[i], true};
}

void Hotbar::setShown(int n) {
    shown_ = std::clamp(n, 6, kMaxSlots);
    current_ = std::clamp(current_, 0, shown_ - 1);
}

void Hotbar::setBar(int b) {
    bar_ = ((b % kBars) + kBars) % kBars;
    current_ = std::clamp(current_, 0, shown_ - 1);
}

void Hotbar::select(int i) { current_ = ((i % shown_) + shown_) % shown_; }
void Hotbar::cycle(int dir) { select(current_ + dir); }

int Hotbar::use(int type) {
    if (type == 0) return current_;
    for (int i = 0; i < shown_; ++i)
        if (slot(i).type == type) { current_ = i; return i; }
    // Recent: the newest in the first recent slot, the others move right (pinned slots stay put).
    std::vector<int> recent;
    for (int i = shown_ - kRecent; i < shown_; ++i)
        if (!slot(i).pinned) recent.push_back(i);
    if (recent.empty()) {  // every slot pinned: replace the current one
        at(current_) = {type, false};
        return current_;
    }
    for (size_t k = recent.size() - 1; k > 0; --k) at(recent[k]) = at(recent[k - 1]);
    at(recent[0]) = {type, false};
    current_ = recent[0];
    return current_;
}

void Hotbar::put(int i, int type) {
    if (i < 0 || i >= kMaxSlots) return;
    for (int k = 0; k < kMaxSlots; ++k)
        if (k != i && slot(k).type == type) at(k) = {};
    at(i) = {type, type != 0};
    current_ = std::min(i, shown_ - 1);
}

void Hotbar::clear(int i) {
    if (i >= 0 && i < kMaxSlots) at(i) = {};
}

void Hotbar::swap(int a, int b) {
    if (a < 0 || b < 0 || a >= kMaxSlots || b >= kMaxSlots || a == b) return;
    std::swap(at(a), at(b));
    at(a).pinned = at(a).type != 0;
    at(b).pinned = at(b).type != 0;
    if (current_ == a) current_ = b;
    else if (current_ == b) current_ = a;
}

json Hotbar::save() const {
    json bars = json::array();
    for (const auto& b : bars_) {
        json slots = json::array();
        for (const Slot& s : b) slots.push_back(json::array({s.type, s.pinned}));
        bars.push_back(slots);
    }
    return json{{"Bars", bars}, {"Bar", bar_}, {"Slot", current_}};
}

void Hotbar::load(const json& j) {
    if (!j.is_object() || !j.contains("Bars") || !j["Bars"].is_array()) return;
    for (size_t b = 0; b < bars_.size() && b < j["Bars"].size(); ++b) {
        const json& slots = j["Bars"][b];
        if (!slots.is_array()) continue;
        for (size_t i = 0; i < bars_[b].size() && i < slots.size(); ++i)
            if (slots[i].is_array() && slots[i].size() == 2 && slots[i][0].is_number_integer())
                bars_[b][i] = {slots[i][0].get<int>(), slots[i][1].is_boolean() && slots[i][1].get<bool>()};
    }
    setBar(j.value("Bar", 0));
    select(j.value("Slot", 0));
}

}  // namespace mvr
