#pragma once
// The in-level dialogue box (1.0 D14, Anthony: "the dialogue system still isn't redeveloped, like I said a lot of times").
// One box for every text a level shows while you play: Message Blocks (1022), NPCs and signs (6032 / 6052), the princess's
// thanks. The level (LevelViewer) decides WHAT shows and WHEN (and pauses play while a box waits for you); this draws it in
// the UI pass with the kit, so the text is crisp at every window size, on the 3DS and on a TV.
// Behaviour (Anthony, docs/QUEUE.md item 51): always at the top of the screen under the HUD, never moves, never goes below
// Mario; compact (only as tall as the text, at most a third of the screen); long text is split into pages with a small
// blinking arrow; the text types out ("Text" sound, the NPC's original typewriter [C]) and a press shows the whole page,
// the next press goes to the next page, the last one closes it; Jump / A, Enter, a click or a tap all press; a visible
// close hint. Look: a style-aware card (cream with dark ink for the SMB-era styles, dark with white text for the rest),
// the speaker's name plate with an icon, a tail to the speaker when it is on screen, a short pop-in (none with Reduce
// motion). Options > Menu look: Classic keeps the Beta 4 pixel box (game/ui/MessageBox.h), drawn in the world pass.
// Beta 6 #62c (the default look, variant 3): a speech bubble instead: one shape with its tail, placed just above (or below) the
// speaker so the tail points at them, never over Mario; signs / Message Blocks get no tail; a plain name tab; no portrait.
#include <cmath>
#include <string>
#include <vector>

struct SDL_Renderer;
struct SDL_Texture;

