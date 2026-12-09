#include "game/levels/VerifiedLevels.h"
#include <cctype>
#include <chrono>
#include <initializer_list>
#include <nlohmann/json.hpp>
#include "engine/platform/Vfs.h"

namespace mvr::verified {

namespace fs = std::filesystem;

namespace {

std::string lower(std::string_view s) {
    std::string out(s);
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

bool hasAny(std::string_view text, std::initializer_list<const char*> words) {
    const std::string t = lower(text);
    for (const char* w : words)
        if (t.find(w) != std::string::npos) return true;
    return false;
}

uint32_t rol(uint32_t v, int n) { return (v << n) | (v >> (32 - n)); }

// "123__Title" or "discord__123__Title..." -> "123" ("" when there is no such prefix; the id has 15+ digits).
std::string leadingId(std::string_view name) {
    if (name.substr(0, 9) == "discord__") name.remove_prefix(9);
    size_t n = 0;
    while (n < name.size() && name[n] >= '0' && name[n] <= '9') ++n;
    return n >= 15 && name.substr(n, 2) == "__" ? std::string(name.substr(0, n)) : std::string();
}

}  // namespace

Verdict parseVerdict(std::string_view s) {
    const std::string t = lower(s);
    if (t == "pass") return Verdict::Pass;
    if (t == "fail") return Verdict::Fail;
    if (t == "not-comparable" || t == "not_comparable" || t == "notcomparable") return Verdict::NotComparable;
    return Verdict::Untested;
}

bool reasonBroken(std::string_view reason) {
    return hasAny(reason, {"crash", "no goal", "no-goal", "unfinishable", "can't be finished", "cannot be finished",
                           "can not be finished", "not finishable", "impossible"});
}

bool reasonRevival(std::string_view reason) {
    return hasAny(reason, {"not-comparable", "not comparable", "needs-revival", "needs revival", "revival-only", "revival only"});
}

VerifyMark classify(const Entry* e, bool loadsHere) {
    if (!loadsHere) return VerifyMark::Broken;  // our own loader cannot read it
    if (!e) return VerifyMark::Unchecked;
    if (e->approved) return VerifyMark::Verified;
    if (e->load == Verdict::Fail || reasonBroken(e->reason)) return VerifyMark::Broken;
    // A stage pack is a container the check cannot compare: not a level of its own (the hub lists its stages instead).
    const bool container = hasAny(e->reason, {"container"});
    if (!container && (e->revivalOnly || reasonRevival(e->reason)))
        return e->bot == 0 ? VerifyMark::Broken : VerifyMark::Revival;
    // Load NOT-COMPARABLE (a 7.8 level Demo 2.1 refuses) or UNTESTED: no data to judge it by.
    if (e->load != Verdict::Pass) return VerifyMark::Unchecked;
    // The draw check (first play frame vs Demo 2.1). The play check (phase 2) is not run yet, so it does not gate the mark.
    if (e->draw == Verdict::Pass) return VerifyMark::Verified;
    if (e->draw == Verdict::Fail) return VerifyMark::Differs;
    return VerifyMark::Unchecked;
}

const char* badgeText(VerifyMark m) {
    switch (m) {
        case VerifyMark::Verified: return "Looks right";
        case VerifyMark::Revival: return "Revival";
        case VerifyMark::Differs: return "Differs from 2.1";
        case VerifyMark::Unchecked: return "Not checked yet";
        case VerifyMark::Broken: return "Broken";
        default: return "";
    }
}

bool Table::loadText(std::string_view text) {
    if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF) text.remove_prefix(3);  // a BOM
    const nlohmann::json j = nlohmann::json::parse(text.begin(), text.end(), nullptr, false);
    if (!j.is_object() || !j.contains("levels") || !j["levels"].is_object()) return false;
    bySha_.clear();
    shaByOnlineId_.clear();
    auto str = [](const nlohmann::json& o, const char* k) {
        const auto it = o.find(k);
        return it != o.end() && it->is_string() ? it->get<std::string>() : std::string();
    };
    for (const auto& [sha, v] : j["levels"].items()) {
        if (!v.is_object() || sha.size() != 40) continue;
        Entry e;
        e.name = str(v, "name");
        e.load = parseVerdict(str(v, "load"));
        e.play = parseVerdict(str(v, "play"));
        e.draw = parseVerdict(str(v, "draw"));
        e.reason = str(v, "reason");
        if (const auto it = v.find("revival_only"); it != v.end() && it->is_boolean()) e.revivalOnly = it->get<bool>();
        if (const std::string bot = str(v, "bot"); !bot.empty()) {
            const Verdict b = parseVerdict(bot);
            e.bot = b == Verdict::Pass ? 1 : b == Verdict::Fail ? 0 : -1;
        }
        const std::string key = lower(sha);
        // "<title> [<digits>].sfmb_map": the Discord thread id the download was named after.
        if (const size_t close = e.name.rfind(']'), open = e.name.rfind('['); open != std::string::npos && close != std::string::npos && close > open + 1) {
            const std::string id = e.name.substr(open + 1, close - open - 1);
            if (id.find_first_not_of("0123456789") == std::string::npos) shaByOnlineId_[id] = key;
        }
        // "<digits>__<title>.sfmb_map": the chart / folder naming, the digits are the Discord thread id.
        if (const std::string id = leadingId(e.name); !id.empty()) shaByOnlineId_[id] = key;
        bySha_[key] = std::move(e);
    }
    return true;
}

bool Table::loadFirst(const std::vector<fs::path>& dirs) {
    for (const fs::path& d : dirs) {
        std::string text;
        if (vfs::readText(d / "parity" / "verified_levels.json", text) && loadText(text)) {
            std::string ap;
            if (vfs::readText(d / "parity" / "approved_levels.json", ap)) loadApprovedText(ap);
            return true;
        }
    }
    return false;
}

bool Table::loadApprovedText(std::string_view text) {
    if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF) text.remove_prefix(3);
    const nlohmann::json j = nlohmann::json::parse(text.begin(), text.end(), nullptr, false);
    if (!j.is_object() || !j.contains("levels") || !j["levels"].is_object()) return false;
    for (const auto& [sha, v] : j["levels"].items()) {
        if (sha.size() != 40) continue;
        const std::string key = lower(sha);
        Entry& e = bySha_[key];  // an approved level the verdict file does not know: made here
        if (e.name.empty() && v.is_object() && v.contains("name") && v["name"].is_string()) e.name = v["name"].get<std::string>();
        if (e.load == Verdict::Untested) e.load = Verdict::Pass;
        if (v.is_object() && v.contains("id") && v["id"].is_string())
            if (const std::string id = leadingId(v["id"].get<std::string>()); !id.empty()) shaByOnlineId_[id] = key;
        if (!e.approved) ++approved_;
        e.approved = true;
    }
    return true;
}

