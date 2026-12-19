// The Help screen (game/states/HelpContent.*, HelpScreen.*; the title's ? icon): the four pages built from the real bindings, the
// page keys, scrolling and the Options button. No window needed.
// Run: build/mvr_help_tests
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <cstdio>
#include <string>
#include "engine/platform/GamePad.h"
#include "game/states/GameConfig.h"
#include "game/states/HelpContent.h"
#include "game/states/HelpScreen.h"

using namespace mvr;

static int failures = 0;
#define CHECK(cond, what)                                                        \
    do {                                                                         \
        if (cond) std::printf("ok:   %s\n", what);                               \
        else { std::printf("FAIL: %s (%s:%d)\n", what, __FILE__, __LINE__); ++failures; } \
    } while (0)

static bool hasLine(const help::Section& s, const std::string& keys, const std::string& textPart) {
    for (const help::Line& l : s.lines)
        if (l.keys == keys && l.text.find(textPart) != std::string::npos) return true;
    return false;
}

int main() {
    CHECK(help::keyName(SDLK_RETURN) == "Enter" && help::keyName(SDLK_ESCAPE) == "Esc" && help::keyName(SDLK_z) == "Z" && help::keyName(SDLK_UNKNOWN) == "(none)",
          "key names read well (Return -> Enter, Escape -> Esc, nothing -> (none))");
    CHECK(help::padName(PadButton::A) == "A" && help::padName(PadButton::LeftShoulder) == "LB" && help::padName(-1).empty(), "pad button names");

    GameConfig cfg;
    const auto pages = help::pages(cfg);
    CHECK(pages.size() == help::kPageCount && pages[help::kControls].title == "Controls" && pages[help::kHowToPlay].title == "How to play" &&
              pages[help::kEditor].title == "Editor" && pages[help::kTips].title == "Tips",
          "four pages: Controls, How to play, Editor, Tips");
    const auto& tips = pages[help::kTips].sections;
    auto tip = [&](const char* key, const char* phrase) {
        for (const auto& section : tips) if (hasLine(section, key, phrase)) return true;
        return false;
    };
    CHECK(tip("", "offline without an account") && tip("", "Get themes") && tip("", "Levels > Online"), "first level guide covers offline play, styles and online codes");
    CHECK(tip("F6", "Workshop") && tip("3 / 4", "Gallery") && tip("G", "ghost"), "Workshop shortcuts are discoverable");
    CHECK(tip("", "Back up") && tip("", "original stays intact"), "guide protects saves and original stages");
    bool allFilled = true;
    for (const help::Page& p : pages) {
        allFilled = allFilled && p.sections.size() >= 3 && p.icon != kit::Icon::None;
        for (const help::Section& s : p.sections) {
            allFilled = allFilled && !s.heading.empty() && !s.lines.empty();
            for (const help::Line& l : s.lines) allFilled = allFilled && !l.text.empty();
        }
    }
    CHECK(allFilled, "every page has sections with a heading and text, and an icon");

    const help::Page& c = pages[help::kControls];
    CHECK(c.sections.size() == 4 && c.sections[0].heading == "Keyboard (PC)" && c.sections[1].heading == "Controller" &&
              c.sections[2].heading.find("Android") != std::string::npos && c.sections[3].heading.find("3DS") != std::string::npos,
          "Controls covers PC, controller, Android touch and the 3DS");
    CHECK(hasLine(c.sections[0], "Left / Right", "Walk") && hasLine(c.sections[0], "X", "Jump") && hasLine(c.sections[0], "Z", "Run") &&
              hasLine(c.sections[0], "Esc", "Pause"),
          "the keyboard section shows the default keys");
    CHECK(hasLine(c.sections[1], "A", "Jump") && hasLine(c.sections[1], "X / B", "Run") && hasLine(c.sections[1], "Start", "Pause") &&
              hasLine(c.sections[1], "Back / Y", "Item Box") && hasLine(c.sections[0], "A", "Item Box"),
          "the controller section shows the default pad bindings");
    // a rebound key shows up
    GameConfig re;
    re.keys[GameConfig::kJump] = SDLK_c;
    re.keys[GameConfig::kLeft] = SDLK_a;
    re.pad[GameConfig::kJump] = {PadButton::Y, -1};
    const auto rp = help::pages(re);
    CHECK(hasLine(rp[help::kControls].sections[0], "C", "Jump") && hasLine(rp[help::kControls].sections[0], "A / Right", "Walk") &&
              hasLine(rp[help::kControls].sections[1], "Y", "Jump"),
          "rebound keys and buttons show up in Help");
    CHECK(pages[help::kEditor].sections[3].lines[0].keys == "F5", "the editor page tells how to test (F5)");

    // The screen
    HelpScreen h;
    CHECK(!h.active() && h.update(UiInput{}) == HelpScreen::Action::None, "closed: nothing happens");
    h.open(cfg);
    CHECK(h.active() && h.page() == 0 && h.pages().size() == 4, "opens on the Controls page");
    UiInput right, left, up, down, cancel, confirm, next, prev;
    right.right = true;
    left.left = true;
    up.up = true;
    down.down = true;
    cancel.cancel = true;
    confirm.confirm = true;
    next.nextTab = true;
    prev.prevTab = true;
    h.update(right);
    CHECK(h.page() == 1, "Right shows the next page");
    h.update(next);
    CHECK(h.page() == 2, "E / RB shows the next page too");
    h.update(right);
    h.update(right);
    CHECK(h.page() == 3, "the last page stops there");
    h.update(left);
    h.update(prev);
    CHECK(h.page() == 1, "Left and Q / LB go back");
    h.update(left);
    h.update(left);
    CHECK(h.page() == 0, "the first page stops there");

    h.setLayout(200, 60);  // 200 u of text in a 60 u window
    CHECK(h.maxScroll() == 140 && h.scrollOffset() == 0, "the scroll range is content minus view");
    h.update(down);
    CHECK(h.scrollOffset() > 0, "Down scrolls");
    h.scrollBy(100000);
    CHECK(h.scrollOffset() == h.maxScroll(), "scrolled to the end");
    h.scrollBy(-100000);
    CHECK(h.scrollOffset() == 0, "and back to the very first line");
    h.scrollBy(30);
    h.setPage(1);
    CHECK(h.scrollOffset() == 0, "a new page starts at its top");
    h.setLayout(40, 60);
    h.scrollBy(10);
    CHECK(h.scrollOffset() == 0, "a page that fits does not scroll");

    // Down past the end reaches the buttons: Back, Options
    h.setLayout(200, 60);
    h.scrollBy(100000);
    h.update(down);
    CHECK(h.focusedButton() == 1, "Down at the end of the page reaches the Back button");
    h.update(right);
    CHECK(h.focusedButton() == 2, "Right moves to Options");
    h.update(right);
    h.update(right);
    CHECK(h.update(confirm) == HelpScreen::Action::None && h.wikiOpen(), "Wiki QR opens from the controller");
    CHECK(h.update(cancel) == HelpScreen::Action::None && !h.wikiOpen(), "Back from the wiki keeps Help open");
    h.update(left);
    h.update(left);
    CHECK(h.update(confirm) == HelpScreen::Action::Options, "Enter on Options opens Options (it stays one step away)");
    h.update(left);
    CHECK(h.focusedButton() == 1 && h.update(confirm) == HelpScreen::Action::Back, "Enter on Back goes back");
    h.update(up);
    CHECK(h.focusedButton() == 0, "Up returns to the page");
    CHECK(h.update(cancel) == HelpScreen::Action::Back, "Esc / B goes back");
    h.close();
    CHECK(!h.active(), "close");

    std::printf("\n%s (%d failure%s)\n", failures ? "FAILED" : "ALL PASSED", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
