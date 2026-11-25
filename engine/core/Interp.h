#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <unordered_map>
#include <vector>

namespace mvr {

// Draw-time interpolation between the last two 60 Hz ticks (ours). The game logic never reads any of this: it only
// moves where things are DRAWN on frames between ticks (144 Hz screens, Options > Frame rate), so physics are the same
// with it on or off.
//
// Drawn position = prev + (cur - prev) * alpha = cur + offset, offset = (prev - cur) * (1 - alpha).
// A step longer than kSnapPx in one tick is a teleport (warp, pipe, respawn, a new object reusing a slot): drawn where
// it is now, never slid across the screen.
inline constexpr double kSnapPx = 32.0;

inline void interpOffset(double prevX, double prevY, double curX, double curY, double alpha, double& ox, double& oy) {
    ox = oy = 0;
    if (std::isnan(prevX) || std::isnan(prevY)) return;
    const double dx = prevX - curX, dy = prevY - curY;
    if (std::fabs(dx) > kSnapPx || std::fabs(dy) > kSnapPx) return;
    const double k = 1.0 - std::clamp(alpha, 0.0, 1.0);
    ox = dx * k;
    oy = dy * k;
}

// Previous-tick positions for whole object lists, without a field in every object class: save(list) at the start of a
// tick records each element's position by index; offset(list, element) finds the element's index from its address.
// When the list changed size during the tick (something spawned or was removed, so indices may have shifted) or moved
// in memory, that list is drawn without interpolation for that one tick (snap) rather than mixing objects up.
class Interpolator {
public:
    template <class V>
    void save(const V& list) {
        Entry& e = lists_[static_cast<const void*>(&list)];
        e.data = list.empty() ? nullptr : static_cast<const void*>(list.data());
        e.size = list.size();
        e.xy.resize(list.size() * 2);
        for (size_t i = 0; i < list.size(); ++i) {
            float x = 0, y = 0;
            pos(list[i], x, y);
            e.xy[i * 2] = x;
            e.xy[i * 2 + 1] = y;
        }
    }
    template <class V, class T>
    void offset(const V& list, const T& item, double alpha, double& ox, double& oy) const {
        ox = oy = 0;
        const auto it = lists_.find(static_cast<const void*>(&list));
        if (it == lists_.end() || list.empty()) return;
        const Entry& e = it->second;
        if (e.data != static_cast<const void*>(list.data()) || e.size != list.size()) return;
        const T* first = &list[0];
        if (&item < first || &item >= first + list.size()) return;
        const size_t i = static_cast<size_t>(&item - first);
        float x = 0, y = 0;
        pos(item, x, y);
        interpOffset(e.xy[i * 2], e.xy[i * 2 + 1], x, y, alpha, ox, oy);
    }
    void clear() { lists_.clear(); }

    // An element's position: x()/y() methods, x/y fields, or its body's (an object wrapping another).
    template <class T>
    static void pos(const T& t, float& x, float& y) {
        if constexpr (requires { t.body.x(); t.body.y(); }) {
            x = static_cast<float>(t.body.x());
            y = static_cast<float>(t.body.y());
        } else if constexpr (requires { t.x(); t.y(); }) {
            x = static_cast<float>(t.x());
            y = static_cast<float>(t.y());
        } else {
            x = static_cast<float>(t.x);
            y = static_cast<float>(t.y);
        }
    }

private:
    struct Entry {
        const void* data = nullptr;
        size_t size = 0;
        std::vector<float> xy;
    };
    std::unordered_map<const void*, Entry> lists_;
};

}  // namespace mvr
