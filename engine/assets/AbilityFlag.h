#pragma once
#include <cctype>
#include <optional>
#include <string>
#include <nlohmann/json.hpp>

// The stage key "AbilityFlag": one int, one bit per ability card (Beta 5 "ability cards").
//
// Evidence (docs/object_index.md, Systems -> "Ability cards / ability flags"):
//  - Bit table [C]: MarioMapEditor "Select ability flags" dialog (v7.8-2023 resource 331; Demo 2.1 the same plus
//    0x2000). Checkbox control 0x3f4.. is tied to its bit at 0x488af4.. (push bit, push id), and each checkbox sits
//    under an icon whose tooltip text is set at 0x488d53.. (the dialog layout pairs them by position).
//  - Card art [C]: Resources/Sprite/AbilityFlag.sprite NamedAnimations (one 8-frame spinning card per ability, names
//    below). Name per bit [I]: the animation names match the tooltips one for one.
//  - Stored on the stage at +0x234 (v7.8) and tested by FUN_00505250(bit) / FUN_0055fd60(bit) (v7.8 Mario.exe). [C]
//  - A set bit turns the ability ON, except NoJump / NoAccel which turn something OFF. 0 = "It's classic SMB1 mode!"
//    (the pause text when no bit is set, v7.8 FUN_005c8e90). [C]
namespace mvr::ability {

enum Bit : int {
    CarryObject = 0x1,          // "You can grab Objects (or Shells)"
    SpinJump = 0x2,             // "You can spin jump by pressing UP + JUMP button"
    AutoAccel = 0x4,            // "Mario runs faster without pressing the accelerator button"
    AutoWalk = 0x8,             // "Auto Run" (card art: AUTORUN)
    HighJumpOutOfWater = 0x10,  // "When Mario comes out of the water, you can jump higher"
    ItemBox = 0x20,             // "You can keep one item and use it whenever you want"
    WallJump = 0x40,            // "Wall Jump & Wall Slide"
    GetItemByShell = 0x80,      // "You can get items by kicking shell"
    NoJump = 0x100,             // "No Jump Mode"
    GroundPound = 0x200,        // "You can perform Ground pound skill by pressing DOWN in the air"
    AirSpin = 0x400,            // "You can perform mid-air Spin by pressing JUMP button in the air"
    NoAccel = 0x800,            // "You can't run even if you press the Run button"
    HealthPoint = 0x1000,       // "Use Health Point mode"
    SuperJump = 0x2000,         // "Use super jump by holding crouch" (Demo 2.1 editor only, not in v7.8) [C]
    SlopeSlide = 0x4000,        // Revival card: hold Down on a slope to slide and bowl through enemies
    DoubleJump = 0x8000,        // Revival card (SM64): a second jump within a few ticks of landing is higher
    LongJump = 0x10000,         // Revival card (SM64): run, crouch and jump = a fast, low, long jump
    MagnetStar = 0x40000,
    NoSlide = 0x80000,
    SwimExpert = 0x100000,
    TripleJump = 0x20000,       // Revival card (SM64): a third chained jump is the highest, with a flip
};

struct Info {
    int bit;
    const char* anim;   // NamedAnimation in AbilityFlag.sprite [C]
    const char* label;  // editor row (ours, short)
    const char* tip;    // the original editor's tooltip [C]
    bool inRevival;     // the move itself exists in Multiverse Revival, so the bit changes play
};

// Bit order = the pause screen's icon order and the stage-intro card order (v7.8 FUN_005c8e90 / FUN_005e6f?? state
// 0x18: bit i -> index i). [C]
inline constexpr Info kAll[] = {
    {CarryObject, "CarryObject", "Carry objects", "You can grab Objects (or Shells)", true},  // shells (LevelViewerAbilities.cpp)
    {SpinJump, "SpinJump", "Spin jump", "You can spin jump by pressing UP + JUMP button", true},  // LevelViewer tick (jump start)
    {AutoAccel, "AutoAccel", "Always run", "Mario runs faster without pressing the accelerator button", true},
    {AutoWalk, "AutoWalk", "Auto run", "Auto Run", true},
    {HighJumpOutOfWater, "HighJumpOutOfWater", "High jump out of water",
     "When Mario comes out of the water, you can jump higher", true},
    {ItemBox, "ItemBox", "Item box", "You can keep one item and use it whenever you want", true},  // LevelViewerAbilities.cpp
    {WallJump, "WallJump", "Wall jump & slide", "Wall Jump & Wall Slide", true},
    {GetItemByShell, "GetItemByShell", "Items from shells", "You can get items by kicking shell", true},  // LevelViewer::updateItems
    {NoJump, "NoJump", "No jump", "No Jump Mode", true},
    {GroundPound, "GroundPound", "Ground pound", "You can perform Ground pound skill by pressing DOWN in the air", true},  // LevelViewerAbilities.cpp
    {AirSpin, "AirSpin", "Air spin", "You can perform mid-air Spin by pressing JUMP button in the air", true},  // LevelViewer tick
    {NoAccel, "NoAccel", "No run", "You can't run even if you press the Run button", true},
    {HealthPoint, "HealthPoint", "Health points", "Use Health Point mode", true},
    {SuperJump, "SuperJump", "Super jump", "Use super jump by holding crouch", true},  // LevelViewer tick (jump start)
    {SlopeSlide, "SlopeSlide", "Slope slide", "Hold Down on a slope to slide and bowl through enemies", true},
    {DoubleJump, "DoubleJump", "Double jump", "Jump again right after landing for a higher second jump (SM64)", true},
    {LongJump, "LongJump", "Long jump", "Run, crouch and jump for a fast, long jump (SM64)", true},
    {TripleJump, "TripleJump", "Triple jump", "A third jump in a row is the highest, with a flip (SM64)", true},
    {MagnetStar, "MagnetStar", "Magnet Star", "A star pulls nearby coins toward you", true},
    {NoSlide, "NoSlide", "No Slide", "Disable wall, slope and belly slides", true},
    {SwimExpert, "SwimExpert", "Swim Expert", "Swim faster and steer up or down underwater", true},
};
inline constexpr int kCount = static_cast<int>(sizeof kAll / sizeof kAll[0]);

inline bool has(int flags, int bit) { return (flags & bit) == bit; }  // FUN_0055fd60: (f & bit) == bit [C]

// The editor's card toggle (ours, Anthony b6 #25). Demo 2.1's "Select ability flags" dialog has no rule between cards: its
// message map has no BN_CLICKED entry for the checkboxes 0x3f4..0x40c (MarioMapEditor.exe; the map at +0xd4 only pairs
// checkbox and bit) [C], so any mix could be ticked. Ours: Double and Triple jump are one at a time (Triple already gives the
// whole chain), and No jump takes Double / Long / Triple off; ticking one of those takes No jump off again.
inline int toggleCard(int flags, int bit) {
    flags ^= bit;
    if (!has(flags, bit)) return flags;  // turning a card off never touches the others
    if (bit == SlopeSlide) flags &= ~NoSlide;
    if (bit == NoSlide) flags &= ~SlopeSlide;
    if (bit == DoubleJump) flags &= ~TripleJump;
    if (bit == TripleJump) flags &= ~DoubleJump;
    if (bit == NoJump) flags &= ~(DoubleJump | LongJump | TripleJump);
    if (bit == DoubleJump || bit == LongJump || bit == TripleJump) flags &= ~NoJump;
    return flags;
}

// The original editor's presets ("Presets" combo, v7.8 MarioMapEditor 0x488fd5..0x48905d). [C]
inline constexpr int kPresetSMB1Classic = 0x0;
// Kept exactly as the original: our own cards (SlopeSlide...) are off unless a creator ticks them, so every Demo 2.1
// level plays as it did there.
inline constexpr int kPresetSMB3 = 0x11;
inline constexpr int kPresetSMW = 0xb3;
inline constexpr int kPresetNSMB = 0x6f1;
inline constexpr int kPresetMarioRun = 0x4e8;
inline constexpr int kPresetSFMB = 0x2b3;

// A stage without the key: 0, no card at all ("It's classic SMB1 mode!"). [C] Both originals clear the field in the Stage
// reset and the loader only overwrites it when the key is there: v7.8 FUN_0056b8b0 `*(stage + 0x234) = 0` (Mario78
// _global.c:183192, called from the Stage ctor @00550950), Demo 2.1 FUN_00577620 `*(stage + 0x300) = 0` (MarioDemo21
// _global.c:278240). (Until Beta 6 this was 0x6d3, the MapEditor help text's example "eg. 1747", which put Air Spin, Spin
// Jump, Carry, Ground Pound... in every stage without the key; Anthony: "double jump seems to be a default".)
// The one exception is ours: the wall jump bit still follows the style rule (NSMB family + Odyssey, ThemeSettings
// "WallJump", LevelViewer) so those styles keep the wall jump they always had here. [ours]
inline int defaultFlags(bool styleWallJump) { return styleWallJump ? static_cast<int>(WallJump) : 0; }

// Our own levels without the key keep the default they were made with until Beta 6 [ours]: 0x6d3 (Air Spin, Spin Jump,
// Carry, Ground Pound...), the wall jump bit by the style rule. Our editor did not write the key for a new level, so 12
// of Anthony's MyLevels and data/ours (Tutorial, Stickman) have none; giving them 0 would take their Carry and Spin away.
inline int legacyDefaultFlags(bool styleWallJump) { return styleWallJump ? 0x6d3 : (0x6d3 & ~WallJump); }

// A key-less file is "ours" (legacyDefaultFlags) when it lies in the player's MyLevels folder (the editor's saves,
// .AutoSave, Downloaded online levels, level-code imports and copies: AppContext saveDir) or in our own data root: the
// play copy's "Ours/" or the repo's "data/ours/", with its Resources / Tutorial / WorldMap folders right below
// (Tutorial, Stickman). Any other folder named "ours" does not count, and neither does the extension: the original Demo
// 2.1 levels are .sfmb_map files too (54 of them have no key and must play with 0). Every other key-less file is an
// original level (Demo 2.1, v7.8, Classic...) and gets defaultFlags.
inline bool ourLevelFile(const std::string& path) {
    std::string p = path;
    for (char& c : p) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (c == '\\') c = '/';
    }
    if (p.rfind("mylevels/", 0) == 0 || p.find("/mylevels/") != std::string::npos) return true;
    for (size_t at = p.find("ours/"); at != std::string::npos; at = p.find("ours/", at + 1)) {
        if (at > 0 && p[at - 1] != '/') continue;  // a whole path segment ("hours/" is not it)
        const std::string below = p.substr(at + 5);
        if (below.rfind("resources/", 0) == 0 || below.rfind("tutorial/", 0) == 0 || below.rfind("worldmap/", 0) == 0) return true;
    }
    return false;
}

// The style rule for a key-less stage's wall jump bit when no ThemeSettings are at hand (loadLevel): the NSMB family and
// Odyssey, the list LevelViewer falls back to (a ThemeSettings "WallJump" key is not read here).
inline bool styleWallJumpByName(const std::string& style) {
    return style == "NSMB" || style == "NSMBR" || style == "NSMBU" || style == "NSMBWii" || style == "SMO";
}

// The stage's "AbilityFlag" if it has one: an integer (a float or a numeric string from an old file is read as one).
inline std::optional<int> read(const nlohmann::json& stage) {
    if (!stage.is_object()) return std::nullopt;
    auto it = stage.find("AbilityFlag");
    if (it == stage.end()) return std::nullopt;
    if (it->is_number_integer()) return it->get<int>();
    if (it->is_number()) return static_cast<int>(it->get<double>());
    if (it->is_string()) {
        try { return std::stoi(it->get<std::string>(), nullptr, 0); } catch (...) { return std::nullopt; }
    }
    return std::nullopt;
}

inline int effective(const nlohmann::json& stage, bool styleWallJump) {
    return read(stage).value_or(defaultFlags(styleWallJump));
}

}  // namespace mvr::ability
