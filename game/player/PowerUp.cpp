#include "game/player/PowerUp.h"
#include <cstddef>

namespace mvr::powerup {

namespace {

// Sheet names are the files in every data folder's Resources/Sprite (MarioIce, MarioTanooki, ...).
constexpr Info kInfo[] = {
    {"", "", "", -1, false},                                  // None
    {"Fire", "MarioFire", "Fire", 4, true},                   // Fire Flower (Item.sprite 4-7, Item.cpp)
    {"Boomerang", "MarioBoomerang", "Boomerang", 0x49, true}, // 73
    {"Ice", "MarioIce", "Ice", 0x2d, true},                   // 45
    {"Super Leaf", "MarioRaccoon", "Raccoon", 0x1c, false},   // 28
    {"Tanooki", "MarioTanooki", "Tanooki", 0x2b, false},      // 43
    {"Frog", "MarioFrog", "Frog", 0x29, false},               // 41
    {"Hammer", "MarioHammer", "Hammer", 0x2a, false},         // 42
    {"Penguin", "MarioPenguin", "Penguin", 0x2c, false},      // 44
    {"Propeller", "MarioPropeller", "Propeller", 0x1f, false},// 31
    {"Blue Shell", "MarioShell", "Shell", 0x1a, false},       // 26
    {"Cloud", "MarioCloud", "Cloud", 0x31, true},             // 49
    {"Weird", "MarioWeird", "Weird", 0x1e, false},            // 30
    {"Mega", "MarioBig", "Mega", 0x36, false},                // 54; drawn 2x (the MarioGiant sheet is 4x, ours scales)
    {"Bubble", "MarioBubble", "Bubble", 0x51, true},          // Demo 2.1 item-frame lookup (2052 and 2112)
    {"Super Ball", "MarioFire", "Fire", 4, true},
};
static_assert(sizeof(kInfo) / sizeof(kInfo[0]) == static_cast<size_t>(Form::Count), "Info table out of step with Form");

struct Entry {
    int type;
    Form form;
};
// Direct item ids (2019/7.8 editor palette). Confirmed from the item factories.
constexpr Entry kDirect[] = {
    {2021, Form::Shell}, {2022, Form::Raccoon}, {2026, Form::Weird}, {2027, Form::Propeller},
    {2029, Form::Frog},  {2030, Form::Hammer},  {2031, Form::Tanooki}, {2032, Form::Penguin},
    {2033, Form::Ice},   {2034, Form::Cloud},   {2018, Form::Giant},   {2052, Form::Bubble},
    {2042, Form::Boomerang}, {2991, Form::SuperBall},
};
// "X or Mushroom" (2101-2112): each id is the progressive version of the direct id 100 lower, except 2112 (Bubble).
constexpr Entry kProgressive[] = {
    {2101, Form::Raccoon}, {2102, Form::Shell}, {2103, Form::Weird}, {2104, Form::Propeller},
    {2105, Form::Frog},    {2106, Form::Hammer}, {2107, Form::Tanooki}, {2108, Form::Penguin},
    {2109, Form::Ice},     {2110, Form::Cloud}, {2111, Form::Boomerang}, {2112, Form::Bubble},
};

}  // namespace

const Info& info(Form form) {
    const auto i = static_cast<size_t>(form);
    return i < static_cast<size_t>(Form::Count) ? kInfo[i] : kInfo[0];
}

const char* name(Form form) { return info(form).name; }
const char* sheetName(Form form) { return info(form).sheet; }
int itemFrame(Form form) { return info(form).itemFrame; }

Form formForItem(int type) {
    for (const Entry& e : kDirect)
        if (e.type == type) return e.form;
    return Form::None;
}

bool isProgressive(int type) {
    for (const Entry& e : kProgressive)
        if (e.type == type) return true;
    return false;
}

Form progressiveFormForItem(int type, bool big) {
    if (!big) return Form::None;  // small Mario gets the Mushroom half
    for (const Entry& e : kProgressive)
        if (e.type == type) return e.form;
    return Form::None;
}

int itemFrameForType(int type, bool big) {
    const Form f = formForItem(type);
    if (f != Form::None) return itemFrame(f);
    if (isProgressive(type)) return big ? itemFrame(progressiveFormForItem(type, true)) : kMushroomFrame;
    return -1;
}

}  // namespace mvr::powerup
