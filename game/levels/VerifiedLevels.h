#pragma once
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace mvr {

// The "verified levels" list (Beta 6, ours: Anthony's design). data/ours/parity/verified_levels.json (written by
// tools/accuracy/parity/make_verified.py on the claude/b6-parity branch) holds, per level file, the parity verdicts of
// Revival against Demo 2.1: SHA-1 of the file's bytes -> {name, load, play, draw, reason}, each check PASS / FAIL /
// UNTESTED / NOT-COMPARABLE. Keyed by the bytes, so the same level under any name matches and any edit makes it a
// different (unknown) level: a badge can never outlive a change.
//
// What the LEVELS hub does with it (GAME and ONLINE tabs only; MY LEVELS and the player's own uploads are never filtered
// or badged):
//   Verified  load, play and draw all PASS: a "Verified" badge, sorted first.
//   Listed    load PASS and not broken: shown, no badge (the interim rule until play / draw are run).
//   Revival   a level using Revival-only features the original cannot open: the entry is marked revival_only, or load is
//             NOT-COMPARABLE, or the reason says not-comparable / needs-revival; shown with a "Revival" badge when our own
//             loader reads it (and the Level bot finished it, when that result exists), else Broken.
//   Broken    load FAIL, or the reason says crash / no goal / unfinishable: hidden; with "Show unverified" on, shown under a
//             red "Broken" label and Play asks first.
//   Hidden    not in the file (new uploads, edited copies) or not checked yet: hidden unless "Show unverified" is on.
//             Exception (GAME tab): a data folder with no parity reference at all (none of its files in the verdict file:
//             SM64, SML, Ours, v5.22 .map sets) is listed normally, no badge, until Revival's own check covers it.
enum class VerifyMark : uint8_t { Hidden, Listed, Verified, Revival, Broken };

namespace verified {

enum class Verdict : uint8_t { Untested, Pass, Fail, NotComparable };
Verdict parseVerdict(std::string_view s);  // "PASS", "FAIL", "NOT-COMPARABLE"; anything else Untested

struct Entry {
    std::string name;
    Verdict load = Verdict::Untested, play = Verdict::Untested, draw = Verdict::Untested;
    std::string reason;
    bool revivalOnly = false;  // optional "revival_only": true (a level made with Revival-only features)
    int bot = -1;              // optional "bot": "PASS" / "FAIL" (the Level bot finished it): 1 / 0, -1 = no result
};

// The reason words (case-insensitive) that make a level Broken / a Revival-only level.
bool reasonBroken(std::string_view reason);
bool reasonRevival(std::string_view reason);

// loadsHere: our own loader read the file (false only when it is known not to: LevelInfo::broken after loadMeta).
VerifyMark classify(const Entry* e, bool loadsHere = true);
inline bool shownByDefault(VerifyMark m) { return m == VerifyMark::Listed || m == VerifyMark::Verified || m == VerifyMark::Revival; }
// List order: Verified first, then Revival, Broken last, the rest keep their order (stable).
inline int sortRank(VerifyMark m) {
    return m == VerifyMark::Verified ? 0 : m == VerifyMark::Revival ? 1 : m == VerifyMark::Broken ? 3 : 2;
}
// The badge text ("" = none): "Verified", "Revival", "Broken" (drawn with a check / warning icon).
const char* badgeText(VerifyMark m);

class Table {
public:
    bool loadText(std::string_view json);  // false when it is not a version-1 verdict file
    // The first <ours>/parity/verified_levels.json of `dirs` (vfs: packed releases too). False when none loads.
    bool loadFirst(const std::vector<std::filesystem::path>& dirs);
    const Entry* find(const std::string& sha1Hex) const;
    // A Discord level downloaded as "<title> [<id>].sfmb_map": the entry whose name carries that "[<id>]". Only for an
    // online stage with no local file to hash yet.
    const Entry* findByOnlineId(const std::string& id) const;
    size_t size() const { return bySha_.size(); }
    bool empty() const { return bySha_.empty(); }

private:
    std::unordered_map<std::string, Entry> bySha_;
    std::unordered_map<std::string, std::string> shaByOnlineId_;
};

// SHA-1 of a byte buffer, 40 lower-case hex digits.
std::string sha1Hex(const uint8_t* data, size_t size);
inline std::string sha1Hex(std::string_view s) { return sha1Hex(reinterpret_cast<const uint8_t*>(s.data()), s.size()); }

// File hashes kept by path + last-write time + size: a list load reads each file once, later loads (and every frame)
// read nothing.
class HashCache {
public:
    // "" when the file cannot be read. mtime / bytes come from the caller's own scan (LevelInfo), so a hit costs no I/O.
    const std::string& hashOf(const std::string& path, int64_t mtime, int64_t bytes);
    // For a file the caller has not stat'ed (an online stage's cached copy): stats it, then as above.
    const std::string& hashOfFile(const std::string& path);
    size_t reads() const { return reads_; }  // files actually read (tests)

private:
    struct Item { int64_t mtime = 0, bytes = -1; bool tried = false; std::string sha; };
    std::unordered_map<std::string, Item> items_;
    size_t reads_ = 0;
};

}  // namespace verified
}  // namespace mvr
