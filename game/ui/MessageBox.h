#pragma once
// One message box for text a level shows (Message Blocks, signs / NPCs, the princess's thanks): ours, 1.0 Beta 4.
// Speech Points keep the original's own Etc.sprite bubble (confirmed from v7.8), drawn in LevelViewerObjects.cpp.
//   - Look: rounded frame (1 px border + inner highlight), padding, a soft drop shadow, colours from one style table:
//     SMB-era styles (SMB, SMB1E, SMBLL, SMB2, SMB3, SML...) a cream box with a dark border; the rest (SMW, NSMB, SM3DW,
//     ...) a dark box with a white border and outlined white text.
//   - Place: the top of the screen under the HUD, or the bottom when Mario is in the top third; never over Mario. A small
//     tail points at the source when it is on screen.
//   - Feel: a short pop-in (scale + fade; none with Reduce motion); text wrapped by measured width (game/ui/LevelText.h);
//     an optional blinking ">" prompt in the corner.
#include <SDL.h>
#include <string>
#include <vector>

namespace mvr {

class BitmapFont;
class TextureCache;

struct MessageBoxStyle {
    SDL_Color fill, border, highlight;
    unsigned text = 0xFFFFFFFF;  // ARGB
    bool outline = true;         // outlined text (dark boxes)
};
// The style table: cream for SMB-era game styles, dark for the rest.
MessageBoxStyle messageBoxStyle(const std::string& gameStyle);
bool smbEraStyle(const std::string& gameStyle);

struct MessageBoxParams {
    int screenW = 416, screenH = 240;
    int playerY = -1;           // Mario's screen y (feet); -1 = unknown (top placement)
    int sourceX = -1, sourceY = -1;  // what the box speaks for, on screen; -1 = no tail
    int openFrames = 1000;      // frames since the box opened (pop-in)
    bool reduceMotion = false;
    bool prompt = false;        // the blinking ">" (more to read / press to close)
    int tick = 0;
    int maxTextWidth = 0;       // 0 = screen width - 64
    // Beta 6 #29 (Anthony: "make sure the text is smooth as well"): when set, the text is not drawn on the world's pixel grid;
    // its lines (world pixels, measured with this font; the ">" prompt as its own line) go here and the UI pass draws them
    // smooth at the output's resolution (drawClassicDialogueText, game/ui/DialogueBox.h).
    struct Line { std::string text; int x = 0, y = 0, w = 0; };
    std::vector<Line>* textOut = nullptr;
};
// Draws `text` (already unescaped) in the box. Returns the box rectangle (for tests / hit checks).
SDL_Rect drawMessageBox(SDL_Renderer* r, TextureCache& tex, const BitmapFont& font, const std::string& text,
                        const MessageBoxStyle& style, const MessageBoxParams& p);
// Where the box goes for a text block of w x h (no drawing): top under the HUD, or the bottom if Mario is up there.
SDL_Rect messageBoxRect(int w, int h, const MessageBoxParams& p);

}  // namespace mvr
