#pragma once
// Little-endian reads for our own binary files (the data pack written by tools/make_pack.py with struct '<').
// Byte by byte, so the result is the same on little-endian CPUs (PC, 3DS, Android) and big-endian PowerPC (Wii, Wii U),
// where a plain memcpy into an integer gives the bytes in the wrong order. constexpr so tests can check it at compile time.
#include <cstddef>
#include <cstdint>

namespace mvr {

template <class T> constexpr T readLE(const uint8_t* p) {
    uint64_t v = 0;
    for (size_t i = 0; i < sizeof(T); ++i) v |= static_cast<uint64_t>(p[i]) << (8 * i);
    return static_cast<T>(v);
}

// Reads a T and moves `p` past it.
template <class T> constexpr T readLEAdvance(const uint8_t*& p) {
    const T v = readLE<T>(p);
    p += sizeof(T);
    return v;
}

}  // namespace mvr
