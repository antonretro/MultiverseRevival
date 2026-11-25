#pragma once
// Section timers for the 3DS benchmark (platform/3ds/N3dsBench.cpp); nothing on other platforms. Ours.
//   MVR_PROF(3, "tiles");   // adds the time to the end of the enclosing scope to slot 3
#ifdef __3DS__
#include <SDL.h>

namespace mvr::prof {
constexpr int kSlots = 24;
struct Slot { const char* name = nullptr; double ms = 0; };
inline Slot* slots() {
    static Slot s[kSlots];
    return s;
}
struct Scope {
    int slot;
    Uint64 t0;
    Scope(int i, const char* name) : slot(i), t0(SDL_GetPerformanceCounter()) { slots()[i].name = name; }
    ~Scope() {
        slots()[slot].ms += static_cast<double>(SDL_GetPerformanceCounter() - t0) * 1000.0 / static_cast<double>(SDL_GetPerformanceFrequency());
    }
};
// An open section that is not a C++ scope (MVR_PROF_BEGIN / MVR_PROF_END).
inline Uint64& startOf(int i) {
    static Uint64 t[kSlots] = {};
    return t[i];
}
inline void begin(int i, const char* name) {
    slots()[i].name = name;
    startOf(i) = SDL_GetPerformanceCounter();
}
inline void end(int i) {
    slots()[i].ms += static_cast<double>(SDL_GetPerformanceCounter() - startOf(i)) * 1000.0 / static_cast<double>(SDL_GetPerformanceFrequency());
}
}  // namespace mvr::prof
#define MVR_PROF_CAT2(a, b) a##b
#define MVR_PROF_CAT(a, b) MVR_PROF_CAT2(a, b)
#define MVR_PROF(slot, name) ::mvr::prof::Scope MVR_PROF_CAT(mvrProf_, __LINE__)(slot, name)
#define MVR_PROF_BEGIN(slot, name) ::mvr::prof::begin(slot, name)
#define MVR_PROF_END(slot) ::mvr::prof::end(slot)
#else
#define MVR_PROF(slot, name) ((void)0)
#define MVR_PROF_BEGIN(slot, name) ((void)0)
#define MVR_PROF_END(slot) ((void)0)
#endif
