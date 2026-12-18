// Mystery Mushroom costumes (game/player/Costume.h): the loader on every CostumeNNN sheet of every data folder, the
// names table, the pick rule, item 2800 / 2801+N in play (rise, pick up, costume, hit), and the editor's picker.
// Run: build/mvr_costume_tests <game data folder> [more, newest first] [--shots <out folder>]
//   --shots writes Mario in three costumes and the picker as PNGs (original art: keep them out of git).
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#ifdef _WIN32
#include <windows.h>
#endif
#include <filesystem>
#include <set>
#include <string>
#include "engine/platform/Teardown.h"
#include "engine/render/TextureCache.h"
#include "engine/ui/UiKit.h"
#include "game/editor/Editor.h"
#include "game/player/Costume.h"
#include "game/profile/Shop.h"
#include "game/states/LevelViewer.h"

namespace fs = std::filesystem;
using namespace mvr;

static int failures = 0;
#define CHECK(cond, what)                                                                    \
    do {                                                                                     \
        if (cond) std::printf("ok:   %s\n", std::string(what).c_str());                     \
        else { std::printf("FAIL: %s (%s:%d)\n", std::string(what).c_str(), __FILE__, __LINE__); ++failures; } \
    } while (0)

static SDL_Event keyEvent(SDL_Keycode k, bool down) {
    SDL_Event e{};
    e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
    e.key.keysym.sym = k;
    e.key.keysym.scancode = SDL_GetScancodeFromKey(k);
    return e;
}
static SDL_Event mouse(Uint32 type, int x, int y, Uint8 button = SDL_BUTTON_LEFT) {
    SDL_Event e{};
    e.type = type;
    if (type == SDL_MOUSEMOTION) { e.motion.x = x; e.motion.y = y; }
    else { e.button.x = x; e.button.y = y; e.button.button = button; }
    return e;
}
static void click(Editor& ed, int x, int y, Uint8 button = SDL_BUTTON_LEFT) {
    ed.handleEvent(mouse(SDL_MOUSEMOTION, x, y));
    ed.handleEvent(mouse(SDL_MOUSEBUTTONDOWN, x, y, button));
    ed.handleEvent(mouse(SDL_MOUSEBUTTONUP, x, y, button));
    ed.tick();
}
static void key(Editor& ed, SDL_Keycode k, Uint16 mod = KMOD_NONE) {
    SDL_SetModState(static_cast<SDL_Keymod>(mod));
    ed.handleEvent(keyEvent(k, true));
    SDL_SetModState(KMOD_NONE);
}

