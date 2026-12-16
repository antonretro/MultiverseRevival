// QR codes (engine/ui/QrCode.h, N-21): our encoder against the Python "qrcode" package, module for module (FNV-1a of the
// 0/1 rows), for 6 links x 8 masks at versions 2..12 (6+ has the version blocks), plus capacity and auto mask.
// The table comes from: python -I tools/qr_reference.py --hashes
// Run: build/mvr_qr_tests   (exit code 0 = all passed)
#define SDL_MAIN_HANDLED  // plain main()
#include <cstdint>
#include <cstdio>
#include <string>

#include "engine/platform/GamePad.h"
#include "engine/platform/OpenLink.h"
#include "engine/ui/QrCode.h"
#include "game/screens/LinkPanel.h"

static int failures = 0;
#define CHECK(c, msg)                                                   \
    do {                                                                \
        if (c) std::printf("ok   %s\n", msg);                           \
        else { std::printf("FAIL %s\n", msg); ++failures; }             \
    } while (0)

struct Ref { int version, mask; uint64_t hash; };
static const Ref kRef[] = {
{2, 0, 0x06a33f8fda0d44bfULL},
{2, 1, 0xad6e345bdf51f051ULL},
{2, 2, 0x8a83b223bc4a726dULL},
{2, 3, 0x6718af0b7562e36bULL},
{2, 4, 0xcd8b4373e62804d5ULL},
{2, 5, 0xc537ceb6fb994640ULL},
{2, 6, 0x89c07bbebfce4de3ULL},
{2, 7, 0x5f314e82644b96a1ULL},
{4, 0, 0x5dc67941962c2b75ULL},
{4, 1, 0x85eaa3c36e2de483ULL},
{4, 2, 0xd90d4af579641b36ULL},
{4, 3, 0x56c436510e3186d6ULL},
{4, 4, 0xc4488797f7c640c3ULL},
{4, 5, 0x61622299bf7ceeb1ULL},
{4, 6, 0x1a35e3f3a2a1c102ULL},
{4, 7, 0xcf6ec791b2db78f4ULL},
{4, 0, 0xc1d964d1f8a67c57ULL},
{4, 1, 0x76014bced09ab0a1ULL},
{4, 2, 0xd481b30a694a8fa0ULL},
{4, 3, 0xe9c88c04ac038fdcULL},
{4, 4, 0x1a550eaf4266e675ULL},
{4, 5, 0xdf88216235a98b4fULL},
{4, 6, 0x5baebb92554eef48ULL},
{4, 7, 0xc430fb8d5d842206ULL},
{6, 0, 0x37260a2443096d6dULL},
{6, 1, 0xfb3ffb92ff181087ULL},
{6, 2, 0xa563ef97920d83d2ULL},
{6, 3, 0x3e82b1a5859205edULL},
{6, 4, 0x2e31a0c552c1a6eaULL},
{6, 5, 0x90a6488b97148782ULL},
{6, 6, 0x52bbc611efd75f91ULL},
{6, 7, 0xd606781357d49633ULL},
{9, 0, 0x55f29121d9bd4795ULL},
{9, 1, 0x2effdd34131208deULL},
{9, 2, 0xf92f7c9712aa1b63ULL},
{9, 3, 0x76aad34e891d87d2ULL},
{9, 4, 0xd45d6d81785ce80bULL},
{9, 5, 0x09b0caab231e7cb6ULL},
{9, 6, 0x224874e8534b6f6eULL},
{9, 7, 0xbcc8cda6434b765cULL},
{12, 0, 0x519bf5dad5c885ebULL},
{12, 1, 0x3649c16abdf2e410ULL},
{12, 2, 0xf27208b0f953205dULL},
{12, 3, 0x567e57278136ff5cULL},
{12, 4, 0x082c1dd1cdbea09dULL},
{12, 5, 0x70cdf0e207b28300ULL},
{12, 6, 0x63e6d53e289c4574ULL},
{12, 7, 0x69028b8d10e4e4ceULL},
};

