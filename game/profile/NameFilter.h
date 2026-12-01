#pragma once
// Name moderation (ours; docs/server_protocol.md section 6 "Name moderation"): the SAME rules the level server will use, so the client can
// say "no" before anything is sent. Player names and online level titles may be typed but must pass check(); a rejected, reported or
// hidden name falls back to randomName() / randomTitle() (two words + a number, adjective + noun). Logic only, no drawing.
//
// Rules (version 1, bump kVersion when the tables below change):
//   - 3..16 characters, letters / digits / spaces only (after trimming);
//   - normalise first: lower case, leetspeak (0>o 1>i 3>e 4>a 5>s 7>t @>a $>s), spaces / dots / dashes / underscores stripped, repeats collapsed;
//   - rejected when the normalised text contains a bad word / slur, looks like a URL or an e-mail, has a run of 5+ digits, or impersonates
//     Nintendo, neoarc, AntonRetro, admin, mod, moderator, staff or official (the short ones only as a whole word of the name, or the
//     start of it for admin / staff / official, so "Model" or "Modern Art" are fine).
#include <cstdint>
#include <string>

namespace mvr::namefilter {

constexpr int kVersion = 1;
constexpr int kMinLen = 3, kMaxLen = 16;
constexpr const char* kRejectedText = "That name can't be used, try another one.";

enum class Reason { Ok, Length, Characters, BadWord, Link, Digits, Impersonation };

struct Result {
    bool ok = true;
    Reason reason = Reason::Ok;
};

// lower case, leetspeak undone, spaces . - _ stripped, repeated characters collapsed ("Sh1iit" -> "shit").
std::string normalise(const std::string& raw);
// The rules above. `raw` is what the player typed (leading / trailing spaces are ignored).
Result check(const std::string& raw);
inline bool allowed(const std::string& raw) { return check(raw).ok; }
// For text another server already accepted (titles / names from neoarc's server, docs/neoarc_server.md): only the bad-word and
// link rules, no length or character limits. True = do not show it.
bool looksOffensive(const std::string& raw);

// Two words + a number, "Swift Koopa 42" (always passes check(), always 16 characters or fewer). The seed picks it, so the same seed
// gives the same name (a dice re-roll passes a new seed).
std::string randomName(uint32_t seed);
// Adjective + noun for an online level title, "Sunny Castle". Always passes check().
std::string randomTitle(uint32_t seed);

}  // namespace mvr::namefilter
