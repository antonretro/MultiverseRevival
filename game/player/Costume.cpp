#include "game/player/Costume.h"
#include "engine/platform/Vfs.h"
#include "engine/ui/Lang.h"
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <map>
#include <set>
#include <SDL.h>
#include <SDL_image.h>

namespace mvr::costume {

namespace fs = std::filesystem;

// Demo 2.1 FUN_00557da0, in order (entry i = costume i). Three names are short strings Ghidra did not inline
// (DAT_00c10de0 "Pit", DAT_00c10eb0 "Ike", DAT_00c113f0 "GLA"; read from the exe). Status: confirmed.
const std::vector<Entry>& table() {
    static const std::vector<Entry> t = {
    {0, "Mario", true},
    {1, "Peach", true},
    {2, "Luigi", true},
    {3, "Bowser", true},
    {4, "Goomba", true},
    {5, "Block", true},
    {-5, "Block", true},
    {7, "Trampoline", true},
    {8, "Toad", true},
    {9, "Bowser Jr.", true},
    {10, "Silver Mario", true},
    {11, "Golden Mario", true},
    {12, "Builder Mario", true},
    {13, "Yoshi", true},
    {14, "Shy Guy", true},
    {15, "Rosalina", true},
    {16, "Wario", true},
    {17, "Mario", true},
    {18, "Shellcreeper", true},
    {19, "Sidestepper", true},
    {20, "Dr.Mario", true},
    {21, "Kart Mario", true},
    {22, "Waluigi", true},
    {23, "Green Yarn Yoshi", true},
    {24, "Pink Yarn Yoshi", true},
    {25, "Blue Yarn Yoshi", true},
    {26, "Mega Yarn Yoshi", true},
    {27, "Donkey Kong Jr.", true},
    {28, "Donkey Kong", true},
    {29, "Diddy Kong", true},
    {30, "Kirby", true},
    {31, "King Dedede", true},
    {32, "Meta Knight", true},
    {33, "Pit", true},
    {34, "Palutena", true},
    {35, "Dark Pit", true},
    {36, "Mega Man", true},
    {37, "Samus", true},
    {38, "Zero Suit Samus", true},
    {39, "Geometry Dash", true},
    {40, "neoarc", true},
    {41, "Marth", true},
    {42, "Ike", true},
    {43, "Lucina", true},
    {44, "Robin", true},
    {45, "Pikachu", true},
    {46, "Charizard", true},
    {47, "Jigglypuff", true},
    {48, "Mewtwo", true},
    {49, "Lucario", true},
    {50, "Greninja", true},
    {51, "TrashBot900", true},
    {52, "Weegee", true},
    {53, "Link", true},
    {54, "Zelda", true},
    {55, "Ganondorf", true},
    {56, "Sheik", true},
    {57, "Giuseppe", true},
    {58, "Toon Link", true},
    {59, "Shulk", true},
    {60, "Ness", true},
    {61, "Lucas", true},
    {62, "Inkling Squid", true},
    {63, "Inkling Boy", true},
    {64, "Inkling Boy", false},
    {65, "Inkling Girl", true},
    {66, "Inkling Girl", true},
    {67, "Epic Nyle", true},
    {68, "Wii Fit Trainer", true},
    {69, "Chibi - Robo", true},
    {70, "Villager", true},
    {71, "JustSimon", true},
    {72, "K.K.Slider", false},
    {73, "Mabel", false},
    {74, "Resetti", false},
    {75, "Rover", false},
    {76, "Blathers", false},
    {77, "Timmy & Tommy", false},
    {78, "Kapp\'n", false},
    {79, "Celeste", false},
    {80, "Kicks", false},
    {81, "Isabelle(Summer Outfit)", false},
    {82, "Isabelle", true},
    {83, "Digby", false},
    {84, "Cyrus", false},
    {85, "Objan", true},
    {86, "Crewmate", true},
    {87, "Captain Falcon", true},
    {88, "Mr.Game & Watch", true},
    {89, "Sonic", true},
    {90, "Duck Hunt", true},
    {91, "PAC - MAN", true},
    {92, "Foreman Spike", false},
    {93, "Little Mac", true},
    {94, "Fox McCloud", true},
    {95, "Falco Lombardi", true},
    {96, "Slippy Toad", true},
    {97, "Peppy Hare", true},
    {98, "Arwing", false},
    {99, "Gato", true},
    {100, "Geno", false},
    {101, "Ashley", true},
    {102, "Nikki", true},
    {103, "Fighter Fly", false},
    {104, "Totem Link", true},
    {105, "Arino KACHO", false},
    {106, "SUPER MARIO KUN", true},
    {107, "Cat Mario", true},
    {108, "Cat Peach", true},
    {109, "Necky", true},
    {110, "Frog Mario", true},
    {111, "Mario Trio", true},
    {112, "GLA", true},
    {113, "Felyne", false},
    {114, "Sky Pop", true},
    {115, "Multiverse Challenger", true},
    {116, "Master Belch", true},
    {117, "Mr.Saturn", true},
    {118, "Captain Toad", true},
    {119, "Bike", true},
    {120, "Birdo", true},
    {121, "Yamamura", true},
    {122, "Daisy", true},
    {123, "Cubist", true},
    {124, "Bulbasaur", true},
    {125, "Charmander", true},
    {126, "Squirtle", true},
    {127, "Chitoge Kirisaki", true},
    {128, "Barbara the Bat", false},
    {129, "Statue Mario", true},
    {130, "Mashiko", false},
    {131, "Toadette", false},
    {132, "Yu Ayasaki", true},
    {133, "Starfy", true},
    {134, "Wolf Link", false},
    {135, "Balloon Fighter", true},
    {136, "Nabbit", true},
    {137, "Peter Griffin", true},
    {138, "Piranha Plant in a Pot", true},
    {139, "Hikari", false},
    {140, "Ayumi Tachibana", true},
    {141, "Baby Mario", true},
    {142, "Iris Archwell", false},
    {143, "Mallo", false},
    {144, "Kojimkj", true},
    {145, "Licorice", true},
    {-146, "Licorice", true},
    {147, "Ninji", true},
    {148, "Popo & Nana", true},
    {149, "Kitty White", true},
    {-149, "Kitty White", true},
    {151, "Mario VS Candy", true},
    {-151, "Mario VS Candy", true},
    {153, "Shaun the Sheep", false},
    {154, "Callie", true},
    {155, "Callie", true},
    {156, "Marie", true},
    {157, "Marie", true},
    {158, "Jumpman", true},
    {159, "Bendy", true},
    {160, "Jordan Harris", true},
    {161, "Natanael Piters", true},
    {162, "Lonely T-Rex", true},
    {163, "Daniel", true},
    };
    return t;
}

static bool oursRuntime(int type) { return type >= kOursRuntimeType + kOursFirst && type <= kOursRuntimeType + kOursLast; }

bool isCostumeItem(int type) { return type == 2800 || (type >= kFirstSpecific && type <= kLastType) || oursRuntime(type); }

int specificCostume(int type) {
    if (oursRuntime(type)) return type - kOursRuntimeType;
    return type >= kFirstSpecific && type <= kLastType ? type - kFirstSpecific : -1;
}

int itemTypeFor(int costume) {
    if (costume < 0 || isOurs(costume)) return kMysteryType;  // ours: a Random shroom in the file, the number in "MVRCostume"
    return std::min(kFirstSpecific + costume, kLastType);
}

int migrateLegacy(int costume) {
    switch (costume) {
        case 164: return kPaintra;
        case 165: return kNoob;
        case 166: return kYumetaro;
        case 167: return kHotelMario;
        default: return costume;
    }
}

int migrateItemType(int itemType, const std::vector<int>& originalNumbers) {
    const int n = itemType >= kFirstSpecific && itemType <= kLastType ? itemType - kFirstSpecific : -1;
    if (n < 164 || n > 167) return -1;
    if (std::find(originalNumbers.begin(), originalNumbers.end(), n) != originalNumbers.end()) return -1;  // neoarc's own now
    return migrateLegacy(n);
}

int itemCostumeOf(const nlohmann::json& itemEntry) {
    if (!itemEntry.is_object()) return -1;
    const auto it = itemEntry.find("MVRCostume");
    if (it == itemEntry.end() || !it->is_number_integer()) return -1;
    const int id = it->get<int>();
    return isOurs(id) ? id : -1;
}

std::string description(int costume) {
    static const nlohmann::json table = [] {
        std::string text;
        const std::string ours = oursDir();
        const fs::path file = fs::path(ours.empty() ? std::string("data/ours") : ours) / "costume_descriptions.json";
        if (vfs::readText(file, text)) {
            nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
            if (j.is_object()) return j;
        }
        return nlohmann::json::object();
    }();
    const auto it = table.find(std::to_string(costume));
    const std::string s = it != table.end() && it->is_string() ? it->get<std::string>() : std::string("A costume from Mario Multiverse's original collection.");
    return lang::tr(s);
}

const char* name(int costume) {
    switch (costume) {
        case kPaintra: return "Tomataro";       // ours: Tomataro, from Anthony's game Paintra
        case kHotelMario: return "Hotel Mario";  // ours: Mario of the CD-i Hotel Mario (sheet ships in data/ours)
        case kYumetaro: return "Yumetaro";       // ours: Yumetaro, from Gimmick! (sheet made from the player's ROM)
        case kNoob: return "Noob";               // ours: Anthony's own art
        case kSmiley: return "Smiley";           // ours: Anthony's character (Verity), own art
        default: break;
    }
    const auto& t = table();
    if (costume >= 0 && costume < static_cast<int>(t.size())) return t[static_cast<size_t>(costume)].name;
    static std::map<int, std::string> made;  // "Costume NNN" for a number past the table (a newer original, or an unnamed one of ours)
    if (costume < 0 || costume > kOursLast) return "Costume";
    std::string& s = made[costume];
    if (s.empty()) {
        char buf[24];
        std::snprintf(buf, sizeof buf, "Costume %03d", costume);
        s = buf;
    }
    return s.c_str();
}

int pick(int itemType, const std::function<int()>& rng) {
    if (const int n = specificCostume(itemType); n >= 0) return n;
    const auto& t = table();
    for (int guard = 0; guard < 100000; ++guard) {
        const int r = ((rng() % kRandomRange) + kRandomRange) % kRandomRange;
        const Entry& e = t[static_cast<size_t>(r)];
        if (e.random && e.index >= 0) return e.index;
    }
    return 0;  // ours: a broken rng never hangs the game
}

bool poolCostume(int id) {
    const auto& t = table();
    if (id >= 0 && id < static_cast<int>(t.size())) return t[static_cast<size_t>(id)].index >= 0;
    const auto ours = oursAvailable();
    return std::find(ours.begin(), ours.end(), id) != ours.end();
}

std::vector<int> readPool(const nlohmann::json& level) {
    std::vector<int> out;
    if (!level.is_object()) return out;
    const auto p = level.find("CostumePool");
    if (p == level.end() || !p->is_array()) return out;
    for (const auto& v : *p)  // CostumePool is ours (Revival only): 164-167 in it can only be a Beta 5 number of ours
        if (v.is_number_integer() && poolCostume(migrateLegacy(v.get<int>()))) out.push_back(migrateLegacy(v.get<int>()));
    return out;
}

bool readPoolOnce(const nlohmann::json& level) {
    if (!level.is_object()) return false;
    const auto o = level.find("CostumePoolOnce");
    return o != level.end() && o->is_boolean() && o->get<bool>();
}

int pickWithPool(int itemType, const std::vector<int>& pool, bool once, int* chosen, const std::function<int()>& rng) {
    if (itemType != kMysteryType || pool.empty()) return pick(itemType, rng);
    if (once && chosen && *chosen >= 0) return *chosen;
    const int n = static_cast<int>(pool.size());
    const int id = pool[static_cast<size_t>(((rng() % n) + n) % n)];
    if (once && chosen) *chosen = id;
    return id;
}

int sheetFor(int costume, bool facingLeft) {
    if (!facingLeft) return costume;
    static constexpr int kMirrored[] = {5, 145, 149, 151};  // Demo FUN_005e95f0 (confirmed list)
    return std::find(std::begin(kMirrored), std::end(kMirrored), costume) != std::end(kMirrored) ? costume + 1 : costume;
}

std::string animationFor(const std::string& a) {
    // Mario's names are the original's (FUN_0063b240): "Walk" below speed 2.0, "Run" above, "RunMax" at full speed. The
    // costume sheet has Walk and Run; RunMax has no counterpart there, so it uses Run (inferred).
    if (a == "RunMax") return "Run";
    // Poses a costume sheet has no own frames for use the nearest plain one (ours): back-view climbing -> Climb / ClimbIdle,
    // carrying -> the same move without the shell.
    if (a == "ClimbBack") return "Climb";
    if (a == "ClimbBackIdle") return "ClimbIdle";
    if (a == "CarryRun") return "Run";
    if (a == "CarryJump") return "Jump";
    if (a == "CarryCrouch") return "Crouch";
    if (a == "CarrySwim") return "Swim";
    for (const char* same : {"Walk", "Run", "Skid", "Jump", "JumpDown", "Crouch", "LookUp", "Swim", "SwimIdle", "Climb", "ClimbIdle", "Victory"})
        if (a == same) return a;
    return "Idle";
}

namespace {
fs::path costumeDir(const std::string& data) { return fs::path(data) / "Resources" / "Sprite" / "Costumes"; }

// "Costume123.png" -> 123; anything else (Costume162@2x.png, CostumeSummary.png) -> -1.
int numberOf(const std::string& file) {
    if (file.size() != 14 || file.rfind("Costume", 0) != 0 || file.substr(10) != ".png") return -1;
    int n = 0;
    for (size_t i = 7; i < 10; ++i) {
        if (file[i] < '0' || file[i] > '9') return -1;
        n = n * 10 + (file[i] - '0');
    }
    return n;
}

std::string fileStem(int id) {
    char buf[16];
    std::snprintf(buf, sizeof buf, "Costume%03d", id);
    return buf;
}

// One of ours in our folder: Costume<id> (1000+), else the Beta 5 file a player built before the renumbering (Yumetaro was
// Costume166, made on the player's PC from their own ROM: it is not in the shipped folder, so it keeps its old name there).
std::string oursStem(const fs::path& dir, int id) {
    const std::string st = fileStem(id);
    if (vfs::exists(dir / (st + ".png"))) return st;
    for (int old = 164; old <= 167; ++old)
        if (migrateLegacy(old) == id && vfs::exists(dir / (fileStem(old) + ".png"))) return fileStem(old);
    return st;
}
}  // namespace

std::vector<int> available(const std::vector<std::string>& dataDirs) {
    std::set<int> ids;
    for (const auto& d : dataDirs) {
        std::error_code ec;
        for (const auto& f : vfs::list(costumeDir(d)))
            if (const int n = numberOf(f.path().filename().string()); n >= 0) ids.insert(n);
    }
    return {ids.begin(), ids.end()};
}

std::vector<int> installed(const std::vector<std::string>& dataDirs) {
    std::vector<int> ids = available(dataDirs);
    for (int id : oursAvailable()) ids.push_back(id);
    return ids;
}

bool isInstalled(const std::vector<std::string>& dataDirs, int id) {
    if (id < 0) return false;
    if (isOurs(id)) {
        const auto ours = oursAvailable();
        return std::find(ours.begin(), ours.end(), id) != ours.end();
    }
    for (const auto& d : dataDirs)
        if (vfs::exists(costumeDir(d) / (fileStem(id) + ".png"))) return true;
    return false;
}

std::vector<int> missingFor(const std::vector<std::string>& dataDirs, const nlohmann::json& level) {
    std::set<int> want;
    auto items = [&](const nlohmann::json& stage) {
        const auto it = stage.find("Item");
        if (it == stage.end() || !it->is_array()) return;
        for (const auto& o : *it) {
            if (!o.is_object()) continue;
            if (const int ours = itemCostumeOf(o); ours >= 0) want.insert(ours);
            else if (const int n = specificCostume(o.value("Type", 0)); n >= 0) want.insert(n);
        }
    };
    if (!level.is_object()) return {};
    items(level);
    if (const auto subs = level.find("SubStage"); subs != level.end() && subs->is_array())
        for (const auto& s : *subs)
            if (s.is_object()) items(s);
    for (int id : readPool(level)) want.insert(id);
    std::vector<int> out;
    for (int id : want)
        if (!isInstalled(dataDirs, id) && !packId(id).empty()) out.push_back(id);
    return out;
}

std::string packId(int id) {
    switch (id) {  // tools/make_theme_packs.py COSTUME_PACKS
        case kNoob: return "CostumeNoob";
        case kYumetaro: return "CostumeYumetaro";
        case kHotelMario: return "CostumeHotelMario";
        case kSmiley: return "CostumeSmiley";
        default: break;
    }
    if (id < 0 || isOurs(id)) return {};  // Tomataro is built in; an unknown one of ours has no pack
    char buf[16];
    std::snprintf(buf, sizeof buf, "Costume%03d", id);
    return buf;
}

std::string oursDir() {
    std::vector<fs::path> tries;
    if (char* base = SDL_GetBasePath()) {
        tries.push_back(fs::path(base) / "Ours");
        tries.push_back(fs::path(base) / ".." / "data" / "ours");
        SDL_free(base);
    }
    tries.push_back(fs::path("data") / "ours");
    // Beta 7: each of ours can be its own costume pack (mounted over the game folder), so any one of them marks the folder.
    // (164-167: the Beta 5 names, e.g. Yumetaro's Costume166 sheet; oursStem reads them.)
    for (const auto& t : tries)
        for (int id : {kPaintra, kHotelMario, kYumetaro, kNoob, kSmiley, 164, 165, 166, 167})
            if (vfs::exists(costumeDir(t.string()) / (fileStem(id) + ".png"))) return t.string();
    return {};
}

std::vector<int> oursAvailable() {
    const std::string d = oursDir();
    if (d.empty()) return {};
    std::vector<int> ids;  // Tomataro, Hotel Mario and Noob ship in data/ours; Yumetaro only when the player has built its sheet
    for (int id : {kPaintra, kHotelMario, kYumetaro, kNoob, kSmiley}) {  // from their own ROM (tools/build_gimmick_costume.py)
        const std::string st = oursStem(costumeDir(d), id);
        if (vfs::exists(costumeDir(d) / (st + ".png")) && vfs::exists(costumeDir(d) / (st + ".sprite"))) ids.push_back(id);
    }
    return ids;
}

bool load(const std::vector<std::string>& dataDirs, int id, Sheet& out) {
    if (id < 0) return false;
    if (isOurs(id)) {  // ours (1000+): only from our folder, with its own layout. 0-999 come from the data folders.
        const std::string d = oursDir();
        if (d.empty()) return false;
        const fs::path dir = costumeDir(d);
        const std::string st = oursStem(dir, id);
        Sheet s;
        s.id = id;
        s.dataDir = d;
        s.ownLayout = true;
        try { s.sheet = loadSprite(dir.string(), st); } catch (...) { return false; }
        if (s.sheet.frames.empty() || !vfs::exists(dir / (st + ".png"))) return false;
        s.sheet.image = (dir / st).string();
        out = std::move(s);
        return true;
    }
    const std::string stem = fileStem(id);
    for (const auto& d : dataDirs) {  // newest first: the caller's order
        const fs::path dir = costumeDir(d);
        if (!vfs::exists(dir / (stem + ".png"))) continue;
        Sheet s;
        s.id = id;
        s.dataDir = d;
        try {
            if (vfs::exists(dir / (stem + ".sprite"))) {
                s.sheet = loadSprite(dir.string(), stem);
                s.ownLayout = true;
            }
        } catch (...) {
            s.sheet = {};
        }
        if (s.sheet.frames.empty()) {
            // The shared layout: this folder's Costume.sprite, else any other folder's (newest first).
            std::vector<std::string> order{d};
            for (const auto& o : dataDirs) if (o != d) order.push_back(o);
            for (const auto& o : order) {
                const fs::path sd = fs::path(o) / "Resources" / "Sprite";
                if (!vfs::exists(sd / "Costume.sprite")) continue;
                try { s.sheet = loadSprite(sd.string(), "Costume"); } catch (...) { s.sheet = {}; }
                if (!s.sheet.frames.empty()) break;
            }
            s.ownLayout = false;
        }
        if (s.sheet.frames.empty()) return false;
        // Older data (2019 / v7.8): Costume.sprite is a 23-frame strip (24x24) with no animation names. The frames
        // are in the same order as the Demo's named layout (idle, crouch, walk x3, run x3, skid, jump, fall, swim,
        // climb, victory, head; compared by eye), so they borrow the newest named sheet's animations (inferred).
        if (s.sheet.animations.empty())
            for (const auto& o : dataDirs) {
                const fs::path sd = fs::path(o) / "Resources" / "Sprite";
                if (!vfs::exists(sd / "Costume.sprite")) continue;
                SpriteSheet named;
                try { named = loadSprite(sd.string(), "Costume"); } catch (...) { continue; }
                if (named.animations.empty() || named.frames.size() != s.sheet.frames.size()) continue;
                s.sheet.animations = named.animations;
                break;
            }
        if (s.sheet.animations.empty()) {  // ours: no named layout anywhere -> frame 0 as Idle
            s.sheet.animations["Idle"].frames = {0};
        }
        s.sheet.image = (dir / stem).string();
        out = std::move(s);
        return true;
    }
    return false;
}

// Rows from the top opaque pixel of the named animation's first frame (or, with allFrames, its tallest frame) down to
// its anchor (the feet), unclamped; 0 when the animation or picture is missing. Cached per picture + animation.
static float topRows(const SpriteSheet& sheet, const std::string& anim, const std::vector<std::string>& dirs, bool allFrames) {
    static std::map<std::string, float> cache;
    std::string png = sheet.image + ".png";
    for (const std::string& d : dirs)
        if (vfs::exists(fs::path(d) / png)) { png = (fs::path(d) / png).string(); break; }
    const std::string key = png + "|" + anim + "|" + std::to_string(sheet.frames.size()) + (allFrames ? "|all" : "");
    if (auto it = cache.find(key); it != cache.end()) return it->second;
    float result = 0;
    const SpriteAnimation* a = sheet.animation(anim);
    if (a && !a->frames.empty()) {
        if (SDL_Surface* raw = vfs::loadSurface(png)) {
            if (SDL_Surface* px = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_RGBA32, 0)) {
                const size_t n = allFrames ? std::min<size_t>(a->frames.size(), 12) : 1;  // the audit looks at 12 frames
                for (size_t k = 0; k < n; ++k) {
                    const int fi = a->frames[k];
                    if (fi < 0 || fi >= static_cast<int>(sheet.frames.size())) continue;
                    const SpriteFrame& f = sheet.frames[fi];
                    int top = -1;
                    for (int y = 0; y < f.h && top < 0; ++y)
                        for (int x = 0; x < f.w; ++x) {
                            const int sx = f.x + x, sy = f.y + y;
                            if (sx >= px->w || sy >= px->h) continue;
                            if (static_cast<const Uint8*>(px->pixels)[sy * px->pitch + sx * 4 + 3] > 8) { top = y; break; }
                        }
                    if (top >= 0) result = std::max(result, std::max(0.0f, f.oy - static_cast<float>(top)));
                }
                SDL_FreeSurface(px);
            }
            SDL_FreeSurface(raw);
        }
    }
    cache[key] = result;
    return result;
}

