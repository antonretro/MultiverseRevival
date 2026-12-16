// Screen flags (game/screens/ScreenFlags.h, D1b): every flag must say exactly what the old hand-kept screen lists of
// app/main.cpp said, for every screen and every NavState. The OLD expressions are copied here word for word (only
// `viewer.playing()` / `editor->...()` read the NavState). No window needed.
// Run: build/mvr_screen_tests   (exit code 0 = all passed)
#include <cstdio>
#include "game/screens/ScreenFlags.h"

using namespace mvr;
using Screen = ScreenId;

static int failures = 0;

namespace {
struct FakeViewer { bool p; bool playing() const { return p; } };
struct FakeEditor { bool t, k; bool playtesting() const { return t; } bool picking() const { return k; } };

struct Old {
    bool overTitle, attractFade, kitAccent, inOptions, pausesMusic, allowsWorkshop, allowsDevOverlays, touchOverlay,
        savesStats, makesThumbs, startCancels, playBottom;
};

Old oldLists(Screen screen, Screen optionsReturn, Screen changelogReturn, const FakeViewer& viewer, const FakeEditor* editor) {
    Old o{};
    // tick: overTitle
    o.overTitle = screen == Screen::Title || screen == Screen::StageSelect || screen == Screen::Levels ||
                                   screen == Screen::Credits || screen == Screen::Update || screen == Screen::StagePack || screen == Screen::Challenge ||
                                   screen == Screen::Planet || (screen == Screen::Summary && !viewer.playing()) ||
                                   ((screen == Screen::Options || screen == Screen::Controls || screen == Screen::Profile || screen == Screen::Avatar) && optionsReturn == Screen::Title) ||
                                   screen == Screen::Adventure || screen == Screen::Worlds || screen == Screen::Ask ||
                                   screen == Screen::PickIcon || screen == Screen::Name || screen == Screen::Music || screen == Screen::Social || screen == Screen::Mail || screen == Screen::Help || screen == Screen::Gallery || screen == Screen::Shop || screen == Screen::MyLevels || screen == Screen::ThemePacks ||  // the demo keeps playing behind them (Beta 7: Theme Packs, title top bar > Packs)
                                   (screen == Screen::Changelog && (changelogReturn == Screen::Title || optionsReturn == Screen::Title));
    // render: the attract fade
    o.attractFade = screen == Screen::Title || screen == Screen::StageSelect || screen == Screen::Levels ||
                screen == Screen::Credits || screen == Screen::Options || screen == Screen::Controls || screen == Screen::Profile || screen == Screen::Avatar ||
                screen == Screen::StagePack || screen == Screen::Challenge || screen == Screen::Planet || screen == Screen::Adventure ||
                screen == Screen::Worlds || screen == Screen::Changelog || screen == Screen::Ask || screen == Screen::Music || screen == Screen::Social || screen == Screen::Mail || screen == Screen::Help || screen == Screen::Gallery || screen == Screen::Shop || screen == Screen::MyLevels || screen == Screen::ThemePacks;
    // render: kit::setStyle before the draw switch
    o.kitAccent = screen == Screen::StageSelect || screen == Screen::Credits || screen == Screen::Controls || screen == Screen::Pause || screen == Screen::Confirm || screen == Screen::Result || screen == Screen::Ask ||
                screen == Screen::Server || screen == Screen::Update || screen == Screen::Changelog || screen == Screen::Music || screen == Screen::Social || screen == Screen::Mail || screen == Screen::Help || screen == Screen::Gallery || screen == Screen::Shop || screen == Screen::MyLevels || screen == Screen::ThemePacks;
    // tick: menu music
    const bool inOptions = screen == Screen::Options || screen == Screen::Controls || screen == Screen::Profile || screen == Screen::Avatar ||
                                   (screen == Screen::Changelog && changelogReturn == Screen::Options);
    o.inOptions = inOptions;
    o.pausesMusic = screen == Screen::Pause || screen == Screen::Confirm || (inOptions && optionsReturn == Screen::Pause);
    // pollEvents: F6
    o.allowsWorkshop = screen==Screen::Title||screen==Screen::Levels||screen==Screen::Play||screen==Screen::Pause||(screen==Screen::Editor&&!editor->playtesting());
    // pollEvents: F7 / F8
    o.allowsDevOverlays = screen != Screen::Play && screen != Screen::Editor;
    // pollEvents: touch fingers; render: the touch overlay
    o.touchOverlay = screen == Screen::Play || (screen == Screen::Editor && editor->playtesting());  // play screens only (platform-b5)
    // render: stats saved between stages
    o.savesStats = screen != Screen::Play;
    // render: level pictures (and thumbs->busy())
    o.makesThumbs = (screen == Screen::Levels || screen == Screen::MyLevels || (screen == Screen::Editor && editor->picking()));
    // onPad / onTouch: Start
    o.startCancels = screen == Screen::Pause;
    // render (3DS): inPlay
    o.playBottom = screen == Screen::Play || screen == Screen::Pause || screen == Screen::Confirm;
    return o;
}
}  // namespace