static void tableChecks() {
    const auto& t = costume::table();
    CHECK(t.size() == 164, "Costume table has 164 entries (Demo FUN_00557da0)");
    bool aligned = true;
    for (size_t i = 0; i < t.size(); ++i) aligned &= t[i].index == static_cast<int>(i) || t[i].index < 0;
    CHECK(aligned, "Entry i is costume i (or a mirrored copy, index < 0)");
    CHECK(std::string(costume::name(0)) == "Mario" && std::string(costume::name(33)) == "Pit" &&
              std::string(costume::name(163)) == "Daniel",
          "Names from the original table (0 Mario, 33 Pit, 163 Daniel)");
    CHECK(std::string(costume::name(170)) == "Costume 170", "Past the table: \"Costume NNN\"");
    CHECK(costume::isCostumeItem(2800) && costume::isCostumeItem(2990) && !costume::isCostumeItem(2799) &&
              !costume::isCostumeItem(2991),
          "Costume items are 2800..2990");
    CHECK(costume::specificCostume(2800) == -1 && costume::specificCostume(2801) == 0 && costume::specificCostume(2888) == 87,
          "2801 + N = costume N, 2800 = random");
    CHECK(costume::itemTypeFor(-1) == 2800 && costume::itemTypeFor(87) == 2888, "Costume -> item type");

    // Pick rule.
    CHECK(costume::pick(2801 + 153, [] { return 0; }) == 153, "A set costume is given even when random never picks it");
    int seq[] = {6, 153, 146, 7};  // mirrored copy, disabled, mirrored copy, then Trampoline
    int k = 0;
    CHECK(costume::pick(2800, [&] { return seq[k++]; }) == 7 && k == 4, "Random skips mirrored copies and disabled entries");
    CHECK(costume::pick(2800, [] { return 163; }) == 0, "rand() % 163: 163 wraps to Mario");
    std::set<int> seen;
    for (int r = 0; r < 163 * 4; ++r) seen.insert(costume::pick(2800, [r] { return r; }));
    bool clean = !seen.count(163);
    for (int id : seen) clean &= t[static_cast<size_t>(id)].random && t[static_cast<size_t>(id)].index == id;
    int enabled = 0;
    for (int i = 0; i < 163; ++i) enabled += t[static_cast<size_t>(i)].random && t[static_cast<size_t>(i)].index >= 0;
    CHECK(clean && static_cast<int>(seen.size()) == enabled,
          "Random gives exactly the " + std::to_string(enabled) + " enabled costumes 0..162");
    CHECK(costume::sheetFor(5, true) == 6 && costume::sheetFor(5, false) == 5 && costume::sheetFor(151, true) == 152 &&
              costume::sheetFor(7, true) == 7,
          "Asymmetric costumes (5, 145, 149, 151) use the mirrored sheet facing left");
    {  // Numbering (Anthony, 2026-12-02): 0-999 = neoarc's original numbering, Revival = 1000+; Beta 5's 164-167 migrate.
        CHECK(costume::kPaintra == 1000 && costume::kHotelMario == 1001 && costume::kYumetaro == 1002 && costume::kNoob == 1003,
              "Our costumes are 1000 Tomataro, 1001 Hotel Mario, 1002 Yumetaro, 1003 Noob");
        CHECK(costume::isOurs(1000) && !costume::isOurs(999) && !costume::isOurs(164), "0-999 are neoarc's numbering, 1000+ ours");
        CHECK(costume::migrateLegacy(164) == 1000 && costume::migrateLegacy(165) == 1003 && costume::migrateLegacy(166) == 1002 &&
                  costume::migrateLegacy(167) == 1001 && costume::migrateLegacy(87) == 87 && costume::migrateLegacy(168) == 168,
              "Beta 5 numbers 164-167 map to the new ones; others unchanged");
        CHECK(costume::migrateItemType(2801 + 166, {}) == 1002 && costume::migrateItemType(2801 + 87, {}) == -1,
              "A Beta 5 set-costume item 2801+166 becomes Yumetaro (1002)");
        CHECK(costume::migrateItemType(2801 + 164, {163, 164}) == -1,
              "...unless a data folder now ships an original costume 164 (neoarc's numbering continues)");
        CHECK(costume::itemTypeFor(1000) == 2800 && costume::itemTypeFor(87) == 2888,
              "Ours are stored as a Random shroom (the number goes in MVRCostume); originals keep 2801+N");
        CHECK(costume::isCostumeItem(costume::kOursRuntimeType + 1001) && costume::specificCostume(costume::kOursRuntimeType + 1001) == 1001,
              "In play an item of ours carries its own number");
        CHECK(costume::itemCostumeOf(nlohmann::json{{"Index", 3}, {"Type", 2800}, {"MVRCostume", 1002}}) == 1002 &&
                  costume::itemCostumeOf(nlohmann::json{{"Index", 3}, {"Type", 2800}, {"MVRCostume", 87}}) == -1,
              "MVRCostume is read only for our numbers");
        CHECK(costume::readPool(nlohmann::json{{"CostumePool", {87, 164}}}) == std::vector<int>({87, 1000}),
              "A level's CostumePool with Beta 5's 164 reads as 1000");
        CHECK(std::string(costume::name(1003)) == "Noob" && std::string(costume::name(500)) == "Costume 500",
              "Names: Noob; an unknown original number past the table is 'Costume NNN'");
        CHECK(shop::fromJson(nlohmann::json{{"Costumes", {164, 167}}}).costumes == std::set<int>({1000, 1001}),
              "Bought costumes saved as 164 / 167 load as 1000 / 1001 (saved back with the new numbers)");
        const auto ours = costume::oursAvailable();
        CHECK(std::find(ours.begin(), ours.end(), costume::kNoob) != ours.end() && std::find(ours.begin(), ours.end(), costume::kPaintra) != ours.end(),
              "Tomataro and Noob ship in data/ours (Costume1000 / Costume1003)");
    }
    {  // ours: Paintra (Anthony's own art, data/ours), costume 1000 (was 164)
        costume::Sheet pt;
        bool ok = costume::load({}, costume::kPaintra, pt) && std::string(costume::name(costume::kPaintra)) == "Tomataro";
        for (const char* an : {"Idle", "Walk", "Run", "Jump", "JumpDown", "Climb"})
            ok &= ok && pt.sheet.animation(an) && !pt.sheet.animation(an)->frames.empty();
        const float h = ok ? costume::visibleHeight(pt) : 0;
        CHECK(ok && h >= 16 && h <= 32, "Tomataro (ours, 1000) loads with Idle/Walk/Run/Jump/JumpDown/Climb and a sane hitbox height");
    }
    {  // ours: Hotel Mario (1001, was 167), Mario of the Philips CD-i game; ships in data/ours, so it is always there
        CHECK(std::string(costume::name(costume::kHotelMario)) == "Hotel Mario", "Costume 1001 is named Hotel Mario");
        const auto ours = costume::oursAvailable();
        const bool listed = std::find(ours.begin(), ours.end(), costume::kHotelMario) != ours.end();
        costume::Sheet hm;
        const bool loads = costume::load({}, costume::kHotelMario, hm);
        bool ok = listed && loads;
        if (loads) {
            for (const char* an : {"Idle", "Walk", "Run", "Skid", "Jump", "JumpDown", "Crouch", "Climb", "Swim", "Victory", "PipeIn", "PipeOut", "DieFreeze"})
                ok &= hm.sheet.animation(an) && !hm.sheet.animation(an)->frames.empty();
            ok &= hm.sheet.animation("Walk") && hm.sheet.animation("Walk")->frames.size() >= 4;
            const float h = costume::visibleHeight(hm);
            ok &= h >= 16 && h <= 32;
            bool same = !hm.sheet.frames.empty();
            for (const SpriteFrame& f : hm.sheet.frames)
                same &= f.w == hm.sheet.frames[0].w && f.h == hm.sheet.frames[0].h && f.ox * 2 == f.w;
            ok &= same;
        }
        CHECK(ok, "Hotel Mario (ours, 1001) is listed, loads idle/walk/jump and every other animation, 4+ walk slots (the game's own 4-step walk), sane hitbox, centred shared frames");
    }
    {  // ours: Yumetaro (1002, was 166), only when built from the player's own Gimmick! ROM (tools/build_gimmick_costume.py)
        CHECK(std::string(costume::name(costume::kYumetaro)) == "Yumetaro", "Costume 1002 is named Yumetaro");
        const auto ours = costume::oursAvailable();
        const bool listed = std::find(ours.begin(), ours.end(), costume::kYumetaro) != ours.end();
        costume::Sheet ym;
        const bool loads = costume::load({}, costume::kYumetaro, ym);
        if (!loads) {
            CHECK(!listed, "Yumetaro is not listed without its sheet (no Gimmick! ROM built)");
        } else {
            bool ok = listed;
            for (const char* an : {"Idle", "Walk", "Run", "Skid", "Jump", "JumpDown", "Crouch", "Climb", "Swim", "Victory"})
                ok &= ym.sheet.animation(an) && !ym.sheet.animation(an)->frames.empty();
            ok &= ym.sheet.animation("Walk") && ym.sheet.animation("Walk")->frames.size() >= 6;
            const float h = costume::visibleHeight(ym);
            CHECK(ok && h >= 16 && h <= 32, "Yumetaro (ours, 1002) is listed and loads every animation, 6+ walk slots, sane hitbox");
            // One shared box and anchor (feet) for every frame, so frames never jump against each other or get cut off.
            bool same = !ym.sheet.frames.empty();
            for (const SpriteFrame& f : ym.sheet.frames)
                same &= f.w == ym.sheet.frames[0].w && f.h == ym.sheet.frames[0].h && f.ox == ym.sheet.frames[0].ox &&
                        f.oy == ym.sheet.frames[0].oy && f.ox * 2 == f.w;
            CHECK(same, "Yumetaro's frames share one box, the feet anchor is the same in every frame and centred (flips in place)");
        }
    }
    CHECK(costume::animationFor("LookUp") == "LookUp", "GH-54: a costume's own LookUp pose is preserved");
    CHECK(costume::animationFor("Walk") == "Walk" && costume::animationFor("Run") == "Run" && costume::animationFor("RunMax") == "Run" &&
              costume::animationFor("DieFreeze") == "Idle",
          "Mario's animation names map onto the costume sheet's");
}

