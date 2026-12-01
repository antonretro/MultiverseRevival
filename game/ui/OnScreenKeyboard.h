#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>
#include "engine/ui/Kit.h"
#include "engine/ui/UiKit.h"

struct SDL_Renderer;

namespace mvr {

// The one on-screen keyboard (ours, Beta 5 pad parity): name entry, searches, the server address, level codes and the
// editor's text prompts all type through it when a pad, a TV remote or touch is in use. It works with:
//   pad / remote  d-pad moves the focus (wraps in a row; up / down pick the nearest key), A presses it,
//                 B deletes (cancels when the text is empty), X deletes, Y types a space, LB shift, RB symbols,
//                 Start = OK, Back = cancel
//   pointer       hover focuses, a click or tap presses (3DS: the stylus on the bottom screen)
//   keyboard      typing, Backspace, Enter = OK, Esc = cancel, Ctrl+V pastes
// The app owns one (AppContext::osk) and draws it over whatever screen opened it; open() takes callbacks.
// Layout: digits on top, QWERTY letters, then Shift / symbols / Space / Paste / Cancel / OK. Kind limits the characters
// (Name: letters, digits, space - . !; Code: base64url; Url: no spaces); Kind::Url has / : on the letter page.
class OnScreenKeyboard {
public:
    enum class Kind { Text, Name, Url, Code };
    enum class Result { None, Done, Cancel };
    enum class Key { Char, Shift, Symbols, Space, Del, Paste, Cancel, Ok };
    struct Cell {
        Key key = Key::Char;
        std::string text;  // Char: what it types; others: its label
        float w = 1;       // width in key units (a row is 10)
    };

    void open(std::string title, std::string text, size_t maxLen, Kind kind,
              std::function<void(const std::string&)> done, std::function<void()> cancel = nullptr);
    bool active() const { return active_; }
    void close() { active_ = false; }
    const std::string& text() const { return text_; }
    const std::string& title() const { return title_; }

    // Input. Each returns Done / Cancel on the press that ends it (the callback has run and the keyboard is closed).
    Result nav(bool up, bool down, bool left, bool right);
    Result pad(int padButton);                      // PadButton ids (A presses the focused key, ...)
    Result typeText(const char* utf8);              // physical keyboard text
    Result key(int sdlKeycode, bool ctrl);          // Backspace, Enter, Esc, Ctrl+V; arrows move the focus
    Result pointer(float x, float y, bool click);   // in the units of the last draw (kit units)
    Result press(int row, int col);                 // a key (tests, pointer)

    // Rows of the current page (shift / symbols applied).
    std::vector<std::vector<Cell>> rows() const;
    int focusRow() const { return row_; }
    int focusCol() const { return col_; }
    bool shift() const { return shift_; }
    bool symbols() const { return symbols_; }

    // Draws a dim over the canvas and the keyboard panel. bottomScreen: fill a 320x240 touch screen (3DS).
    void draw(SDL_Renderer* r, const UiSkin& skin, bool bottomScreen = false);
    float drawScale() const { return scale_; }  // px per unit of the last draw (pointer conversion)

private:
    Result finish(bool ok);
    void insert(const std::string& s);
    void backspace();
    bool allowed(unsigned char c) const;
    void clampFocus();

    bool active_ = false;
    std::string title_, text_;
    size_t maxLen_ = 32;
    Kind kind_ = Kind::Text;
    bool shift_ = false, symbols_ = false;
    int row_ = 1, col_ = 0;
    std::function<void(const std::string&)> done_;
    std::function<void()> cancel_;
    std::vector<std::vector<kit::FRect>> keyRects_;  // last draw, per row / col
    float scale_ = 1;
    int frame_ = 0;
};

}  // namespace mvr