const Entry* Table::find(const std::string& sha1Hex) const {
    if (sha1Hex.empty()) return nullptr;
    const auto it = bySha_.find(sha1Hex);
    return it == bySha_.end() ? nullptr : &it->second;
}

const Entry* Table::findByOnlineId(const std::string& id) const {
    const auto it = shaByOnlineId_.find(id);
    return it == shaByOnlineId_.end() ? nullptr : find(it->second);
}

std::string sha1Hex(const uint8_t* data, size_t size) {
    uint32_t h[5] = {0x67452301u, 0xEFCDAB89u, 0x98BADCFEu, 0x10325476u, 0xC3D2E1F0u};
    auto block = [&h](const uint8_t* p) {
        uint32_t w[80];
        for (int i = 0; i < 16; ++i)
            w[i] = (uint32_t(p[i * 4]) << 24) | (uint32_t(p[i * 4 + 1]) << 16) | (uint32_t(p[i * 4 + 2]) << 8) | uint32_t(p[i * 4 + 3]);
        for (int i = 16; i < 80; ++i) w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
        for (int i = 0; i < 80; ++i) {
            uint32_t f, k;
            if (i < 20) { f = (b & c) | (~b & d); k = 0x5A827999u; }
            else if (i < 40) { f = b ^ c ^ d; k = 0x6ED9EBA1u; }
            else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8F1BBCDCu; }
            else { f = b ^ c ^ d; k = 0xCA62C1D6u; }
            const uint32_t t = rol(a, 5) + f + e + k + w[i];
            e = d; d = c; c = rol(b, 30); b = a; a = t;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e;
    };
    size_t i = 0;
    for (; i + 64 <= size; i += 64) block(data + i);
    uint8_t tail[128] = {};
    const size_t rest = size - i;
    for (size_t k = 0; k < rest; ++k) tail[k] = data[i + k];
    tail[rest] = 0x80;
    const size_t tailLen = rest + 1 + 8 <= 64 ? 64 : 128;
    const uint64_t bits = static_cast<uint64_t>(size) * 8;
    for (int k = 0; k < 8; ++k) tail[tailLen - 1 - k] = static_cast<uint8_t>(bits >> (8 * k));
    block(tail);
    if (tailLen == 128) block(tail + 64);
    static const char* hex = "0123456789abcdef";
    std::string out;
    out.reserve(40);
    for (uint32_t v : h)
        for (int s = 28; s >= 0; s -= 4) out += hex[(v >> s) & 15];
    return out;
}

const std::string& HashCache::hashOf(const std::string& path, int64_t mtime, int64_t bytes) {
    Item& it = items_[path];
    if (it.tried && it.bytes == bytes && it.mtime == mtime) return it.sha;  // a failed read is not retried either
    it.mtime = mtime;
    it.bytes = bytes;
    it.sha.clear();
    it.tried = true;
    std::vector<uint8_t> data;
    ++reads_;
    if (vfs::read(path, data)) it.sha = sha1Hex(data.data(), data.size());
    return it.sha;
}

const std::string& HashCache::hashOfFile(const std::string& path) {
    std::error_code ec;
    const int64_t bytes = vfs::fileSize(path);
    int64_t mtime = 0;
    if (const auto t = fs::last_write_time(path, ec); !ec)
        mtime = std::chrono::duration_cast<std::chrono::seconds>(t.time_since_epoch()).count();
    return hashOf(path, mtime, bytes);
}

}  // namespace mvr::verified
