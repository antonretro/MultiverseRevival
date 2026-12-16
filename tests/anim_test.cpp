// UI kit motion + token checks (D1): springs settle and keep velocity when retargeted, frame-rate independence,
// bezier curves, stagger order, sequences, Reduce motion = instant, per-id eased values, and the section 1.4 contrast
// loop over every style seed. Run: build/mvr_anim_tests (exit code 0 = all passed). No window needed.
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "engine/ui/Anim.h"
#include "engine/platform/Vfs.h"
#include "engine/ui/IconFont.h"
#include "engine/ui/Kit.h"
#include <set>
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include "engine/platform/GamePad.h"
#include "engine/platform/Screen.h"

using namespace mvr;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

// Runs a spring from 0 to 1 at a frame rate; returns seconds until resting (or -1) and the peak value.
static float settle(anim::Spring s, float fps, float* peak = nullptr) {
    anim::SpringValue v;
    v.s = s;
    v.snap(0);
    v.set(1);
    float t = 0, top = 0;
    while (t < 5) {
        const bool moving = v.step(1.0f / fps);
        t += 1.0f / fps;
        top = std::max(top, v.value);
        if (!moving) break;
    }
    if (peak) *peak = top;
    return v.resting() && std::fabs(v.value - 1) < 1e-6f ? t : -1;
}