OpaqueBox opaqueBox(const SpriteSheet& sheet, const std::string& widthAnim, const std::vector<std::string>& topAnims,
                    const std::vector<std::string>& dirs) {
    static std::map<std::string, OpaqueBox> cache;
    std::string png = sheet.image + ".png";
    for (const std::string& d : dirs)
        if (vfs::exists(fs::path(d) / png)) { png = (fs::path(d) / png).string(); break; }
    std::string key = png + "|" + std::to_string(sheet.frames.size()) + "|" + widthAnim;
    for (const std::string& a : topAnims) key += "," + a;
    if (auto it = cache.find(key); it != cache.end()) return it->second;
    OpaqueBox out;
    SDL_Surface* raw = vfs::loadSurface(png);
    SDL_Surface* px = raw ? SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_RGBA32, 0) : nullptr;
    // One frame's opaque extent relative to its anchor: (left, right, top); false if the frame is empty.
    auto measure = [&](int fi, float& l, float& r, float& t) {
        if (!px || fi < 0 || fi >= static_cast<int>(sheet.frames.size())) return false;
        const SpriteFrame& f = sheet.frames[fi];
        int lo = f.w, hi = -1, top = -1;
        for (int y = 0; y < f.h; ++y)
            for (int x = 0; x < f.w; ++x) {
                const int sx = f.x + x, sy = f.y + y;
                if (sx < 0 || sy < 0 || sx >= px->w || sy >= px->h) continue;
                if (static_cast<const Uint8*>(px->pixels)[sy * px->pitch + sx * 4 + 3] <= 8) continue;
                lo = std::min(lo, x); hi = std::max(hi, x);
                if (top < 0) top = y;
            }
        if (hi < lo) return false;
        l = lo - f.ox; r = hi + 1 - f.ox; t = f.oy - top;
        return true;
    };
    if (const SpriteAnimation* a = sheet.animation(widthAnim); a && px) {
        bool any = false;
        for (size_t k = 0; k < std::min<size_t>(a->frames.size(), 12); ++k) {
            float l, r, t;
            if (!measure(a->frames[k], l, r, t)) continue;
            // The narrowest frame of the animation (an idle breath or a walk stride can stick an arm or foot out).
            if (!any || r - l < out.right - out.left) { out.left = l; out.right = r; }
            out.top = std::max(out.top, t);
            any = true;
        }
        for (const std::string& name : topAnims)
            if (const SpriteAnimation* b = sheet.animation(name))
                for (size_t k = 0; k < std::min<size_t>(b->frames.size(), 12); ++k) {
                    float l, r, t;
                    if (measure(b->frames[k], l, r, t)) out.top = std::max(out.top, t);
                }
        out.ok = any && out.top > 0;
    }
    if (px) SDL_FreeSurface(px);
    if (raw) SDL_FreeSurface(raw);
    cache[key] = out;
    return out;
}

