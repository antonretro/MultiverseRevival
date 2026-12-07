// Local profile checks (R6, ours): name / flag / avatar rules, the Texture-style avatar JSON, GameConfig round trip with
// clamping, the profile screen's typing and flag steps. Writes only to the temp folder.
// Run: build/mvr_profile_tests
#define SDL_MAIN_HANDLED  // plain main(): only SDL key codes are used here (as in menu_test.cpp)
#include "game/states/ProfileHub.h"
#include "game/profile/NameFilter.h"
#include <SDL.h>
#include <cstdio>
#include <filesystem>
#include <string>
#include <nlohmann/json.hpp>
#include "game/editor/PixelArtEditor.h"
#include "game/profile/Profile.h"
#include "game/states/GameConfig.h"
#include "game/states/NavReturn.h"
#include "game/states/AvatarScreens.h"
#include "game/states/MenuScreens.h"

namespace fs = std::filesystem;
using namespace mvr;
namespace pa = mvr::pixelart;
using profile::Profile;

static int failures = 0;
#define CHECK(cond, what)                                                        \
    do {                                                                         \
        if (cond) std::printf("ok:   %s\n", what);                               \
        else { std::printf("FAIL: %s (%s:%d)\n", what, __FILE__, __LINE__); ++failures; } \
    } while (0)

static pa::Bitmap sampleAvatar() {
    pa::Bitmap b(profile::kAvatarSide, profile::kAvatarSide);
    for (int i = 0; i < 16; ++i) b.set(i, i, pa::rgba(0xFF, 0x20, static_cast<unsigned>(i * 15)));
    b.set(0, 15, pa::rgba(0, 0, 0, 0x80));  // a half-transparent pixel survives the round trip too
    return b;
}

