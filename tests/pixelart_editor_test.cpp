// Pixel art editor checks (game/editor/PixelArtEditor.*): encode / decode, the Texture entry the loader reads, pure
// editing ops, the class's undo / keys, and a level save round trip with a new picture.
// Run: build/mvr_pixelart_editor_tests <game data folder> [more folders]   (writes only to the temp folder)
#include <algorithm>
#include <SDL.h>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>
#include "engine/assets/Codec.h"
#include "engine/assets/Level.h"
#include "engine/assets/LevelWriter.h"
#include <cstdlib>
#include "engine/render/TextureCache.h"
#include "engine/ui/UiKit.h"
#include "engine/ui/Kit.h"
#include "engine/ui/Anim.h"
#include "engine/platform/Screen.h"
#include "game/editor/PixelArtEditor.h"
#include "engine/platform/GamePad.h"
#include "game/objects/PixelArt.h"

namespace fs = std::filesystem;
using namespace mvr;
namespace pa = mvr::pixelart;

static int failures = 0;
#define CHECK(cond, what)                                                        \
    do {                                                                         \
        if (cond) std::printf("ok:   %s\n", what);                               \
        else { std::printf("FAIL: %s (%s:%d)\n", what, __FILE__, __LINE__); ++failures; } \
    } while (0)

static SDL_Event key(SDL_Keycode k, bool down = true) {
    SDL_Event e{};
    e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
    e.key.keysym.sym = k;
    e.key.keysym.mod = KMOD_NONE;
    e.key.repeat = 0;
    return e;
}

static pa::Bitmap pattern(int w, int h, unsigned seed) {
    pa::Bitmap b(w, h);
    unsigned s = seed * 2654435761u + 1;
    for (auto& v : b.px) {
        s = s * 1103515245u + 12345u;
        v = static_cast<uint8_t>(s >> 16);
    }
    return b;
}

