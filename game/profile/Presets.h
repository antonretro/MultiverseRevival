#pragma once
// Pre-built messages (ours; docs/server_protocol.md section 6 "No free text between players"): nothing another player can read is free
// text. A message is a phrase from a pick-list with its slots filled from word lists, or a stamp. On the wire (and in saves) only ids
// are stored: {"p": phraseId, "w": [wordId, ...]} or {"s": stampId}. The tables below ship with the game and are versioned (kVersion);
// unknown ids are dropped. Logic only, no drawing.
#include <optional>
#include <string>
#include <vector>

namespace mvr::presets {

constexpr int kVersion = 2;  // 2 (Beta 7): stamps 9-36, our profile icons

// A word list a phrase slot draws from.
enum class List { Praise = 1, Thing = 2, Style = 3, Place = 4 };

struct Word {
    int id;  // unique over all lists, never reused
    List list;
    const char* text;
};
struct Phrase {
    int id;                 // never reused
    const char* pattern;    // "[1] [2]!": a number in brackets is slot 1, 2 ... filled with a word of slotList(n)
    std::vector<List> slots;
};
struct Stamp {
    int id;
    const char* name;  // drawn as a picture by the screen; the name is its caption and its text form
};

const std::vector<Word>& words();
const std::vector<Phrase>& phrases();
const std::vector<Stamp>& stamps();
std::vector<const Word*> wordsOf(List list);
const Phrase* findPhrase(int id);
const Stamp* findStamp(int id);
const Word* findWord(int id);

// One message: a phrase with its words (one id per slot), or a stamp.
struct Message {
    int phrase = 0;            // 0 = this is a stamp
    std::vector<int> words;
    int stamp = 0;
    bool isStamp() const { return stamp != 0; }
    bool operator==(const Message& o) const { return phrase == o.phrase && words == o.words && stamp == o.stamp; }
};

bool valid(const Message& m);          // known ids, one word of the right list per slot
std::string render(const Message& m);  // "Great level!", "Try that jump", "[Star]"; empty when not valid
std::string toJson(const Message& m);  // {"p":2,"w":[1,2]} or {"s":3}
// Parses and validates; anything else (extra keys, text, unknown ids, wrong word lists) gives nothing: free text is refused.
std::optional<Message> fromJson(const std::string& json);

}  // namespace mvr::presets
