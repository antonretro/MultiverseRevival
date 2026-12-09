#pragma once
// The dialogue box's typewriter, as pure logic (Beta 6 item 29, Anthony: "more dynamic when talking to characters"). No SDL, no
// renderer: the level (LevelViewer::tickDialogue) steps it once per tick and plays what it reports; tests drive it directly.
//
// Pace: each speaker has a voice (voiceFor): ticks per letter, a long stop after . ! ? (and each dot of "..."), a short one
// after , ; : and at the end of a line. Holding the button types one letter a tick and skips the stops; a press shows the whole
// page, the next press goes to the next page, the last one closes the box. A Message Block keeps the original's stops in both
// looks (5 ticks a letter, 25 after "." only); only its blips are ours.
// Classic (Options > Menu look: Classic) keeps the original's pace exactly (v7.8 [C]): a Message Block 1 letter every 5 ticks,
// 25 after "."; an NPC / sign every 2, 10 after "." "," "!"; the "Text" sound on every letter.
// Blips (ours): the style's own "Text" sound, played at the voice's pitch, only on letters / digits and at most one every
// `blipGap` ticks, so fast text (holding) never machine-guns it.
// Emphasis (ours): ALL-CAPS words (2+ letters) and the word with a "!" pop in and give the box a small shake. Plain text, so
// original levels need nothing new; a text that is all capitals is not shouting every word (only its "!" words count).
#include <string>
#include <vector>

namespace mvr::dlgpace {

// Per-byte flags of a page (DialogueLayout::pageFlags).
enum : unsigned char { kEmphasis = 1, kLineEnd = 2 };

// Which bytes of `text` (the whole text, effect tags already stripped; spaces and "\n" kept) are emphasised.
std::vector<unsigned char> emphasisMask(const std::string& text);

struct Voice {
    int charTicks = 2;    // ticks per letter
    int longPause = 10;   // after . ! ?
    int shortPause = 6;   // after , ; :
    int linePause = 6;    // at the end of a line
    int blipGap = 3;      // at least this many ticks between two blips
    int pitchPct = 100;   // the blip's pitch (100 = the sound as recorded)
};
// kind: DialogueView::Kind as an int (0 Message, 1 Npc, 2 Sign, 3 Princess); speaker: the name plate.
Voice voiceFor(int kind, const std::string& speaker, bool classic);

// Ticks to wait after the letter at `at` of `page` was typed. flags: per byte of page (may be shorter / empty).
int delayAfter(const Voice& v, int kind, const std::string& page, const std::vector<unsigned char>& flags, int at, bool classic);

struct Page {
    const std::string* text = nullptr;               // the shown page's bytes (lines joined)
    const std::vector<unsigned char>* flags = nullptr;
    int chars = 1 << 20;  // bytes on the page (1 << 20 until the UI laid it out: nothing counts as fully typed)
    int pages = 1;
};

enum class Action { None, FinishPage, NextPage, Close };

struct Step {
    int typed = -1;          // the byte typed this tick (-1 = none)
    bool blip = false;       // play the talk blip
    bool emphasis = false;   // an emphasised word started: shake the box
    Action action = Action::None;
};

struct Typewriter {
    int page = 0;
    int reveal = 0;          // bytes of the page typed so far
    int wait = 0;            // ticks until the next letter
    int sinceBlip = 1 << 20; // ticks since the last blip
    int idle = 0;            // ticks since the last letter (the pop of the last letters finishes)
    int pageTicks = 0;       // ticks since the page started (name / portrait bounce)
    void reset() { *this = Typewriter{}; }
    // One tick. press: a fresh press (Jump / A, Enter, a click, a tap); held: the button kept down (types fast).
    Step tick(const Voice& v, int kind, const Page& p, bool press, bool held, bool instant, bool classic);
};

}  // namespace mvr::dlgpace
