// Pre-built messages and name moderation (game/profile/Presets.*, NameFilter.*; docs/server_protocol.md section 6). No window.
// Run: build/mvr_presets_tests
#include <cstdio>
#include <string>
#include "game/profile/MessageComposer.h"
#include "game/profile/NameFilter.h"
#include "game/profile/Presets.h"

using namespace mvr;

static int failures = 0;
#define CHECK(cond, what)                                                        \
    do {                                                                         \
        if (cond) std::printf("ok:   %s\n", what);                               \
        else { std::printf("FAIL: %s (%s:%d)\n", what, __FILE__, __LINE__); ++failures; } \
    } while (0)

int main() {
    // a phrase round-trips as ids -> text
    presets::Message m;
    m.phrase = 2;
    m.words = {1, 10};  // [Praise: Great] [Thing: level]
    CHECK(presets::valid(m) && presets::render(m) == "Great level!", "a phrase renders from its ids");
    const std::string json = presets::toJson(m);
    CHECK(json == R"({"p":2,"w":[1,10]})", "and goes on the wire as ids only");
    const auto back = presets::fromJson(json);
    CHECK(back && *back == m && presets::render(*back) == "Great level!", "the ids parse back to the same message and text");
    presets::Message st;
    st.stamp = 3;
    CHECK(presets::render(st) == "[Mushroom]" && presets::fromJson(presets::toJson(st)) && *presets::fromJson(presets::toJson(st)) == st, "a stamp round-trips");
    // Beta 7: our 28 icons are stamps 9-36; 1-8 keep their ids and names (old messages read the same).
    CHECK(presets::stamps().size() == 36 && presets::findStamp(1) && std::string(presets::findStamp(1)->name) == "Star" &&
              presets::findStamp(8) && std::string(presets::findStamp(8)->name) == "Cap", "stamps 1-8 unchanged");
    presets::Message robot;
    robot.stamp = 36;
    CHECK(presets::render(robot) == "[Robot]" && presets::fromJson(R"({"s":36})") && !presets::fromJson(R"({"s":37})"),
          "stamp 36 (Robot) reads, 37 is unknown");
    presets::Message thanks;
    thanks.phrase = 1;
    CHECK(presets::render(thanks) == "Thanks!", "a phrase without slots");
    // free text and bad ids are refused
    CHECK(!presets::fromJson(R"({"p":1,"text":"hello"})") && !presets::fromJson(R"({"text":"hello"})") && !presets::fromJson("\"hello\"") && !presets::fromJson("nope"),
          "free text is refused");
    CHECK(!presets::fromJson(R"({"p":2,"w":[10,1]})") && !presets::fromJson(R"({"p":2,"w":[1]})") && !presets::fromJson(R"({"p":99})") && !presets::fromJson(R"({"s":99})"),
          "wrong list, wrong count and unknown ids are dropped");
    CHECK(!presets::fromJson(R"({"s":1,"p":1})"), "a stamp cannot carry a phrase");
    CHECK(!presets::fromJson(R"({"s":4294967299})") && !presets::fromJson(R"({"p":4294967297})") && !presets::fromJson(R"({"p":2,"w":[4294967297,10]})") && !presets::fromJson(R"({"s":-1})"),
          "ids outside a sane range are refused (no wrapping into a valid id)");
    bool allRender = true;
    for (const auto& p : presets::phrases()) {  // every phrase fills with the first word of each slot's list
        presets::Message x;
        x.phrase = p.id;
        for (presets::List l : p.slots) x.words.push_back(presets::wordsOf(l).front()->id);
        allRender = allRender && presets::valid(x) && !presets::render(x).empty() && presets::render(x).find('[') == std::string::npos;
    }
    CHECK(allRender, "every phrase in the table renders");

    // the composer builds only valid messages
    presets::Composer c;
    CHECK(c.preview() == "Thanks!" && !c.stampMode() && c.slotCount() == 0, "the composer starts on the first phrase");
    c.selectPhrase(1);
    c.cycleWord(0, 1);
    c.cycleWord(1, 3);
    CHECK(c.slotCount() == 2 && c.preview() == "Awesome secret!" && presets::valid(c.message()), "a phrase with two words: pick-lists fill the slots");
    c.cycleWord(0, -1);
    c.cycleWord(0, -1);
    CHECK(c.preview() == "Fantastic secret!", "words wrap around their list");
    c.selectStamp(2);
    CHECK(c.stampMode() && c.preview() == "[Mushroom]" && presets::valid(c.message()), "a stamp");
    bool everyOk = true;
    for (int i = 0; i < static_cast<int>(presets::phrases().size()); ++i) {
        c.selectPhrase(i);
        for (int s = 0; s < c.slotCount(); ++s) c.cycleWord(s, 3);
        everyOk = everyOk && presets::valid(c.message()) && presets::fromJson(presets::toJson(c.message())) && *presets::fromJson(presets::toJson(c.message())) == c.message();
    }
    CHECK(everyOk, "every composed message is valid and round-trips through the wire format");

    // names
    using namefilter::check;
    CHECK(check("Mario").ok && check("Swift Koopa 42").ok && check("  Luigi  ").ok && check("Anton99").ok, "ordinary names pass");
    CHECK(check("ab").reason == namefilter::Reason::Length && check("a very long name indeed").reason == namefilter::Reason::Length && check("   ").reason == namefilter::Reason::Length,
          "length 3 to 16");
    CHECK(check("hi!!").reason == namefilter::Reason::Characters && check("me@x.com").reason == namefilter::Reason::Characters && check("a_b").reason == namefilter::Reason::Characters,
          "letters, digits and spaces only (so no links or e-mails either)");
    CHECK(!check("sh1t").ok && !check("5h1t head").ok && !check("F u c k").ok && !check("fuuuck").ok && !check("n1gg4").ok, "bad words, also in leetspeak, spaced or stretched");
    CHECK(check("wwwcool").reason == namefilter::Reason::Link && check("http fun").reason == namefilter::Reason::Link, "links are refused");
    CHECK(check("Player12345").reason == namefilter::Reason::Digits && check("Player1234").ok, "a run of 5 digits is a number");
    CHECK(!check("N1ntendo").ok && !check("Neo Arc").ok && !check("AntonRetro").ok && !check("Admin Bob").ok && !check("Bob Staff").ok && !check("moderator").ok && !check("Official").ok,
          "impersonation is refused, leetspeak and spaces included");
    CHECK(check("Model Maker").ok && check("Modern Art").ok && check("Classic").ok, "short impersonation words only count as a whole word");
    CHECK(namefilter::normalise("Sh1iit_Hea-d") == "shithead" && namefilter::normalise("Hello World") == "heloworld", "normalise: leetspeak, separators stripped, repeats collapsed");

    // ordinary names that contain a bad-word look-alike must pass (the substring traps)
    std::string wrongly;
    for (const char* ok : {"Connor", "Conan", "Falcon", "Bacon", "Icon", "Contra", "Document", "Cucumber", "Torpedo", "Montenegro", "Therapist", "Spicy", "Hospice",
                           "Shiitake", "Much Ink", "Staffordshire", "Officially", "Cassandra", "Mario Bassist", "Sussex", "Scunthorpe", "Classic", "Dickson", "Assam",
                           "Bassett", "Analyst", "Grape", "Cockpit", "Essex", "Con", "Toadette", "Koopa Troopa", "Princess Peach", "Donkey Kong", "Wario64", "Waluigi",
                           "Modern Art", "Model Maker", "Adminton", "Peacock", "Negro", "Il Negro"})
        if (!check(ok).ok) wrongly += std::string(" ") + ok;
    CHECK(wrongly.empty(), "42 ordinary names pass (Italian Negro = black is fine) (Connor, Falcon, Document, Torpedo, Spicy, Shiitake, Much Ink, Staffordshire ...)");
    if (!wrongly.empty()) std::printf("  wrongly rejected:%s\n", wrongly.c_str());
    CHECK(!check("Shit Head").ok && !check("ShitHead").ok && !check("s h i t").ok && !check("Cum42").ok && !check("cooon").ok && !check("Nazi").ok && !check("Admin1").ok &&
              !check("Mod").ok && !check("Staff Bob").ok,
          "short bad words and impersonations still count as whole words (also stretched, spaced, with a number)");

    // random names and titles always pass, are short enough, and differ between seeds
    bool good = true, titles = true;
    std::string a = namefilter::randomName(1), b = namefilter::randomName(2);
    for (uint32_t s = 0; s < 500; ++s) {
        const std::string n = namefilter::randomName(s), t = namefilter::randomTitle(s);
        good = good && namefilter::check(n).ok && n.size() <= 16;
        titles = titles && namefilter::check(t).ok;
    }
    CHECK(good && titles, "500 random names and titles all pass the filter");
    CHECK(namefilter::randomName(7) == namefilter::randomName(7) && a != b, "the same seed gives the same name, another seed another one");
    // every word pair passes (no combination makes a bad word)
    bool pairs = true;
    for (const char* ad : {"Swift", "Brave", "Lucky", "Tiny", "Jolly", "Sunny", "Fuzzy", "Happy", "Wild", "Zippy", "Bouncy", "Clever", "Sneaky", "Speedy", "Cosmic", "Mighty", "Sleepy", "Shiny", "Nimble", "Plucky"})
        for (const char* no : {"Koopa", "Goomba", "Toad", "Shroom", "Pipe", "Star", "Thwomp", "Boo", "Bobomb", "Yoshi", "Lakitu", "Cheep", "Spiny", "Bullet", "Coin", "Flower", "Chomp", "Wiggle", "Buzzy", "Squid"})
            pairs = pairs && namefilter::check(std::string(ad) + " " + no + " 42").ok;
    CHECK(pairs, "every adjective + noun pair of the name lists passes");

    std::printf("\n%s (%d failure%s)\n", failures ? "FAILED" : "ALL PASSED", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
