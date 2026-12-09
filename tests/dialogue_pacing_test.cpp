// Dialogue typewriter logic (Beta 6 item 29, game/ui/DialoguePacing.h): pace and stops per voice, Classic = the original's
// pace, hold to type fast, press = whole page / next page / close, rate-limited blips, emphasis words. Pure logic, no window.
// Run: build/mvr_dialogue_tests (exit code 0 = all passed).
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>
#include "game/ui/DialoguePacing.h"

using namespace mvr::dlgpace;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

namespace {

constexpr int kMsg = 0, kNpc = 1, kSign = 2;

// Ticks until the whole page is typed (no presses, nothing held).
int ticksToType(const Voice& v, int kind, const std::string& text, const std::vector<unsigned char>& flags, bool classic) {
    Typewriter tw;
    Page p{&text, &flags, static_cast<int>(text.size()), 1};
    for (int t = 1; t < 10000; ++t) {
        tw.tick(v, kind, p, false, false, false, classic);
        if (tw.reveal >= p.chars) return t;
    }
    return -1;
}

}  // namespace

int main() {
    const std::vector<unsigned char> none;

    // ---- Classic: the original's pace exactly (v7.8 [C]).
    {
        const Voice npc = voiceFor(kNpc, "Toad", true), msg = voiceFor(kMsg, "", true);
        CHECK(delayAfter(npc, kNpc, "Hi, you.", none, 0, true) == 2, "classic NPC: 2 ticks a letter");
        CHECK(delayAfter(npc, kNpc, "Hi, you.", none, 2, true) == 10, "classic NPC: 10 after ','");
        CHECK(delayAfter(npc, kNpc, "Hi? you", none, 2, true) == 2, "classic NPC: no stop after '?' (as the original)");
        CHECK(delayAfter(msg, kMsg, "Hi, you.", none, 2, true) == 5, "classic Message Block: no stop after ','");
        CHECK(delayAfter(msg, kMsg, "Hi. you", none, 2, true) == 25, "classic Message Block: 25 after '.'");
        // The whole text: first letter at once, then 2 / 10 per letter.
        CHECK(ticksToType(npc, kNpc, "Hi, you", none, true) == 1 + 2 + 10 + 2 + 2 + 2 + 2, "classic NPC: whole text at the original pace");
    }

    // ---- Ours: stops after . ! ? , and at line ends; none inside "1.5"; "?!" stops once; "..." stops on every dot.
    {
        const Voice v = voiceFor(kNpc, "Toad", false);
        CHECK(delayAfter(v, kNpc, "Hi. Yo", none, 2, false) == v.longPause, "'.' then a space: long stop");
        CHECK(delayAfter(v, kNpc, "Why? Yo", none, 3, false) == v.longPause, "'?' stops (new)");
        CHECK(delayAfter(v, kNpc, "Hey! Yo", none, 3, false) == v.longPause, "'!' stops");
        CHECK(delayAfter(v, kNpc, "Hi, yo", none, 2, false) == v.shortPause, "',' short stop");
        CHECK(delayAfter(v, kNpc, "It is 1.5 m", none, 7, false) == v.charTicks, "'1.5': no stop inside a number");
        CHECK(delayAfter(v, kNpc, "What?! No", none, 4, false) == v.charTicks, "'?!': no stop after the '?'");
        CHECK(delayAfter(v, kNpc, "What?! No", none, 5, false) == v.longPause, "'?!': stop after the '!'");
        CHECK(delayAfter(v, kNpc, "Um... ok", none, 2, false) == v.longPause && delayAfter(v, kNpc, "Um... ok", none, 3, false) == v.longPause,
              "'...': a stop on every dot");
        std::vector<unsigned char> fl(8, 0);
        fl[3] = kLineEnd;  // "Helo" | "next" (the lines joined without their break)
        CHECK(delayAfter(v, kNpc, "Helonext", fl, 3, false) == v.linePause, "a line end stops");
        CHECK(delayAfter(v, kNpc, "Helonext", fl, 2, false) == v.charTicks, "mid-line: no stop");
        fl[3] = kLineEnd;
        CHECK(delayAfter(v, kNpc, "end.next", fl, 3, false) == v.longPause, "'.' at a line end: the long stop (the line end is a boundary)");
        CHECK(delayAfter(v, kNpc, "Hi.", none, 2, false) == v.charTicks, "the page's last letter: no stop to wait out");
    }

    // ---- Voices: per speaker.
    {
        const Voice toad = voiceFor(kNpc, "Toad", false), neo = voiceFor(kNpc, "neoarc", false), sign = voiceFor(kSign, "Sign", false);
        const Voice blue = voiceFor(kNpc, "Blue Toad", false), toadette = voiceFor(kNpc, "Toadette", false), msg = voiceFor(kMsg, "", false);
        CHECK(toad.pitchPct != neo.pitchPct, "Toad and neoarc sound different");
        CHECK(blue.pitchPct == toad.pitchPct, "Blue Toad has the Toad voice (whole words)");
        CHECK(toadette.pitchPct != toad.pitchPct, "Toadette is not matched as Toad");
        CHECK(sign.charTicks > toad.charTicks && sign.pitchPct < 100, "a sign reads slower, lower");
        CHECK(msg.charTicks == 5 && msg.longPause == 25, "a Message Block keeps the original's 5 / 25");
        // Modern Message Blocks keep the original's stops exactly: 25 after '.' only, nothing after ! ? , ; : or at a line end.
        std::vector<unsigned char> fl(12, 0);
        fl[3] = kLineEnd;
        const std::string t = "Hey! Why? a, b; c: d.";
        CHECK(delayAfter(msg, kMsg, t, none, 3, false) == 5, "Message Block (Modern): no stop after '!'");
        CHECK(delayAfter(msg, kMsg, t, none, 8, false) == 5, "Message Block (Modern): no stop after '?'");
        CHECK(delayAfter(msg, kMsg, t, none, 11, false) == 5 && delayAfter(msg, kMsg, t, none, 14, false) == 5 &&
                  delayAfter(msg, kMsg, t, none, 17, false) == 5,
              "Message Block (Modern): no stop after , ; :");
        CHECK(delayAfter(msg, kMsg, "Hi. you", none, 2, false) == 25, "Message Block (Modern): 25 after '.'");
        CHECK(delayAfter(msg, kMsg, "Helonext", fl, 3, false) == 5, "Message Block (Modern): no stop at a line end");
        CHECK(ticksToType(msg, kMsg, "Hi! A. b", none, false) == ticksToType(voiceFor(kMsg, "", true), kMsg, "Hi! A. b", none, true),
              "Message Block (Modern): whole text at exactly the Classic / original pace");
    }

    // ---- Typewriter: press finishes the page, then next page, then close; hold types one a tick.
    {
        const Voice v = voiceFor(kNpc, "Toad", false);
        const std::string page = "Hello there, friend";
        Typewriter tw;
        Page p{&page, &none, static_cast<int>(page.size()), 2};
        Step s = tw.tick(v, kNpc, p, false, false, false, false);
        CHECK(s.typed == 0 && tw.reveal == 1, "the first letter shows on the first tick");
        CHECK(s.blip, "the first letter blips");
        tw.tick(v, kNpc, p, false, false, false, false);
        CHECK(tw.reveal == 1, "then waits charTicks");
        s = tw.tick(v, kNpc, p, true, false, false, false);
        CHECK(s.action == Action::FinishPage && tw.reveal == p.chars, "a press shows the whole page");
        s = tw.tick(v, kNpc, p, true, false, false, false);
        CHECK(s.action == Action::NextPage && tw.page == 1 && tw.reveal == 0 && tw.pageTicks == 0, "the next press: next page, untyped, bounce restarts");
        s = tw.tick(v, kNpc, p, false, false, false, false);
        CHECK(s.typed == 0, "the new page types from its first letter");
        tw.reveal = p.chars;
        s = tw.tick(v, kNpc, p, true, false, false, false);
        CHECK(s.action == Action::Close, "a press on the last typed page closes");

        Typewriter h;
        Page one{&page, &none, static_cast<int>(page.size()), 1};
        int blips = 0, lastBlip = -100, minGap = 1000;
        for (int t = 0; t < static_cast<int>(page.size()); ++t) {
            const Step st = h.tick(v, kNpc, one, false, true, false, false);
            if (st.blip) {
                ++blips;
                minGap = std::min(minGap, t - lastBlip);
                lastBlip = t;
            }
        }
        CHECK(h.reveal == static_cast<int>(page.size()), "holding: one letter a tick, stops skipped");
        CHECK(blips > 0 && minGap >= v.blipGap, "holding: blips never closer than blipGap ticks");
        CHECK(blips < static_cast<int>(page.size()) / 2, "holding: far fewer blips than letters");

        Typewriter c;
        int cb = 0;
        for (int t = 0; t < 400 && c.reveal < one.chars; ++t) cb += c.tick(voiceFor(kNpc, "Toad", true), kNpc, one, false, true, false, true).blip;
        CHECK(cb == one.chars, "classic: the Text tick on every letter (as the original)");

        Typewriter in;
        in.tick(v, kNpc, one, false, false, true, false);
        CHECK(in.reveal == one.chars, "Instant: the whole page on the first tick");
        Typewriter un;
        Page unknown{&page, &none, 1 << 20, 1};
        for (int t = 0; t < 5; ++t) un.tick(v, kNpc, unknown, false, false, true, false);
        CHECK(un.reveal < 100, "Instant waits for the layout (nothing counts as typed before it)");

        // Spaces / punctuation never blip.
        const std::string dots = ". . . .";
        Typewriter d;
        Page dp{&dots, &none, static_cast<int>(dots.size()), 1};
        int db = 0;
        for (int t = 0; t < 200; ++t) db += d.tick(v, kNpc, dp, false, false, false, false).blip;
        CHECK(db == 0, "punctuation and spaces are silent");
    }

    // ---- Emphasis: ALL-CAPS words and "!" words; not "I"; a text in capitals throughout only pops its "!" words.
    {
        const std::string t = "Watch out for the GOOMBAS, I said. Run!";
        const std::vector<unsigned char> m = emphasisMask(t);
        const size_t g = t.find("GOOMBAS"), run = t.find("Run!"), i = t.find(" I ") + 1, w = t.find("Watch");
        CHECK(m.size() == t.size(), "a flag per byte");
        CHECK(m[g] && m[g + 6] && m[g + 7], "GOOMBAS, (with its comma) is emphasised");
        CHECK(m[run] && m[run + 3], "the '!' word is emphasised");
        CHECK(!m[i], "a lone capital 'I' is not");
        CHECK(!m[w], "ordinary words are not");
        CHECK(!m[g - 1], "the space before is not");
        const std::string shout = "WELCOME TO MY LEVEL. HAVE FUN!";
        const std::vector<unsigned char> sm = emphasisMask(shout);
        CHECK(!sm[0] && !sm[shout.find("LEVEL")], "all-caps text: its words are not each emphasised");
        CHECK(sm[shout.find("FUN!")], "all-caps text: its '!' word still is");
        CHECK(emphasisMask("").empty(), "empty text");

        // The box shake fires once per emphasised word, as it starts typing; never in Classic.
        const Voice v = voiceFor(kNpc, "Toad", false);
        Typewriter tw;
        Page p{&t, &m, static_cast<int>(t.size()), 1};
        int shakes = 0;
        for (int k = 0; k < 2000 && tw.reveal < p.chars; ++k) shakes += tw.tick(v, kNpc, p, false, false, false, false).emphasis;
        CHECK(shakes == 2, "one shake per emphasised word (GOOMBAS, / Run!)");
        Typewriter cl;
        int cs = 0;
        for (int k = 0; k < 2000 && cl.reveal < p.chars; ++k) cs += cl.tick(voiceFor(kNpc, "Toad", true), kNpc, p, false, false, false, true).emphasis;
        CHECK(cs == 0, "Classic: no shake");
    }

    // ---- Pace sanity: a Toad line types in a lively but readable time; the stops add up.
    {
        const Voice v = voiceFor(kNpc, "Toad", false);
        const std::string a = "Hello there friend", b = "Hello. There, friend";
        const int ta = ticksToType(v, kNpc, a, none, false), tb = ticksToType(v, kNpc, b, none, false);
        CHECK(ta > 0 && ta < 60, "18 letters type in under a second");
        CHECK(tb > ta + v.longPause, "the stops make it longer");
    }

    std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