float headHeight(const SpriteSheet& sheet, const std::string& anim, const std::vector<std::string>& dirs) {
    return topRows(sheet, anim, dirs, false);
}

float spriteTop(const SpriteSheet& sheet, const std::vector<std::string>& dirs) {
    float top = 0;
    for (const char* a : {"Idle", "Walk", "Jump"}) top = std::max(top, topRows(sheet, animationFor(a), dirs, true));
    return top;
}

float bigBoxHeight(const SpriteSheet& sheet, const std::vector<std::string>& dirs) {
    const float top = spriteTop(sheet, dirs);
    return top > 0 ? std::min(kMaxBoxHeight, top - kBoxBelowSprite) : 0.0f;
}

float visibleHeight(const Sheet& s) {
    const float h = bigBoxHeight(s.sheet, {});
    return h <= 0 ? 0.0f : std::min(32.0f, std::max(16.0f, h));
}

namespace {
struct BoxOverride { int id; float stand, crouch, width; };
constexpr BoxOverride kBoxOverrides[] = {
    {-1, 0, 0, 0},  // (none yet: add {costume id, standing height, crouch height, width} here when a measurement is wrong)
};
}  // namespace

Box boxFor(const Sheet& s) {
    for (const BoxOverride& o : kBoxOverrides)
        if (o.id == s.id && o.id >= 0) return {o.stand, o.crouch, o.width};
    Box b;
    b.stand = visibleHeight(s);
    const float c = headHeight(s.sheet, animationFor("Crouch"));
    b.crouch = (b.stand > 0 && c >= 6 && c < b.stand) ? std::min(c, 16.0f) : 0.0f;
    // Idle body width: the first Idle frame's opaque columns.
    if (const SpriteAnimation* a = s.sheet.animation(animationFor("Idle")); a && !a->frames.empty())
        if (SDL_Surface* raw = vfs::loadSurface(s.sheet.image + ".png")) {
            if (SDL_Surface* px = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_RGBA32, 0)) {
                const int fi = a->frames[0];
                if (fi >= 0 && fi < static_cast<int>(s.sheet.frames.size())) {
                    const SpriteFrame& f = s.sheet.frames[fi];
                    int lo = f.w, hi = -1;
                    for (int y = 0; y < f.h; ++y)
                        for (int x = 0; x < f.w; ++x) {
                            const int sx = f.x + x, sy = f.y + y;
                            if (sx >= px->w || sy >= px->h) continue;
                            if (static_cast<const Uint8*>(px->pixels)[sy * px->pitch + sx * 4 + 3] > 8) { lo = std::min(lo, x); hi = std::max(hi, x); }
                        }
                    if (hi >= lo) b.width = std::clamp(static_cast<float>(hi - lo + 1), 8.0f, kMaxBoxWidth);
                }
                SDL_FreeSurface(px);
            }
            SDL_FreeSurface(raw);
        }
    return b;
}

