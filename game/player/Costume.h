#pragma once
#include <nlohmann/json.hpp>
#include <functional>
#include <string>
#include <vector>
#include "engine/assets/Sprite.h"

namespace mvr {

// Mystery Mushroom costumes (Super Mario Maker style): Mario wears one of ~164 CostumeNNN sheets.
//
// Original (Demo 2.1 = newest data; 2019 v5.22 agrees except where noted):
//   item 2800 "Mystery shroom" (type-name fn @ Demo _global.c:252065), class MysteryMushroom: a Mushroom
//     (2019 ctor @ 0x00559880 calls Mushroom::Mushroom), Item.sprite frame 0x1b (Demo factory 004b8b60:
//     puVar6[0x4c] = 0x1b)                                                                        (confirmed)
//   items 2801..2990 (0xaf1..0xbae) = a SPECIFIC costume, number = type - 2801; the factory keeps the type
//     (2019 Stage.c:2370, Demo FUN_0058d390)                                                       (confirmed)
//   collecting (Demo FUN_005e2950 default case, 2019 ControllableObject.c:2205):
//     2800 -> random: repeat r = rand() % 163 until table[r] is enabled and its index >= 0;
//             2019: rand() % 163, then 6 / 150 / 152 -> one less (no table)                       (confirmed)
//     not while Mega (power 0xe); same costume again: no change; power state 5 = Costume,
//     costume number at Mario+0x138 (Demo) / ControllableObject+0x10 (2019)                       (confirmed)
//     "PowerUp" sound (default case of the 2019 collect-sound switch), 1000 points                 (confirmed)
//   hit while in costume (Demo FUN_005e5d30, 2019 FUN_00604ea0): power -> 1 (small), "PowerDownHelmet"
//                                                                                                  (confirmed)
//   Mushroom while in costume: no change (only power 1 grows); Fire Flower: power 4 (costume gone) (confirmed)
//   names: the costume table built by Demo FUN_00557da0, 164 entries {index, name, enabled}; index < 0 marks
//     the mirrored copy of the costume before it (6, 146, 150, 152)                                 (confirmed)
//   sheet (Demo FUN_005e95f0, 2019 FUN_005fbf70): "Costume%03d" image on the Costume.sprite layout, from
//     Resources/Sprite/Costumes ("Costumes\\%ls", 2019 _global.c:82420). Costumes 5, 145, 149, 151 use the
//     next sheet (a pre-mirrored copy) when (flag XOR state 6); 2019 lists only 5, 149, 151.       (confirmed)
//     The flag is taken as "facing left" and state 6 is not identified (ours: facing only, by the sheets'
//     mirrored art)                                                                                 (inferred)
//   Costumes/CostumeNNN.sprite (Demo data only: 145, 146, 151, 152, 162) gives that costume its own frame
//     layout                                                                                        (inferred from data)
//   The costume is a big-sized Mario (CostumeCharacter vfunction232: 12 wide, height from the stage's big
//     height)                                                                                       (confirmed for the
//                                                                                                   Costume character;
//                                                                                                   Mario state 5 inferred)
namespace costume {

constexpr int kMysteryType = 2800;    // random costume
constexpr int kFirstSpecific = 2801;  // 2801 + N = costume N
constexpr int kLastType = 2990;       // 0xbae
constexpr int kRandomRange = 163;     // rand() % 0xa3: the last table entry (163) never comes up at random
constexpr int kMysteryItemFrame = 27; // Item.sprite frame 0x1b
constexpr int kPoints = 1000;
// NUMBERING RULE (Anthony, 2026-12-02): 0-999 are reserved for neoarc's original numbering (the game's own table is 0-163 today;
// any 164-999 a data folder ships is loaded as an original costume, so future neoarc costumes just work). Revival's own costumes
// are 1000 and up and come ONLY from our data folder (data/ours, shipped as "Ours" next to the exe):
//   1000 Tomataro (Anthony's game Paintra, tools/make_paintra_costume.py)
//   1001 Hotel Mario (Philips CD-i; sheet cut by tools/build_hotelmario_costume.py, ships in data/ours)
//   1002 Yumetaro (Sunsoft's Gimmick!; built on the player's PC from their own ROM by tools/build_gimmick_costume.py, never in git)
//   1003 Noob (Anthony's own art)
//   1004 Smiley (Anthony's character Verity, renamed; tools/animation/art/smiley_pixel.py)
// They used to be 164-167 (Beta 5); migrateLegacy maps old numbers on load (profile, level pools and items) and the new number is
// written back on the next save.
constexpr int kOursFirst = 1000;
constexpr int kPaintra = 1000;
constexpr int kHotelMario = 1001;
constexpr int kYumetaro = 1002;
constexpr int kNoob = 1003;
constexpr int kSmiley = 1004;
constexpr int kOursLast = 1999;
inline bool isOurs(int costume) { return costume >= kOursFirst && costume <= kOursLast; }
// The Beta 5 number of one of ours (164 Paintra, 165 Noob, 166 Yumetaro, 167 Hotel Mario) -> its Revival number; else unchanged.
// Only for places where 164-167 can only have meant ours (a profile's bought costumes, a level's CostumePool); a placed item
// (2801 + 164..167) is migrated by migrateItemType, which first checks that no data folder has an original costume of that number.
int migrateLegacy(int costume);
// A level's item type: 2801 + 164..167 placed by Beta 5 for ours -> ours, unless a data folder now ships that original costume.
// Returns the Revival costume number (>= 1000) or -1 when the item is not a Beta 5 "ours" item.
int migrateItemType(int itemType, const std::vector<int>& originalNumbers);
// Ours placed in a level: the item is stored as a Random Mystery shroom (2800, so the original game reads a valid item) with
// "MVRCostume": <number> in its Item entry; in play the item carries kOursRuntimeType + number (never written to a file).
constexpr int kOursRuntimeType = 100000;
int itemCostumeOf(const nlohmann::json& itemEntry);  // MVRCostume when it is one of ours, else -1
std::string oursDir();                      // the folder holding Resources/Sprite/Costumes/Costume1000.png, or ""
std::vector<int> oursAvailable();           // our extra costume numbers that exist on disk

struct Entry {
    int index;         // costume number, or < 0 for a mirrored copy (not picked at random)
    const char* name;  // the original's name
    bool random;       // can come up from the Mystery Mushroom
};
const std::vector<Entry>& table();  // 164 entries, entry i = costume i (the original's own table)

bool isCostumeItem(int type);                // 2800..2990, and ours in play (kOursRuntimeType + number)
int specificCostume(int type);               // N for 2801+N (or ours in play), -1 for 2800 (random) or anything else
int itemTypeFor(int costume);                // -1 -> 2800, N -> 2801 + N; ours -> 2800 (the number goes in "MVRCostume")
const char* name(int costume);               // the table's name, or "Costume NNN" past the table
// A one- or two-line description (ours, 1.0): <ours>/costume_descriptions.json keyed by costume number, translated
// (lang::tr). A number with no entry gets a neutral line. Shown in the Shop and the editor's costume picker.
std::string description(int costume);
// The pick rule. rng: like rand() (0..RAND_MAX). Returns the costume number for this item type.
int pick(int itemType, const std::function<int()>& rng);
// Ours (D7 C4b): a stage's "Random pool" (level JSON "CostumePool": costume numbers, "CostumePoolOnce": one pick for
// the whole play). A Random Mystery shroom (2800) picks from the pool when it has any; a set costume (2801+N) and an
// empty pool keep the original rule. `once` / `*chosen`: the first pick is kept and reused (-1 = none yet).
int pickWithPool(int itemType, const std::vector<int>& pool, bool once, int* chosen, const std::function<int()>& rng);
// A pool entry the game can wear: a table costume that is not a mirrored copy, or one of ours on disk.
bool poolCostume(int id);
// The stage's pool read defensively (wrong types -> empty / false; unknown numbers left out): level JSON.
std::vector<int> readPool(const nlohmann::json& level);
bool readPoolOnce(const nlohmann::json& level);
// The sheet to draw: the pre-mirrored copy for the asymmetric costumes when facing left.
int sheetFor(int costume, bool facingLeft);
// Mario's animation name -> the costume sheet's (Costume.sprite names: Idle, Walk, Run, Skid, Jump, JumpDown,
// Crouch, Swim, SwimIdle, Climb, ClimbIdle, Victory, Head). Mario's walk is "Run", his sprint "RunMax".
std::string animationFor(const std::string& marioAnim);

// ---- sheets
// Every CostumeNNN.png number in <data>/Resources/Sprite/Costumes of any data folder (sorted, unique).
std::vector<int> available(const std::vector<std::string>& dataDirs);
// Beta 7 (Anthony, Dec 14): only Tomataro is built in; every other costume is a download (one pack each). Costumes are
// looks only: one that is not installed shows no costume ("it should just not show any costume"). installed() =
// available() + oursAvailable(): what a random Mystery Mushroom picks from.
std::vector<int> installed(const std::vector<std::string>& dataDirs);
bool isInstalled(const std::vector<std::string>& dataDirs, int id);
// The costumes a level names (set-costume items 2801+N, ours in "MVRCostume", the Random pool) that are not installed:
// the missing-pack prompt offers their packs as optional ("Costume%03d" / our pack ids, packId()).
std::vector<int> missingFor(const std::vector<std::string>& dataDirs, const nlohmann::json& level);
std::string packId(int id);  // "Costume042", "CostumeNoob", ...; "" for Tomataro (built in) and unknown numbers
struct Sheet {
    int id = -1;
    SpriteSheet sheet;    // frames + named animations; sheet.image = absolute PNG path without ".png"
    std::string dataDir;  // the data folder it came from
    bool ownLayout = false;  // Costumes/CostumeNNN.sprite instead of the shared Costume.sprite
};
// The sheet for costume `id` from the first (newest) data folder that has the PNG. False if none has it or no
// layout loads.
bool load(const std::vector<std::string>& dataDirs, int id, Sheet& out);
// Hitbox rule (Anthony): big Mario's box top sits kBoxBelowSprite px below the sprite's top opaque pixel. Reference
// measured from the SMB sheet [I]: MarioBig Idle / Walk are 32 px tall, Jump / AirSpin (arm up) 34 px, and the original
// ControllableObjectBigHeight is 32 [C] -> the box top is 2 px under the tallest of Idle / Walk / Jump. Sides: Idle body
// 16 px wide, box 12 -> 2 px in from each side (the box width stays 12 in every style, see docs/hitbox_audit.md).
// The box never exceeds kMaxBoxHeight (two tiles: big Mario still fits a two-tile gap).
constexpr float kBoxBelowSprite = 2.0f, kMaxBoxHeight = 32.0f;
// Hitbox height for a worn costume: bigBoxHeight of its sheet, 16..32. The original has no per-costume size (its
// CostumeCharacter box comes from the stage's small / big heights), so this is ours (inferred). 0 if unreadable.
float visibleHeight(const Sheet& s);
// The costume's hitbox (Anthony, final: the box depends on the costume): standing = visibleHeight (16..32), crouch = the Crouch
// frame's head, 6..16 and below the standing height, else 0 (Player then uses the Demo's 14 px duck), width = the Idle
// frame's opaque width clamped to 8..14 (the box stays centred on the feet). boxOverride is a small
// table of costume ids whose measured numbers need a hand-set value (empty until one does); it wins over the measurement.
// The widest costume box: 14, so every costume still drops into a one-tile hole / shaft (a 16 wide box only fits when it is exactly
// tile-aligned; 14 leaves 2 px of slack).
constexpr float kMaxBoxWidth = 14.0f;
struct Box { float stand = 0, crouch = 0, width = 0; };  // width: the Idle body width, 8..kMaxBoxWidth (0 = unreadable)
Box boxFor(const Sheet& s);
// Sweep check of a costume's first Idle frame (tests): feetErr = rows the lowest opaque pixel sits below (+) / above (-) the
// anchor (the ground line), centreErr = columns the opaque body's centre is right (+) / left (-) of the anchor, runs = separate
// opaque column groups (gaps of 4+ empty columns): a frame that draws exactly one character has 1. ok = false if unreadable.
struct IdleCheck { bool ok = false; float feetErr = 0, centreErr = 0; int runs = 0; int frameW = 0, frameH = 0; };
IdleCheck checkIdle(const Sheet& s);
// Draw offsets for the few costumes whose art is off its anchor (found by the alignment sweep): shift the sprite by (dx, dy)
// pixels as seen on screen when facing right (mirrored when facing left). The hitbox is never moved, only the drawing. 0 = none.
struct DrawOffset { float dx = 0, dy = 0; };
DrawOffset drawOffset(int id);
// The draw offset for one loaded costume: the hand-set table above first; else, on the shared layout (Costume.sprite), its
// first Idle frame's feet measured onto the ground line (Beta 6.5 #35: the shared layout anchors one row below the lowest
// drawn pixel, so those costumes hovered 1 px). At most 2 rows; a costume with its own .sprite keeps its own anchor.
// Measured once per picture (cached).
DrawOffset drawOffsetFor(const Sheet& s);
// Rows from the first frame's top opaque pixel of one animation down to the anchor at the feet, unclamped. 0 if unreadable.
float headHeight(const SpriteSheet& sheet, const std::string& anim, const std::vector<std::string>& dirs = {});
// The sprite's top: the tallest frame of Idle / Walk / Jump (animation names mapped for costume sheets), unclamped.
float spriteTop(const SpriteSheet& sheet, const std::vector<std::string>& dirs = {});
// The opaque pixels of a sprite, relative to its anchor (the feet point): left / right = columns from the anchor (left is
// negative, right is the last opaque column + 1), top = rows above the anchor. Width is read from `widthAnim`'s frames, top from
// the tallest frame of every animation in `topAnims` (missing ones skipped). ok = false if nothing is readable. Cached per
// picture + animations, so it costs one PNG read per sheet (Anthony 2026-12-03: the hurt box comes from each sprite).
struct OpaqueBox { bool ok = false; float left = 0, right = 0, top = 0; };
OpaqueBox opaqueBox(const SpriteSheet& sheet, const std::string& widthAnim, const std::vector<std::string>& topAnims,
                    const std::vector<std::string>& dirs = {});
// Big box height = spriteTop - kBoxBelowSprite, at most kMaxBoxHeight; 0 if unreadable.
float bigBoxHeight(const SpriteSheet& sheet, const std::vector<std::string>& dirs = {});

}  // namespace costume
}  // namespace mvr
