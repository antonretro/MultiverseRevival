#include "engine/assets/Codec.h"
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <miniz.h>

namespace mvr::codec {

std::vector<uint8_t> readFile(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) throw std::runtime_error("cannot open " + path);
    return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}

std::vector<uint8_t> base64Decode(std::string_view text) {
    auto val = [](char c) -> int {
        if (c >= 'A' && c <= 'Z') return c - 'A';
        if (c >= 'a' && c <= 'z') return c - 'a' + 26;
        if (c >= '0' && c <= '9') return c - '0' + 52;
        if (c == '+' || c == '-') return 62;
        if (c == '/' || c == '_') return 63;
        return -1;
    };
    std::vector<uint8_t> out;
    out.reserve(text.size() * 3 / 4);
    uint32_t acc = 0;
    int bits = 0;
    for (char c : text) {
        int v = val(c);
        if (v < 0) continue;  // skips '=', whitespace
        acc = (acc << 6) | static_cast<uint32_t>(v);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out.push_back(static_cast<uint8_t>((acc >> bits) & 0xff));
        }
    }
    return out;
}

std::string base64Encode(const std::vector<uint8_t>& data) {
    static const char* abc = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve((data.size() + 2) / 3 * 4);
    for (size_t i = 0; i < data.size(); i += 3) {
        const uint32_t n = (uint32_t(data[i]) << 16) | (i + 1 < data.size() ? uint32_t(data[i + 1]) << 8 : 0) |
                           (i + 2 < data.size() ? uint32_t(data[i + 2]) : 0);
        out += abc[(n >> 18) & 63];
        out += abc[(n >> 12) & 63];
        out += i + 1 < data.size() ? abc[(n >> 6) & 63] : '=';
        out += i + 2 < data.size() ? abc[n & 63] : '=';
    }
    return out;
}

std::vector<uint8_t> zlibDeflate(const std::vector<uint8_t>& data) {
    mz_ulong len = mz_compressBound(static_cast<mz_ulong>(data.size()));
    std::vector<uint8_t> out(len);
    if (mz_compress2(out.data(), &len, data.data(), static_cast<mz_ulong>(data.size()), MZ_DEFAULT_LEVEL) != MZ_OK)
        throw std::runtime_error("zlib deflate failed");
    out.resize(len);
    return out;
}

std::vector<uint8_t> zlibInflate(const std::vector<uint8_t>& data) {
    size_t outLen = 0;
    void* p = tinfl_decompress_mem_to_heap(data.data(), data.size(), &outLen, TINFL_FLAG_PARSE_ZLIB_HEADER);
    if (!p) throw std::runtime_error("zlib inflate failed");
    std::vector<uint8_t> out(static_cast<uint8_t*>(p), static_cast<uint8_t*>(p) + outLen);
    mz_free(p);
    return out;
}

static bool startsWith(const std::vector<uint8_t>& d, const char* prefix) {
    size_t n = std::strlen(prefix);
    return d.size() >= n && std::memcmp(d.data(), prefix, n) == 0;
}

bool isNeoarcEncrypted(const std::vector<uint8_t>& data) { return startsWith(data, "Neoarc's Json Encrypted"); }
bool isNeoarcBJson(const std::vector<uint8_t>& data) { return startsWith(data, "Neoarc's bJson"); }

static size_t afterBar(const std::vector<uint8_t>& data) {
    for (size_t i = 0; i < data.size() && i < 64; ++i)
        if (data[i] == '|') return i + 1;
    throw std::runtime_error("missing '|' after header");
}

std::string decryptNeoarcJson(const std::vector<uint8_t>& data) {
    static constexpr uint8_t kKey[8] = {19, 82, 3, 15, 18, 44, 66, 77};
    size_t start = afterBar(data);
    if (data.size() < start + 32) throw std::runtime_error("encrypted file too short");
    size_t len = data.size() - start - 32;  // trailing 32 chars = MD5 hex
    std::string out(len, '\0');
    for (size_t i = 0; i < len; ++i) out[i] = static_cast<char>(data[start + i] ^ kKey[i % 8]);
    return out;
}

std::vector<uint8_t> bJsonPayload(const std::vector<uint8_t>& data) {
    return {data.begin() + static_cast<std::ptrdiff_t>(afterBar(data)), data.end()};
}

}  // namespace mvr::codec