int main() {
    // Names: printable ASCII, trimmed, capped at 16, blank becomes the default.
    CHECK(profile::cleanName("  Anthony  ") == "Anthony", "name is trimmed");
    CHECK(profile::cleanName("A\tB\x01" "C") == "ABC", "control characters are dropped");
    CHECK(profile::cleanName("   ") == profile::kDefaultName, "a blank name becomes the default");
    CHECK(profile::cleanName(std::string(40, 'x')).size() == profile::kMaxName, "names are capped at 16 characters");
    CHECK(profile::cleanName("Zo\xC3\xAB") == "Zo", "non-ASCII bytes are dropped");

    // Flags: None below 0, the 2019 sheet's 45 frames (0..44) above that.
    CHECK(profile::kFlagCount == 45, "45 flag frames (v5.22 WorldFlag.sprite)");
    CHECK(profile::clampFlag(-5) == profile::kNoFlag, "a flag below 0 is None");
    CHECK(profile::clampFlag(0) == 0 && profile::clampFlag(44) == 44, "frames 0 and 44 are kept");
    CHECK(profile::clampFlag(45) == 44 && profile::clampFlag(999) == 44, "a flag past the sheet is the last frame");

    // Avatar: the Data string round trip and the Texture entry form (16 x 16, ZippedBase64).
    const pa::Bitmap av = sampleAvatar();
    const auto decoded = pa::decode(16, 16, pa::encode(av));
    CHECK(decoded && decoded->px == av.px, "avatar encode / decode round trip");
    const nlohmann::json entry = pa::makeEntry("Avatar", av);
    CHECK(entry["Width"] == 16 && entry["Height"] == 16 && entry["DataType"] == "ZippedBase64",
          "avatar is stored as a 16 x 16 ZippedBase64 Texture entry");

    // Profile JSON round trip.
    Profile p;
    p.name = "Ana";
    p.flag = 12;
    p.avatar = av;
    const Profile q = profile::fromJson(profile::toJson(p));
    CHECK(q.name == "Ana" && q.flag == 12 && q.avatar.px == av.px, "profile JSON round trip keeps name, flag and avatar");

    // Bad input keeps the defaults; a wrongly sized avatar becomes blank 16 x 16.
    const Profile bad = profile::fromJson(nlohmann::json::parse(
        R"({"Name": 5, "Flag": "x", "Avatar": {"Width": 4, "Height": 4, "DataType": "ZippedBase64", "Data": "??"}})"));
    CHECK(bad.name == profile::kDefaultName && bad.flag == profile::kNoFlag, "wrong types keep the default name and flag");
    CHECK(bad.avatar.w == 16 && bad.avatar.h == 16, "an undecodable avatar becomes a blank 16 x 16");
    pa::Bitmap small(4, 4);
    small.set(0, 0, pa::rgba(255, 0, 0));
    const Profile wrongSize = profile::fromJson({{"Avatar", pa::makeEntry("A", small)}});
    CHECK(wrongSize.avatar.w == 16 && wrongSize.avatar.h == 16, "a 4 x 4 avatar is replaced by a 16 x 16 blank");

    // setCurrent sanitises what it stores.
    Profile wild;
    wild.name = "  \x01 ";
    wild.flag = 200;
    profile::setCurrent(wild);
    CHECK(profile::current().name == profile::kDefaultName && profile::current().flag == 44,
          "setCurrent cleans the name and clamps the flag");

    // GameConfig: the profile is saved with the other settings and read back.
    profile::setCurrent(p);
    GameConfig c;
    c.character = "Luigi";
    const std::string text = c.toJson();
    profile::setCurrent(Profile{});
    GameConfig back;
    CHECK(back.fromJson(text), "GameConfig JSON parses");
    CHECK(profile::current().name == "Ana" && profile::current().flag == 12 && profile::current().avatar.px == av.px,
          "GameConfig round trip restores the profile");
    CHECK(back.character == "Luigi", "GameConfig round trip keeps the other settings");

    // GameConfig clamps a bad profile in the file (long name, flag past the sheet).
    nlohmann::json file = nlohmann::json::parse(text);
    file["Profile"]["Name"] = std::string(60, 'n');
    file["Profile"]["Flag"] = 999;
    GameConfig clamped;
    clamped.fromJson(file.dump());
    CHECK(profile::current().name.size() == profile::kMaxName && profile::current().flag == 44,
          "a config file's profile is clamped on load");

    // File save / load in the temp folder.
    const fs::path dir = fs::temp_directory_path() / "mvr_profile_test";
    fs::create_directories(dir);
    const std::string path = (dir / "config.json").string();
    profile::setCurrent(p);
    CHECK(c.save(path), "config saves to the temp folder");
    profile::setCurrent(Profile{});
    GameConfig loaded;
    CHECK(loaded.load(path) && profile::current().name == "Ana" && loaded.character == "Luigi",
          "config loads the profile back from disk");
    fs::remove_all(dir);

    // Profile screen: type a name, step the flag, open the painter.
    ProfileHub screen;
    profile::setCurrent(Profile{});
    screen.open();
    UiInput enter;
    enter.confirm = true;
    // Name (1.0 Beta 4): Enter on the row opens the name screen (keyboard or on-screen keys); typing happens there.
    CHECK(screen.update(enter) == ProfileHub::Action::EditName, "Enter on the name row opens the name screen");
    NamePromptScreen names;
    names.open(profile::current().name, false);
    CHECK(!names.name().empty() && namefilter::check(names.name()).ok, "the default name starts as a random suggestion that passes the name filter");
    names.typeKey(SDLK_b, true);
    names.typeKey(SDLK_o, false);
    names.typeKey(SDLK_b, false);
    names.typeKey(SDLK_7, false);
    CHECK(names.name() == "Bob7", "typed letters and digits make the name (Shift capitals)");
    names.typeKey(SDLK_BACKSPACE, false);
    CHECK(names.name() == "Bob", "Backspace deletes");
    names.typeKey(SDLK_7, false);
    names.typeKey(SDLK_RETURN, false);
    CHECK(names.update(UiInput{}) == NamePromptScreen::Action::Done && names.name() == "Bob7", "Enter finishes with the name");
    for (int i = 0; i < 30; ++i) names.typeKey(SDLK_z, false);
    CHECK(names.name().size() <= profile::kMaxName, "the name stops at kMaxName characters");
    NamePromptScreen skip;
    skip.open("Player", true);
    skip.typeKey(SDLK_ESCAPE, false);
    CHECK(skip.update(UiInput{}) == NamePromptScreen::Action::Skip, "Escape skips");
    NamePromptScreen dice;
    dice.open("Player", false);
    dice.setSeedForTest(100);
    dice.pressKey("Dice");
    dice.update(UiInput{});
    CHECK(dice.name() == namefilter::randomName(101) && namefilter::check(dice.name()).ok, "the dice rolls the next random name, which passes the filter");
    dice.typeKey(SDLK_x, false);
    CHECK(dice.name() == "x", "the first key replaces the suggested name");
    dice.reject();
    CHECK(dice.rejected(), "a rejected name shows the message until the next key");
    NamePromptScreen backName;
    backName.open("Player", false);
    UiInput cancelKey;
    cancelKey.cancel = true;
    backName.update(cancelKey);
    CHECK(backName.name().empty(), "Back drops the suggested name first");
    CHECK(backName.update(cancelKey) == NamePromptScreen::Action::Skip, "and Back again leaves the name screen");

    // The kit keyboard (b55): phone-style rows, Shift capitalises one letter, up / down move to the nearest key of the next row.
    {
        NamePromptScreen kb;
        kb.open("Player", false);
        CHECK(kb.keyCount() == 42 && kb.focusKey() == 0, "the keyboard has 42 keys (digits, qwerty, Del / Shift / Dice, Cancel / Space / OK) and starts on the first");
        kb.pressKey("w");
        kb.update(UiInput{});
        CHECK(kb.name() == "W", "the first key replaces the suggestion, capitalised (Shift is on at the start)");
        kb.pressKey("i");
        kb.update(UiInput{});
        CHECK(kb.name() == "Wi", "Shift turns itself off after a letter");
        kb.pressKey("Shift");
        kb.update(UiInput{});
        kb.pressKey("n");
        kb.update(UiInput{});
        CHECK(kb.name() == "WiN", "tapping Shift capitalises the next letter");
        kb.pressKey("Space");
        kb.update(UiInput{});
        kb.pressKey("x");
        kb.update(UiInput{});
        CHECK(kb.name() == "WiN X", "Shift comes back on after a space");
        kb.pressKey("Del");
        kb.update(UiInput{});
        kb.pressKey("Del");
        kb.update(UiInput{});
        CHECK(kb.name() == "WiN", "Del removes the last character");
        NamePromptScreen nav;
        nav.open("Player", true);
        UiInput dn, up, rt;
        dn.down = true;
        up.up = true;
        rt.right = true;
        nav.update(dn);
        CHECK(nav.focusKey() == 10, "down from 1 lands on q");
        nav.update(dn);
        nav.update(dn);
        CHECK(nav.focusKey() == 30, "down twice more reaches Shift (the nearest key of the Shift row)");
        nav.update(dn);
        CHECK(nav.focusKey() == 39, "and the bottom row (Skip on the first run)");
        nav.update(dn);
        CHECK(nav.focusKey() == 39, "down stops at the bottom row");
        nav.update(up);
        CHECK(nav.focusKey() == 30, "up goes back to Shift");
        for (int i = 0; i < 11; ++i) nav.update(rt);
        CHECK(nav.focusKey() == 41, "right walks along the keys to OK");
        nav.update(rt);
        CHECK(nav.focusKey() == 0, "and wraps to the first key");
        nav.pressKey("Skip");
        CHECK(nav.update(UiInput{}) == NamePromptScreen::Action::Skip, "the first-run bottom-left key is Skip");
    }

    UiInput down;
    down.down = true;
    UiInput right;
    right.right = true;
    UiInput left;
    left.left = true;
    screen.update(down);  // Flag
    CHECK(screen.update(right) == ProfileHub::Action::Changed && profile::current().flag == 0,
          "right on Flag steps from None to frame 0");
    CHECK(screen.update(left) == ProfileHub::Action::Changed && profile::current().flag == profile::kNoFlag,
          "left on Flag steps back to None");
    CHECK(screen.update(left) == ProfileHub::Action::None, "None cannot go lower");
    screen.update(down);  // Avatar
    CHECK(screen.update(enter) == ProfileHub::Action::PaintAvatar, "Enter on Avatar asks for the painter");
    screen.setAvatar(av);
    CHECK(profile::current().avatar.px == av.px, "setAvatar stores the painted picture");

    // ---- the profile screen returns to the screen that opened it (not always Options)
    {
        enum class Scr { Title, Options, Profile, PickIcon };
        NavReturn<Scr> nav(Scr::Options);
        CHECK(nav.peek() == Scr::Options, "with no origin the profile returns to Options (the old behaviour)");
        nav.enter(Scr::Title);  // the title's profile chip / F8 path
        // sub-screens (icon picker, name box, painter) come and go without calling enter()
        CHECK(nav.peek() == Scr::Title, "sub-screens do not change where Back goes");
        CHECK(nav.leave() == Scr::Title, "Back returns to the title when the profile was opened from it");
        CHECK(nav.peek() == Scr::Options, "the origin resets after leaving");
        nav.enter(Scr::Options);
        CHECK(nav.leave() == Scr::Options, "Back returns to Options when opened from Options > Profile");
        nav.enter(Scr::Title);
        nav.enter(Scr::Options);
        CHECK(nav.leave() == Scr::Options, "opening it again from elsewhere replaces the origin");
    }

    // ---- C1b: avatar slots (up to 10 painted avatars kept in the profile)
    {
        auto pic = [](int seed) {
            pa::Bitmap b(profile::kAvatarSide, profile::kAvatarSide);
            for (int i = 0; i < 16; ++i) b.set(i, (i + seed) % 16, pa::rgba(0x20 + seed * 9, 0x80, static_cast<unsigned>(i * 15)));
            return b;
        };
        Profile p;
        CHECK(p.slots.empty() && p.activeSlot == -1 && !profile::slotsFull(p), "a new profile has no slots");
        CHECK(profile::addSlot(p, pic(1)) == 0 && profile::addSlot(p, pic(2)) == 1 && p.slots.size() == 2, "addSlot appends");
        CHECK(profile::addSlot(p, pa::Bitmap(8, 8)) == -1, "a wrong-sized picture is refused");
        CHECK(profile::useSlot(p, 1) && p.activeSlot == 1 && p.avatar.px == pic(2).px, "useSlot copies the slot into the avatar");
        CHECK(!profile::useSlot(p, 5) && !profile::useSlot(p, -1), "useSlot refuses a bad index");
        CHECK(profile::setSlot(p, 1, pic(7)) && p.avatar.px == pic(7).px, "editing the active slot updates the avatar");
        CHECK(profile::setSlot(p, 0, pic(8)) && p.avatar.px == pic(7).px, "editing another slot leaves the avatar alone");
        CHECK(profile::duplicateSlot(p, 0) == 2 && p.slots[2].px == pic(8).px && p.activeSlot == 1, "duplicateSlot appends a copy");
        CHECK(profile::deleteSlot(p, 0) && p.slots.size() == 2 && p.activeSlot == 0, "deleting an earlier slot moves the active index down");
        CHECK(profile::deleteSlot(p, 0) && p.activeSlot == -1 && p.avatar.px == pic(7).px, "deleting the active slot keeps the picture as the avatar");
        CHECK(!profile::deleteSlot(p, 9), "deleteSlot refuses a bad index");
        for (int i = 0; i < 20; ++i) profile::addSlot(p, pic(i));
        CHECK(static_cast<int>(p.slots.size()) == profile::kMaxSlots && profile::slotsFull(p) && profile::addSlot(p, pic(3)) == -1,
              "at most 10 slots");

        // JSON and the config file: slots and the active index come back.
        Profile q;
        profile::addSlot(q, pic(1));
        profile::addSlot(q, pic(2));
        profile::addSlot(q, pic(3));
        profile::useSlot(q, 2);
        const Profile back = profile::fromJson(profile::toJson(q));
        CHECK(back.slots.size() == 3 && back.slots[1].px == pic(2).px && back.activeSlot == 2 && back.avatar.px == pic(3).px,
              "slots and the active slot survive JSON");
        const nlohmann::json badJson = nlohmann::json::parse(R"({"Slots":[1,"x",null],"ActiveSlot":2})");
        const Profile bad2 = profile::fromJson(badJson);
        CHECK(bad2.slots.empty() && bad2.activeSlot == -1, "bad slot entries are dropped and the active index is cleared");
        nlohmann::json mixed = profile::toJson(q);
        mixed["Slots"].insert(mixed["Slots"].begin(), 5);  // a broken entry before the real ones
        mixed["ActiveSlot"] = 3;                           // = the old index 2
        const Profile m = profile::fromJson(mixed);
        CHECK(m.slots.size() == 3 && m.activeSlot == 2, "a dropped slot shifts the active index with it");
        nlohmann::json many = profile::toJson(q);
        for (int i = 0; i < 20; ++i) many["Slots"].push_back(many["Slots"][0]);
        CHECK(profile::fromJson(many).slots.size() == static_cast<size_t>(profile::kMaxSlots), "JSON with too many slots is cut to 10");

        GameConfig sc;
        profile::setCurrent(q);
        const std::string text = sc.toJson();
        profile::setCurrent(Profile{});
        GameConfig sb;
        CHECK(sb.fromJson(text) && profile::current().slots.size() == 3 && profile::current().activeSlot == 2,
              "GameConfig round trip keeps the slots");

        // The picker: first row = Paint + 10 slots, then the built-in icons.
        AvatarPickScreen pick;
        std::vector<std::pair<std::string, pa::Bitmap>> icons = {{"One", pic(11)}, {"Two", pic(12)}};
        pick.open(icons, q.avatar, q.slots, q.activeSlot);
        CHECK(pick.count() == 1 + AvatarPickScreen::kSlotCells + 2 && pick.focus() == 3 && pick.onSlot(), "the picker opens on the active slot");
        UiInput confirm;
        confirm.confirm = true;
        CHECK(pick.update(confirm) == AvatarPickScreen::Action::PickSlot && pick.slot() == 2, "Enter on a slot picks it");
        pick.key(SDLK_e);
        CHECK(pick.update(UiInput{}) == AvatarPickScreen::Action::EditSlot && pick.slot() == 2, "E edits the focused slot");
        pick.key(SDLK_d);
        CHECK(pick.update(UiInput{}) == AvatarPickScreen::Action::DuplicateSlot, "D copies it");
        pick.key(SDLK_DELETE);
        CHECK(pick.update(UiInput{}) == AvatarPickScreen::Action::None && pick.deleteAsked(), "Delete asks first");
        pick.key(SDLK_DELETE);
        CHECK(pick.update(UiInput{}) == AvatarPickScreen::Action::DeleteSlot, "a second Delete removes it");
        UiInput right;
        right.right = true;
        pick.open(icons, q.avatar, q.slots, q.activeSlot);
        for (int i = 0; i < 4; ++i) pick.update(right);  // 3 -> 7: an empty slot
        CHECK(!pick.onSlot() && pick.update(confirm) == AvatarPickScreen::Action::Paint, "Enter on an empty slot paints a new icon");
        pick.open(icons, q.avatar, q.slots, q.activeSlot);
        for (int i = 0; i < 8; ++i) pick.update(right);  // 3 -> 11: the first built-in icon
        CHECK(pick.focus() == 11 && pick.update(confirm) == AvatarPickScreen::Action::Pick && pick.picked().px == icons[0].second.px,
              "Enter on a built-in icon picks it");
        std::vector<pa::Bitmap> ten;
        for (int i = 0; i < 10; ++i) ten.push_back(pic(i));
        pick.open(icons, q.avatar, ten, 0);
        UiInput left;
        left.left = true;
        for (int i = 0; i < 1; ++i) pick.update(left);  // slot 1 -> Paint (cell 0)
        CHECK(pick.focus() == 0 && pick.update(confirm) == AvatarPickScreen::Action::None, "Paint does nothing while all 10 slots are used");
    }


    std::printf("\n%s (%d failure%s)\n", failures ? "FAILED" : "ALL PASSED", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