static uint64_t fnv(const mvr::qr::Code& c) {
    uint64_t h = 0xcbf29ce484222325ULL;
    for (uint8_t d : c.dark) {
        h ^= static_cast<uint8_t>(d ? '1' : '0');
        h *= 0x100000001b3ULL;
    }
    return h;
}

int main() {
    const std::string cases[] = {
        "https://discord.gg/abc123",
        "https://antonretro.com/library/mario-multiverse-revival",
        "https://levels.antonretro.com/stage/1234567890123456",
        "https://discord.com/channels/123456789012345678/123456789012345678/123456789012345678",
        "https://themes.antonretro.com/packs/" + std::string(130, 'x'),
        "https://example.com/" + std::string(200, 'y'),
    };
    int same = 0, n = 0;
    for (size_t c = 0; c < 6; ++c)
        for (int m = 0; m < 8; ++m, ++n) {
            const Ref& r = kRef[c * 8 + static_cast<size_t>(m)];
            const mvr::qr::Code q = mvr::qr::encodeAt(cases[c], r.version, m);
            if (q.ok() && q.version == r.version && q.mask == m && q.size == 17 + 4 * r.version && fnv(q) == r.hash) ++same;
            else std::printf("     differs: case %zu version %d mask %d\n", c, r.version, m);
        }
    CHECK(same == n && n == 48, "48 / 48 codes equal the reference module for module");
    const mvr::qr::Code a = mvr::qr::encode("https://discord.gg/abc123");
    CHECK(a.ok() && a.version == 2 && a.mask >= 0 && a.mask < 8, "auto: the smallest version and a mask");
    CHECK(mvr::qr::encode(std::string(412, 'z')).version == 15, "412 bytes fit (version 15)");
    CHECK(!mvr::qr::encode(std::string(413, 'z')).ok(), "413 bytes do not: no code (the link text still shows)");
    {  // links::open (N-21): the browser first; no browser, or a TV box, shows the link panel
        std::string shown;
        mvr::LinkPanel panel;
        mvr::links::setFallback([&](const std::string& u) { shown = u; panel.open(u); });
        mvr::links::setOpenerForTests([](const std::string&) { return true; });
        CHECK(mvr::links::open("https://discord.gg/abc123") && shown.empty() && !panel.active(), "a browser took it: no panel");
        mvr::links::setOpenerForTests([](const std::string&) { return false; });
        CHECK(!mvr::links::open("https://discord.gg/abc123") && shown == "https://discord.gg/abc123" && panel.active() &&
                  panel.code().ok() && panel.code().version == 2,
              "no browser: the panel shows the link and its QR code");
        panel.close();
        shown.clear();
        mvr::PadPrompts::tvBox = true;
        mvr::links::setOpenerForTests([](const std::string&) { return true; });
        CHECK(!mvr::links::open("https://discord.gg/abc123") && panel.active(), "TV box: the panel shows even when a handler took it");
        mvr::PadPrompts::tvBox = false;
        mvr::UiInput back;
        back.cancel = true;
        panel.update(back);
        CHECK(!panel.active(), "Back closes the panel");
        // Review: a TV remote's keys (AppInput hands an open overlay's key presses to LinkPanel::keyToUi).
        for (const SDL_Keycode k : {SDLK_AC_BACK, SDLK_SELECT, SDLK_KP_ENTER}) {
            panel.open("https://discord.gg/abc123");
            mvr::UiInput key;
            mvr::LinkPanel::keyToUi(k, -1, 0, 1, 2, 3, key);
            panel.update(key);
            CHECK(!panel.active(), k == SDLK_AC_BACK ? "remote Back (AC_BACK) closes the panel"
                                                     : "remote OK (SELECT / KP_ENTER) presses Close");
        }
        {
            mvr::UiInput key;
            mvr::LinkPanel::keyToUi(SDLK_DOWN, -1, 0, 1, 2, 3, key);
            CHECK(key.down && !key.confirm && !key.cancel, "an arrow is only an arrow");
        }
        mvr::links::setOpenerForTests({});
        mvr::links::setFallback({});
    }
    std::printf(failures ? "\n%d check(s) FAILED\n" : "\nall checks passed\n", failures);
    return failures ? 1 : 0;
}
