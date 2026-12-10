#pragma once
// Pixel art editor for the Manage dialog (ours). It draws the level's "Texture" pictures: {ID, Width, Height, DataType,
// Data} with DataType "ZippedBase64" and Data = base64(zlib(RGBA rows, BOTTOM to top in the file, 4 bytes a pixel)). That is the
// format game/objects/PixelArt.cpp reads and all 400 pictures in the shipped levels use. The editor's Bitmap is top-down;
// encode / decode swap the rows.
//
// Status of the numbers: the encoding and the RGBA order are confirmed from the files; the 64 px side limit and the
// 8 px size steps of a new picture are confirmed (Demo 2.1 MarioMapEditor.exe and Stage::AddCustomTexture, see the
// token notes below). The 16-colour palette is ours. Keys: see draw() and handleEvent(). Mouse works everywhere the keys do.
#include <cstdint>
#include <optional>
#include <string>
#include <vector>
#include <SDL.h>
#include <nlohmann/json.hpp>
#include "engine/ui/UiKit.h"

namespace mvr {

namespace pixelart {

using Colour = uint32_t;  // 0xRRGGBBAA
constexpr Colour kClear = 0;
constexpr int kMinSide = 1;
constexpr int kMaxSide = 64;

constexpr Colour rgba(unsigned r, unsigned g, unsigned b, unsigned a = 255) {
    return ((r & 255u) << 24) | ((g & 255u) << 16) | ((b & 255u) << 8) | (a & 255u);
}
int channel(Colour c, int i);                 // 0 R, 1 G, 2 B, 3 A
Colour withChannel(Colour c, int i, int v);  // v clamped to 0..255

struct Bitmap {
    int w = 0, h = 0;
    std::vector<uint8_t> px;  // RGBA, rows top to bottom
    Bitmap() = default;
    Bitmap(int width, int height);  // transparent
    bool inside(int x, int y) const { return x >= 0 && y >= 0 && x < w && y < h; }
    Colour get(int x, int y) const;
    void set(int x, int y, Colour c);  // ignores pixels outside
};

// The Data string: base64(zlib(RGBA)). Status: confirmed (round trip of the shipped pictures).
std::string encode(const Bitmap& b);
// Width x Height picture from a Data string; nullopt when it does not decode or is too short.
std::optional<Bitmap> decode(int width, int height, const std::string& data);
// A Texture entry -> picture (nullopt for an entry the loader would skip too).
std::optional<Bitmap> decodeEntry(const nlohmann::json& entry);
nlohmann::json makeEntry(const std::string& id, const Bitmap& b);
// "Art1", "Art2", ... the first ID no entry of `textures` uses.
std::string nextId(const nlohmann::json& textures);

// Demo 2.1's PixelArt tokens (8.0 "PixelArt tokens"). Status: confirmed from the 2.1 decomp unless marked.
//   cost     a picture costs (Width / 8) * (Height / 8) tokens, C integer division. Editor MarioMapEditor.exe @0061f120
//            (fastcall: (ecx / 8) * (edx / 8)); game Mario.exe Stage::AddCustomTexture, _global.c l.301156
//            "iVar5 = (iVar5 / 8) * (int)local_18;".
//   limit    0x101 = 257 tokens a stage, the sum over the main stage's "Texture" list (_global.c FUN_00597fc0, l.301403:
//            walks the 0x480 parent chain to the main stage, then sums its list at +0xe4). Editor @004b4440 returns 0x101,
//            @00660170 = 0x101 - used. (A 2.1 stage's message still says "128 tokens": text written for 8.0.)
//   check    a new picture is refused when cost > available, with "There are not enough available token so you can't
//            create this." (editor @004a99ac: cmp required, [this+0x174] available; jle = allowed, so equal fits).
//   title    the PixelArt manager's title ends in " | Token used %d/%d (%d available)" (editor @004b4450).
//   sizes    the create dialog's size grid gives 8 .. 64 in steps of 8 a side, 16 x 16 first (editor @004a9b79 clamps the
//            cell to 7 and stores cell * 8 + 8; "16x16" default). The game's AddCustomTexture throws "Invalid PixelArt"
//            for a side that is not a multiple of 8 in 0 .. 64 and for a picture over the budget (l.301151 - 301181);
//            we keep loading every level as before (ours: no level is refused).
constexpr int kTokenLimit = 0x101;
constexpr int kSizeStep = 8;
constexpr int tokenCost(int w, int h) { return (w / 8) * (h / 8); }
int tokensUsed(const nlohmann::json& textures);  // the sum of tokenCost over the list (entries that are not objects: 0)
inline int tokensAvailable(const nlohmann::json& textures) { return kTokenLimit - tokensUsed(textures); }
// "Token used 12/257 (245 available)": the manager title's text (the original's format without the " | " in front).
std::string tokenTitle(const nlohmann::json& textures);
inline constexpr const char* kNoTokensToCreate = "There are not enough available token so you can't create this.";

// Editing operations (pure; the class below wraps them with undo and the mouse / keys).
void stroke(Bitmap& b, int x0, int y0, int x1, int y1, Colour c);  // straight line of pixels (pencil or eraser)
void fill(Bitmap& b, int x, int y, Colour c);                       // 4-way flood fill of the same colour
void flipH(Bitmap& b);
void flipV(Bitmap& b);
void clear(Bitmap& b);

extern const Colour kPalette[16];

}  // namespace pixelart

class PixelArtEditor {
public:
    enum class Result { None, Save, Cancel };
    enum class Tool { Pencil, Eraser, Fill, Pick };