static void loaderChecks(const std::vector<std::string>& dirs) {
    static const char* const names[] = {"Idle", "Walk", "Run", "Skid", "Jump", "JumpDown", "Crouch", "Swim", "SwimIdle",
                                        "Climb", "ClimbIdle", "Victory", "Head"};
    int total = 0;
    for (const auto& d : dirs) {
        const std::vector<std::string> one{d};
        const auto ids = costume::available(one);
        if (ids.empty()) continue;
        std::vector<std::string> order{d};  // this folder's sheets; the others only lend a named layout
        for (const auto& o : dirs) if (o != d) order.push_back(o);
        int ok = 0, own = 0;
        std::string bad;
        for (int id : ids) {
            costume::Sheet s;
            bool good = costume::load(order, id, s) && !s.sheet.frames.empty() && s.dataDir == d;
            if (good) {
                for (const char* n : names) good &= s.sheet.animation(n) && !s.sheet.animation(n)->frames.empty();
                SDL_Surface* png = IMG_Load((s.sheet.image + ".png").c_str());
                good &= png != nullptr;
                if (png) {
                    for (const auto& f : s.sheet.frames) good &= f.x >= 0 && f.y >= 0 && f.x + f.w <= png->w && f.y + f.h <= png->h;
                    for (const auto& [n, a] : s.sheet.animations)
                        for (int fi : a.frames) good &= fi >= 0 && fi < static_cast<int>(s.sheet.frames.size());
                    SDL_FreeSurface(png);
                }
            }
            ok += good;
            own += good && s.ownLayout;
            if (!good) bad += " " + std::to_string(id);
        }
        total += static_cast<int>(ids.size());
        CHECK(ok == static_cast<int>(ids.size()),
              fs::path(d).filename().string() + ": " + std::to_string(ok) + "/" + std::to_string(ids.size()) +
                  " sheets load, frames on the PNG, all 13 animations (" + std::to_string(own) + " with their own .sprite)" + bad);
    }
    const auto all = costume::available(dirs);
    CHECK(all.size() >= 160, "Costume sheets in the data folders: " + std::to_string(all.size()) + " numbers (" +
                                 std::to_string(total) + " files)");
    costume::Sheet s;
    CHECK(costume::load(dirs, 145, s) && s.dataDir == dirs.front(), "Newest data folder first");
}

