#pragma once
// First-time tutorial (ours, 1.0 Beta 4). An original level, Ours/Tutorial/Tutorial.map (made with the editor's level
// code by tools/tutorial/make_tutorial.cpp), and the tip boxes that pop up as Mario walks through it, from
// Ours/Tutorial/tutorial.json:
//   {"Level": "Tutorial.map", "Tips": [{"From": 2, "To": 14, "Title": "Walk", "Text": "Press {Left} / {Right} to walk."}]}
// From / To are tile columns: a tip shows while Mario's x is inside [From, To). {Left} {Right} {Up} {Down} {Jump} {Run}
// {Pause} become the player's key names. The editor's first-time tips are a fixed list here too. Logic only, no SDL.
#include <string>
#include <string_view>
#include <vector>

namespace mvr::tutorial {

struct Tip {
    int from = 0, to = 0;  // tile columns, [from, to)
    std::string title, text;
};
struct Script {
    std::string level;     // level file name, next to tutorial.json
    std::vector<Tip> tips;
};

Script parse(std::string_view json);
// Finds Tutorial/tutorial.json in the first of `dirs` that has it; `levelPath` gets the level's full path.
bool load(const std::vector<std::string>& dirs, Script& out, std::string& levelPath);

// The tip for Mario at tile column `tx`, or -1.
int tipAt(const Script& s, int tx);
// Replaces {Action} tokens: `keyName(action)` returns the name to show ("Z"), or "" to leave the token as the action
// name ("Jump").
template <class F>
std::string fillKeys(std::string text, F keyName) {
    size_t at = 0;
    while ((at = text.find('{', at)) != std::string::npos) {
        const size_t end = text.find('}', at);
        if (end == std::string::npos) break;
        const std::string action = text.substr(at + 1, end - at - 1);
        std::string name = keyName(action);
        if (name.empty()) name = action;
        text.replace(at, end - at + 1, name);
        at += name.size();
    }
    return text;
}

// Which tips a run has seen: each shows once per run, in order of first sight.
class Tracker {
public:
    void reset() { seen_.clear(); current_ = -1; }
    // Mario at column tx: returns the tip to show now (-1 none). A tip shown once is not shown again after Mario
    // leaves its range (so walking back does not repeat it).
    int update(const Script& s, int tx);
    int current() const { return current_; }
    const std::vector<int>& seen() const { return seen_; }

private:
    std::vector<int> seen_;
    int current_ = -1;
};

// The editor's first-time tips (title, text), shown one after another the first time the editor opens.
struct EditorTip { const char* title; const char* text; };
const std::vector<EditorTip>& editorTips();

}  // namespace mvr::tutorial