static bool samePixels(const pa::Bitmap& a, const pa::Bitmap& b) {
    return a.w == b.w && a.h == b.h && a.px == b.px;
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::printf("usage: mvr_pixelart_editor_tests <game data folder> [more folders]\n");
        return 2;
    }

    // --- colour helpers ---
    {
        const pa::Colour c = pa::rgba(1, 2, 3, 4);
        CHECK(c == 0x01020304u && pa::channel(c, 0) == 1 && pa::channel(c, 1) == 2 && pa::channel(c, 2) == 3 && pa::channel(c, 3) == 4,
              "rgba packs R G B A in order");
        CHECK(pa::withChannel(c, 2, 200) == pa::rgba(1, 2, 200, 4), "withChannel changes only that channel");
        CHECK(pa::channel(pa::withChannel(c, 0, 999), 0) == 255 && pa::channel(pa::withChannel(c, 0, -5), 0) == 0,
              "withChannel clamps to 0..255");
    }

    // --- encode / decode ---
    {
        const pa::Bitmap b = pattern(5, 3, 7);
        const std::string data = pa::encode(b);
        const auto back = pa::decode(5, 3, data);
        CHECK(back && samePixels(*back, b), "encode then decode gives the same pixels");
        CHECK(!pa::decode(6, 3, data), "decode refuses a size the data cannot fill");
        CHECK(!pa::decode(5, 3, "not base64 !!"), "decode refuses broken data");
        CHECK(!pa::decode(0, 3, data), "decode refuses an empty size");

        const nlohmann::json entry = pa::makeEntry("Test1", b);
        CHECK(entry["DataType"] == "ZippedBase64" && entry["Width"] == 5 && entry["Height"] == 3 && entry["ID"] == "Test1",
              "makeEntry writes ID, Width, Height and DataType ZippedBase64");
        const auto fromEntry = pa::decodeEntry(entry);
        CHECK(fromEntry && samePixels(*fromEntry, b), "decodeEntry reads back what makeEntry wrote");

        // The game's own loader must read what the editor writes.
        nlohmann::json list = nlohmann::json::array({entry});
        const auto images = loadPixelArtImages(list);
        CHECK(images.size() == 1 && images[0].id == "Test1" && images[0].rgba == b.px,
              "the game's loadPixelArtImages reads the editor's entry");

        nlohmann::json textures = nlohmann::json::array({{{"ID", "Art1"}}, {{"ID", "Art3"}}});
        CHECK(pa::nextId(textures) == "Art2", "nextId takes the first free ArtN");
        CHECK(pa::nextId(nlohmann::json()) == "Art1", "nextId on an empty list is Art1");
    }

    // --- pure editing ops ---
    {
        pa::Bitmap b(4, 4);
        pa::stroke(b, 0, 0, 3, 3, pa::rgba(255, 0, 0));
        int set = 0;
        for (int y = 0; y < 4; ++y)
            for (int x = 0; x < 4; ++x) set += b.get(x, y) != pa::kClear;
        CHECK(set == 4 && b.get(0, 0) == pa::rgba(255, 0, 0) && b.get(3, 3) == pa::rgba(255, 0, 0) && b.get(1, 0) == pa::kClear,
              "stroke draws a straight diagonal line (4 pixels)");

        pa::Bitmap w(3, 3);
        for (int y = 0; y < 3; ++y) w.set(1, y, pa::rgba(0, 0, 0));  // a wall down the middle
        pa::fill(w, 0, 0, pa::rgba(0, 255, 0));
        CHECK(w.get(0, 0) == pa::rgba(0, 255, 0) && w.get(0, 2) == pa::rgba(0, 255, 0) && w.get(2, 0) == pa::kClear,
              "fill stays on its side of the wall");
        pa::Bitmap same = w;
        pa::fill(same, 0, 0, pa::rgba(0, 255, 0));
        CHECK(samePixels(same, w), "fill with the colour already there changes nothing");

        pa::Bitmap f(3, 2);
        f.set(0, 0, pa::rgba(1, 0, 0));
        f.set(2, 1, pa::rgba(0, 2, 0));
        pa::Bitmap h = f;
        pa::flipH(h);
        CHECK(h.get(2, 0) == pa::rgba(1, 0, 0) && h.get(0, 1) == pa::rgba(0, 2, 0), "flipH mirrors left and right");
        pa::flipH(h);
        CHECK(samePixels(h, f), "flipH twice is the picture again");
        pa::Bitmap v = f;
        pa::flipV(v);
        CHECK(v.get(0, 1) == pa::rgba(1, 0, 0) && v.get(2, 0) == pa::rgba(0, 2, 0), "flipV mirrors top and bottom");
        pa::clear(v);
        CHECK(v.get(0, 1) == pa::kClear && v.get(2, 0) == pa::kClear, "clear makes every pixel transparent");
    }

    // --- the class: open, sizing, strokes, undo / redo, keys ---
    {
        PixelArtEditor ed;
        nlohmann::json none;
        CHECK(ed.open(none, -1) && ed.sizing() && ed.index() == -1 && ed.id() == "Art1", "a new picture starts with the size chooser");
        ed.setSize(8, 4);
        CHECK(!ed.sizing() && ed.bitmap().w == 8 && ed.bitmap().h == 4 && ed.bitmap().get(0, 0) == pa::kClear,
              "setSize makes a transparent picture of that size");

        ed.setTool(PixelArtEditor::Tool::Pencil);
        ed.setColour(pa::rgba(255, 0, 0));
        ed.beginStroke(PixelArtEditor::Tool::Pencil);
        ed.paintAt(0, 0);
        ed.paintAt(3, 0);
        ed.endStroke();
        CHECK(ed.bitmap().get(2, 0) == pa::rgba(255, 0, 0) && ed.bitmap().get(3, 0) == pa::rgba(255, 0, 0), "pencil stroke paints the line");
        ed.undo();
        CHECK(ed.bitmap().get(2, 0) == pa::kClear && ed.canRedo(), "undo removes the stroke");
        ed.redo();
        CHECK(ed.bitmap().get(2, 0) == pa::rgba(255, 0, 0) && !ed.canRedo(), "redo puts it back");

        ed.beginStroke(PixelArtEditor::Tool::Fill);
        ed.paintAt(7, 3);
        ed.endStroke();
        CHECK(ed.bitmap().get(7, 3) == pa::rgba(255, 0, 0), "fill tool fills the clear area");
        ed.undo();
        CHECK(ed.bitmap().get(7, 3) == pa::kClear && ed.bitmap().get(2, 0) == pa::rgba(255, 0, 0), "undo takes back only the fill");

        // Keys: the cursor starts at (0, 0); Right, Right puts it on (2, 0).
        ed.setColour(pa::rgba(0x10, 0x00, 0x00));
        ed.handleEvent(key(SDLK_RIGHT));
        ed.handleEvent(key(SDLK_RIGHT));
        ed.handleEvent(key(SDLK_2));  // Erase tool
        CHECK(ed.tool() == PixelArtEditor::Tool::Eraser, "key 2 selects the eraser");
        ed.handleEvent(key(SDLK_SPACE));
        ed.handleEvent(key(SDLK_SPACE, false));
        CHECK(ed.bitmap().get(2, 0) == pa::kClear, "Space with the erase tool clears the cursor pixel");
        ed.handleEvent(key(SDLK_1));
        ed.handleEvent(key(SDLK_SPACE));
        ed.handleEvent(key(SDLK_SPACE, false));
        CHECK(ed.bitmap().get(2, 0) == pa::rgba(0x10, 0x00, 0x00), "key 1 selects the pencil and Space paints in the colour");

        // Colour focus: Tab, then Right adds one to red.
        ed.handleEvent(key(SDLK_TAB));
        ed.handleEvent(key(SDLK_RIGHT));
        CHECK(pa::channel(ed.colour(), 0) == 0x11, "Tab then Right raises the red channel by one");
        ed.handleEvent(key(SDLK_TAB));

        // ] from a colour that is not on the palette goes to the first palette colour.
        ed.handleEvent(key(SDLK_RIGHTBRACKET));
        CHECK(ed.colour() == pa::kPalette[0], "] from a colour off the palette goes to palette colour 1");

        // Save and Cancel come from Enter and Esc.
        CHECK(ed.handleEvent(key(SDLK_RETURN)) == PixelArtEditor::Result::Save, "Enter asks for a save");
        CHECK(ed.handleEvent(key(SDLK_ESCAPE)) == PixelArtEditor::Result::Cancel, "Esc asks to cancel");

        // Clear is undoable.
        const pa::Bitmap beforeClear = ed.bitmap();
        ed.clearAll();
        CHECK(ed.bitmap().get(0, 0) == pa::kClear && ed.bitmap().get(3, 0) == pa::kClear, "clear empties the picture");
        ed.undo();
        CHECK(samePixels(ed.bitmap(), beforeClear), "clear is undoable");
    }

    // --- Demo 2.1 PixelArt tokens: (W / 8) * (H / 8) a picture, 0x101 a stage, a new picture must fit ---
    {
        CHECK(pa::kTokenLimit == 257, "the stage budget is 0x101 = 257 tokens (editor @004b4440, game l.301155)");
        CHECK(pa::tokenCost(16, 16) == 4 && pa::tokenCost(64, 64) == 64 && pa::tokenCost(8, 64) == 8 && pa::tokenCost(48, 32) == 24,
              "a picture costs (W / 8) * (H / 8) tokens");
        CHECK(pa::tokenCost(7, 64) == 0 && pa::tokenCost(15, 15) == 1, "the cost uses C integer division, like the original");
        nlohmann::json none;
        CHECK(pa::tokensUsed(none) == 0 && pa::tokensAvailable(none) == 257, "an empty stage has all 257 tokens");
        nlohmann::json list = nlohmann::json::array({pa::makeEntry("a", pa::Bitmap(16, 16)), pa::makeEntry("b", pa::Bitmap(64, 32)),
                                                     nlohmann::json("not a picture")});
        CHECK(pa::tokensUsed(list) == 4 + 32 && pa::tokensAvailable(list) == 257 - 36, "used = the sum over the Texture list");
        CHECK(pa::tokenTitle(list) == "Token used 36/257 (221 available)", "the manager title: Token used %d/%d (%d available)");

        PixelArtEditor ed;
        ed.open(list, -1);
        ed.setTokensAvailable(pa::tokensAvailable(list));
        CHECK(ed.sizeW() == 16 && ed.sizeH() == 16 && ed.tokensRequired() == 4, "a new picture starts at 16 x 16 (4 tokens)");
        ed.handleEvent(key(SDLK_RIGHT));
        CHECK(ed.sizeW() == 24, "the size chooser steps 8 px a side");
        for (int i = 0; i < 10; ++i) ed.handleEvent(key(SDLK_RIGHT));
        CHECK(ed.sizeW() == 64, "the width stops at 64");
        for (int i = 0; i < 10; ++i) ed.handleEvent(key(SDLK_LEFT));
        CHECK(ed.sizeW() == 8, "the width stops at 8");

        // A full stage: 4 pictures of 64 x 64 = 256 tokens, 1 left. 8 x 8 (1 token) fits exactly, 16 x 8 does not.
        nlohmann::json full = nlohmann::json::array();
        for (int i = 0; i < 4; ++i) full.push_back(pa::makeEntry("big" + std::to_string(i), pa::Bitmap(64, 64)));
        CHECK(pa::tokensAvailable(full) == 1, "four 64 x 64 pictures leave 1 token");
        PixelArtEditor fe;
        fe.open(full, -1);
        fe.setTokensAvailable(pa::tokensAvailable(full));
        fe.handleEvent(key(SDLK_RETURN));
        CHECK(fe.sizing() && fe.refused() == std::string(pa::kNoTokensToCreate),
              "16 x 16 over the budget is refused with the original's message");
        fe.handleEvent(key(SDLK_LEFT));
        fe.handleEvent(key(SDLK_DOWN));
        fe.handleEvent(key(SDLK_LEFT));
        CHECK(fe.sizeW() == 8 && fe.sizeH() == 8 && fe.refused().empty(), "changing the size clears the message");
        fe.handleEvent(key(SDLK_RETURN));
        CHECK(!fe.sizing() && fe.bitmap().w == 8 && fe.bitmap().h == 8, "a picture that uses the last token exactly is created");
        using namespace PadButton;
        PixelArtEditor pe;
        pe.open(full, -1);
        pe.setTokensAvailable(0);
        pe.pad(A, true);
        CHECK(pe.sizing() && !pe.refused().empty(), "pad A is refused the same way");

        // Loading never changes: a stage over the budget still gives every picture to the game.
        nlohmann::json over = full;
        over.push_back(pa::makeEntry("extra", pa::Bitmap(64, 64)));
        CHECK(pa::tokensAvailable(over) < 0 && loadPixelArtImages(over).size() == over.size(),
              "a stage over the budget still loads all its pictures");

        // Every shipped level fits the budget (the original refuses a stage over it at load).
        int levels = 0, most = 0;
        std::string mostName;
        for (int a = 1; a < argc; ++a) {
            const fs::path maps = fs::path(argv[a]) / "Resources" / "Map";
            if (!fs::exists(maps)) continue;
            for (const auto& e : fs::recursive_directory_iterator(maps)) {
                if (!e.is_regular_file() || e.path().extension() != ".sfmb_map") continue;
                try {
                    const Level lv = loadLevel(e.path().string());
                    if (!lv.raw.contains("Texture")) continue;
                    ++levels;
                    const int used = pa::tokensUsed(lv.raw["Texture"]);
                    if (used > most) { most = used; mostName = e.path().filename().string(); }
                } catch (const std::exception&) {
                }
            }
        }
        std::printf("      %d levels with pixel art; most tokens: %d (%s)\n", levels, most, mostName.c_str());
        CHECK(levels == 0 || most <= pa::kTokenLimit, "every shipped level fits in 257 tokens");
    }

    // --- real pictures from the shipped levels, and a level save round trip ---
    fs::path withTexture;
    nlohmann::json sample;
    for (int a = 1; a < argc && withTexture.empty(); ++a) {
        const fs::path maps = fs::path(argv[a]) / "Resources" / "Map";
        if (!fs::exists(maps)) continue;
        for (const auto& e : fs::recursive_directory_iterator(maps)) {
            if (!e.is_regular_file()) continue;
            const std::string ext = e.path().extension().string();
            if (ext != ".sfmb_map" && ext != ".map") continue;
            try {
                const Level lv = loadLevel(e.path().string());
                if (lv.raw.contains("Texture") && lv.raw["Texture"].is_array() && !lv.raw["Texture"].empty()) {
                    withTexture = e.path();
                    sample = lv.raw["Texture"];
                    break;
                }
            } catch (const std::exception&) {
            }
        }
    }
    if (withTexture.empty()) {
        CHECK(false, "a level with pixel art was found in the data folders");
    } else {
        int decoded = 0, reencoded = 0;
        for (const auto& entry : sample) {
            const auto b = pa::decodeEntry(entry);
            if (!b) continue;
            ++decoded;
            const auto again = pa::decode(b->w, b->h, pa::encode(*b));
            if (again && samePixels(*again, *b)) ++reencoded;
        }
        std::printf("      %s: %d pictures decoded\n", withTexture.filename().string().c_str(), decoded);
        CHECK(decoded == static_cast<int>(sample.size()) && reencoded == decoded, "every picture of a shipped level decodes and re-encodes");

        // Edit the first shipped picture, save the level, load it again: the picture reads back as edited.
        PixelArtEditor ed;
        CHECK(ed.open(sample, 0) && !ed.sizing(), "open edits an existing picture");
        const pa::Bitmap original = ed.bitmap();
        ed.flipH();
        ed.flipH();
        CHECK(samePixels(ed.bitmap(), original), "flip twice returns the shipped picture unchanged");

        Level base = loadLevel(withTexture.string());
        nlohmann::json j = levelToJson(base);
        nlohmann::json& list = j["Texture"];
        if (!list.is_array()) list = nlohmann::json::array();
        pa::Bitmap made(6, 5);
        pa::stroke(made, 0, 0, 5, 4, pa::rgba(0x20, 0xc0, 0x20));
        pa::fill(made, 0, 4, pa::rgba(0xff, 0xd8, 0x00));
        list.push_back(pa::makeEntry("RoundTrip1", made));
        const fs::path tmp = fs::temp_directory_path() / "mvr_pixelart_editor_test.sfmb_map";
        saveLevel(levelFromJson(j, withTexture.string()), tmp.string());
        const Level back = loadLevel(tmp.string());
        CHECK(back.raw["Texture"] == j["Texture"], "a saved level keeps its Texture list as it was");
        PixelArtEditor reopened;
        const int newest = static_cast<int>(back.raw["Texture"].size()) - 1;
        CHECK(reopened.open(back.raw["Texture"], newest) && reopened.id() == "RoundTrip1" && samePixels(reopened.bitmap(), made),
              "the new picture reopens from the saved level with the same pixels");
        const auto images = loadPixelArtImages(back.raw["Texture"]);
        bool inGame = false;
        for (const auto& im : images) inGame = inGame || (im.id == "RoundTrip1" && im.rgba == made.px);
        CHECK(inGame, "the game's loader reads the saved picture");
        std::error_code ec;
        fs::remove(tmp, ec);
    }

    // --- the pad (PixelArtEditor::pad): A held paints along the d-pad, B undoes, Start saves ---
    {
        using namespace PadButton;
        PixelArtEditor ed;
        nlohmann::json none;
        ed.open(none, -1);
        ed.pad(A, true);
        CHECK(!ed.sizing(), "pad A creates the picture from the size chooser");
        ed.setTool(PixelArtEditor::Tool::Pencil);
        ed.setColour(pa::rgba(0, 255, 0));
        ed.pad(A, true);
        ed.pad(DpadRight, true);
        ed.pad(A, false);
        ed.pad(DpadRight, true);
        CHECK(ed.bitmap().get(0, 0) == pa::rgba(0, 255, 0) && ed.bitmap().get(1, 0) == pa::rgba(0, 255, 0) && ed.bitmap().get(2, 0) == pa::kClear,
              "pad: A held paints while the d-pad moves, released it only moves");
        ed.pad(B, true);
        CHECK(ed.bitmap().get(0, 0) == pa::kClear, "pad B undoes the stroke");
        ed.pad(X, true);
        CHECK(ed.tool() == PixelArtEditor::Tool::Eraser, "pad X: the next tool");
        CHECK(ed.pad(Start, true) == PixelArtEditor::Result::Save, "pad Start saves");
    }

    // Optional picture of the painter (MVR_SHOT_DIR=<folder>): 1248x720 and 400x240, for the layout check by eye.
    if (const char* dir = std::getenv("MVR_SHOT_DIR")) {
        SDL_Init(SDL_INIT_VIDEO);
        const std::string spriteDir = std::string(argv[1]) + "/Resources/Sprite";
        for (const auto& sz : {std::pair<int, int>{1248, 720}, std::pair<int, int>{400, 240}, std::pair<int, int>{320, 240}}) {
            SDL_Surface* surf = SDL_CreateRGBSurfaceWithFormat(0, sz.first, sz.second, 32, SDL_PIXELFORMAT_ARGB8888);
            SDL_Renderer* r = SDL_CreateSoftwareRenderer(surf);
            {
                TextureCache tex(r);
                tex.setSearchPaths({spriteDir});
                UiSkin skin = UiSkin::load(tex, spriteDir);
                screenLayout() = ScreenLayout{};
                screenLayout().update(sz.first, sz.second);
                PixelArtEditor::setLayoutWidth(std::min(416, screenLayout().uiW));
                PixelArtEditor ed;
                ed.open(nlohmann::json::array({pa::makeEntry("avatar", pattern(16, 16, 3))}), 0);
                SDL_SetRenderDrawColor(r, 40, 60, 110, 255);
                SDL_RenderClear(r);
                for (int f = 0; f < 30; ++f) { anim::tick(1.0f / 60); ed.draw(r, skin); }
                kit::shutdown();
            }
            const std::string out = std::string(dir) + "/painter_" + std::to_string(sz.first) + "x" + std::to_string(sz.second) + ".bmp";
            SDL_SaveBMP(surf, out.c_str());
            std::printf("wrote %s\n", out.c_str());
            SDL_DestroyRenderer(r);
            SDL_FreeSurface(surf);
        }
    }
    // Layout (design pass polish): Undo / Redo / Flip / Clear never sit on the R G B A sliders (UI units scale it as a whole).
    for (int w : {416, 400, 320}) {  // the menu area, the 3DS top screen, its bottom screen (design pass 3DS fit)
        PixelArtEditor::setLayoutWidth(w);
        CHECK(PixelArtEditor::layoutClean(), ("pixel art at " + std::to_string(w) + " wide: nothing overlaps or leaves the window").c_str());
    }
    PixelArtEditor::setLayoutWidth(416);
    std::printf("%s (%d failures)\n", failures ? "FAILED" : "PASSED", failures);
    return failures ? 1 : 0;
}
