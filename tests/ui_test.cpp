// Checks for the bitmap font metrics, UiMenu navigation and Hud number formatting.
// Run: build/mvr_ui_tests [path/to/Resources/Sprite]   (exit code 0 = all passed)
// Without a path it uses a synthetic font; with one it also checks the original FontPP.sprite.
#include <cmath>
#include <cstdio>
#include "engine/platform/Screen.h"
#include "engine/ui/BitmapFont.h"
#include "engine/ui/UiKit.h"
#include "game/ui/Hud.h"
#include "game/states/LevelViewer.h"
#include "game/states/StageCamera.h"

using namespace mvr;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

// 256 glyphs laid out like FontPP: 16x16 grid of 8x8 cells, widths trimmed per character.
static SpriteSheet syntheticFont() {
    SpriteSheet s;
    for (int i = 0; i < 256; ++i) {
        SpriteFrame f;
        f.x = (i % 16) * 8; f.y = (i / 16) * 8; f.h = 8;
        f.w = i == ' ' ? 6 : i == 'i' ? 4 : 7;
        s.frames.push_back(f);
    }
    return s;
}

int main(int argc, char** argv) {
    {
        BitmapFont font(syntheticFont(), true);
        CHECK(font.loaded(), "Synthetic font has frames");
        CHECK(font.glyph('A') && font.glyph('A')->x == 8 && font.glyph('A')->y == 32, "'A' (0x41) is cell 1 of row 4");
        CHECK(font.glyph(256) == nullptr, "Codes past 255 have no glyph");
        CHECK(font.glyph('$') == font.glyph(3), "'$' draws the coin glyph, code 3");
        CHECK(font.advance('A') == 8, "Advance = ink width 7 + 1 px (RenderManager::vfunction19)");
        CHECK(font.textWidth("") == 0, "Empty string has width 0");
        CHECK(font.textWidth("A") == 8, "Measured width keeps the trailing +1, like vfunction22");
        CHECK(font.textWidth("Ai A") == 8 + 5 + 7 + 8, "Proportional widths add up");
        CHECK(font.textWidth("AAA\nA") == 24, "Width is the widest line");
        CHECK(font.textHeight("A\nA") == 16, "Two lines of 8 px");
        BitmapFont fixed = BitmapFont::fixedGrid();
        CHECK(fixed.textWidth("Ai A") == 32 && fixed.glyph('A')->w == 8, "Fixed Font: 8 px cells and pitch");
        size_t i = 0;
        CHECK(BitmapFont::nextCode("\xC3\xA9", i) == 0xE9 && i == 2, "UTF-8 e-acute maps to Latin-1 0xE9");
        i = 0;
        CHECK(BitmapFont::nextCode("\xE2\x82\xAC", i) == '?' && i == 3, "Code points past U+00FF become '?'");
    }
    {
        ScreenLayout s;
        CHECK(s.uiScale == 1 && s.uiW == 416 && s.uiH == 240, "Default layout is the identity (416x240)");
        s.update(1248, 720);  // 3x window
        CHECK(s.worldScale == 3 && s.uiScale == 2 && s.uiW == 624 && s.uiH == 360, "3x window: world 3x, UI 2x");
        CHECK(s.menuX == 104 && s.menuY == 60, "416x240 menu area is centred on the 624x360 canvas");
        int wx, wy;
        CHECK(s.uiToWorld(312, 180, wx, wy) && wx == 208 && wy == 120, "UI centre is the world centre");
        CHECK(s.worldToUiX(208) == 312 && s.worldToUiY(120) == 180, "World centre back to UI units");
        s.update(1920, 1080);  // letterboxed: 4x world = 1664x960
        CHECK(s.worldScale == 4 && s.worldX == 128 && s.worldY == 60, "1080p: 4x world, letterboxed");
        CHECK(!s.uiToWorld(10, 10, wx, wy), "Letterbox bars are outside the world");
        s.uiSize = ScreenLayout::Large;
        s.update(1248, 720);
        CHECK(s.uiScale == 3, "Large UI = world scale");
        s.uiSize = ScreenLayout::Small;
        s.update(832, 480);
        CHECK(s.uiScale == 1, "Small UI never goes below 1x");
    }
    {
        // Options > View (saved as "AspectRatio"): Original stays 416x240; Fill widens to the window; Large shows more.
        ScreenLayout s;
        s.update(1920, 1080);
        CHECK(s.worldW == 416 && s.worldH == 240 && s.worldScale == 4, "Original view: 416x240 at 4x in 1080p");
        s.viewMode = ScreenLayout::ViewFill;
        s.update(1920, 1080);
        CHECK(s.worldW == 480 && s.worldH == 270 && s.worldX == 0 && s.worldY == 0, "Fill view: 480x270 at 4x, no bars at all in 1080p");
        s.update(1248, 720);
        CHECK(s.worldW == 416 && s.worldH == 240 && s.worldScale == 3, "Fill in a 16:10-ish 3x window keeps 416 wide");
        s.viewMode = ScreenLayout::ViewLarge;
        s.update(1920, 1080);
        CHECK(s.worldW == 640 && s.worldH == 360 && s.worldScale == 3, "Large view: 640x360 at 3x in 1080p");
        s.update(1248, 720);
        CHECK(s.worldW == 624 && s.worldH == 360 && s.worldScale == 2, "Large view: 624x360 at 2x in a 3x window");
        int wx, wy;
        CHECK(s.uiToWorld(s.uiW - 1, s.uiH - 1, wx, wy) && wx == 623 && wy == 359, "Large: the bottom-right UI point is the last world pixel");
        // Editor zoom: a bigger world target drawn into the same rectangle.
        s.viewMode = ScreenLayout::ViewOriginal;
        s.update(1248, 720);
        s.setZoom(50);
        CHECK(s.worldW == 832 && s.worldH == 480 && s.worldPx == 1.5, "Zoom 50%: 832x480 world drawn at 1.5 px per pixel");
        CHECK(s.uiToWorld(312, 180, wx, wy) && wx == 416 && wy == 240, "Zoom 50%: the UI centre is the world centre");
        s.setZoom(25);
        CHECK(s.worldW == 1664 && s.worldH == 960, "Zoom 25%: four times the view");
        s.setZoom(100);
        CHECK(s.worldW == 416 && s.worldPx == 3.0, "Zoom back to 100%");
    }
    {
        // The original's stage camera (game/states/StageCamera.h, Demo FUN_0059eaa0).
        StageCamera c;
        c.levelW = 256 * 16;
        c.levelH = 256;
        c.start(100, 208);
        CHECK(c.x == 0 && c.y == 0, "Start near the left edge: camera at 0,0 (clamped)");
        c.x = 1000;
        c.follow(1000 + 208 + 20, 208);  // inside the +-26 px dead zone
        CHECK(c.x == 1000, "Inside the dead zone the camera stays still");
        c.follow(1000 + 208 + 26 + 80, 208);  // 80 px past the zone edge
        CHECK(c.x == 1010, "Past the dead zone it moves 1/8 of the distance (80 -> 10 px)");
        double last = c.x;
        bool steady = true;
        for (int i = 0; i < 300; ++i) {  // Mario standing still: the camera settles and never oscillates
            c.follow(1500, 208);
            if (c.x < last) steady = false;
            last = c.x;
        }
        CHECK(steady && std::fabs(c.x + 208 + 26 - 1500) < 0.01, "Standing still: it eases in from one side and stops at the zone edge");
        const int p0 = LevelViewer::cameraPixel(c.x, c.x, 0.5), p1 = LevelViewer::cameraPixel(c.x, c.x, 1.0);
        CHECK(p0 == p1, "A settled camera draws at the same whole pixel every frame");
        c.canGoBack = false;
        const double before = c.x;
        c.follow(before + 10, 208);
        CHECK(c.x == before, "CanGoBack off: never scrolls left");
        c.canGoBack = true;
        c.levelH = 512;  // two pages high
        c.y = 256;
        c.follow(c.x + 208, 320);  // a jump in the bottom screen: py < levelH - 16 - 240 + 48 is false
        CHECK(c.y == 256, "A jump in the bottom screen does not move the camera up");
        c.y = 0;
        c.follow(c.x + 208, 120 + 15 + 600);
        CHECK(c.y == 8, "Falling: at most 8 px a frame (dy capped at 64, then 1/8)");
        c.autoScroll = 4;  // Horz Normal: 2 px a frame
        const double ax = c.x;
        c.follow(0, 0);
        CHECK(c.x == ax + 2, "AutoScroll 4 adds 2 px a frame");
        c.autoScroll = 0;
        c.stopX = 50 * 16;
        c.follow(4000, 300);
        CHECK(c.x <= 50 * 16 - 416, "A CameraStop is the camera's right edge");
    }
    if (argc > 1) {
        BitmapFont font = BitmapFont::load(argv[1]);
        CHECK(font.glyph(' ') && font.glyph(' ')->w == 6, "Original font: space is 6 px");
        CHECK(font.glyph('i') && font.glyph('i')->w == 4, "Original font: 'i' is 4 px");
        CHECK(font.glyph('M') && font.glyph('M')->w == 7, "Original font: 'M' is 7 px");
        CHECK(font.textWidth("WORLD") == 34 + 5, "Original font: \"WORLD\" measures 39 px (L is 6 wide)");
    }
    {
        UiMenu m;
        m.add("Play");
        m.add("Editor", -1, false);
        m.add("Options");
        m.add("Quit");
        UiInput down; down.down = true;
        UiInput up; up.up = true;
        UiInput ok; ok.confirm = true;
        UiInput back; back.cancel = true;
        CHECK(m.focus() == 0, "Menu starts on the first item");
        CHECK(m.update(down) == UiMenu::Event::Moved && m.focus() == 2, "Down skips the disabled item");
        CHECK(m.update(up) == UiMenu::Event::Moved && m.focus() == 0, "Up skips it too");
        CHECK(m.update(up) == UiMenu::Event::Moved && m.focus() == 3, "Up from the top wraps to the bottom");
        CHECK(m.update(ok) == UiMenu::Event::Activated, "Confirm activates the focused item");
        CHECK(m.update(back) == UiMenu::Event::Cancelled, "Cancel reports Cancelled");
        m.wrap = false;
        m.setFocus(3);
        CHECK(m.update(down) == UiMenu::Event::None && m.focus() == 3, "No wrap: down at the bottom stays");
        m.layout(10, 20, 80, 16, 2);
        CHECK(m.items[2].rect.y == 20 + 2 * 18, "Vertical layout: 16 px buttons, 2 px gap");
        CHECK(m.hit(15, 20 + 18 + 4) == -1, "Pointer over a disabled button hits nothing");
        CHECK(m.hit(15, 20 + 36 + 4) == 2, "Pointer hit finds the button");
    }
    {
        UiMenu g;
        g.columns = 3;
        for (int k = 0; k < 6; ++k) g.add("", UiIcon::Play);
        UiInput right; right.right = true;
        UiInput down; down.down = true;
        g.update(right);
        g.update(down);
        CHECK(g.focus() == 4, "Grid: right then down moves one column and one row");
    }
    {
        CHECK(Hud::digits(42, 3) == "042", "Hud pads numbers with zeros");
        CHECK(Hud::digits(123456, 3) == "999", "Hud clamps to the field width");
        CHECK(Hud::digits(-5, 2) == "00", "Hud shows negatives as zero");
        CHECK(Hud::frameFor('7', 0) == 7 && Hud::frameFor('*', 0) == 26 && Hud::frameFor('\x0F', 0) == 11,
              "HUD string chars map to Hud frames (digits, x, clock)");
        CHECK(Hud::frameFor('$', 0) == 12 && Hud::frameFor('$', 15) == 13 && Hud::frameFor('$', 30) == 14 &&
                  Hud::frameFor('$', 55) == 13 && Hud::frameFor('$', 60) == 12,
              "Coin spins 12/13/14/13 over 60 frames");
        CHECK(Hud::frameFor('A', 0) == -1, "Letters fall back to the fixed Font");
    }
    std::printf(failures ? "\n%d check(s) FAILED\n" : "\nall checks passed\n", failures);
    return failures ? 1 : 0;
}
