#pragma once
// Theme pack checks (docs/BETA7_MODULAR_PLAN.md sections 2 and 5): SHA-256 of a downloaded pack (streamed, chunk by chunk)
// and the ed25519 signature on packs.json. Small, self-contained, the same on every platform (no OS crypto, no library).
// SHA tables are generated (fractional parts of prime roots, exact integer math); ed25519 verify follows TweetNaCl
// (public domain) with its curve constants derived at start-up. Checked against FIPS 180 and RFC 8032 vectors in
// tests/theme_pack_download_test.cpp.
#include <cstddef>
#include <cstdint>
#include <string>

namespace mvr::packs {

class Sha256 {
public:
    Sha256();
    void update(const void* data, size_t size);
    void finish(uint8_t out[32]);
    std::string hex();  // finish() as 64 lower-case hex digits
private:
    void block(const uint8_t* p);
    uint32_t h_[8];
    uint8_t buf_[64];
    size_t used_ = 0;
    uint64_t total_ = 0;
};

class Sha512 {
public:
    Sha512();
    void update(const void* data, size_t size);
    void finish(uint8_t out[64]);
private:
    void block(const uint8_t* p);
    uint64_t h_[8];
    uint8_t buf_[128];
    size_t used_ = 0;
    uint64_t total_ = 0;
};

std::string toHex(const uint8_t* data, size_t size);

// True when `sig` (64 bytes) is a valid ed25519 signature of msg by `publicKey` (32 bytes). Rejects non-canonical s.
bool ed25519Verify(const uint8_t publicKey[32], const void* msg, size_t size, const uint8_t sig[64]);

// packs.json check: true when any built-in key (PackKey.h) verifies `sig` over `list`.
bool packListSigned(const std::string& list, const std::string& sig);

}  // namespace mvr::packs