    // Opens picture `index` of the Texture list. index -1 starts a new picture: the size chooser comes first.
    // False when the picture at `index` cannot be decoded.
    bool open(const nlohmann::json& textures, int index);
    int index() const { return index_; }
    const std::string& id() const { return id_; }
    bool sizing() const { return sizing_; }
    const pixelart::Bitmap& bitmap() const { return bmp_; }
    nlohmann::json entry() const { return pixelart::makeEntry(id_, bmp_); }

    // Keys and mouse, in the 416x240 menu area (the editor maps the pointer there).
    Result handleEvent(const SDL_Event& e);
    // Pad (PadButton ids; down / up edges): d-pad moves the cursor (paints while A is held), A paints, X next tool,
    // Y colour bars, LB / RB colour, B undo, LT / RT flip, Start save, Back cancel. Size chooser: d-pad, A / Start create.
    Result pad(int button, bool down);
    // Kit look (docs/modals.md: one modern painter for the editor's pixel art, the enemy template picture and the avatar).
    void draw(SDL_Renderer* r, const UiSkin& skin) const;
    // Where the 416x240 area sits on the UI canvas: the editor draws at (0, 0); the avatar painter at the menu offset.
    void setOrigin(int x, int y) { originX_ = x; originY_ = y; }

    // Editing (each stroke, fill, flip or clear is one undo step).
    void setTool(Tool t) { tool_ = t; }
    Tool tool() const { return tool_; }
    void setColour(pixelart::Colour c) { colour_ = c; }
    pixelart::Colour colour() const { return colour_; }
    void beginStroke(Tool t);
    void paintAt(int x, int y);
    void endStroke();
    void flipH();
    void flipV();
    void clearAll();
    void undo();
    void redo();
    bool canUndo() const { return !undo_.empty(); }
    bool canRedo() const { return !redo_.empty(); }
    bool padPainting() const { return padPaint_; }
    // Size chooser (sizing() only): sets the new picture's size and leaves the chooser.
    void setSize(int w, int h);
    // Tokens (Demo 2.1): the stage's free tokens, set by the screen that opens a new picture (default: the whole budget).
    // Create in the size chooser is refused while tokensRequired() > tokensAvailable(); refused() then holds the message.
    void setTokensAvailable(int n) { tokensAvail_ = n; }
    int tokensAvailable() const { return tokensAvail_; }
    int tokensRequired() const { return pixelart::tokenCost(sizeW_, sizeH_); }
    bool tryCreate();  // Create / Enter / pad A: setSize when the tokens allow, else the refusal message
    const std::string& refused() const { return refused_; }

private:
    bool padPaint_ = false;  // pad A held: the d-pad paints as it moves

public:
    void setSizeFocus(int which) { sizeFocus_ = which; }
    // The right column's parts (tools, palette, colour, R G B A sliders, commands) never overlap (tests).
    static bool layoutClean();
    // The painter's width in UI units (416 menu area; 400 / 320 on the 3DS screens): the right column hugs the edge.
    // The screen that shows it sets this before input and drawing (Avatar, the editor).
    static void setLayoutWidth(int w);
    static int layoutWidth();
    int sizeW() const { return sizeW_; }
    int sizeH() const { return sizeH_; }

private:
    enum class Btn { Undo, Redo, FlipH, FlipV, Clear, Save, Cancel };
    static UiRect buttonRect(Btn b);
    static UiRect toolRect(int i);
    static UiRect swatchRect(int i);
    static UiRect barRect(int channel);
    UiRect canvasRect() const;
    UiRect pictureRect() const;
    int zoom() const;
    bool pixelAt(int mx, int my, int& x, int& y) const;
    Result doButton(Btn b);
    void record(const pixelart::Bitmap& before);  // one undo step when the picture changed
    void setBar(int channel, int mx);
    void sizeStep(int which, int delta);
    Result handleSizingEvent(const SDL_Event& e);
    void drawSizing(SDL_Renderer* r, const UiSkin& skin) const;
    // The "New pixel art" dialog (kit look, docs/modals.md): one layout for drawing and clicks, in editor UI units.
    struct SizingLayout {
        UiRect win, row[2], minus[2], plus[2], cancel, create, tokens, message;  // tokens: required / available; message: a refusal
        int headH = 0;
    };
    static SizingLayout sizingLayout();  // in the painter's 416 x 240 area (the same units as the events)
    int originX_ = 0, originY_ = 0;      // where that area sits on the UI canvas (setOrigin)

    pixelart::Bitmap bmp_;
    pixelart::Bitmap before_;  // the picture when the current stroke began
    std::string id_;
    int index_ = -1;
    bool sizing_ = false;
    int sizeW_ = 16, sizeH_ = 16, sizeFocus_ = 0;
    int tokensAvail_ = pixelart::kTokenLimit;
    std::string refused_;
    int sizeHoverX_ = -1, sizeHoverY_ = -1;  // the pointer, in event units (hover looks)

    Tool tool_ = Tool::Pencil;
    Tool strokeTool_ = Tool::Pencil;
    bool stroking_ = false;
    int lastX_ = -1, lastY_ = -1;
    pixelart::Colour colour_ = pixelart::rgba(0x1f, 0x1f, 0x1f);
    int cursorX_ = 0, cursorY_ = 0;
    bool focusRgba_ = false;
    int rgbaFocus_ = 0;
    int barDrag_ = -1;

    std::vector<pixelart::Bitmap> undo_, redo_;
};

}  // namespace mvr
