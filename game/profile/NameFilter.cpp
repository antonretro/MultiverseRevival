#include "game/profile/NameFilter.h"
#include <algorithm>
#include <array>
#include <cctype>

namespace mvr::namefilter {

namespace {

// Bad words and slurs, plain letters (they are normalised the same way as the name before the substring test, so write them as words).
// This is the shared, versioned table: extend it here and bump kVersion.
constexpr std::array kBadWords = {
    "fuck", "shit", "bitch", "cunt", "nigger", "nigga", "faggot", "retard", "whore", "slut", "asshole", "bastard", "dickhead", "cocksucker",
    "pussy", "rapist", "nazi", "hitler", "porn", "tits", "twat", "wanker", "paedo", "pedo", "molest", "cum", "jizz", "dildo",
    "blowjob", "handjob", "killyourself", "negro", "spic", "kike", "chink", "tranny", "coon",
};
// Impersonation: always a substring ...
constexpr std::array kImpersonationAnywhere = {"nintendo", "neoarc", "antonretro", "moderator"};
// ... and these only as a whole word (or the start of the name for the longer ones), so "Model" / "Modern Art" pass.
constexpr std::array kImpersonationEdge = {"admin", "mod", "staff", "official"};

std::string collapse(const std::string& s) {
    std::string out;
    for (char c : s)
        if (out.empty() || out.back() != c) out.push_back(c);
    return out;
}

bool contains(const std::string& hay, const std::string& needle) { return hay.find(needle) != std::string::npos; }

bool hasDigitRun(const std::string& s, size_t run) {
    size_t n = 0;
    for (char c : s) {
        if (c == ' ') continue;  // "12 34 5" is still a number
        n = std::isdigit(static_cast<unsigned char>(c)) ? n + 1 : 0;
        if (n >= run) return true;
    }
    return false;
}

uint32_t mix(uint32_t x) {  // a small integer hash, so seeds 1, 2, 3 ... give unrelated picks
    x += 0x9E3779B9u;
    x ^= x >> 16;
    x *= 0x85EBCA6Bu;
    x ^= x >> 13;
    x *= 0xC2B2AE35u;
    x ^= x >> 16;
    return x;
}

// Short words (6 letters at most) so "adjective noun NN" stays within 16 characters.
constexpr std::array kNameAdjectives = {"Swift", "Brave", "Lucky", "Tiny", "Jolly", "Sunny", "Fuzzy", "Happy", "Wild", "Zippy", "Bouncy", "Clever",
                                        "Sneaky", "Speedy", "Cosmic", "Mighty", "Sleepy", "Shiny", "Nimble", "Plucky"};
constexpr std::array kNameNouns = {"Koopa", "Goomba", "Toad", "Shroom", "Pipe", "Star", "Thwomp", "Boo", "Bobomb", "Yoshi", "Lakitu", "Cheep",
                                   "Spiny", "Bullet", "Coin", "Flower", "Chomp", "Wiggle", "Buzzy", "Squid"};
constexpr std::array kTitleAdjectives = {"Sunny", "Spooky", "Frozen", "Tricky", "Blazing", "Flying", "Secret", "Hidden", "Wobbly", "Stormy",
                                         "Golden", "Rocky", "Sleepy", "Bouncy", "Crazy", "Twisty", "Windy", "Mossy", "Sparkly", "Lava"};
constexpr std::array kTitleNouns = {"Castle", "Garden", "Canyon", "Fortress", "Island", "Cavern", "Meadow", "Tower", "Jungle", "Bridge",
                                    "Hills", "Valley", "Ruins", "Factory", "Harbor", "Peaks", "Swamp", "Desert", "Skyway", "Temple"};

}  // namespace

namespace {
std::string leetLower(const std::string& raw) {  // normalised but repeats kept (links are checked on this)
    std::string s;
    for (unsigned char c : raw) {
        char l = static_cast<char>(std::tolower(c));
        switch (l) {
            case '0': l = 'o'; break;
            case '1': l = 'i'; break;
            case '3': l = 'e'; break;
            case '4': l = 'a'; break;
            case '5': l = 's'; break;
            case '7': l = 't'; break;
            case '@': l = 'a'; break;
            case '$': l = 's'; break;
            case ' ': case '.': case '-': case '_': continue;
            default: break;
        }
        s.push_back(l);
    }
    return s;
}
}  // namespace

std::string normalise(const std::string& raw) { return collapse(leetLower(raw)); }

Result check(const std::string& raw) {
    const size_t first = raw.find_first_not_of(' ');
    if (first == std::string::npos) return {false, Reason::Length};
    const std::string name = raw.substr(first, raw.find_last_not_of(' ') - first + 1);
    if (static_cast<int>(name.size()) < kMinLen || static_cast<int>(name.size()) > kMaxLen) return {false, Reason::Length};
    for (unsigned char c : name)
        if (!std::isalnum(c) && c != ' ') return {false, Reason::Characters};  // also keeps '@', '.', '/' and ':' (links, e-mails) out
    if (hasDigitRun(name, 5)) return {false, Reason::Digits};
    const std::string n = normalise(name);
    const std::string flat = leetLower(name);  // repeats kept: "www" is three w
    if (contains(flat, "http") || contains(flat, "www") || contains(flat, "dotcom") || contains(flat, "dotnet") || contains(flat, "dotorg")) return {false, Reason::Link};
    for (const char* w : kImpersonationAnywhere)
        if (contains(n, collapse(w))) return {false, Reason::Impersonation};
    // The short ones: a whole word of the name ("Admin Bob", "Bob mod"), the whole name, or the start of it for the longer ones.
    for (const char* w : kImpersonationEdge) {
        const std::string e = collapse(w);
        if (n == e) return {false, Reason::Impersonation};
        if (e.size() >= 5 && n.compare(0, e.size(), e) == 0) return {false, Reason::Impersonation};
        size_t pos = 0;
        while (pos <= name.size()) {
            const size_t sp = name.find(' ', pos), end = sp == std::string::npos ? name.size() : sp;
            if (end > pos && normalise(name.substr(pos, end - pos)) == e) return {false, Reason::Impersonation};
            if (sp == std::string::npos) break;
            pos = sp + 1;
        }
    }
    for (const char* w : kBadWords)
        if (contains(n, collapse(w))) return {false, Reason::BadWord};
    return {};
}

std::string randomName(uint32_t seed) {
    const uint32_t h = mix(seed), h2 = mix(h ^ 0x5bd1e995u);
    std::string name = std::string(kNameAdjectives[h % kNameAdjectives.size()]) + " " + kNameNouns[(h >> 8) % kNameNouns.size()] + " " +
                       std::to_string(10 + h2 % 90);
    if (!check(name).ok) name = "Lucky Toad 42";  // a safe default if a word pair ever trips the table
    return name;
}

std::string randomTitle(uint32_t seed) {
    const uint32_t h = mix(seed ^ 0xA5A5A5A5u);
    std::string title = std::string(kTitleAdjectives[h % kTitleAdjectives.size()]) + " " + kTitleNouns[(h >> 8) % kTitleNouns.size()];
    if (!check(title).ok) title = "Sunny Castle";
    return title;
}

}  // namespace mvr::namefilter
