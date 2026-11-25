// Mario's collision box follows his form: small / big heights from the style, crouching, a worn costume's own height,
// squeezed by low ceilings; stomps and slopes still work.
// Run: build/mvr_hitbox_tests [data dir ...]   (data dirs only for the 164-costume height sweep)
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <SDL.h>
#include <SDL_image.h>
#undef main  // SDL.h renames main to SDL_main; this test links without SDL2main
#include "engine/assets/Codec.h"
#include "engine/assets/Sprite.h"
#include "engine/platform/Vfs.h"
#include "game/player/Costume.h"
#include "game/player/Player.h"

using namespace mvr;

static int failures = 0;
#define CHECK(cond, what)                                                               \
    do {                                                                                \
        if (cond) std::printf("ok:   %s\n", what);                                      \
        else { std::printf("FAIL: %s (%s:%d)\n", what, __FILE__, __LINE__); ++failures; } \
    } while (0)

// Floor from row 20 (top y = 320); optional ceiling tile row across the whole width.
struct World {
    int ceilingRow = -1;
    int ceilingFromTx = 0;  // the ceiling row starts at this column (a one-tile corridor to walk into)
    TileCollision operator()(int tx, int ty) const {
        if (ty >= 20) return TileCollision::Solid;
        if (ty == ceilingRow && tx >= ceilingFromTx) return TileCollision::Solid;
        return TileCollision::None;
    }
};

static Player settled(const World& w, bool big, float bigH = 28, float costumeH = 0) {
    Player p;
    p.setBigHeight(bigH);
    p.setCostumeHeight(costumeH);
    p.setBig(big);
    p.spawn(100, 320);
    for (int i = 0; i < 3; ++i) p.tick({}, std::cref(w), 0.33f);
    return p;
}

// Jumps with the button held until the head hits something; returns Mario's feet y at that moment (0 if no bonk).
static float bonkY(Player p, const World& w) {
    PlayerInput in;
    in.jump = true;
    for (int t = 0; t < 120; ++t) {
        p.tick(in, std::cref(w), 0.33f);
        int tx, ty;
        if (p.takeHeadHit(tx, ty)) return p.y();
    }
    return 0;
}

