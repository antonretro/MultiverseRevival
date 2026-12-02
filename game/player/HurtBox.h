#pragma once
// Mario's enemy / hurt box per style family (ours, numbers from the real games' disassemblies; docs/hitbox_audit.md,
// "Hurt box"). The terrain box (Player::height(), kHalfWidth) stays the Multiverse one so levels play the same; only
// contact with enemies, hazards and enemy shots uses this smaller box, as SMB1 / SMB3 / SMW do. The box is centred on
// Mario's x and its bottom stays at his feet (stomps keep working the same); `top` is how far above the feet it reaches.
#include <algorithm>
#include <string>

namespace mvr::hurtbox {

enum class Family { SMB1, SMB3, SMW, Default };

struct Box { float halfWidth = 6, top = 16; };

// SMB3 / SMW physics styles use their game's box; the other NES / Game Boy styles (SMB, Lost Levels, All-Stars, SML,
// Mario Maker SMB) use SMB1's; everything else (NSMB, HD, Odyssey, arcade / custom styles) uses Default.
inline Family familyFor(const std::string& style, int physicsMode) {
    if (physicsMode == 1) return Family::SMB3;
    if (physicsMode == 2) return Family::SMW;
    auto starts = [&](const char* p) { return style.rfind(p, 0) == 0; };
    if (starts("SMB") || starts("SMAS") || starts("SML") || starts("MegaSMM")) return Family::SMB1;
    return Family::Default;
}

// terrainH = Player::height() right now (already the crouch height while ducking). Never taller than the terrain box.
inline Box forPlayer(Family f, bool big, bool crouching, float terrainH) {
    Box b;
    switch (f) {
    case Family::SMB1:  // BoundBoxCtrlData rows 0 / 1 / 2 (smbdis.asm 12766-12769): big 12x24, small 10x12, big crouch 12x12
        b = !big ? Box{5, 12} : crouching ? Box{6, 12} : Box{6, 24};
        break;
    case Family::SMB3:  // Player_BoundBox (prg000.asm 5190-5193): small / ducking 8 wide, top 15; big 10 wide, top 27
        b = (!big || crouching) ? Box{4, 15} : Box{5, 27};
        break;
    case Family::SMW:  // MairoClipDispY / MarioClippingHeight (bank_03.asm 6941-6945): 12 wide; big 26, small / ducking 12
        b = (!big || crouching) ? Box{6, 12} : Box{6, 26};
        break;
    case Family::Default:  // ours: SMW-like insets from the terrain box (6 px under a big head, 4 under a small / ducking one)
        b = Box{6, (big && !crouching) ? terrainH - 6 : terrainH - 4};
        break;
    }
    b.top = std::clamp(b.top, std::min(8.0f, terrainH), terrainH);
    return b;
}

}  // namespace mvr::hurtbox