namespace mvr {

class UiSkin;

struct DialogueView {
    bool on = false;
    enum class Kind { Message, Npc, Sign, Princess } kind = Kind::Message;
    std::string speaker;   // the name plate ("Toad", "neoarc", "Sign", "Princess"); empty = none
    std::string text;      // the whole text, unescaped ("\n" = a new line)
    int srcX = -1, srcY = -1;  // the speaker on the world view (world pixels), -1 = off screen / none
    bool blocking = false; // play waits: a press pages / closes; false = shown while it lasts (the princess)
    int page = 0;          // the page shown
    int reveal = 0;        // characters of that page typed so far (a large number = all)
    int openTicks = 0;     // ticks since this box opened (pop-in)
    std::string style;     // the game style (frame colours)
    float textScale = 1.0f;  // an NPC's TextFont: 1 Small, 0.75 Tiny, 1.25 ThemeFont (NonPlayerCharacter.h)
    bool wordWrap = true;    // false: lines break only at the text's own "\n"
    int effect = 0;          // TextEffect: how the text shows (below); a message's own setting, "MVRTextEffect" in the level
    // Beta 6 #29 (ours, the look; Classic has none of it):
    int pageTicks = 1 << 20; // ticks since the page started: the name pill and the portrait hop once
    int idleTicks = 1 << 20; // ticks since the last letter was typed (a letter's pop finishes even when it is the page's last)
    float shake = 0;         // 0..1: the box's small shake when an emphasised word starts
    int charTicks = 2;       // the speaker's ticks per letter (a letter's age for its pop: dlgpace::Voice::charTicks)
    bool emphasis = false;   // ALL-CAPS / "!" words pop in as they type (only with the plain Typewriter effect)
    SDL_Texture* portrait = nullptr;  // the speaker's own sprite frame in the portrait disc (else the kind's icon)
    int portraitX = 0, portraitY = 0, portraitW = 0, portraitH = 0;  // its rectangle on the sheet
    bool portraitFlip = false;
    int playerX = -1, playerY = -1;  // Mario on the world view (world pixels: centre x, feet y), -1 = none: the bubble keeps off him
};

// Text effects (b55, ours). 0 Typewriter is the default: steady letter by letter with the soft "Text" tick. Inline tags give one
// stretch its own effect: {shake}WHAT{/}  {wave}..{/}  {pop}..{/}  {fade}..{/}  {rainbow}..{/}. Reduce motion: every effect falls
// back to the plain typewriter (Instant stays instant).
enum class TextEffect { Typewriter = 0, Instant, Pop, Wave, Shake, Fade, Rainbow, Count };
const char* const* textEffectNames();  // Count labels, for the editor's dropdown
// The text without its effect tags (what is typed, wrapped and counted); `fx`, when given, gets one value per byte of the result
// (0 = the message's own effect, else a TextEffect >= Pop).
std::string stripDialogueTags(const std::string& text, std::vector<unsigned char>* fx = nullptr);

struct DialogueLayout {
    int pages = 1;      // pages the text needs at this window size
    int pageChars = 0;  // characters on the shown page (the typewriter's end)
    std::string pageText;  // that page's characters in order (the typewriter's pauses look at them)
    std::vector<unsigned char> pageFlags;  // per byte of pageText: dlgpace::kEmphasis / kLineEnd (DialoguePacing.h)
};

// Draws the box; returns the layout so the level knows when a page is fully typed and how many pages there are.
DialogueLayout drawDialogue(SDL_Renderer* r, const UiSkin& skin, const DialogueView& d, bool reduceMotion);
// The same wrap / pagination without drawing (tests; a fixed size in kit units).
DialogueLayout layoutDialogue(const std::string& text, float maxTextW, int linesPerPage, int page, float textSize, bool wordWrap = true);

// The Classic box's text (Options > Menu look: Classic, Beta 6 #29): the box stays the Beta 4 pixel box in the world pass, its
// text is drawn here in the UI pass, smooth at the output's resolution, on the same lines / places the pixel font laid out.
struct ClassicDialogueText {
    struct Line { std::string text; int x = 0, y = 0, w = 0; };  // world pixels (MessageBoxParams::Line)
    std::vector<Line> lines;
    unsigned argb = 0xFFFFFFFF;  // the style's text colour
    bool outline = false;        // dark boxes: outlined white text
};
void drawClassicDialogueText(SDL_Renderer* r, const UiSkin& skin, const ClassicDialogueText& t);

// The idle hop of the box's Next / Close button (ours, Beta 6: Anthony "make its bobbing smooth"): `t` seconds of real time ->
// a y offset in kit units, 0 (rest) up to -1.5, sine-eased at both ends (a cosine), one hop every 0.63 s, never rounded.
inline float idleHop(float t) { return -0.75f * (1.0f - std::cos(t * 10.0f)); }

// Press to talk (Options > Game > Dialogue, ours): a small "Talk" bubble over the speaker (worldX / worldY: its top centre
// on the world view, world pixels) with the button to press: `key` drawn as a badge ("Up", the bound key, "Tap").
// b55: worldX / worldY are fractional (locked to the speaker, from the smoothed camera); `alpha` 0..1 is the fade in / out, and the
// bubble rises 4 px into place as it fades in (no rise with Reduce motion).
void drawTalkPrompt(SDL_Renderer* r, const UiSkin& skin, float worldX, float worldY, const std::string& key, int tick, bool reduceMotion,
                    float alpha = 1.0f);

// Text tokens a level's text may hold, as Demo 2.1 fills them (FUN_00556590 [C]): {Name} the character being played (Mario,
// Luigi, Toad, Peach, or the costume's name), {UserName} / {USERNAME} the player's name (the demo had "Demo User"; ours: the
// profile name, the second in capitals), {FPS} {FPS.1} {FPS.2} the frame rate with 0 / 1 / 2 decimals, {SpriteCount} the
// objects in the level. Anything else in braces stays as typed.
struct DialogueTokens {
    std::string name, userName;
    double fps = 60.0;
    int spriteCount = 0;
};
std::string fillDialogueTokens(const std::string& text, const DialogueTokens& t);

}  // namespace mvr
