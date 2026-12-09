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
// or badged). The load check and the draw check (first play frame vs Demo 2.1, draw_compare.py) both feed it:
//   Verified  load and draw PASS: a green "Looks right" badge, sorted first.
//   Revival   a level using Revival-only features the original cannot open (the entry is marked revival_only, or the reason
//             says not-comparable / needs-revival): a blue "Revival" badge when our own loader reads it (and the Level bot
//             finished it, when that result exists), else Broken.
//   Differs   load PASS, draw FAIL: shown, an amber "Differs from 2.1" badge.
//   Unchecked no data: not in the file (new uploads, edited copies, folders with no 2.1 reference such as SM64, SML, Ours,
//             v5.22 .map sets), or a check not run / not comparable (7.8-only levels): a grey "Not checked yet" badge.
//   Broken    load FAIL, the reason says crash / no goal / unfinishable, or our loader cannot read it: never listed, except
//             when a search names it (red "Broken" badge); Play asks first.
//   Listed    no badge, never filtered: the player's own uploads.
// The footer's "Only show ready levels" toggle (config "OnlyReadyLevels", On by default) lists Verified levels only.
// data/ours/parity/approved_levels.json (tools/accuracy/parity/make_approved.py, from the stage chart's Approved rows) is
// the ready list: a level in it is Verified whatever the other file says.
enum class VerifyMark : uint8_t { Listed, Unchecked, Differs, Verified, Revival, Broken };

namespace verified {

enum class Verdict : uint8_t { Untested, Pass, Fail, NotComparable };
Verdict parseVerdict(std::string_view s);  // "PASS", "FAIL", "NOT-COMPARABLE"; anything else Untested

struct Entry {
    std::string name;
    Verdict load = Verdict::Untested, play = Verdict::Untested, draw = Verdict::Untested;
    std::string reason;
    bool revivalOnly = false;  // optional "revival_only": true (a level made with Revival-only features)
    bool approved = false;     // listed in parity/approved_levels.json (the stage chart's Approved rows): always "Looks right"
    int bot = -1;              // optional "bot": "PASS" / "FAIL" (the Level bot finished it): 1 / 0, -1 = no result
};

// The reason words (case-insensitive) that make a level Broken / a Revival-only level.
bool reasonBroken(std::string_view reason);
bool reasonRevival(std::string_view reason);

// loadsHere: our own loader read the file (false only when it is known not to: LevelInfo::broken after loadMeta).
VerifyMark classify(const Entry* e, bool loadsHere = true);
// Listed with "Only show ready levels" off (everything but Broken) / on (Looks right only; the player's own uploads too).
inline bool shownByDefault(VerifyMark m) { return m != VerifyMark::Broken; }
inline bool shownWhenReadyOnly(VerifyMark m) { return m == VerifyMark::Verified || m == VerifyMark::Listed; }
// List order: Looks right, Revival, Differs from 2.1, Not checked yet (and no badge), Broken; stable inside each.
inline int sortRank(VerifyMark m) {
    switch (m) {
        case VerifyMark::Verified: return 0;
        case VerifyMark::Revival: return 1;
        case VerifyMark::Differs: return 2;
        case VerifyMark::Broken: return 4;
        default: return 3;
    }
}
// The badge text ("" = none): "Looks right", "Revival", "Differs from 2.1", "Not checked yet", "Broken".
const char* badgeText(VerifyMark m);

class Table {
public:
    // data/ours/parity/approved_levels.json {"version":1,"levels":{"<sha1>":{"id","name"}}}: marks those levels approved.
    bool loadApprovedText(std::string_view json);
    bool loadText(std::string_view json);  // false when it is not a version-1 verdict file
    // The first <ours>/parity/verified_levels.json of `dirs` (vfs: packed releases too). False when none loads.
    bool loadFirst(const std::vector<std::filesystem::path>& dirs);
    const Entry* find(const std::string& sha1Hex) const;
    // A Discord level downloaded as "<title> [<id>].sfmb_map": the entry whose name carries that "[<id>]". Only for an
    // online stage with no local file to hash yet.
    const Entry* findByOnlineId(const std::string& id) const;
    size_t approvedCount() const { return approved_; }
    size_t size() const { return bySha_.size(); }
    bool empty() const { return bySha_.empty(); }

private:
    std::unordered_map<std::string, Entry> bySha_;
    std::unordered_map<std::string, std::string> shaByOnlineId_;
    size_t approved_ = 0;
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