DrawOffset drawOffset(int id) {
    struct Fix { int id; float dx, dy; };
    static constexpr Fix kFixes[] = {
        {107, 2, 0},  // body 2.5 columns left of the anchor
        {108, 2, 0},  // body 2.5 columns left of the anchor
        {135, 2, 0},  // body 2.5 columns left of the anchor
        {142, 0, 2},  // floats 2 rows above the ground line
    };
    for (const Fix& f : kFixes)
        if (f.id == id) return {f.dx, f.dy};
    return {};
}

DrawOffset drawOffsetFor(const Sheet& s) {
    DrawOffset o = drawOffset(s.id);
    // A hand entry that only moves the body sideways (e.g. 135 Balloon Fighter, dx 2) still gets the measured feet fix.
    if (o.dy != 0 || s.ownLayout || s.sheet.image.empty()) return o;
    static std::map<std::string, float> cache;  // per picture
    auto it = cache.find(s.sheet.image);
    if (it == cache.end()) {
        const IdleCheck c = checkIdle(s);
        const float dy = c.ok && c.feetErr >= -2.0f && c.feetErr <= 2.0f ? -c.feetErr : 0.0f;
        it = cache.emplace(s.sheet.image, dy).first;
    }
    o.dy = it->second;
    return o;
}

IdleCheck checkIdle(const Sheet& s) {
    IdleCheck r;
    const SpriteAnimation* a = s.sheet.animation(animationFor("Idle"));
    if (!a || a->frames.empty()) return r;
    SDL_Surface* raw = vfs::loadSurface(s.sheet.image + ".png");
    if (!raw) return r;
    if (SDL_Surface* px = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_RGBA32, 0)) {
        const int fi = a->frames[0];
        if (fi >= 0 && fi < static_cast<int>(s.sheet.frames.size())) {
            const SpriteFrame& f = s.sheet.frames[fi];
            int lo = f.w, hi = -1, bottom = -1, gap = 99, runs = 0;
            for (int x = 0; x < f.w; ++x) {
                bool col = false;
                for (int y = 0; y < f.h; ++y) {
                    const int sx = f.x + x, sy = f.y + y;
                    if (sx >= px->w || sy >= px->h) continue;
                    if (static_cast<const Uint8*>(px->pixels)[sy * px->pitch + sx * 4 + 3] > 8) { col = true; bottom = std::max(bottom, y); }
                }
                if (col) { lo = std::min(lo, x); hi = std::max(hi, x); if (gap >= 4) ++runs; gap = 0; }
                else ++gap;
            }
            if (hi >= lo) {
                r.ok = true;
                r.feetErr = static_cast<float>(bottom + 1) - f.oy;
                r.centreErr = (lo + hi + 1) * 0.5f - f.ox;
                r.runs = runs;
                r.frameW = f.w;
                r.frameH = f.h;
            }
        }
        SDL_FreeSurface(px);
    }
    SDL_FreeSurface(raw);
    return r;
}

}  // namespace mvr::costume