// Plays a block with `itemType` above Mario: jump, walk right after the item. Returns the costume after `ticks`.
struct PlayResult { int costume = -1, costumeAt = -1, scoreGain = 0; bool died = false; int costumeAfter = -1; };
static PlayResult play(LevelViewer& v, int itemType, bool goomba, int ticks) {
    const int ground = v.level().heightTiles - 3;
    v.editTile(5, ground - 3, 2);  // "?" block
    v.setItemAt(5, ground - 3, itemType);
    if (goomba) v.addObject("Enemy", 3001, 26 * 16 + 8, (ground - 1) * 16);
    v.startPlaytest(5 * 16 + 8, static_cast<float>(ground * 16));
    PlayResult res;
    for (int t = 0; t < ticks; ++t) {
        if (t == 5) v.handleEvent(keyEvent(SDLK_z, true));
        if (t == 30) v.handleEvent(keyEvent(SDLK_z, false));
        if (t == 90) v.handleEvent(keyEvent(SDLK_RIGHT, true));
        v.tick();
        if (v.takeEvent() != LevelViewer::Event::None) res.died = true;
        if (v.costume() >= 0 && res.costumeAt < 0) { res.costumeAt = t; res.costume = v.costume(); }
    }
    v.handleEvent(keyEvent(SDLK_RIGHT, false));
    res.costumeAfter = v.costume();
    v.stopPlaytest();
    return res;
}

static void savePng(SDL_Renderer* r, SDL_Texture* target, const fs::path& file) {
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, 416, 240, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
    IMG_SavePNG(s, file.string().c_str());
    SDL_FreeSurface(s);
    std::printf("shot: %s\n", file.string().c_str());
}

#ifdef _WIN32
// Crash report (an intermittent access violation at exit was hunted with this): the fault address and the stack's return
// addresses relative to the exe, for addr2line.
static LONG WINAPI crashReport(EXCEPTION_POINTERS* ep) {
    const char* base = reinterpret_cast<const char*>(GetModuleHandleA(nullptr));
    std::printf("CRASH code %08lx at +0x%llx accessing %p\n", ep->ExceptionRecord->ExceptionCode,
                static_cast<unsigned long long>(reinterpret_cast<const char*>(ep->ExceptionRecord->ExceptionAddress) - base),
                ep->ExceptionRecord->NumberParameters > 1 ? reinterpret_cast<void*>(ep->ExceptionRecord->ExceptionInformation[1]) : nullptr);
    void* st[32];
    const USHORT n = CaptureStackBackTrace(0, 32, st, nullptr);
    for (USHORT i = 0; i < n; ++i) std::printf("  frame %u +0x%llx\n", i, static_cast<unsigned long long>(reinterpret_cast<const char*>(st[i]) - base));
    return EXCEPTION_EXECUTE_HANDLER;
}
#endif

