#pragma once
// Theme pack list signing (docs/BETA7_MODULAR_PLAN.md section 2): themes.antonretro.com serves packs.json.sig, an ed25519
// signature of the exact packs.json bytes (and wii/packs.json.sig for the Wii's plain-http list). The game trusts a list
// only when one of these public keys verifies it; every pack's sha256 then comes from that list.
// The private half is E:\mvr_keys\packs_ed25519.key on Anthony's PC: never in git, never uploaded.
// tools/make_theme_packs.py --sign E:\mvr_keys\packs_ed25519.key writes the .sig files (tools/ed25519_ref.py).
// A new key is added here (and shipped in an update) before the server switches to it.
#include <cstdint>

namespace mvr::packs {

inline constexpr uint8_t kPackListKeys[][32] = {
    // 2026-12-14
    {0xb9, 0x61, 0xd3, 0xae, 0x71, 0xf3, 0x3e, 0x67, 0x04, 0x33, 0xa6, 0xb0, 0x85, 0x34, 0x49, 0x66,
     0xf3, 0x47, 0xb8, 0x3a, 0xea, 0x38, 0x68, 0xc6, 0x8a, 0x6c, 0xed, 0x24, 0xda, 0x21, 0x89, 0x11},
};

}  // namespace mvr::packs
