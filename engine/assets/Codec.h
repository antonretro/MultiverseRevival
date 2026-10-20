#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// Byte-level codecs used by the original file formats.
namespace mvr::codec {

std::vector<uint8_t> readFile(const std::string& path);

std::vector<uint8_t> base64Decode(std::string_view text);
std::string base64Encode(const std::vector<uint8_t>& data);  // standard alphabet, '=' padding

// zlib stream (header 78 xx) -> raw bytes. Throws on error.
std::vector<uint8_t> zlibInflate(const std::vector<uint8_t>& data);
// raw bytes -> zlib stream (default level, header 78 9C). Throws on error.
std::vector<uint8_t> zlibDeflate(const std::vector<uint8_t>& data);

// "Neoarc's Json Encrypted vX.Y|" + (json XOR key[i % 8]) + md5hex(json)
// Original: reader @ 0x004a51b0 (v5.22), key table @ 0x00797044.
// Status: confirmed (all 34 ThemeSettings + 49 levels decrypt; MD5 verified in tools/sfmb_json.py).
// The MD5 check is not repeated here.
bool isNeoarcEncrypted(const std::vector<uint8_t>& data);
std::string decryptNeoarcJson(const std::vector<uint8_t>& data);

// "Neoarc's bJson v0.1|" + MessagePack. Returns the MessagePack bytes after the '|'.
bool isNeoarcBJson(const std::vector<uint8_t>& data);
std::vector<uint8_t> bJsonPayload(const std::vector<uint8_t>& data);

}  // namespace mvr::codec