int main() {
    anim::setReduceMotion(false);

    // --- springs settle, with the overshoot section 17.1 promises
    {
        float pk = 0;
        const float g = settle(anim::kGentle, 60, &pk);
        CHECK(g > 0 && g < 1.0f, "spring.gentle settles under 1 s");
        CHECK(pk <= 1.0005f, "spring.gentle (critically damped) does not overshoot");
        const float sn = settle(anim::kSnappy, 60, &pk);
        CHECK(sn > 0 && sn < 1.0f, "spring.snappy settles under 1 s");
        CHECK(pk > 1.02f && pk < 1.10f, "spring.snappy overshoots ~5%");
        const float b = settle(anim::kBouncy, 60, &pk);
        CHECK(b > 0 && b < 1.5f, "spring.bouncy settles");
        CHECK(pk > 1.15f && pk < 1.30f, "spring.bouncy overshoots ~20%");
        const float w = settle(anim::kWobbly, 60, &pk);
        CHECK(w > 0 && w < 2.5f, "spring.wobbly settles");
        CHECK(pk > 1.15f, "spring.wobbly overshoots");
    }
    // --- frame-rate independent: the value after 0.1 s matches at 30, 60 and 144 fps
    {
        auto at = [](float fps) {
            anim::SpringValue v;
            v.s = anim::kSnappy;
            v.snap(0);
            v.set(100);
            const int n = static_cast<int>(std::lround(0.1f * fps));
            for (int i = 0; i < n; ++i) v.step(1.0f / fps);
            return v.value;
        };
        const float a = at(30), b = at(60), c = at(120);
        CHECK(std::fabs(a - b) < 1.5f && std::fabs(b - c) < 1.5f, "snappy spring at 0.1 s: same within 1.5% at 30/60/120 fps");
    }
    // --- retargeting keeps the velocity (no jump)
    {
        anim::SpringValue v;
        v.snap(0);
        v.set(10);
        for (int i = 0; i < 4; ++i) v.step(1.0f / 60);
        const float before = v.value, vel = v.velocity;
        v.set(-10);
        CHECK(v.value == before && v.velocity == vel, "retarget keeps value and velocity");
        v.step(1.0f / 60);
        CHECK(std::fabs(v.value - before) < 1.0f, "retarget: next frame moves smoothly");
    }
    // --- bezier curves
    {
        CHECK(anim::kOut.at(0) == 0 && anim::kOut.at(1) == 1, "ease.out ends at 0 and 1");
        CHECK(anim::kOut.at(0.5f) > 0.75f, "ease.out is fast early (decelerates)");
        CHECK(anim::kIn.at(0.5f) < 0.45f, "ease.in is slow early");
        CHECK(std::fabs(anim::kInOut.at(0.5f) - 0.5f) < 0.02f, "ease.inOut passes the middle at 0.5");
        float top = 0;
        for (int i = 0; i <= 100; ++i) top = std::max(top, anim::kBack.at(i / 100.0f));
        CHECK(top > 1.05f, "ease.back overshoots");
        CHECK(std::fabs(anim::kLinear.at(0.3f) - 0.3f) < 1e-3f, "linear bezier is the identity");
        float prev = -1;
        bool mono = true;
        for (int i = 0; i <= 200; ++i) {
            const float y = anim::kOut.at(i / 200.0f);
            if (y < prev - 1e-5f) mono = false;
            prev = y;
        }
        CHECK(mono, "ease.out is monotonic");
    }
    // --- tween
    {
        anim::Tween t;
        t.from = 0; t.to = 10; t.duration = 0.2f; t.curve = anim::kOut;
        int frames = 0;
        while (t.step(1.0f / 60) && frames < 100) ++frames;
        CHECK(t.done() && std::fabs(t.value() - 10) < 1e-4f, "tween reaches its end");
        CHECK(frames >= 10 && frames <= 13, "200 ms tween lasts ~12 frames at 60 fps");
    }
    // --- stagger order and cap
    {
        bool rising = true;
        for (int i = 1; i < 9; ++i)
            if (!(anim::stagger(i) > anim::stagger(i - 1))) rising = false;
        CHECK(rising, "stagger grows in reading order");
        CHECK(anim::stagger(0) == 0, "first item has no delay");
        CHECK(std::fabs(anim::stagger(3) - 0.120f) < 1e-6f, "stagger 40 ms per item");
        CHECK(anim::stagger(20) == anim::stagger(9), "stagger caps at 9 items");
        CHECK(std::fabs(anim::stagger(2, 0.030f) - 0.060f) < 1e-6f, "rows stagger 30 ms");
        anim::setLight(true);
        CHECK(anim::stagger(9) == anim::stagger(5), "light mode (3DS): stagger caps at 5");
        anim::setLight(false);
    }
    // --- sequence: order, wait, together, cues, skip
    {
        std::vector<int> order;
        std::vector<UiSfx> cues;
        anim::setCueSink([&](UiSfx s, float, int) { cues.push_back(s); });
        anim::Tween a{0, 1, 0.1f}, b{0, 1, 0.2f};
        anim::Sequence seq;
        seq.call([&] { order.push_back(1); })
            .wait(0.05f)
            .cue(UiSfx::Pop)
            .together({[&](float dt) { return !a.step(dt); }, [&](float dt) { return !b.step(dt); }})
            .call([&] { order.push_back(2); });
        int frames = 0;
        while (seq.step(1.0f / 60) && frames < 200) ++frames;
        CHECK(order.size() == 2 && order[0] == 1 && order[1] == 2, "sequence runs steps in order");
        CHECK(cues.size() == 1 && cues[0] == UiSfx::Pop, "sequence plays its cue once");
        CHECK(frames >= 14 && frames <= 17, "wait 50 ms + together (longest 200 ms) ~ 15 frames");
        anim::Sequence s2;
        bool reached = false;
        s2.wait(10).cue(UiSfx::Fanfare).call([&] { reached = true; });
        cues.clear();
        s2.step(1.0f / 60);
        s2.skip();
        CHECK(reached && s2.done(), "skip() jumps to the end");
        CHECK(cues.empty(), "skip() does not play the skipped cues");
        anim::setCueSink(nullptr);
    }
    // --- per-id eased values
    {
        const uint32_t id = anim::id("test.row", 7);
        CHECK(anim::ease(id, 5) == 5, "first ease() snaps to the target");
        anim::ease(id, 15);
        anim::tick(1.0f / 60);
        const float mid = anim::ease(id, 15);
        CHECK(mid > 5 && mid < 15, "ease() moves toward a new target over frames");
        for (int i = 0; i < 120; ++i) { anim::tick(1.0f / 60); anim::ease(id, 15); }
        CHECK(std::fabs(anim::ease(id, 15) - 15) < 1e-3f, "ease() settles");
        const uint32_t f = anim::id("test.fade");
        anim::fade(f, 0);
        anim::fade(f, 1, 0.14f);
        for (int i = 0; i < 9; ++i) { anim::tick(1.0f / 60); anim::fade(f, 1, 0.14f); }
        CHECK(anim::fade(f, 1, 0.14f) > 0.9f, "fade() reaches ~95% in one duration (tau = d/3)");
        CHECK(anim::id("a") != anim::id("b") && anim::id("a", 1) != anim::id("a", 2), "ids differ");
        anim::tick(1.0f);  // clamped to 1/20 s
        CHECK(std::fabs(anim::lastDt() - 0.05f) < 1e-6f, "tick() clamps dt to 1/20 s");
    }
    // --- Reduce motion = instant
    {
        anim::setReduceMotion(true);
        anim::SpringValue v;
        v.snap(0);
        v.set(50);
        CHECK(v.value == 50 && v.resting(), "Reduce motion: springs snap");
        CHECK(anim::stagger(5) == 0, "Reduce motion: no stagger");
        anim::Tween t{0, 1, 0.5f};
        t.step(0.1f);
        CHECK(t.done(), "Reduce motion: tweens last at most 90 ms");
        CHECK(anim::breathe() == 0.5f, "Reduce motion: no breathing");
        const uint32_t id = anim::id("test.rm");
        anim::ease(id, 0);
        CHECK(anim::ease(id, 30) == 30, "Reduce motion: ease() is instant");
        anim::setReduceMotion(false);
    }
    // --- section 1.4 contrast loop: every style seed through the clamp
    {
        const char* styles[] = {"SMB", "SMBLL", "SMB2", "SMB3", "SMW", "YoshiIsland", "SML1", "SML2Color", "NSMB", "NSMBU",
                                "SM64", "WarioLand", "MarioArcade", "MegaSMM"};
        bool allSeeded = true, accentOk = true, textOk = true;
        for (const char* s : styles) {
            const uint32_t seed = kit::styleSeed(s);
            if (!seed) { allSeeded = false; std::printf("  no seed: %s\n", s); continue; }
            const uint32_t a = kit::clampAccent(seed), t = kit::textOn(a);
            if (kit::contrast(a, 0x151518) < 3 || kit::contrast(a, 0x0B0B0D) < 3) { accentOk = false; std::printf("  accent low: %s\n", s); }
            if (kit::contrast(a, t) < 4.5) { textOk = false; std::printf("  text low: %s\n", s); }
        }
        for (int c = 1; c < kit::kAccentCount; ++c) {
            const uint32_t a = kit::clampAccent(kit::accentRgb(c));
            if (kit::contrast(a, 0x151518) < 3) accentOk = false;
            if (kit::contrast(a, kit::textOn(a)) < 4.5) textOk = false;
        }
        for (uint32_t sky : {0x5C94FCu, 0x000000u, 0xFFFFFFu, 0x101010u, 0x88FF88u}) {
            const uint32_t a = kit::clampAccent(kit::seedFromSky(sky));
            if (kit::contrast(a, 0x151518) < 3 || kit::contrast(a, kit::textOn(a)) < 4.5) accentOk = false;
        }
        CHECK(allSeeded, "every style family has a seed accent");
        CHECK(accentOk, "accent >= 3:1 on panel and bg for every seed, override and sky");
        CHECK(textOk, "accentText >= 4.5:1 on the accent for every seed");
        const kit::Look l = kit::baseLook();
        CHECK(kit::contrast(l.text, l.panel) >= 7 && kit::contrast(l.text, l.window) >= 7 && kit::contrast(l.text, l.panelAlt) >= 7,
              "text on panel / window / panelAlt >= 7:1");
        CHECK(kit::contrast(l.textDim, l.panel) >= 4.5, "textDim on panel >= 4.5:1");
        CHECK(kit::styleSeed("smw") == 0xE8B020 && kit::styleSeed("Custom") == 0, "seed lookup ignores case; unknown = 0");
    }
    // --- the token table swaps at runtime (a future Classic theme, D15)
    {
        anim::setReduceMotion(true);
        kit::Look classic = kit::baseLook();
        classic.panel = kit::argb(0x10183A);
        classic.knob = kit::argb(0xFFD800);
        kit::setTheme(classic);
        CHECK(kit::look().panel == kit::argb(0x10183A) && kit::look().knob == kit::argb(0xFFD800), "setTheme swaps the whole token table");
        kit::setTheme(kit::baseLook());
        CHECK(kit::look().panel == kit::baseLook().panel, "setTheme back to Modern");
        anim::setReduceMotion(false);
    }
    // --- Phosphor icons (D16): one codepoint per Icon, present in the outline and fill fonts
    {
        std::set<uint32_t> seen;
        bool unique = true;
        for (int i = 1; i < static_cast<int>(kit::Icon::kCount); ++i) {
            const uint32_t cp = kit::iconCodepoint(static_cast<kit::Icon>(i));
            if (cp == 0 || !seen.insert(cp).second) unique = false;
        }
        CHECK(unique, "every kit::Icon has its own Phosphor codepoint");
        const std::string dir = vfs::baseDir() + "../data/ours/Resources/Font/";
        bool all = true, loaded = true;
        for (const char* file : {"Phosphor.ttf", "Phosphor-Fill.ttf", "Phosphor-Bold.ttf"}) {
            std::vector<uint8_t> bytes;
            auto font = vfs::read(dir + file, bytes) ? IconFont::load(std::move(bytes)) : nullptr;
            if (!font) { loaded = false; continue; }
            for (uint32_t cp : seen)
                if (!font->has(cp)) all = false;
        }
        CHECK(loaded, "Phosphor outline, fill and bold fonts ship in data/ours/Resources/Font");
        CHECK(all, "every icon is in all three weights");
    }
    // --- colour helpers
    {
        CHECK(kit::mix(0xFF000000, 0xFFFFFFFF, 0.5f) == 0xFF808080, "mix halfway");
        CHECK(kit::withAlpha(0xFF123456, 0.5f) == 0x80123456, "withAlpha halves alpha");
    }

    // --- the shared Back (design pass sheet c): drawn in the corner, clickable only while a screen draws it
    {
        SDL_Surface* surf = SDL_CreateRGBSurfaceWithFormat(0, 1280, 720, 32, SDL_PIXELFORMAT_ARGB8888);
        SDL_Renderer* r = surf ? SDL_CreateSoftwareRenderer(surf) : nullptr;
        CHECK(r != nullptr, "software renderer for the Back test");
        if (r) {
            PadPrompts::active = false;
            kit::begin(r, 1280, 720);
            const kit::FRect rc = kit::backRect();
            CHECK(std::fabs(rc.x * 3 - 32) < 0.5f && std::fabs(rc.y * 3 - 28) < 0.5f && std::fabs(rc.h * 3 - 44) < 0.5f,
                  "Back sits 32 / 28 px in from the top-left corner, 44 px tall at 720p");
            kit::backFrameReset();
            CHECK(!kit::backHit(40, 50), "no Back drawn: a click in the corner is not Back");
            kit::backButton(r, {});
            kit::end(r);
            kit::backFrameReset();  // next frame: the Back drawn last frame is live
            CHECK(kit::backHit(40, 50), "a click on the drawn Back hits it");
            CHECK(!kit::backHit(640, 360), "a click in the middle of the screen is not Back");
            kit::backFrameReset();  // a frame where the screen drew no Back
            CHECK(!kit::backHit(40, 50), "a screen without the Back gets its corner clicks back");
            // The 3DS bottom screen (320x240, 1 px per u, pixel mode): a stylus tap arrives as whole UI pixels (window.toUi
            // truncates; uiScale 1), before the on-screen keyboard or any screen sees it (AppContext::pollEvents, review).
            kit::begin(r, 320, 240);
            const kit::FRect c = kit::backRect(true);
            CHECK(kit::canvas().pixel && c.w == c.h && std::fabs(c.h - kit::kBackH) < 0.01f, "3DS bottom: the compact Back is a circle");
            kit::backButton(r, {}, true);
            kit::end(r);
            kit::backFrameReset();
            CHECK(kit::backHit(10, 10) && kit::backHit(18, 17) && kit::backHit(26, 25), "3DS bottom: stylus taps on the circle hit it");
            CHECK(!kit::backHit(31, 17) && !kit::backHit(18, 30), "3DS bottom: taps beside it do not");
            // Accented Latin in the smooth font (coordinator, 2026-12-01): "Cafe" with an e-acute is wider than "Caf".
            kit::loadFonts(r);
            kit::begin(r, 1280, 720);
            const float caf = kit::textW("Caf", 6), cafe = kit::textW("Caf\xC3\xA9", 6);
            const float ns = kit::textW("Se\xC3\xB1or \xC3\x9C" "ber \xC2\xA9 \xE2\x84\xA2", 6);
            kit::end(r);
            CHECK(cafe > caf + 0.5f, "the smooth font draws e-acute (Cafe wider than Caf)");
            CHECK(ns > kit::textW("Seor ber  ", 6) + 4, "n-tilde, U-umlaut, (c) and (tm) have width in the smooth font");
            kit::shutdown();  // the fonts' textures belong to this renderer: free them first, as the game does at exit (N-3)
            SDL_DestroyRenderer(r);
        }
        if (surf) SDL_FreeSurface(surf);
    }

    // --- area colours (design pass): the area's colour becomes the accent; a picked accent still wins
    {
        anim::setReduceMotion(true);  // no cross-fade: look() is the new look at once
        kit::setStyle("SMB", 0, kit::FollowStyle);
        kit::setArea(kit::Area::Levels);
        const kit::Argb levels = kit::look().accent;
        kit::setArea(kit::Area::Adventure);
        const kit::Argb adventure = kit::look().accent;
        const auto green = [](kit::Argb c) { return static_cast<int>((c >> 8) & 0xFF) - static_cast<int>((c >> 16) & 0xFF); };
        CHECK(kit::area() == kit::Area::Adventure, "setArea remembers the area");
        CHECK(green(levels) > 40 && green(adventure) < -40, "Levels' accent is green, Adventure's is red");
        // With motion on, entering an area shows its accent on the very first frame (Anthony, ship 67: red -> blue fade).
        anim::setReduceMotion(false);
        kit::setArea(kit::Area::Adventure);
        (void)kit::look();
        kit::setArea(kit::Area::Levels);
        CHECK(kit::look().accent == levels,
              "Entering an area: its accent from the first frame (no fade from the last area's)");
        kit::setArea(kit::Area::Options);
        kit::setArea(kit::Area::Adventure);
        CHECK(kit::look().accent == adventure, "Two area changes in one frame still land on the last area's accent at once");
        kit::setArea(kit::Area::None);
        // #151: the closing menu's fade draws in the OLD screen's colour and leaves the new screen's look as it was.
        const kit::Argb here = kit::look().accent;
        {
            const kit::AreaScope own(kit::Area::Levels);
            CHECK(kit::look().accent == levels, "AreaScope: the old screen is drawn in its own area colour");
            kit::setStyle("SMB", 0, kit::AntonCutRed);  // what a screen's own drawUi may do
        }
        CHECK(kit::area() == kit::Area::None && kit::look().accent == here, "AreaScope: the current look comes back after it");
        anim::setReduceMotion(false);
    }

    // --- no slivers (Anthony: "I can see slivers of behind it at the bottom and the right side"): a fill over the whole UI
    // canvas (the game's whole-number UI scale) and over the whole kit canvas (its float scale) reaches the window's last
    // pixel column and row, at odd window sizes, every UI size, pixel-perfect and free layouts.
    {
        const int sizes[][2] = {{1920, 1080}, {1366, 768}, {2560, 1440}, {1280, 720}, {1777, 999}};
        const int uiSizes[] = {50, 75, 100, 115, 125};  // Options > UI size (%)
        bool uiOk = true, kitOk = true, edOk = true;
        for (const auto& wh : sizes) {
            const int w = wh[0], h = wh[1];
            SDL_Surface* surf = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
            SDL_Renderer* r = surf ? SDL_CreateSoftwareRenderer(surf) : nullptr;
            if (!r) { CHECK(false, "software renderer for the sliver test"); if (surf) SDL_FreeSurface(surf); continue; }
            auto edgesBlack = [&] {
                SDL_RenderSetScale(r, 1, 1);
                SDL_RenderSetViewport(r, nullptr);
                const SDL_Point pts[] = {{w - 1, h - 1}, {w - 1, 0}, {0, h - 1}, {w - 1, h / 2}, {w / 2, h - 1}};
                for (const SDL_Point& p : pts) {
                    Uint32 px = 0;
                    const SDL_Rect one{p.x, p.y, 1, 1};
                    if (SDL_RenderReadPixels(r, &one, SDL_PIXELFORMAT_ARGB8888, &px, 4) != 0 || (px & 0xFFFFFF) != 0) return false;
                }
                return true;
            };
            for (int us : uiSizes) {
                for (bool perfect : {true, false}) {
                    ScreenLayout sl;
                    sl.uiPercent = us;
                    sl.pixelPerfect = perfect;
                    sl.update(w, h);
                    SDL_SetRenderDrawColor(r, 255, 0, 0, 255);  // "what is behind": red
                    SDL_RenderClear(r);
                    SDL_RenderSetScale(r, sl.uiScale, sl.uiScale);
                    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
                    const SDL_Rect all{0, 0, sl.uiW, sl.uiH};
                    SDL_RenderFillRect(r, &all);
                    if (!edgesBlack()) { uiOk = false; std::printf("  sliver: UI canvas %dx%d size %d %s\n", w, h, us, perfect ? "pixel" : "free"); }
                }
                kit::setUiPercent(us);
                SDL_SetRenderDrawColor(r, 255, 0, 0, 255);
                SDL_RenderClear(r);
                const kit::Canvas cv = kit::begin(r);
                kit::fill(r, {0, 0, cv.w, cv.h}, kit::argb(0x000000));
                kit::end(r);
                if (!edgesBlack()) { kitOk = false; std::printf("  sliver: kit canvas %dx%d size %d\n", w, h, us); }
            }
            // The editor's own sizes (Small / Medium / Large: 3.25 / 3.5 / 4 at 1080p): its bars reach the last column / row.
            for (int ed = 1; ed <= 3; ++ed) {
                ScreenLayout sl;
                sl.editorUi = 1;
                sl.editorPercent = ed == 1 ? 85 : ed == 2 ? 100 : 120;  // the Small / Medium / Large presets (Beta 6.5 #1)
                sl.update(w, h);
                SDL_SetRenderDrawColor(r, 255, 0, 0, 255);
                SDL_RenderClear(r);
                SDL_RenderSetScale(r, sl.uiScale, sl.uiScale);
                SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
                const SDL_Rect all{0, 0, sl.uiW, sl.uiH};
                SDL_RenderFillRect(r, &all);
                if (!edgesBlack()) { edOk = false; std::printf("  sliver: editor canvas %dx%d size %d (%.2f)\n", w, h, ed, sl.uiScale); }
                // Seams between stacked dock groups (Beta 6: a 1 px line of the level between Properties and Objects at
                // 3.25): rows 1 unit tall, then columns 1 unit wide, filled edge to edge through kit::fill and
                // edlook-style fillRectPx, leave no red pixel anywhere.
                for (int pass = 0; pass < 2; ++pass) {
                    SDL_RenderSetScale(r, 1, 1);
                    SDL_SetRenderDrawColor(r, 255, 0, 0, 255);
                    SDL_RenderClear(r);
                    kit::beginScaled(r, sl.uiScale);
                    const int n = pass == 0 ? sl.uiH : sl.uiW;
                    for (int i = 0; i < n; ++i) {
                        const kit::FRect band = pass == 0 ? kit::FRect{0, static_cast<float>(i), static_cast<float>(sl.uiW), 1}
                                                          : kit::FRect{static_cast<float>(i), 0, 1, static_cast<float>(sl.uiH)};
                        if (i % 2) {
                            kit::fill(r, band, kit::argb(0x000000));
                        } else {
                            SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
                            kit::fillRectPx(r, band);
                        }
                    }
                    kit::end(r);
                    SDL_RenderSetScale(r, 1, 1);
                    std::vector<Uint32> pix(static_cast<size_t>(w) * h);
                    if (SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, pix.data(), w * 4) != 0) { edOk = false; continue; }
                    for (size_t i = 0; i < pix.size(); ++i)
                        if ((pix[i] & 0xFFFFFF) != 0) {
                            edOk = false;
                            std::printf("  seam: editor %dx%d size %d (%.2f) %s at %d,%d\n", w, h, ed, sl.uiScale, pass == 0 ? "rows" : "columns",
                                        static_cast<int>(i % w), static_cast<int>(i / w));
                            break;
                        }
                }
            }
            SDL_DestroyRenderer(r);
            SDL_FreeSurface(surf);
        }
        kit::setUiPercent(100);
        CHECK(uiOk, "no slivers: a full UI-canvas fill covers the last pixel column and row (5 sizes x 5 UI sizes x 2 layouts)");
        CHECK(kitOk, "no slivers: a full kit-canvas fill covers the last pixel column and row (5 sizes x 5 UI sizes)");
        CHECK(edOk, "no slivers or seams: editor fills reach the last pixel column / row and neighbouring rects meet (5 sizes x Small / Medium / Large)");
    }

    std::printf(failures ? "\n%d FAILED\n" : "\nall passed\n", failures);
    return failures ? 1 : 0;
}
