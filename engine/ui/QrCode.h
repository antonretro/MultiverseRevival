#pragma once
// QR codes for links the game cannot open itself (N-21, TV box test: a TV box with no browser showed nothing when the
// Discord button was pressed; now it shows the link and a QR code to scan with a phone).
// Byte mode, error correction level M, versions 1..15 (URLs up to 412 bytes). Follows the QR Code standard (ISO/IEC
// 18004): Reed-Solomon over GF(256) with 0x11D, interleaved blocks, the 8 masks scored by the standard's 4 penalty rules.
// Checked module-for-module against the Python "qrcode" package (tests/qr_test.cpp + tools/qr_reference.py).
#include <cstdint>
#include <string_view>
#include <vector>

namespace mvr::qr {

struct Code {
    int version = 0;  // 0 = the text did not fit (over 412 bytes)
    int size = 0;     // modules per side (17 + 4 * version)
    int mask = -1;
    std::vector<uint8_t> dark;  // size * size, row by row: 1 = dark module
    bool at(int x, int y) const { return x >= 0 && y >= 0 && x < size && y < size && dark[static_cast<size_t>(y * size + x)] != 0; }
    bool ok() const { return version > 0; }
};

// The smallest version that fits. forceMask 0..7 picks that mask (tests); -1 = the lowest penalty, as the standard says.
Code encode(std::string_view text, int forceMask = -1);
// The same at a fixed version (tests; version 0 = the smallest that fits).
Code encodeAt(std::string_view text, int version, int forceMask = -1);

}  // namespace mvr::qr
