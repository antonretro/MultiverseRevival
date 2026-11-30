#pragma once
#include <array>
#include <vector>
#include <nlohmann/json.hpp>

namespace mvr {

// The Mario Maker 1-style selection toolbar (docs/ui_design_system.md 14.3b): numbered slots of palette types, the
// last three filled automatically with recent brushes (unless something is pinned there), four saved bars.
// Pure state, saved in MyLevels/editor_ui.json ("Hotbar"); drawn and clicked by the editor shell (EditorShell.cpp).
class Hotbar {
public:
    static constexpr int kMaxSlots = 12;  // 10 shown at 720p, 12 at 1080p+, 8 on the 3DS
    static constexpr int kBars = 4;
    static constexpr int kRecent = 3;     // the last shown slots are Recent

    struct Slot {
        int type = 0;         // palette type, 0 = empty
        bool pinned = false;  // put there by hand: Recent never replaces it
    };

    Hotbar();
    void setShown(int n);  // slots shown (8..12); Recent stays the last three of them
    int shown() const { return shown_; }

    int bar() const { return bar_; }
    void setBar(int b);
    int current() const { return current_; }
    void select(int slot);         // also wraps
    void cycle(int dir);           // L / R, Ctrl+wheel
    const Slot& slot(int i) const { return bars_[static_cast<size_t>(bar_)][static_cast<size_t>(i)]; }
    int currentType() const { return slot(current_).type; }
    bool isRecentSlot(int i) const { return i >= shown_ - kRecent && i < shown_ && !slot(i).pinned; }

    // A brush was armed (from anywhere): select its slot when the bar has it, else put it in the Recent slots
    // (newest first) and select it there. Returns the slot.
    int use(int type);
    // Drag onto a slot (inventory, palette, eyedropper): pins it there; a copy elsewhere on the bar is cleared.
    void put(int slot, int type);
    void clear(int slot);          // dragged off the bar (it puffs)
    void swap(int a, int b);       // drag to reorder

    nlohmann::json save() const;
    void load(const nlohmann::json& j);

private:
    std::array<std::array<Slot, kMaxSlots>, kBars> bars_{};
    int bar_ = 0, current_ = 0, shown_ = 10;
    Slot& at(int i) { return bars_[static_cast<size_t>(bar_)][static_cast<size_t>(i)]; }
};

}  // namespace mvr
