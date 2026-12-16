#include "game/profile/Presets.h"
#include <nlohmann/json.hpp>

namespace mvr::presets {

namespace {
using L = List;
// Ids are never reused or renumbered: a message stored today must read the same after an update.
const std::vector<Word> kWords = {
    {1, L::Praise, "Great"}, {2, L::Praise, "Awesome"}, {3, L::Praise, "Fun"}, {4, L::Praise, "Tricky"}, {5, L::Praise, "Cool"}, {6, L::Praise, "Fantastic"},
    {10, L::Thing, "level"}, {11, L::Thing, "jump"}, {12, L::Thing, "music"}, {13, L::Thing, "secret"}, {14, L::Thing, "trick"}, {15, L::Thing, "idea"},
    {20, L::Style, "Super Mario Bros"}, {21, L::Style, "Mario World"}, {22, L::Style, "Mario 64"}, {23, L::Style, "Yoshi's Island"}, {24, L::Style, "Wario Land"},
    {30, L::Place, "the end"}, {31, L::Place, "the castle"}, {32, L::Place, "the pipe"}, {33, L::Place, "the secret"},
};
const std::vector<Phrase> kPhrases = {
    {1, "Thanks!", {}},
    {2, "[1] [2]!", {L::Praise, L::Thing}},
    {3, "Try that [1]", {L::Thing}},
    {4, "Let's play [1]", {L::Style}},
    {5, "Can you beat [1]?", {L::Place}},
    {6, "Good game!", {}},
    {7, "Nice try!", {}},
    {8, "Play my level!", {}},
};
const std::vector<Stamp> kStamps = {
    {1, "Star"}, {2, "Coin"}, {3, "Mushroom"}, {4, "Heart"}, {5, "Question block"}, {6, "1-Up"}, {7, "Fire flower"}, {8, "Cap"},
    // Beta 7 (version 2): the 28 built-in profile icons (data/ours/Resources/Sprite/ProfileIcons, in file order) as stamps.
    {9, "Happy"}, {10, "Derp"}, {11, "Crosseyed"}, {12, "Tongue"}, {13, "Wink"}, {14, "Cool"}, {15, "Sleepy"},
    {16, "Shocked"}, {17, "Angry"}, {18, "Nerd"}, {19, "Drool"}, {20, "Love"}, {21, "Sick"}, {22, "Upside down"},
    {23, "Silly teeth"}, {24, "Melting"}, {25, "Heart"}, {26, "Star"}, {27, "Ghost"}, {28, "Cat"}, {29, "Slime"},
    {30, "Pizza"}, {31, "Skull"}, {32, "Rocket"}, {33, "Gamepad"}, {34, "Crown"}, {35, "Cupcake"}, {36, "Robot"},
};
}  // namespace

const std::vector<Word>& words() { return kWords; }
const std::vector<Phrase>& phrases() { return kPhrases; }
const std::vector<Stamp>& stamps() { return kStamps; }

std::vector<const Word*> wordsOf(List list) {
    std::vector<const Word*> out;
    for (const Word& w : kWords)
        if (w.list == list) out.push_back(&w);
    return out;
}
const Phrase* findPhrase(int id) {
    for (const Phrase& p : kPhrases)
        if (p.id == id) return &p;
    return nullptr;
}
const Stamp* findStamp(int id) {
    for (const Stamp& s : kStamps)
        if (s.id == id) return &s;
    return nullptr;
}
const Word* findWord(int id) {
    for (const Word& w : kWords)
        if (w.id == id) return &w;
    return nullptr;
}

bool valid(const Message& m) {
    if (m.isStamp()) return m.phrase == 0 && m.words.empty() && findStamp(m.stamp) != nullptr;
    const Phrase* p = findPhrase(m.phrase);
    if (!p || m.words.size() != p->slots.size()) return false;
    for (size_t i = 0; i < p->slots.size(); ++i) {
        const Word* w = findWord(m.words[i]);
        if (!w || w->list != p->slots[i]) return false;
    }
    return true;
}

std::string render(const Message& m) {
    if (!valid(m)) return {};
    if (m.isStamp()) return std::string("[") + findStamp(m.stamp)->name + "]";
    const Phrase* p = findPhrase(m.phrase);
    std::string out;
    const std::string pat = p->pattern;
    for (size_t i = 0; i < pat.size(); ++i) {
        if (pat[i] == '[' && i + 2 < pat.size() + 0 && pat[i + 1] >= '1' && pat[i + 1] <= '9' && pat[i + 2] == ']') {
            out += findWord(m.words[static_cast<size_t>(pat[i + 1] - '1')])->text;
            i += 2;
        } else {
            out.push_back(pat[i]);
        }
    }
    // A sentence starts with a capital ("level!" never happens: the praise word comes first, but a slot may start a pattern).
    if (!out.empty() && out[0] >= 'a' && out[0] <= 'z') out[0] = static_cast<char>(out[0] - 'a' + 'A');
    return out;
}

std::string toJson(const Message& m) {
    nlohmann::json j;
    if (m.isStamp()) j["s"] = m.stamp;
    else {
        j["p"] = m.phrase;
        j["w"] = m.words;
    }
    return j.dump();
}

// An integer in a sane id range (so 4294967299 can never wrap into a valid id).
static bool smallInt(const nlohmann::json& j) {
    if (!j.is_number_integer()) return false;
    const long long v = j.get<long long>();
    return v >= 0 && v <= 1000000;
}

std::optional<Message> fromJson(const std::string& json) {
    const nlohmann::json j = nlohmann::json::parse(json, nullptr, false);
    if (!j.is_object()) return std::nullopt;
    Message m;
    for (auto it = j.begin(); it != j.end(); ++it) {  // only "p" / "w" / "s": any other field (text!) is refused
        if (it.key() == "s" && smallInt(*it)) m.stamp = it->get<int>();
        else if (it.key() == "p" && smallInt(*it)) m.phrase = it->get<int>();
        else if (it.key() == "w" && it->is_array()) {
            for (const auto& w : *it) {
                if (!smallInt(w)) return std::nullopt;
                m.words.push_back(w.get<int>());
            }
        } else return std::nullopt;
    }
    if (m.stamp != 0 && (m.phrase != 0 || !m.words.empty())) return std::nullopt;
    if (!valid(m)) return std::nullopt;
    return m;
}

}  // namespace mvr::presets
