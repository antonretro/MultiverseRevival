// Little-endian decoding used by the data pack (engine/platform/LittleEndian.h, engine/platform/Vfs.cpp).
// The static_asserts run in the compiler, so building this file for the Wii (devkitPPC, big-endian) checks it there too:
//   powerpc-eabi-g++ -std=gnu++20 -fsyntax-only -I. tests/endian_test.cpp
// Run: build/mvr_endian_tests   (exit code 0 = all passed)
#include <cstdio>
#include <cstring>
#include "engine/platform/LittleEndian.h"

using mvr::readLE;

namespace {
// The bytes tools/make_pack.py writes for struct.pack('<HIQ', 0x1234, 0x89ABCDEF, 0x0102030405060708).
constexpr uint8_t kBuf[] = {0x34, 0x12, 0xEF, 0xCD, 0xAB, 0x89, 0x08, 0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01};
static_assert(readLE<uint16_t>(kBuf) == 0x1234, "u16 little-endian");
static_assert(readLE<uint32_t>(kBuf + 2) == 0x89ABCDEFu, "u32 little-endian");
static_assert(readLE<uint64_t>(kBuf + 6) == 0x0102030405060708ull, "u64 little-endian");
static_assert(readLE<uint8_t>(kBuf + 1) == 0x12, "u8");
constexpr bool advances() {
    const uint8_t* p = kBuf;
    const uint16_t a = mvr::readLEAdvance<uint16_t>(p);
    const uint32_t b = mvr::readLEAdvance<uint32_t>(p);
    return a == 0x1234 && b == 0x89ABCDEFu && p == kBuf + 6;
}
static_assert(advances(), "readLEAdvance moves past the value");
}  // namespace

int main() {
    int failures = 0;
    // The same at run time (a buffer the compiler can't see through).
    uint8_t buf[sizeof kBuf];
    std::memcpy(buf, kBuf, sizeof buf);
    volatile size_t off = 6;
    if (readLE<uint64_t>(buf + off) != 0x0102030405060708ull) { std::printf("FAIL: u64 at run time\n"); ++failures; }
    else std::printf("ok:   u64 little-endian at run time\n");
    if (readLE<uint32_t>(buf + 2) != 0x89ABCDEFu) { std::printf("FAIL: u32 at run time\n"); ++failures; }
    else std::printf("ok:   u32 little-endian at run time\n");
    std::printf(failures ? "\n%d FAILED\n" : "\nall passed\n", failures);
    return failures ? 1 : 0;
}
