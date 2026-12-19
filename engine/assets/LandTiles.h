#pragma once
#include <SDL.h>
#include <miniz.h>
#include <algorithm>
#include <string_view>

namespace landtiles {
// Only the two original 16x16 cells identify these old sheets. Keep custom
// replacements intact even when they reuse the same folder and file names.
inline bool candidate(std::string_view name) {
    return name.starts_with("Tile") && name.ends_with(".png");
}
inline bool repair(SDL_Surface* sheet) {
    if (!sheet || sheet->w != 256 || sheet->h != 512 || sheet->format->format != SDL_PIXELFORMAT_RGBA32 ||
        SDL_LockSurface(sheet) != 0) return false;
    auto* first = static_cast<Uint8*>(sheet->pixels) + 16 * 4;
    mz_ulong crc = MZ_CRC32_INIT;
    for (int y = 0; y < 16; ++y) crc = mz_crc32(crc, first + y * sheet->pitch, 32 * 4);
    const bool reversed = crc == 0x1114d743u || crc == 0xd0021d20u;
    if (reversed) {
        for (int y = 0; y < 16; ++y) {
            auto* row = first + y * sheet->pitch;
            std::swap_ranges(row, row + 64, row + 64);
        }
    }
    SDL_UnlockSurface(sheet);
    return reversed;
}
}
