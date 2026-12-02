// The local inbox (game/profile/Mailbox.*, game/states/MailScreen.*, title Mail icon): the mails built from the changelog, the
// read / deleted state and its save, and the screen's keys. No window needed.
// Run: build/mvr_mail_tests
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <cstdio>
#include <string>
#include "game/profile/Mailbox.h"
#include "game/states/GameConfig.h"
#include "game/states/MailScreen.h"

using namespace mvr;

static int failures = 0;
#define CHECK(cond, what)                                                        \
    do {                                                                         \
        if (cond) std::printf("ok:   %s\n", what);                               \
        else { std::printf("FAIL: %s (%s:%d)\n", what, __FILE__, __LINE__); ++failures; } \
    } while (0)

static std::vector<changelog::Entry> sample() {
    return {{"1.0 Beta 4", "2026-11-25", "Classic Adventure", {"NEW GAME is now Classic Adventure.", "3 save slots."}},
            {"1.0 Beta 3", "2026-11-20", "Online", {"Level server."}}};
}

int main() {
    mail::setState({});
    const auto all = mail::build(sample(), "Anton");
    CHECK(all.size() == 3, "one mail per version plus the welcome mail");
    CHECK(all[0].id == "v:1.0 Beta 4" && all[1].id == "v:1.0 Beta 3" && all[2].id == "welcome", "newest version first, the welcome mail last (the oldest)");
    CHECK(all[0].subject == "What's new in 1.0 Beta 4: Classic Adventure" && all[0].from == "Multiverse Revival" && all[0].date == "2026-11-25", "subject, sender, date");
    CHECK(all[0].body.size() == 2 && all[0].body[0] == "- NEW GAME is now Classic Adventure.", "the changes are the body");
    CHECK(all[2].body[0] == "Hi Anton," && all[2].date == "2026-11-20", "the welcome mail greets the player and takes the first version's date");
    CHECK(mail::build({}, "").size() == 1 && mail::build({}, "")[0].body[0] == "Hi player,", "no changelog: just the welcome mail, with a default greeting");

    CHECK(mail::unread(all) == 3 && !mail::takeDirty(), "everything starts unread");
    mail::markRead("welcome");
    CHECK(mail::unread(all) == 2 && mail::isRead("welcome") && mail::takeDirty() && !mail::takeDirty(), "reading a mail counts it once and raises the dirty flag once");
    mail::markRead("welcome");
    CHECK(!mail::takeDirty(), "reading it again changes nothing");
    mail::markUnread("welcome");
    CHECK(mail::unread(all) == 3, "unread again");
    mail::remove("v:1.0 Beta 3");
    CHECK(mail::visible(all).size() == 2 && mail::unread(all) == 2 && mail::isDeleted("v:1.0 Beta 3"), "deleting hides a mail and drops it from the unread count");
    mail::markAllRead(mail::visible(all));
    CHECK(mail::unread(all) == 0 && !mail::isRead("v:1.0 Beta 3"), "mark all read touches only the visible mails");
    mail::restoreAll();
    CHECK(mail::visible(all).size() == 3 && mail::unread(all) == 1, "restoring brings the deleted mail back (still unread)");

    // JSON and the config file
    mail::remove("welcome");
    const mail::State s = mail::state();
    const mail::State back = mail::fromJson(mail::toJson(s));
    CHECK(back.read == s.read && back.deleted == s.deleted, "the state survives JSON");
    const mail::State bad = mail::fromJson(nlohmann::json::parse(R"({"Read":[1,"a",null],"Deleted":"x"})"));
    CHECK(bad.read.size() == 1 && bad.read.count("a") == 1 && bad.deleted.empty(), "bad entries are ignored");
    GameConfig c;
    const std::string text = c.toJson();
    mail::setState({});
    GameConfig loaded;
    CHECK(loaded.fromJson(text) && mail::isDeleted("welcome") && mail::isRead("v:1.0 Beta 4"), "the config round trip keeps read / deleted mail");

    // The screen
    mail::setState({});
    MailScreen m;
    m.open(all);
    CHECK(m.active() && m.count() == 3 && m.selected() == 0 && mail::isRead("v:1.0 Beta 4"), "opens on the newest unread mail and marks it read");
    UiInput down, up, confirm, cancel, right, left;
    down.down = true;
    up.up = true;
    confirm.confirm = true;
    cancel.cancel = true;
    right.right = true;
    left.left = true;
    m.update(down);
    CHECK(m.selected() == 1 && mail::isRead("v:1.0 Beta 3") && !mail::isRead("welcome"), "down shows the next mail and marks it read");
    m.update(down);
    m.update(down);
    CHECK(m.selected() == 2 && mail::isRead("welcome"), "the last mail stops there");
    m.update(up);
    m.key(SDLK_u);
    CHECK(!mail::isRead("v:1.0 Beta 3"), "U marks the mail unread");
    m.key(SDLK_a);
    CHECK(mail::unread(all) == 0, "A marks everything read");
    m.key(SDLK_DELETE);
    CHECK(m.count() == 2 && mail::isDeleted("v:1.0 Beta 3") && m.selected() == 1 && m.current() && m.current()->id == "welcome", "Delete removes the mail and shows the next one");
    m.key(SDLK_y);
    CHECK(m.count() == 3, "Y restores deleted mail");
    m.update(confirm);
    CHECK(m.column() == MailScreen::kReader, "Enter focuses the reader");
    CHECK(m.update(cancel) == MailScreen::Action::None && m.column() == MailScreen::kList, "Esc goes back to the list");
    CHECK(m.update(cancel) == MailScreen::Action::Back, "Esc again leaves");
    m.close();

    mail::setState({});
    MailScreen none;
    none.open({});
    none.update(down);
    none.update(confirm);
    none.key(SDLK_DELETE);
    CHECK(none.count() == 0 && none.current() == nullptr, "an empty inbox: nothing to show, nothing breaks");

    std::printf("\n%s (%d failure%s)\n", failures ? "FAILED" : "ALL PASSED", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