int main(int argc, char** argv) {
#ifdef _WIN32
    SetUnhandledExceptionFilter(crashReport);
#endif
    std::setvbuf(stdout, nullptr, _IONBF, 0);  // a crash must not lose the output (an intermittent access violation was hunted this way)
    std::vector<std::string> dirs;
    std::string shots;
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--shots" && i + 1 < argc) shots = argv[++i];
        else dirs.push_back(argv[i]);
    }
    if (dirs.empty()) { std::printf("usage: mvr_costume_tests <data folder>... [--shots <out folder>]\n"); return 2; }
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("costume test", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 416, 240);

    tableChecks();
    loaderChecks(dirs);
    {
        // The hitbox depends on the costume (Anthony, final): every costume has a standing box of 16..32 and a duck box of
        // 6..16 (or none, then the Demo's 14); Yumetaro (Costume1002) is the first test case.
        int n = 0, bad = 0, tall = 0, small = 0;
        for (int id : costume::available(dirs)) {
            costume::Sheet sh;
            if (!costume::load(dirs, id, sh)) continue;
            const costume::Box b = costume::boxFor(sh);
            ++n;
            if (b.stand < 16 || b.stand > 32 || b.crouch > 16 || (b.crouch > 0 && b.crouch >= b.stand) || b.width < 8 || b.width > costume::kMaxBoxWidth) {
                ++bad;
                std::printf("      costume %d box %.0f / %.0f wide %.0f out of range\n", id, b.stand, b.crouch, b.width);
            }
            if (b.stand >= 28) ++tall; else ++small;
            if (id == costume::kYumetaro) std::printf("      Yumetaro (1002): stand %.0f, crouch %.0f, width %.0f\n", b.stand, b.crouch, b.width);
        }
        std::printf("      %d costume boxes: %d standing >= 28, %d shorter, %d out of range\n", n, tall, small, bad);
        CHECK(n > 100 && bad == 0, "every costume has a measured box: stand 16..32, crouch <= 16, width 8..14");
        // Alignment sweep (Anthony): in every costume's Idle frame the feet sit on the ground line (within 1 px), the body is
        // centred on the anchor (within 2 px) and exactly one character is drawn (one group of opaque columns).
        int feetBad = 0, centreBad = 0, multi = 0, unreadable = 0;
        for (int id : costume::available(dirs)) {
            costume::Sheet sh;
            if (!costume::load(dirs, id, sh)) continue;
            costume::IdleCheck c = costume::checkIdle(sh);
            if (c.ok) { const costume::DrawOffset o = costume::drawOffsetFor(sh); c.feetErr += o.dy; c.centreErr += o.dx; }  // after its draw offset
            if (!c.ok) { ++unreadable; std::printf("      costume %d Idle unreadable%s", id, "\n"); continue; }
            // Beta 6.5 #35: a shared-layout costume stands exactly on the line (it hovered 1 px, inside the old 1 px slack).
            if (!sh.ownLayout && costume::drawOffset(id).dy == 0 && std::fabs(c.feetErr) > 0.0f) {
                ++feetBad;
                std::printf("      costume %d (shared layout) feet %+.0f rows from the ground line%s", id, c.feetErr, "\n");
            } else if (std::fabs(c.feetErr) > 1.0f) { ++feetBad; std::printf("      costume %d feet %+.0f rows from the ground line (frame %dx%d)%s", id, c.feetErr, c.frameW, c.frameH, "\n"); }
            if (std::fabs(c.centreErr) > 2.0f) { ++centreBad; std::printf("      costume %d body %+.1f columns off centre%s", id, c.centreErr, "\n"); }
            if (c.runs != 1) { ++multi; std::printf("      costume %d Idle draws %d separate bodies (frame %dx%d)%s", id, c.runs, c.frameW, c.frameH, "\n"); }
        }
        std::printf("      alignment: %d feet off, %d off centre, %d not one character, %d unreadable%s", feetBad, centreBad, multi, unreadable, "\n");
        CHECK(multi == 0 && unreadable == 0, "every costume's Idle frame draws exactly one character");
        CHECK(feetBad == 0 && centreBad == 0, "every costume stands on the ground line, centred on the box");
    }
    {
        const std::string spriteDir = (fs::path(dirs.front()) / "Resources" / "Sprite").string();
        TextureCache tex(r);
        tex.setSearchPaths({spriteDir});
        UiSkin skin = UiSkin::load(tex, spriteDir);
        LevelViewer viewer(r, dirs);
        {
            // R3 (ours): Options > Character picks the sheets (Luigi, Toad, Peach have their own in the demo data).
            viewer.setCharacter("Luigi");
            CHECK(viewer.character() == "Luigi" && viewer.smallPlayerSheet().image == "LuigiSmall",
                  "Luigi plays with LuigiSmall");
            // Peach is a roster option only where the STYLE has her own sheet: the shared Demo 2.1 one does not count.
            viewer.setCharacter("Peach");
            CHECK(viewer.characterAvailable("Peach") == (viewer.character() == "Peach"),
                  "Peach plays only when the style has a real Peach sheet, else Mario");
            // Beta 7 hides Yellow Toad if this style has no yellow sheet. Demo 2.1 and
            // v5.22 ship the blue sheet only. An old saved yellow pick must still play.
            CHECK(viewer.characterAvailable("Toad"), "Blue Toad is available in the test data");
            const bool yellow = viewer.characterAvailable("YellowToad");
            viewer.setCharacter("YellowToad");
            CHECK(viewer.character() == (yellow ? "YellowToad" : "Toad"), "Yellow Toad plays when available, else Blue Toad");
            CHECK(yellow || viewer.smallPlayerSheet().image == "ToadSmall", "Missing yellow art uses the blue sheet");
            CHECK(viewer.playerBoxHeight() > 0, "A saved Yellow Toad pick has a valid hitbox");
            viewer.setCharacter("Toad");
            CHECK(viewer.character() == "Toad" && viewer.smallPlayerSheet().image == "ToadSmall",
                  "Toad plays with ToadSmall (v5.22 data has it)");
            // Toad's big box is 24 px (Toad::vfunction232 @005c1610) and stays 24 after a power-up; Mario's is the style's.
            viewer.giveBig();
            CHECK(viewer.playerBoxHeight() == 24.0f, "big Toad's box is 24 px");
            viewer.giveForm(powerup::Form::Fire);
            CHECK(viewer.playerBoxHeight() == 24.0f, "Toad's box stays 24 px after a power-up");
            viewer.setCharacter("Mario");
            viewer.giveBig();
            CHECK(viewer.playerBoxHeight() != 24.0f, "big Mario's box is not Toad's 24");
            CHECK(viewer.character() == "Mario" && viewer.smallPlayerSheet().image == "MarioSmall", "Mario is back");
        }
        {  // ship 62 (Anthony): NSMBU ships only ToadSmall; big Toad must keep the style's own art, never the shared 8-bit ToadBig
            const std::string before = viewer.styleName();
            viewer.levelData()["GameTheme"] = "NSMBU";
            viewer.applySettings();
            viewer.setCharacter("Toad");
            if (viewer.styleName() == "NSMBU" && viewer.character() == "Toad") {
                CHECK(viewer.bigPlayerSheet().image == "ToadSmall", "NSMBU big Toad wears the style's own Toad (no shared SMB1 ToadBig)");
                viewer.setCharacter("YellowToad");
                CHECK(viewer.bigPlayerSheet().image.rfind("YellowToad", 0) == 0 || viewer.bigPlayerSheet().image == "ToadSmall",
                      "NSMBU big Yellow Toad: its own yellow sheet (or the style's blue one), never the shared one");
            }
            viewer.setCharacter("Mario");
            viewer.levelData()["GameTheme"] = before;
            viewer.applySettings();
        }
        const fs::path saveDir = fs::temp_directory_path() / "mvr_costume_test";
        Editor ed(r, viewer, skin, saveDir.string());
        ed.setClassicLayout(true);  // the canvas starts at x = 0 (the modern layout puts the dock on the left)
        ed.open();
        key(ed, SDLK_n, KMOD_LCTRL);  // a new 16-page level: ground, start point, nothing else

        // --- play
        PlayResult a = play(viewer, 2800, false, 700);
        CHECK(a.costume >= 0 && costume::table()[static_cast<size_t>(a.costume)].random,
              "Mystery shroom (2800) rises from the block; touching it gives a random costume (" +
                  std::string(a.costume >= 0 ? costume::name(a.costume) : "none") + ")");
        PlayResult b = play(viewer, 2801 + 87, false, 700);
        CHECK(b.costume == 87, "A set-costume item (2801+87) gives costume 87 (" + std::string(costume::name(87)) + ")");
        PlayResult c = play(viewer, 2801 + 13, true, 1100);
        CHECK(c.costume == 13 && c.costumeAfter == -1 && !c.died,
              "A hit in costume: back to small Mario, not dead (costume at tick " + std::to_string(c.costumeAt) + ")");

        // --- editor: the picker on a block holding a Mystery shroom
        const int ground = viewer.level().heightTiles - 3, tx = 5, ty = ground - 3;
        viewer.setItemAt(tx, ty, 2800);
        ed.tick();  // the editor puts its own camera back on the viewer
        const int sx = tx * 16 + 8 - static_cast<int>(std::floor(viewer.cameraX()));
        const int sy = ty * 16 + 8 - static_cast<int>(std::floor(viewer.cameraY()));
        ed.handleEvent(mouse(SDL_MOUSEMOTION, sx, sy));
        key(ed, SDLK_c);
        CHECK(!ed.editing(), "C on a Mystery shroom block opens the costume picker");
        for (int i = 0; i < 12; ++i) { ed.renderWorld(1.0); ed.renderUi(); ed.tick(); }  // thumbnails, a few per frame
        if (!shots.empty()) {
            fs::create_directories(shots);
            SDL_SetRenderTarget(r, target);
            ed.renderWorld(1.0);
            ed.renderUi();
            savePng(r, target, fs::path(shots) / "costume_picker.png");
            SDL_SetRenderTarget(r, nullptr);
        }
        key(ed, SDLK_RIGHT);
        key(ed, SDLK_RIGHT);
        key(ed, SDLK_RIGHT);
        key(ed, SDLK_RETURN);
        CHECK(ed.editing() && viewer.itemAt(tx, ty) == 2801 + 2, "Picking the 4th cell (Luigi) stores item 2803 in the block");
        // Pick (middle click) arms the set costume; drawing places it in another block.
        click(ed, sx, sy, SDL_BUTTON_MIDDLE);
        viewer.editTile(tx + 2, ty, 2);
        click(ed, sx + 32, sy);
        CHECK(viewer.itemAt(tx + 2, ty) == 2803, "The picked set costume draws into another block");
        ed.handleEvent(mouse(SDL_MOUSEMOTION, sx, sy));
        key(ed, SDLK_c);
        key(ed, SDLK_HOME);
        key(ed, SDLK_RETURN);
        CHECK(viewer.itemAt(tx, ty) == 2800, "\"Random\" (first cell) stores 2800 again");
        {  // the last of ours (Noob, 1003, ships in data/ours) is the picker's last cell: stored as 2800 + "MVRCostume" (1000+ numbering)
            const auto ours = costume::oursAvailable();
            if (!ours.empty()) {
                shop::State bought = shop::state();
                for (int id : ours) bought.costumes.insert(id);  // ours must be bought before they can be placed
                shop::setState(bought);
                ed.handleEvent(mouse(SDL_MOUSEMOTION, sx, sy));
                key(ed, SDLK_c);
                key(ed, SDLK_END);
                for (int i = 0; i < 40; ++i) { ed.renderWorld(1.0); ed.renderUi(); ed.tick(); }
                if (!shots.empty()) {
                    SDL_SetRenderTarget(r, target);
                    ed.renderWorld(1.0);
                    ed.renderUi();
                    savePng(r, target, fs::path(shots) / "costume_picker_yumetaro.png");
                    SDL_SetRenderTarget(r, nullptr);
                }
                key(ed, SDLK_RETURN);
                CHECK(viewer.itemAt(tx, ty) == costume::kMysteryType && viewer.itemCostumeAt(tx, ty) == ours.back(),
                      "Our last costume is in the picker (last cell) and stores a Random shroom with MVRCostume = its number");
                // A Beta 5 level: a set-costume item 2801+166 (Yumetaro's old number) and a pool with 164 are renumbered on load.
                nlohmann::json& raw = const_cast<nlohmann::json&>(viewer.level().raw);
                viewer.setItemAt(tx, ty, costume::kFirstSpecific + 166);
                raw["CostumePool"] = {87, 164};
                const bool neoarcHas166 = [&] { const auto a = costume::available(viewer.dataDirs()); return std::find(a.begin(), a.end(), 166) != a.end(); }();
                CHECK(viewer.testMigrateOurCostumes() >= 1 && raw["CostumePool"] == nlohmann::json({87, 1000}),
                      "Level migration: CostumePool 164 -> 1000");
                CHECK(neoarcHas166 || (viewer.itemAt(tx, ty) == costume::kMysteryType && viewer.itemCostumeAt(tx, ty) == costume::kYumetaro),
                      "Level migration: item 2967 (Beta 5 Yumetaro) -> 2800 + MVRCostume 1002, kept for the next save");
                CHECK(viewer.testMigrateOurCostumes() == 0, "Migration runs once: the new numbers stay");
            }
        }

        // --- shots: Mario in three costumes
        if (!shots.empty()) {
            const int ids[] = {13, 87, 5};
            for (int id : ids) {
                viewer.startPlaytest(12 * 16 + 8, static_cast<float>(ground * 16));
                for (int t = 0; t < 10; ++t) viewer.tick();
                viewer.wearCostume(id);
                if (id == 5) viewer.handleEvent(keyEvent(SDLK_LEFT, true));  // the mirrored sheet
                for (int t = 0; t < 20; ++t) viewer.tick();
                viewer.handleEvent(keyEvent(SDLK_LEFT, false));
                SDL_SetRenderTarget(r, target);
                viewer.render(1.0);
                char name[48];
                std::snprintf(name, sizeof name, "costume_mario_%03d.png", id);
                savePng(r, target, fs::path(shots) / name);
                SDL_SetRenderTarget(r, nullptr);
                viewer.stopPlaytest();
            }
            {   // Hotel Mario (ours, 1001): standing, walking, jumping
                struct Pose { const char* name; SDL_Keycode hold; int ticks; };
                const Pose poses[] = {{"stand", 0, 20}, {"walk_a", SDLK_RIGHT, 14}, {"walk_b", SDLK_RIGHT, 22},
                                      {"jump", SDLK_z, 8}, {"left", SDLK_LEFT, 18}};
                for (const Pose& ps : poses) {
                    viewer.startPlaytest(12 * 16 + 8, static_cast<float>(ground * 16));
                    for (int t = 0; t < 10; ++t) viewer.tick();
                    viewer.wearCostume(costume::kHotelMario);
                    for (int t = 0; t < 10; ++t) viewer.tick();
                    if (ps.hold) viewer.handleEvent(keyEvent(ps.hold, true));
                    for (int t = 0; t < ps.ticks; ++t) viewer.tick();
                    SDL_SetRenderTarget(r, target);
                    viewer.render(1.0);
                    savePng(r, target, fs::path(shots) / (std::string("costume_hotelmario_") + ps.name + ".png"));
                    SDL_SetRenderTarget(r, nullptr);
                    if (ps.hold) viewer.handleEvent(keyEvent(ps.hold, false));
                    viewer.stopPlaytest();
                }
            }
            // Yumetaro (ours, 1002), when its sheet was built from the player's Gimmick! ROM: standing, walking, jumping.
            const auto ours = costume::oursAvailable();
            if (std::find(ours.begin(), ours.end(), costume::kYumetaro) != ours.end()) {
                struct Pose { const char* name; SDL_Keycode hold; int ticks; };
                const Pose poses[] = {{"stand", 0, 20}, {"walk_a", SDLK_RIGHT, 14}, {"walk_b", SDLK_RIGHT, 22},
                                      {"jump", SDLK_z, 8}, {"left", SDLK_LEFT, 18}};
                for (const Pose& ps : poses) {
                    viewer.startPlaytest(12 * 16 + 8, static_cast<float>(ground * 16));
                    for (int t = 0; t < 10; ++t) viewer.tick();
                    viewer.wearCostume(costume::kYumetaro);
                    for (int t = 0; t < 10; ++t) viewer.tick();
                    if (ps.hold) viewer.handleEvent(keyEvent(ps.hold, true));
                    for (int t = 0; t < ps.ticks; ++t) viewer.tick();
                    SDL_SetRenderTarget(r, target);
                    viewer.render(1.0);
                    savePng(r, target, fs::path(shots) / (std::string("costume_yumetaro_") + ps.name + ".png"));
                    SDL_SetRenderTarget(r, nullptr);
                    if (ps.hold) viewer.handleEvent(keyEvent(ps.hold, false));
                    viewer.stopPlaytest();
                }
            }
        }
    }
    std::printf("\n%s (%d failure%s)\n", failures ? "FAILED" : "ALL PASSED", failures, failures == 1 ? "" : "s");
    std::printf("teardown: start\n");
    shutdownBeforeRenderer();  // the kit's font textures + audio / decode threads go before the renderer (else: a flaky crash after SDL_Quit)
    SDL_DestroyTexture(target);
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    std::printf("teardown: before SDL_Quit\n");
    SDL_Quit();
    std::printf("teardown: after SDL_Quit\n");
    return failures ? 1 : 0;
}