int main(int argc, char** argv) {
    World open;
    // Heights by form.
    CHECK(settled(open, false).height() == 16.0f, "small Mario is 16 tall (ControllableObjectSmallHeight, confirmed)");
    CHECK(settled(open, true).height() == 28.0f, "big Mario uses the style's big height (28)");
    CHECK(settled(open, true, 32).height() == 32.0f, "big Mario in a 32 style is 32 tall");
    CHECK(settled(open, true, 29).height() == 29.0f, "big Mario in SMW is 29 tall");
    CHECK(settled(open, true, 28, 30).height() == 30.0f, "a costume 30 tall makes the box 30");
    CHECK(settled(open, false, 28, 30).height() == 16.0f, "the costume height only counts while big");

    // Crouching.
    {
        Player p = settled(open, true);
        PlayerInput d; d.down = true;
        p.tick(d, std::cref(open), 0.33f);
        CHECK(p.crouching() && p.height() == Player::kCrouchBig, "big Mario crouches to 10");
        p.tick({}, std::cref(open), 0.33f);
        CHECK(!p.crouching() && p.height() == 28.0f, "he stands up again with room");
        Player s = settled(open, false);
        s.tick(d, std::cref(open), 0.33f);
        CHECK(s.height() == Player::kCrouchSmall, "small Mario crouches to 7");
    }

    // Low ceiling: row 18 leaves exactly 16 above the floor.
    {
        World low; low.ceilingRow = 18;
        Player s = settled(low, false);
        CHECK(s.height() == 16.0f && !s.crouching(), "small Mario fits under a 16 px ceiling");
        Player b = settled(low, true);
        CHECK(b.crouching() && b.height() == Player::kCrouchBig, "growing under a low ceiling keeps him crouched");
        b.setCostumeHeight(0);
        // Ceiling removed: stands up.
        Player b2 = b;
        b2.tick({}, std::cref(open), 0.33f);
        CHECK(b2.height() == 28.0f, "and he stands once the ceiling is gone");
    }

    // A taller box bonks lower: ceiling row 16 (bottom at y = 272).
    {
        World c; c.ceilingRow = 16;
        const float small = bonkY(settled(c, false), c);
        const float big = bonkY(settled(c, true), c);
        const float tall = bonkY(settled(c, true, 28, 32), c);
        std::printf("      bonk feet y: small %.1f big %.1f tall costume %.1f\n", small, big, tall);
        CHECK(small == 272 + 16 && big == 272 + 28 && tall == 272 + 32, "head hits the ceiling at the box top for each height");
        CHECK(tall > big && big > small, "a taller character's feet stop lower under the same ceiling");
    }

    // Stomp bounce unchanged.
    {
        Player p = settled(open, true);
        p.bounce(true);
        CHECK(p.vy() < 0, "stomp bounce still launches upward");
    }

    // Slope walking: a 45 degree ramp rising to the right starting at tile x = 10 on row 19.
    {
        auto ramp = [](int tx, int ty) {
            if (ty >= 20) return TileCollision::Solid;
            if (ty == 19 && tx >= 10 && tx < 14) return TileCollision::SlopeSteepUp;
            if (ty < 19 && tx >= 14) return TileCollision::Solid;
            return TileCollision::None;
        };
        for (int bigForm = 0; bigForm < 2; ++bigForm) {
            Player p; p.setBig(bigForm); p.spawn(100, 320);
            PlayerInput in; in.right = true;
            float best = 320;
            for (int t = 0; t < 200; ++t) { p.tick(in, ramp, 0.33f); best = std::min(best, p.y()); }
            CHECK(best < 320 - 8, bigForm ? "big Mario still walks up a slope" : "small Mario still walks up a slope");
        }
    }

    // Per style: the box top is the drawn head top (needs data: a dir that holds Resources/GameThemes).
    if (argc > 1) {
        namespace fs = std::filesystem;
        auto readJson = [](const fs::path& p) {
            nlohmann::json j;
            try {
                auto bytes = codec::readFile(p.string());
                std::string text = codec::isNeoarcEncrypted(bytes) ? codec::decryptNeoarcJson(bytes) : std::string(bytes.begin(), bytes.end());
                if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF) text.erase(0, 3);
                j = nlohmann::json::parse(text);
            } catch (...) {}
            return j;
        };
        // First opaque row of the animation's first frame, scanned here independently of costume::headHeight.
        auto topRow = [](const SpriteSheet& sh, const std::string& png, const std::string& anim, float& oy) {
            const SpriteAnimation* a = sh.animation(anim);
            if (!a || a->frames.empty()) return -1;
            const SpriteFrame& f = sh.frames[a->frames[0]];
            oy = f.oy;
            SDL_Surface* raw = vfs::loadSurface(png);
            if (!raw) return -1;
            SDL_Surface* px = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_RGBA32, 0);
            SDL_FreeSurface(raw);
            int top = -1;
            for (int y = 0; y < f.h && top < 0; ++y)
                for (int x = 0; x < f.w; ++x)
                    if (static_cast<Uint8*>(px->pixels)[(f.y + y) * px->pitch + (f.x + x) * 4 + 3] > 8) { top = y; break; }
            SDL_FreeSurface(px);
            return top;
        };
        // Tallest opaque row over up to 12 frames of Idle / Walk / Jump, scanned here independently of costume::spriteTop.
        auto reach = [](const SpriteSheet& sh, const std::string& png) {
            float best = 0;
            SDL_Surface* raw = vfs::loadSurface(png);
            if (!raw) return 0.0f;
            SDL_Surface* px = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_RGBA32, 0);
            SDL_FreeSurface(raw);
            for (const char* an : {"Idle", "Walk", "Jump"}) {
                const SpriteAnimation* a = sh.animation(an);
                if (!a) continue;
                for (size_t k = 0; k < a->frames.size() && k < 12; ++k) {
                    const SpriteFrame& f = sh.frames[a->frames[k]];
                    int top = -1;
                    for (int y = 0; y < f.h && top < 0; ++y)
                        for (int x = 0; x < f.w; ++x)
                            if (static_cast<Uint8*>(px->pixels)[(f.y + y) * px->pitch + (f.x + x) * 4 + 3] > 8) { top = y; break; }
                    if (top >= 0) best = std::max(best, f.oy - top);
                }
            }
            SDL_FreeSurface(px);
            return best;
        };
        int boxes = 0, bad = 0, tunnelsBig = 0;
        for (const std::string& dir : std::vector<std::string>(argv + 1, argv + argc)) {
            const fs::path themes = fs::path(dir) / "Resources" / "GameThemes";
            if (!fs::exists(themes)) continue;
            for (const auto& e : fs::directory_iterator(themes)) {
                if (!e.is_directory()) continue;
                const std::string style = e.path().filename().string();
                const nlohmann::json ts = readJson(e.path() / "ThemeSettings.json");
                if (!ts.is_object()) continue;  // a theme folder without a readable ThemeSettings
                const std::string base = ts.value("BaseTheme", std::string());
                std::vector<fs::path> dirs{e.path() / "Sprite"};
                if (!base.empty()) dirs.push_back(themes / base / "Sprite");
                dirs.push_back(themes / "SMB" / "Sprite");
                dirs.push_back(fs::path(dir) / "Resources" / "Sprite");
                for (const char* form : {"MarioSmall", "MarioBig"}) {
                    SpriteSheet sh;
                    fs::path found;
                    for (const auto& d : dirs) {
                        if (!fs::exists(d / (std::string(form) + ".sprite"))) continue;
                        try { sh = loadSprite(d.string(), form); found = d; } catch (...) {}
                        if (sh.animation("Idle")) break;
                    }
                    float oy = 0;
                    const fs::path png = found / (sh.image + ".png");
                    const int top = sh.animation("Idle") ? topRow(sh, png.string(), "Idle", oy) : -1;
                    if (top < 0) continue;  // an old text-format sheet without animations (the game borrows them): skipped here
                    const bool big = std::string(form) == "MarioBig";
                    const float head = costume::headHeight(sh, "Idle", {found.string()});
                    const float crouchHead = costume::headHeight(sh, "Crouch", {found.string()});
                    const std::string tag = style + (big ? " big" : " small");
                    ++boxes;
                    if (head != oy - top) { ++bad; std::printf("FAIL: %s headHeight %.0f != %.0f\n", tag.c_str(), head, oy - top); continue; }
                    // Anthony's rule: big box top = 2 px below the sprite's top opaque pixel (tallest of Idle/Walk/Jump), <= 32.
                    const float top3 = reach(sh, png.string());
                    const float want = std::min(32.0f, top3 - 2.0f);
                    if (big && (costume::bigBoxHeight(sh, {found.string()}) != want)) { ++bad; std::printf("FAIL: %s box %.0f != sprite top %.0f - 2\n", tag.c_str(), costume::bigBoxHeight(sh, {found.string()}), top3); continue; }
                    // A block over his head, the floor at row 20: the box top meets the block bottom (y = 272).
                    World ceil; ceil.ceilingRow = 16;  // bottom of the block at y = 272
                    Player p; p.setSmallHeight(16); p.setBigHeight(big ? want : 28); p.setBig(big); p.setCostumeHeight(0);
                    p.spawn(100, 320);
                    for (int i = 0; i < 3; ++i) p.tick({}, std::cref(ceil), 0.33f);
                    const float feet = p.y();
                    const float bonk = bonkY(p, ceil);
                    // World y of the sprite's top pixel at the bonk frame is 2 px above the block's bottom edge (272) when not capped.
                    const float headTop = bonk - top3;
                    if (big && (feet != 320.0f || (top3 - 2.0f <= 32.0f && headTop != 270.0f))) { ++bad; std::printf("FAIL: %s sprite top at the bonk is y=%.1f (want 270), feet %.1f\n", tag.c_str(), headTop, feet); }
                    if (big) {  // big fits a two-tile gap (floor y 320, ceiling bottom y 288)
                        World gap2; gap2.ceilingRow = 17; gap2.ceilingFromTx = 10;
                        Player q; q.setSmallHeight(16); q.setBigHeight(want); q.setBig(true); q.spawn(100, 320);
                        PlayerInput r; r.right = true;
                        for (int t = 0; t < 200; ++t) q.tick(r, std::cref(gap2), 0.33f);
                        if (q.x() < 200) { ++bad; std::printf("FAIL: %s big Mario cannot enter a two-tile gap (x=%.0f)\n", tag.c_str(), q.x()); } else ++tunnelsBig;
                    }
                    // Small keeps the 16 px box in every style (Anthony's call): walks into a one-tile corridor standing.
                    if (!big) {
                        (void)crouchHead;
                        World gap; gap.ceilingRow = 18; gap.ceilingFromTx = 10;
                        Player q; q.setSmallHeight(16); q.setBig(false); q.spawn(100, 320);
                        PlayerInput r; r.right = true;
                        for (int t = 0; t < 200; ++t) q.tick(r, std::cref(gap), 0.33f);
                        if (q.x() < 200) { ++bad; std::printf("FAIL: %s small Mario cannot enter a one-tile gap (x=%.0f)\n", tag.c_str(), q.x()); }
                    }
                }
            }
        }
        std::printf("      %d style x size boxes checked, %d problems\n", boxes, bad);
        CHECK(bad == 0 && boxes > 20, "every style: big box top = sprite top - 2 (<= 32), feet on the floor, small (16 px) walks into a one-tile gap");
        CHECK(tunnelsBig > 10, "every style: big Mario walks into a two-tile gap");
    }

    // Costume sweep (needs data).
    if (argc > 1) {
        std::vector<std::string> dirs(argv + 1, argv + argc);
        int n = 0, bad = 0, lo = 99, hi = 0;
        for (int id : costume::available(dirs)) {
            costume::Sheet sh;
            if (!costume::load(dirs, id, sh)) continue;
            const float h = costume::visibleHeight(sh);
            ++n;
            if (h < 16 || h > 32) ++bad; else { lo = std::min(lo, static_cast<int>(h)); hi = std::max(hi, static_cast<int>(h)); }
        }
        std::printf("      %d costumes measured, heights %d..%d, unreadable %d\n", n, lo, hi, bad);
        CHECK(n > 100 && bad == 0, "every costume has a measured box height of 16..32");
    }
    std::printf(failures ? "%d FAILED\n" : "all hitbox tests passed\n", failures);
    return failures ? 1 : 0;
}
