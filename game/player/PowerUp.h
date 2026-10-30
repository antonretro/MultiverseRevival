#pragma once
#include <cstdint>

namespace mvr::powerup {

// Mario's power-up forms (the sheet each one wears in Resources/Sprite/Mario<Name>.sprite, and the item that gives it).
//
// Item ids and frames: v7.8 item factory FUN_00527e80 / Demo FUN_004b8b60; each class's own vfunction238 gives the
// Item.sprite frame. Status: confirmed for every id/frame below unless marked.
//   SuitItemBase vfunction238 @ 0x005a3fc0 (v7.8): 2029 Frog 0x29, 2030 Hammer 0x2a, 2031 Tanooki 0x2b, 2032 Penguin 0x2c
//   IceFlower ctor @ 0x0059bdc0 sets frame 0x2d, CloudFlower 0x31, BoomerangFlower 0x49
//   SuperLeaf vfunction238 @ 0x005a20b0: 0x1c / 0x1d (leaf on the ground / fluttering down)
//   TurtleShell (2021 Blue Shell) vfunction238: 0x1a, WeirdMushroom: 0x1e, PropellerMushroom: 0x1f
//   GiantMushroom: 0x36, Clock: 0x24 (its own class, not a suit: it freezes the enemies)
//   Bubble Flower is Demo 2.1 only; the frame is placed by eye (the sheet has no Bubble class in v7.8 data).
//
// The style names ("Raccoon", "Ice", ...) are the ones ThemeSettings "SupportedPowerUps" lists; game/states/StyleRules.cpp
// already maps the item ids to them, and a style that does not support a form turns that item into a Fire Flower.
enum class Form : uint8_t {
    None = 0,
    Fire,
    Boomerang,
    Ice,
    Raccoon,   // Super Leaf
    Tanooki,
    Frog,
    Hammer,
    Penguin,
    Propeller,
    Shell,
    Cloud,
    Weird,
    Giant,
    Bubble,
    Count
};

struct Info {
    const char* name;       // for the HUD / debug
    const char* sheet;      // Mario sheet key (Resources/Sprite/<sheet>.sprite)
    const char* styleName;  // ThemeSettings SupportedPowerUps name
    int itemFrame;          // Item.sprite frame of the power-up item
    bool flower;            // true: the item stays where it comes out; false: it walks like a Mushroom
};

// Never returns null: unknown forms give a blank Info.
const Info& info(Form form);
const char* name(Form form);
const char* sheetName(Form form);
int itemFrame(Form form);

// The form a power-up item gives, or None when the type is not a suit item (coins, mushrooms, keys, ...).
Form formForItem(int type);

// Progressive items ("Ice Flower or Mushroom", 2101-2112): the mushroom when Mario is small, else the form.
Form progressiveFormForItem(int type, bool big);

// True for 2101-2112.
bool isProgressive(int type);

// Item.sprite frame for a suit item type. Progressive items show the Mushroom while Mario is small (they give the
// Mushroom then, exactly like 2100 does). -1 for a type that is not a suit item.
int itemFrameForType(int type, bool big);
// Mushroom frame (Item.sprite 2), for a progressive item while small.
constexpr int kMushroomFrame = 2;

}  // namespace mvr::powerup
