#include "engine/ui/QrCode.h"

#include <algorithm>
#include <cstdlib>

namespace mvr::qr {
namespace {

constexpr int kMaxVersion = 15;
// Level M, per version (index 0 unused): error correction codewords per block, and the number of blocks (the standard's
// table 9).
constexpr int kEccPerBlock[kMaxVersion + 1] = {0, 10, 16, 26, 18, 24, 16, 18, 22, 22, 26, 30, 22, 22, 24, 24};
constexpr int kBlocks[kMaxVersion + 1] = {0, 1, 1, 1, 2, 2, 4, 4, 4, 5, 5, 5, 8, 9, 9, 10};
constexpr int kFormatEccM = 0;  // the 2 format bits for level M

int rawDataModules(int ver) {  // modules left for data + error correction after every function pattern
    int n = (16 * ver + 128) * ver + 64;
    if (ver >= 2) {
        const int align = ver / 7 + 2;
        n -= (25 * align - 10) * align - 55;
        if (ver >= 7) n -= 36;
    }
    return n;
}

int dataCodewords(int ver) { return rawDataModules(ver) / 8 - kEccPerBlock[ver] * kBlocks[ver]; }

int byteCapacity(int ver) {  // mode (4 bits) + count (8 or 16 bits) + the bytes
    return (dataCodewords(ver) * 8 - 4 - (ver <= 9 ? 8 : 16)) / 8;
}

uint8_t gfMul(uint8_t a, uint8_t b) {
    int z = 0;
    for (int i = 7; i >= 0; --i) {
        z = (z << 1) ^ ((z >> 7) * 0x11D);
        if ((b >> i) & 1) z ^= a;
    }
    return static_cast<uint8_t>(z);
}

std::vector<uint8_t> rsDivisor(int degree) {
    std::vector<uint8_t> d(static_cast<size_t>(degree), 0);
    d.back() = 1;
    uint8_t root = 1;
    for (int i = 0; i < degree; ++i) {
        for (size_t j = 0; j < d.size(); ++j) {
            d[j] = gfMul(d[j], root);
            if (j + 1 < d.size()) d[j] ^= d[j + 1];
        }
        root = gfMul(root, 0x02);
    }
    return d;
}

std::vector<uint8_t> rsRemainder(const std::vector<uint8_t>& data, const std::vector<uint8_t>& div) {
    std::vector<uint8_t> r(div.size(), 0);
    for (uint8_t b : data) {
        const uint8_t f = static_cast<uint8_t>(b ^ r[0]);
        r.erase(r.begin());
        r.push_back(0);
        for (size_t i = 0; i < r.size(); ++i) r[i] ^= gfMul(div[i], f);
    }
    return r;
}

std::vector<int> alignmentPositions(int ver) {
    if (ver == 1) return {};
    const int n = ver / 7 + 2, size = ver * 4 + 17;
    const int step = (ver * 4 + n * 2 + 1) / (n * 2 - 2) * 2;
    std::vector<int> pos(static_cast<size_t>(n));
    pos[0] = 6;
    for (int i = n - 1, p = size - 7; i >= 1; --i, p -= step) pos[static_cast<size_t>(i)] = p;
    return pos;
}

struct Grid {
    int size;
    std::vector<uint8_t> dark, fixed;  // fixed = a function pattern (never data, never masked)
    explicit Grid(int s) : size(s), dark(static_cast<size_t>(s * s), 0), fixed(static_cast<size_t>(s * s), 0) {}
    void set(int x, int y, bool d) {
        dark[static_cast<size_t>(y * size + x)] = d ? 1 : 0;
        fixed[static_cast<size_t>(y * size + x)] = 1;
    }
    bool get(int x, int y) const { return dark[static_cast<size_t>(y * size + x)] != 0; }
    bool isFixed(int x, int y) const { return fixed[static_cast<size_t>(y * size + x)] != 0; }
};

void drawFormat(Grid& g, int mask) {
    const int data = kFormatEccM << 3 | mask;
    int rem = data;
    for (int i = 0; i < 10; ++i) rem = (rem << 1) ^ ((rem >> 9) * 0x537);
    const int bits = (data << 10 | rem) ^ 0x5412;
    auto bit = [&](int i) { return ((bits >> i) & 1) != 0; };
    const int s = g.size;
    for (int i = 0; i <= 5; ++i) g.set(8, i, bit(i));
    g.set(8, 7, bit(6));
    g.set(8, 8, bit(7));
    g.set(7, 8, bit(8));
    for (int i = 9; i < 15; ++i) g.set(14 - i, 8, bit(i));
    for (int i = 0; i < 8; ++i) g.set(s - 1 - i, 8, bit(i));
    for (int i = 8; i < 15; ++i) g.set(8, s - 15 + i, bit(i));
    g.set(8, s - 8, true);  // the dark module
}

void drawFunctionPatterns(Grid& g, int ver) {
    const int s = g.size;
    for (int i = 0; i < s; ++i) {  // timing
        g.set(6, i, i % 2 == 0);
        g.set(i, 6, i % 2 == 0);
    }
    auto finder = [&](int cx, int cy) {  // with its light separator
        for (int dy = -4; dy <= 4; ++dy)
            for (int dx = -4; dx <= 4; ++dx) {
                const int x = cx + dx, y = cy + dy;
                if (x < 0 || y < 0 || x >= s || y >= s) continue;
                const int d = std::max(std::abs(dx), std::abs(dy));
                g.set(x, y, d != 2 && d != 4);
            }
    };
    finder(3, 3);
    finder(s - 4, 3);
    finder(3, s - 4);
    const std::vector<int> ap = alignmentPositions(ver);
    const size_t n = ap.size();
    for (size_t i = 0; i < n; ++i)
        for (size_t j = 0; j < n; ++j) {
            if ((i == 0 && j == 0) || (i == 0 && j == n - 1) || (i == n - 1 && j == 0)) continue;  // under the finders
            for (int dy = -2; dy <= 2; ++dy)
                for (int dx = -2; dx <= 2; ++dx) g.set(ap[i] + dx, ap[j] + dy, std::max(std::abs(dx), std::abs(dy)) != 1);
        }
    drawFormat(g, 0);  // reserves the format areas (redrawn with the real mask)
    if (ver >= 7) {
        int rem = ver;
        for (int i = 0; i < 12; ++i) rem = (rem << 1) ^ ((rem >> 11) * 0x1F25);
        const long bits = static_cast<long>(ver) << 12 | rem;
        for (int i = 0; i < 18; ++i) {
            const bool b = ((bits >> i) & 1) != 0;
            const int a = s - 11 + i % 3, c = i / 3;
            g.set(a, c, b);
            g.set(c, a, b);
        }
    }
}

bool maskBit(int mask, int x, int y) {
    switch (mask) {
        case 0: return (x + y) % 2 == 0;
        case 1: return y % 2 == 0;
        case 2: return x % 3 == 0;
        case 3: return (x + y) % 3 == 0;
        case 4: return (x / 3 + y / 2) % 2 == 0;
        case 5: return x * y % 2 + x * y % 3 == 0;
        case 6: return (x * y % 2 + x * y % 3) % 2 == 0;
        default: return ((x + y) % 2 + x * y % 3) % 2 == 0;
    }
}

void applyMask(Grid& g, int mask) {
    for (int y = 0; y < g.size; ++y)
        for (int x = 0; x < g.size; ++x)
            if (!g.isFixed(x, y) && maskBit(mask, x, y)) g.dark[static_cast<size_t>(y * g.size + x)] ^= 1;
}

long penalty(const Grid& g) {
    const int s = g.size;
    long p = 0;
    auto line = [&](bool rows) {
        for (int a = 0; a < s; ++a) {
            int run = 0;
            bool prev = false;
            std::vector<bool> v(static_cast<size_t>(s));
            for (int b = 0; b < s; ++b) {
                const bool d = rows ? g.get(b, a) : g.get(a, b);
                v[static_cast<size_t>(b)] = d;
                if (b > 0 && d == prev) {
                    ++run;
                    if (run == 5) p += 3;
                    else if (run > 5) ++p;
                } else run = 1;
                prev = d;
            }
            // 1:1:3:1:1 finder-like patterns with 4 light modules on one side (light beyond the edge counts)
            auto lightAt = [&](int i) { return i < 0 || i >= s || !v[static_cast<size_t>(i)]; };
            for (int b = 0; b + 7 <= s; ++b) {
                static const bool pat[7] = {true, false, true, true, true, false, true};
                bool m = true;
                for (int k = 0; k < 7 && m; ++k) m = v[static_cast<size_t>(b + k)] == pat[k];
                if (!m) continue;
                const bool before = lightAt(b - 1) && lightAt(b - 2) && lightAt(b - 3) && lightAt(b - 4);
                const bool after = lightAt(b + 7) && lightAt(b + 8) && lightAt(b + 9) && lightAt(b + 10);
                if (before || after) p += 40;
            }
        }
    };
    line(true);
    line(false);
    for (int y = 0; y + 1 < s; ++y)
        for (int x = 0; x + 1 < s; ++x) {
            const bool d = g.get(x, y);
            if (d == g.get(x + 1, y) && d == g.get(x, y + 1) && d == g.get(x + 1, y + 1)) p += 3;
        }
    long darkCount = 0;
    for (uint8_t d : g.dark) darkCount += d;
    const long total = static_cast<long>(s) * s;
    const long k = (std::labs(darkCount * 20 - total * 10) + total - 1) / total - 1;
    p += std::max(0L, k) * 10;
    return p;
}

}  // namespace

Code encodeAt(std::string_view text, int version, int forceMask) {
    Code out;
    int ver = version;
    if (ver <= 0) {
        for (int v = 1; v <= kMaxVersion && ver <= 0; ++v)
            if (static_cast<int>(text.size()) <= byteCapacity(v)) ver = v;
    }
    if (ver <= 0 || ver > kMaxVersion || static_cast<int>(text.size()) > byteCapacity(ver)) return out;

    // Data bits: byte mode, the count, the bytes, a terminator, then pad bytes 0xEC 0x11.
    std::vector<bool> bits;
    auto put = [&](uint32_t v, int n) {
        for (int i = n - 1; i >= 0; --i) bits.push_back(((v >> i) & 1) != 0);
    };
    put(0x4, 4);
    put(static_cast<uint32_t>(text.size()), ver <= 9 ? 8 : 16);
    for (char c : text) put(static_cast<uint8_t>(c), 8);
    const size_t capBits = static_cast<size_t>(dataCodewords(ver)) * 8;
    put(0, static_cast<int>(std::min<size_t>(4, capBits - bits.size())));
    put(0, static_cast<int>((8 - bits.size() % 8) % 8));
    for (uint8_t pad = 0xEC; bits.size() < capBits; pad ^= 0xEC ^ 0x11) put(pad, 8);
    std::vector<uint8_t> data(bits.size() / 8, 0);
    for (size_t i = 0; i < bits.size(); ++i)
        if (bits[i]) data[i / 8] = static_cast<uint8_t>(data[i / 8] | (1 << (7 - i % 8)));

    // Split into blocks, add each block's error correction, interleave.
    const int nBlocks = kBlocks[ver], eccLen = kEccPerBlock[ver], raw = rawDataModules(ver) / 8;
    const int nShort = nBlocks - raw % nBlocks, shortLen = raw / nBlocks;
    const std::vector<uint8_t> div = rsDivisor(eccLen);
    std::vector<std::vector<uint8_t>> blocks;
    for (int i = 0, k = 0; i < nBlocks; ++i) {
        const int len = shortLen - eccLen + (i < nShort ? 0 : 1);
        std::vector<uint8_t> b(data.begin() + k, data.begin() + k + len);
        k += len;
        const std::vector<uint8_t> ecc = rsRemainder(b, div);
        if (i < nShort) b.push_back(0);  // placeholder, skipped when interleaving
        b.insert(b.end(), ecc.begin(), ecc.end());
        blocks.push_back(std::move(b));
    }
    std::vector<uint8_t> all;
    for (size_t i = 0; i < blocks[0].size(); ++i)
        for (size_t j = 0; j < blocks.size(); ++j)
            if (static_cast<int>(i) != shortLen - eccLen || static_cast<int>(j) >= nShort) all.push_back(blocks[j][i]);

    Grid g(ver * 4 + 17);
    drawFunctionPatterns(g, ver);
    {  // the codewords, in the standard's zigzag of 2-module columns from the bottom right
        size_t i = 0;
        for (int right = g.size - 1; right >= 1; right -= 2) {
            if (right == 6) right = 5;
            for (int vert = 0; vert < g.size; ++vert)
                for (int j = 0; j < 2; ++j) {
                    const int x = right - j;
                    const bool up = ((right + 1) & 2) == 0;
                    const int y = up ? g.size - 1 - vert : vert;
                    if (g.isFixed(x, y) || i >= all.size() * 8) continue;
                    g.dark[static_cast<size_t>(y * g.size + x)] = static_cast<uint8_t>((all[i >> 3] >> (7 - (i & 7))) & 1);
                    ++i;
                }
        }
    }
    int mask = forceMask;
    if (mask < 0 || mask > 7) {
        long best = -1;
        for (int m = 0; m < 8; ++m) {
            Grid t = g;
            applyMask(t, m);
            drawFormat(t, m);
            const long p = penalty(t);
            if (best < 0 || p < best) { best = p; mask = m; }
        }
    }
    applyMask(g, mask);
    drawFormat(g, mask);
    out.version = ver;
    out.size = g.size;
    out.mask = mask;
    out.dark = std::move(g.dark);
    return out;
}

Code encode(std::string_view text, int forceMask) { return encodeAt(text, 0, forceMask); }

}  // namespace mvr::qr
