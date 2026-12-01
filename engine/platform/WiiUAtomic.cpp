// Wii U only: 64-bit atomic load / store for std::atomic<int64_t> (engine/audio/Audio.cpp). The Wii U's 32-bit
// PowerPC has no 8-byte atomic instructions, so GCC calls __atomic_load_8 / __atomic_store_8 from libatomic, which
// devkitPPC does not ship. These do the same under one small spinlock (a 4-byte exchange, native on PowerPC). Only
// plain loads and stores are needed today; add more __atomic_*_8 helpers here if the linker asks for them.
// tools/build_wiiu.py compiles every engine/**/*.cpp; the desktop, Android and 3DS builds don't use this file.
#if defined(__WIIU__) || defined(__WII__)  // the Wii's Broadway is the same 32-bit PowerPC family
#include <cstdint>

namespace {
volatile int g_lock = 0;
void lock() {
    while (__atomic_exchange_n(&g_lock, 1, __ATOMIC_ACQUIRE)) {
    }
}
void unlock() { __atomic_store_n(&g_lock, 0, __ATOMIC_RELEASE); }
}  // namespace

extern "C" {
uint64_t __atomic_load_8(const volatile void* p, int) {
    lock();
    const uint64_t v = *static_cast<const volatile uint64_t*>(p);
    unlock();
    return v;
}
void __atomic_store_8(volatile void* p, uint64_t v, int) {
    lock();
    *static_cast<volatile uint64_t*>(p) = v;
    unlock();
}
}
#endif
