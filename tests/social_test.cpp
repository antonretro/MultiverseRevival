// Chat / Friends screens (game/states/SocialScreen.*, title icon row): the text for each kind, and the keys. No window needed.
// Run: build/mvr_social_tests
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <cstdio>
#include <string>
#include "game/states/SocialScreen.h"

using namespace mvr;

static int failures = 0;
#define CHECK(cond, what)                                                        \
    do {                                                                         \
        if (cond) std::printf("ok:   %s\n", what);                               \
        else { std::printf("FAIL: %s (%s:%d)\n", what, __FILE__, __LINE__); ++failures; } \
    } while (0)

int main() {
    using K = SocialScreen::Kind;
    CHECK(std::string(SocialScreen::title(K::Chat)) == "Messages" && std::string(SocialScreen::title(K::Friends)) == "Friends", "titles");
    for (K k : {K::Chat, K::Friends}) {
        const bool chat = k == K::Chat;
        CHECK(!std::string(SocialScreen::tagline(k)).empty() && std::string(SocialScreen::tagline(k)).find("online service") != std::string::npos,
              chat ? "Messages says why it is not available" : "Friends says why it is not available");
        CHECK(SocialScreen::features(k).size() == 3, chat ? "Messages lists what it will do" : "Friends lists what it will do");
        for (const auto& f : SocialScreen::features(k))
            if (f.first == kit::Icon::None || !*f.second) { CHECK(false, "every feature has an icon and a line"); break; }
    }

    SocialScreen s;
    CHECK(!s.active() && s.update(UiInput{}) == SocialScreen::Action::None, "closed: nothing happens");
    s.open(K::Friends);
    CHECK(s.active() && s.kind() == K::Friends, "opens as Friends");
    UiInput cancel, confirm, right;
    cancel.cancel = true;
    confirm.confirm = true;
    right.right = true;
    CHECK(s.update(cancel) == SocialScreen::Action::Back, "Esc goes back");
    // Messages opens on the composer (phrase chips), so its Esc still goes back; the footer buttons are checked on Friends.
    s.open(K::Chat);
    CHECK(s.kind() == K::Chat && s.update(cancel) == SocialScreen::Action::Back, "Messages: Esc goes back");
    s.open(K::Friends);
    CHECK(s.kind() == K::Friends && s.update(confirm) == SocialScreen::Action::Back, "Enter on Back goes back");
    s.open(K::Friends);
    s.update(right);
    CHECK(s.update(confirm) == SocialScreen::Action::OnlineSettings, "right then Enter opens the Online settings");
    s.update(right);  // the focus is on Online settings: right wraps to Back
    CHECK(s.update(confirm) == SocialScreen::Action::Back, "the focus wraps between the two buttons");
    s.close();
    CHECK(!s.active(), "close");

    std::printf("\n%s (%d failure%s)\n", failures ? "FAILED" : "ALL PASSED", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