int main() {
    long checked = 0;
    for (int s = 0; s < kScreenCount; ++s)
        for (int o = 0; o < kScreenCount; ++o)
            for (int c = 0; c < kScreenCount; ++c)
                for (int bits = 0; bits < 8; ++bits) {
                    const Screen screen = static_cast<Screen>(s);
                    NavState nav;
                    nav.optionsReturn = static_cast<Screen>(o);
                    nav.changelogReturn = static_cast<Screen>(c);
                    nav.viewerPlaying = bits & 1;
                    nav.editorPlaytesting = bits & 2;
                    nav.editorPicking = bits & 4;
                    const FakeViewer viewer{nav.viewerPlaying};
                    const FakeEditor editor{nav.editorPlaytesting, nav.editorPicking};
                    const Old want = oldLists(screen, nav.optionsReturn, nav.changelogReturn, viewer, &editor);
                    const ScreenFlags got = flagsFor(screen, nav);
                    const bool pairs[][2] = {
                        {want.overTitle, got.overTitle}, {want.attractFade, got.attractFade}, {want.kitAccent, got.kitAccent},
                        {want.inOptions, got.inOptions}, {want.pausesMusic, got.pausesMusic},
                        {want.allowsWorkshop, got.allowsWorkshop}, {want.allowsDevOverlays, got.allowsDevOverlays},
                        {want.touchOverlay, got.touchOverlay}, {want.savesStats, got.savesStats},
                        {want.makesThumbs, got.makesThumbs}, {want.startCancels, got.startCancels},
                        {want.playBottom, got.playBottom}};
                    static const char* names[] = {"overTitle", "attractFade", "kitAccent", "inOptions", "pausesMusic",
                                                  "allowsWorkshop", "allowsDevOverlays", "touchOverlay", "savesStats",
                                                  "makesThumbs", "startCancels", "playBottom"};
                    for (int k = 0; k < 12; ++k) {
                        ++checked;
                        if (pairs[k][0] != pairs[k][1] && failures++ < 20)
                            std::printf("FAIL: %s screen %d optionsReturn %d changelogReturn %d bits %d: old %d new %d\n", names[k], s,
                                        o, c, bits, pairs[k][0], pairs[k][1]);
                    }
                }
    // Pause > Options > "Restart now" (review, Beta 6): the question over a paused stage must not run the title demo on it.
    // overTitle is what makes AppContext::tick call openAttract (which replaces a stale stage) and tickAttract (demo input
    // on the viewer), so false here = the paused stage is neither ticked nor changed; its music stays held.
    for (int o = 0; o < kScreenCount; ++o) {
        NavState nav;
        nav.optionsReturn = static_cast<Screen>(o);
        nav.viewerPlaying = true;
        nav.askOverPause = true;
        const ScreenFlags f = flagsFor(Screen::Ask, nav);
        ++checked;
        if (f.overTitle || f.attractFade || !f.pausesMusic) {
            ++failures;
            std::printf("FAIL: Ask over a paused stage: overTitle %d attractFade %d pausesMusic %d (want 0 0 1)\n", f.overTitle,
                        f.attractFade, f.pausesMusic);
        }
        nav.askOverPause = false;  // over the title it is as before: the demo plays on behind
        const ScreenFlags t = flagsFor(Screen::Ask, nav);
        ++checked;
        if (!t.overTitle || t.pausesMusic) {
            ++failures;
            std::printf("FAIL: Ask over the title: overTitle %d pausesMusic %d (want 1 0)\n", t.overTitle, t.pausesMusic);
        }
    }
    // Beta 7 review (blocker): Theme Packs opened from the editor's "Get more styles..." must not run the title demo on the
    // viewer, which holds the edit level (tickAttract would pan it, openAttract would replace it and lose unsaved edits).
    {
        NavState nav;
        nav.packsOverEditor = true;
        const ScreenFlags f = flagsFor(Screen::ThemePacks, nav);
        ++checked;
        if (f.overTitle || f.attractFade) {
            ++failures;
            std::printf("FAIL: Theme Packs over the editor: overTitle %d attractFade %d (want 0 0)\n", f.overTitle, f.attractFade);
        }
        NavState hub;  // the missing-pack question over the Levels hub: the opened level gets no title demo either
        hub.askOverHub = true;
        const ScreenFlags q = flagsFor(Screen::Ask, hub);
        ++checked;
        if (q.overTitle || q.attractFade) {
            ++failures;
            std::printf("FAIL: missing-pack question over the hub: overTitle %d attractFade %d (want 0 0)\n", q.overTitle, q.attractFade);
        }
        nav.packsOverEditor = false;  // from the title it is as before
        ++checked;
        if (!flagsFor(Screen::ThemePacks, nav).overTitle) {
            ++failures;
            std::printf("FAIL: Theme Packs from the title: overTitle 0 (want 1)\n");
        }
    }
    // b6-polish3: the yes / no questions are the top layer (AppFrame draws a closing menu's fade under them), from the title
    // and over a paused stage alike; no other screen is.
    for (int s = 0; s < kScreenCount; ++s)
        for (int overPause = 0; overPause < 2; ++overPause) {
            NavState nav;
            nav.askOverPause = overPause != 0;
            nav.optionsReturn = overPause ? Screen::Pause : Screen::Title;
            const Screen sc = static_cast<Screen>(s);
            const bool want = sc == Screen::Ask || sc == Screen::Confirm;
            ++checked;
            if (flagsFor(sc, nav).modal != want) {
                ++failures;
                std::printf("FAIL: screen %d modal %d (want %d)\n", s, flagsFor(sc, nav).modal, want);
            }
        }
    // b6-inputlock: THE level-start input gate (stageInputGated -> LevelViewer::setInputLock). Every way into a stage ends in one
    // of these steps, so each must be gated: the stage intro card (all menu / pack / challenge / adventure / online / editor
    // "In game" starts and every retry after a death or restart), a fade / circle over the stage (closing before, opening after:
    // Skip Stage Intro's fade in, the Intro -> Play fade out, the death fade), and nothing gated once play has settled.
    {
        struct Step { const char* path; Screen screen; bool fx; bool want; };
        const Step steps[] = {
            {"intro card (Levels / pack / challenge / adventure / online / editor In game / retry)", Screen::Intro, false, true},
            {"intro card fading in", Screen::Intro, true, true},
            {"intro -> play fade out", Screen::Intro, true, true},
            {"Skip Stage Intro: fade in over the stage", Screen::Play, true, true},
            {"death / restart fade out", Screen::Play, true, true},
            {"play, settled", Screen::Play, false, false},
            {"pause menu, settled", Screen::Pause, false, false},
        };
        for (const Step& st : steps) {
            ++checked;
            if (stageInputGated(st.screen, st.fx, false) != st.want) {
                ++failures;
                std::printf("FAIL: input gate: %s: gated %d (want %d)\n", st.path, !st.want, st.want);
            }
        }
        for (int s = 0; s < kScreenCount; ++s) {  // any screen under a running transition: gated; the title demo: never
            ++checked;
            if (!stageInputGated(static_cast<Screen>(s), true, false) ||
                (static_cast<Screen>(s) != Screen::Intro && stageInputGated(static_cast<Screen>(s), true, true))) {
                ++failures;
                std::printf("FAIL: input gate: screen %d under a transition\n", s);
            }
        }
    }
    std::printf("%ld checks, %d failed\n", checked, failures);
    return failures ? 1 : 0;
}
