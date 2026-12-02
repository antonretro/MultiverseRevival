#include "game/profile/NameFilter.h"
#include <algorithm>
#include <array>
#include <vector>

namespace mvr::namefilter {

namespace {

// ---- The tables (shared with the server; extend here and bump kVersion). Words are plain letters.
// Long, unambiguous words: found anywhere in the name once spaces are stripped and repeats collapsed ("f u c k", "fuuuck").
constexpr std::array kBadSubstrings = {
    "fuck", "bitch", "nigger", "nigga", "faggot", "retard", "whore", "asshole", "bastard", "dickhead", "cocksucker", "hitler", "killyourself",
    "blowjob", "handjob", "tranny", "wanker", "jizz", "dildo",
};
// Short or ambiguous words: only as a whole word of the name (with an optional number after it), or stretched ("cooom"). Substring matching
// would reject Falcon, Document, Torpedo, Montenegro, Therapist, Spicy, Hospice and Shiitake.
constexpr std::array kBadWords = {
    "shit", "cunt", "slut", "pussy", "nazi", "porn", "tits", "twat", "kkk", "paedo", "pedo", "cum", "spic", "kike", "chink", "coon",
    "rapist", "rape", "molest",
};
// Those that also count at the START of a word ("ShitHead", "Cunty"), because nothing innocent starts with them.
constexpr std::array kBadPrefixes = {"shit", "cunt", "slut", "pussy"};
// Impersonation: these anywhere in the name ...
constexpr std::array kImpersonationAnywhere = {"nintendo", "neoarc", "antonretro", "moderator"};
// ... and these only as a whole word (optionally with a number), so "Model" / "Modern Art" / "Staffordshire" / "Officially" pass.
constexpr std::array kImpersonationWords = {"admin", "mod", "staff", "official"};

bool isAlnumAscii(unsigned char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'); }
bool isDigitAscii(char c) { return c >= '0' && c <= '9'; }
char lowerAscii(unsigned char c) { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : static_cast<char>(c); }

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
        n = isDigitAscii(c) ? n + 1 : 0;
        if (n >= run) return true;
    }
    return false;
}

// lower case + leetspeak, separators dropped, repeats KEPT.
std::string leetLower(const std::string& raw) {
    std::string s;
    for (unsigned char c : raw) {
        char l = lowerAscii(c);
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

// The words of a name: split at spaces; a run of single letters ("s h i t") is joined into one word.
std::vector<std::string> wordsOf(const std::string& name) {
    std::vector<std::string> raw, out;
    std::string cur;
    for (char c : name) {
        if (c == ' ') { if (!cur.empty()) raw.push_back(cur); cur.clear(); }
        else cur.push_back(c);
    }
    if (!cur.empty()) raw.push_back(cur);
    std::string joined;
    auto flushJoined = [&] { if (!joined.empty()) out.push_back(joined); joined.clear(); };
    for (const std::string& w : raw) {
        if (w.size() == 1) { joined += w; continue; }
        flushJoined();
        out.push_back(w);
    }
    flushJoined();
    return out;
}

// A word with a trailing number cut off ("Cum42" -> "cum"), leetspeak undone ("sh1t" -> "shit").
std::string wordForm(const std::string& w) {
    std::string t = leetLower(w);
    // a trailing number was leetspeak-converted: cut the digits from the ORIGINAL word instead
    size_t end = w.size();
    while (end > 0 && isDigitAscii(w[end - 1])) --end;
    if (end < w.size() && end > 0) t = leetLower(w.substr(0, end));
    return t;
}

// `form` is the word `w` exactly, or `w` with letters stretched ("cooom", "shiiit"): never a shorter word that merely collapses to it ("con").
bool isWord(const std::string& form, const std::string& w) { return form == w || (form.size() > w.size() && collapse(form) == collapse(w)); }

}  // namespace

std::string normalise(const std::string& raw) { return collapse(leetLower(raw)); }

Result check(const std::string& raw) {
    const size_t first = raw.find_first_not_of(' ');
    if (first == std::string::npos) return {false, Reason::Length};
    const std::string name = raw.substr(first, raw.find_last_not_of(' ') - first + 1);
    if (static_cast<int>(name.size()) < kMinLen || static_cast<int>(name.size()) > kMaxLen) return {false, Reason::Length};
    for (unsigned char c : name)
        if (!isAlnumAscii(c) && c != ' ') return {false, Reason::Characters};  // also keeps '@', '.', '/' and ':' (links, e-mails) out
    if (hasDigitRun(name, 5)) return {false, Reason::Digits};
    const std::string flat = leetLower(name);  // spaces stripped, repeats kept: "www" is three w
    if (contains(flat, "http") || contains(flat, "www") || contains(flat, "dotcom") || contains(flat, "dotnet") || contains(flat, "dotorg")) return {false, Reason::Link};
    const std::string n = collapse(flat);
    for (const char* w : kImpersonationAnywhere)
        if (contains(n, collapse(w))) return {false, Reason::Impersonation};
    const std::vector<std::string> words = wordsOf(name);
    for (const std::string& w : words) {
        const std::string form = wordForm(w);
        for (const char* imp : kImpersonationWords)
            if (isWord(form, imp)) return {false, Reason::Impersonation};
    }
    for (const char* w : kBadSubstrings)
        if (contains(n, collapse(w))) return {false, Reason::BadWord};
    for (const std::string& w : words) {
        const std::string form = wordForm(w);
        for (const char* bad : kBadWords)
            if (isWord(form, bad)) return {false, Reason::BadWord};
        for (const char* bad : kBadPrefixes)
            if (form.compare(0, std::string(bad).size(), bad) == 0) return {false, Reason::BadWord};
    }
    return {};
}

bool looksOffensive(const std::string& raw) {
    const std::string flat = leetLower(raw);
    if (contains(flat, "http") || contains(flat, "www") || contains(flat, "dotcom") || contains(flat, "dotnet") || contains(flat, "dotorg")) return true;
    const std::string n = collapse(flat);
    for (const char* w : kBadSubstrings)
        if (contains(n, collapse(w))) return true;
    std::string spaced = raw;  // punctuation splits words too ("Level!" -> "Level")
    for (char& c : spaced)
        if (!isAlnumAscii(static_cast<unsigned char>(c)) && c != '@' && c != '$') c = ' ';
    for (const std::string& w : wordsOf(spaced)) {
        const std::string form = wordForm(w);
        for (const char* bad : kBadWords)
            if (isWord(form, bad)) return true;
        for (const char* bad : kBadPrefixes)
            if (form.compare(0, std::string(bad).size(), bad) == 0) return true;
    }
    return false;
}

namespace {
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
