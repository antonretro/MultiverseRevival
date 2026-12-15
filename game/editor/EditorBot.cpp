// The level bot in the editor (Beta 5.5): Play > "Can this be beaten?" (the bot plays the level at full speed, then the path it
// took is drawn, or a marker shows where it got stuck), "Watch bot play" (the same bot drives a live play-test at 1x / 2x / 4x)
// and "Bot settings" (skill, speed, character, power-up, allowed moves, tries, show path / ghost). Every one is a real button.
// The bot itself is game/editor/LevelBot.cpp (the runner from tests/beat_bot.cpp). It plays the same engine the play-test uses,
// inside Mode::Playtest, so it sees exactly what a player would: nothing about the level is faked or skipped.
#include <SDL.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include "engine/audio/Audio.h"
#include "engine/platform/GamePad.h"
#include "engine/platform/Screen.h"
#include "game/editor/Editor.h"

namespace mvr {

namespace {
constexpr int kTitleH = 20;
constexpr int kRow = 17;
constexpr float kTxt = 6.0f, kSmall = 5.0f, kTiny = 4.5f;
int uiW() { return screenLayout().uiW; }
int uiH() { return screenLayout().uiH; }
kit::FRect F(UiRect r) { return {static_cast<float>(r.x), static_cast<float>(r.y), static_cast<float>(r.w), static_cast<float>(r.h)}; }
const kit::Look& K() { return kit::look(); }
void sfx(UiSfx s) {
    if (const char* n = kit::soundName(s); n && *n) playSE(n);
}
struct CharChoice { const char* id; const char* label; };
constexpr CharChoice kChars[] = {{"Mario", "Mario"}, {"Luigi", "Luigi"}, {"Toad", "Blue Toad"}, {"YellowToad", "Yellow Toad"}};
}  // namespace

// ================================================================ settings window

// The settings window follows the kit's dialog look: a striped header, pill buttons, the one shared Back (top-left), a body that
// scrolls (wheel, finger drag, pad / arrow keys) so every row stays a real button at 400x240, and the two run buttons pinned below.
namespace {
constexpr int kHead = 20, kFootH = 34, kBotRow = 15, kBotRows = 17, kFootRow = 99;
const char* const kBotLabels[kBotRows] = {"Character", "", "Power-up", "", "Skill", "Effort", "Time limit", "Moves", "", "", "", "", "", "Goals", "Collect", "Speed", "Path"};
std::string speedId(float s) { return s == 0.5f ? "0.5" : std::to_string(static_cast<int>(s)); }
std::string speedLabel(float s) { return speedId(s) + "x"; }
}  // namespace

UiRect Editor::botBackRect() const {
    const kit::FRect b = kit::backRect(uiW() < 340);
    return {static_cast<int>(b.x), static_cast<int>(b.y), static_cast<int>(b.w + 0.5f), static_cast<int>(b.h + 0.5f)};
}

UiRect Editor::botRect() const {
    const UiRect back = botBackRect();
    const int w = std::min(384, uiW() - 16);
    const int h = std::min(236, uiH() - (back.y + back.h + 4) - 4);  // always below the Back; centred when the screen is tall
    const int top = std::max(back.y + back.h + 4, (uiH() - h) / 2);
    return {(uiW() - w) / 2, top, w, std::max(60, h)};
}

UiRect Editor::botBody() const {
    const UiRect w = botRect();
    return {w.x + 1, w.y + kHead, w.w - 2, std::max(10, w.h - kHead - kFootH)};
}

UiRect Editor::botFoot() const {
    const UiRect w = botRect();
    return {w.x, w.y + w.h - kFootH, w.w, kFootH};
}

int Editor::botContentH() const { return 6 + kBotRows * kBotRow; }

void Editor::botReveal(int hit) const {
    const std::vector<DockHit> hs = botHits();
    if (hit < 0 || hit >= static_cast<int>(hs.size()) || hs[static_cast<size_t>(hit)].tab >= kFootRow || hs[static_cast<size_t>(hit)].tab < 0) return;
    const int off = 3 + hs[static_cast<size_t>(hit)].tab * kBotRow;  // the row's top inside the content
    const int bh = botBody().h, maxS = std::max(0, botContentH() - bh);
    if (off - 3 < botScroll_) botScroll_ = off - 3;
    if (off + kBotRow > botScroll_ + bh) botScroll_ = off + kBotRow - bh;
    botScroll_ = std::clamp(botScroll_, 0, maxS);
}

void Editor::openBotSettings() {
    if (mode_ != Mode::Edit || botBusy()) return;
    if (!modern()) { toast("Bot settings are in the new layout (Window > Classic off)"); return; }
    botLoadFromLevel();  // this level's own settings (Design.Bot); the player's speed / trail choices stay
    botScroll_ = 0;
    botDragging_ = botDragMoved_ = false;
    botFocus_ = PadPrompts::active ? 0 : -1;
    botOpen_ = true;
}

// Level fields live in the level file (Design.Bot): the same level gives the same verdict for whoever opens it. Speed / trail /
// ghost are how this player likes to watch, so they live in editor_ui.json ("Bot") and never mark the level changed.
void Editor::botLoadFromLevel() {
    BotSettings s;  // defaults for every level field
    s.speed = botSet_.speed;
    s.showPath = botSet_.showPath;
    s.ghost = botSet_.ghost;
    const nlohmann::json& raw = viewer_.levelData();
    if (auto d = raw.find("Design"); d != raw.end() && d->is_object())
        if (auto b = d->find("Bot"); b != d->end() && b->is_object()) {
            auto geti = [&](const char* k, int def, int lo, int hi) {
                try { return std::clamp(b->value(k, def), lo, hi); } catch (const std::exception&) { return def; }
            };
            auto getb = [&](const char* k, bool def) {
                try { return b->value(k, def); } catch (const std::exception&) { return def; }
            };
            try {
                const std::string c = b->value("Character", s.character);
                for (const CharChoice& cc : kChars) if (c == cc.id) s.character = c;
            } catch (const std::exception&) {}
            s.power = geti("Power", s.power, 0, static_cast<int>(kBotPowers.size()) - 1);
            s.skill = geti("Skill", s.skill, 0, 2);
            s.effort = geti("Effort", s.effort, 0, 2);
            s.timeLimit = geti("Time", s.timeLimit, 0, 2);
            s.run = getb("Run", s.run); s.stomp = getb("Stomp", s.stomp); s.swim = getb("Swim", s.swim);
            s.vines = getb("Vines", s.vines); s.pipes = getb("Pipes", s.pipes); s.doors = getb("Doors", s.doors);
            s.spin = getb("Spin", s.spin); s.pound = getb("Pound", s.pound); s.wall = getb("Wall", s.wall);
            s.cardsOnly = getb("CardsOnly", s.cardsOnly);
            s.goals = getb("Goals", s.goals);
            s.collectWatch = getb("CollectWatch", s.collectWatch);
            s.collectCheck = getb("CollectCheck", s.collectCheck);
        }
    s.tries = kBotEfforts[static_cast<size_t>(s.effort)].tries;
    botSet_ = s;
}

void Editor::botSaveToLevel() {
    const BotSettings d;
    const BotSettings& s = botSet_;
    const bool same = s.character == d.character && s.power == d.power && s.skill == d.skill && s.effort == d.effort && s.timeLimit == d.timeLimit &&
                      s.run == d.run && s.stomp == d.stomp && s.swim == d.swim && s.vines == d.vines && s.pipes == d.pipes && s.doors == d.doors &&
                      s.spin == d.spin && s.pound == d.pound && s.wall == d.wall && s.cardsOnly == d.cardsOnly && s.goals == d.goals &&
                      s.collectWatch == d.collectWatch && s.collectCheck == d.collectCheck;
    nlohmann::json& raw = viewer_.levelData();
    // The block LevelWriter seeds into a level that has none (Camera + PlayBot defaults).
    const nlohmann::json seed = {{"Camera", {{"X", 0.0}, {"Y", 0.0}}},
                                 {"PlayBot", {{"X", 40.0}, {"Y", static_cast<double>(viewer_.level().heightTiles * 16 - 3 * 16)}}}};
    if (same) {  // all defaults: the level file stays as it was, with no empty (or only-seeded) Design left behind
        if (auto dz = raw.find("Design"); dz != raw.end() && dz->is_object()) {
            dz->erase("Bot");
            if (dz->empty() || *dz == seed) raw.erase("Design");
        }
        return;
    }
    if (!raw.contains("Design") || !raw["Design"].is_object()) raw["Design"] = seed;
    raw["Design"]["Bot"] = {{"Character", s.character}, {"Power", s.power}, {"Skill", s.skill}, {"Effort", s.effort}, {"Time", s.timeLimit},
                            {"Run", s.run}, {"Stomp", s.stomp}, {"Swim", s.swim}, {"Vines", s.vines}, {"Pipes", s.pipes}, {"Doors", s.doors},
                            {"Spin", s.spin}, {"Pound", s.pound}, {"Wall", s.wall}, {"CardsOnly", s.cardsOnly}, {"Goals", s.goals},
                            {"CollectWatch", s.collectWatch}, {"CollectCheck", s.collectCheck}};
}

std::vector<Editor::DockHit> Editor::botHits() const {
    std::vector<DockHit> out;
    const UiRect w = botRect(), body = botBody(), foot = botFoot();
    const int cx = w.x + 8 + 76, cw = w.w - 8 - 76 - 10;  // 76: "Character" / "Watch speed" fit at the smallest screen's text size
    auto add = [&](UiRect rc, std::string cmd, int row) {
        DockHit h;
        h.rc = rc;
        h.cmd = std::move(cmd);
        h.tab = row;
        out.push_back(std::move(h));
    };
    int row = 0;
    auto chips = [&](const std::vector<std::string>& ids) {
        const int n = static_cast<int>(ids.size()), gap = 3, y = body.y + 3 + row * kBotRow - botScroll_;
        const int each = (cw - gap * (n - 1)) / n;
        for (int i = 0; i < n; ++i) add({cx + i * (each + gap), y, each, kBotRow - 3}, ids[static_cast<size_t>(i)], row);
        ++row;
    };
    chips({"bot:char:Mario", "bot:char:Luigi"});  // two chips per row so every name fits whole in both looks
    // Yellow Toad's chip only where the style has real art of him (as Peach has none at all): no greyed-out chip.
    if (viewer_.characterAvailable("YellowToad")) chips({"bot:char:Toad", "bot:char:YellowToad"});
    else chips({"bot:char:Toad"});
    chips({"bot:power:0", "bot:power:1", "bot:power:2"});
    chips({"bot:power:3", "bot:power:4"});
    chips({"bot:skill:0", "bot:skill:1", "bot:skill:2"});
    chips({"bot:effort:0", "bot:effort:1", "bot:effort:2"});
    chips({"bot:time:0", "bot:time:1", "bot:time:2"});
    chips({"bot:mv:run", "bot:mv:spin"});
    chips({"bot:mv:pound", "bot:mv:wall"});
    chips({"bot:mv:stomp", "bot:mv:swim"});
    chips({"bot:mv:vines", "bot:mv:pipes"});
    chips({"bot:mv:doors"});
    chips({"bot:mv:cards"});
    chips({"bot:goals"});
    chips({"bot:collect:watch", "bot:collect:check"});
    {
        std::vector<std::string> ids;
        for (float s : kBotSpeeds) ids.push_back("bot:speed:" + speedId(s));
        chips(ids);
    }
    chips({"bot:show:path", "bot:show:ghost"});
    // the two run buttons, pinned under the body
    const int by = foot.y + 17, bw = (w.w - 20 - 4) / 2;
    add({w.x + 10, by, bw, 14}, "bot:check", kFootRow);
    add({w.x + 10 + bw + 4, by, bw, 14}, "bot:watch", kFootRow);
    add(botBackRect(), "bot:close", -5);  // the shared Back: last, and not in the focus order
    return out;
}

void Editor::drawBotSettings() {
    kit::scrim(r_, 0.45f);
    const UiRect w = botRect(), body = botBody(), foot = botFoot();
    kit::window(r_, F(w), 1);
    kit::stripedHeader(r_, {static_cast<float>(w.x), static_cast<float>(w.y), static_cast<float>(w.w), static_cast<float>(kHead)}, K().accent, kit::rWindow);
    kit::textMid(r_, "Level bot", w.x + 10.0f, w.y + 3.0f, kHead - 6, kTxt + 1.5f, K().accentText, kit::Align::Left, kit::Weight::Heavy);
    if (w.w >= 250) kit::textMid(r_, "Can it beat this level?", w.x + w.w - 10.0f, w.y + 3.0f, kHead - 6, kTiny, K().accentText, kit::Align::Right);
    const std::vector<DockHit> hits = botHits();
    const int maxScroll = std::max(0, botContentH() - body.h);
    botScroll_ = std::clamp(botScroll_, 0, maxScroll);
    // ---- the scrolling body: row labels, then the chips
    const SDL_Rect clip{body.x, body.y, body.w, body.h};
    SDL_RenderSetClipRect(r_, &clip);
    for (int i = 0; i < kBotRows; ++i)
        if (*kBotLabels[i]) kit::textMid(r_, kBotLabels[i], w.x + 10.0f, static_cast<float>(body.y + 3 + i * kBotRow - botScroll_), kBotRow - 3, kSmall, K().textDim);
    auto drawChip = [&](const DockHit& h, size_t idx) {
        const std::string& c = h.cmd;
        const bool big = h.tab == kFootRow;
        const bool hover = h.rc.contains(mouseX_, mouseY_) && (big || body.contains(mouseX_, mouseY_));
        bool on = false, off = false;
        std::string label;
        if (c.rfind("bot:skill:", 0) == 0) { const int i = std::stoi(c.substr(10)); on = botSet_.skill == i; label = kBotSkills[static_cast<size_t>(i)]; }
        else if (c.rfind("bot:effort:", 0) == 0) { const int i = std::stoi(c.substr(11)); on = botSet_.effort == i; label = kBotEfforts[static_cast<size_t>(i)].label; }
        else if (c.rfind("bot:time:", 0) == 0) { const int i = std::stoi(c.substr(9)); on = botSet_.timeLimit == i; label = kBotTimes[static_cast<size_t>(i)].label; }
        else if (c.rfind("bot:speed:", 0) == 0) { const float s = std::stof(c.substr(10)); on = botSet_.speed == s; label = speedLabel(s); }
        else if (c.rfind("bot:char:", 0) == 0) {
            const std::string id = c.substr(9);
            on = botSet_.character == id;
            off = !viewer_.characterAllowedHere(id);  // this level's style or character list leaves them out
            for (const CharChoice& cc : kChars) if (id == cc.id) label = cc.label;
        }
        else if (c.rfind("bot:power:", 0) == 0) { const size_t i = std::stoul(c.substr(10)); on = static_cast<size_t>(botSet_.power) == i; label = kBotPowers[i].label; }
        else if (c.rfind("bot:mv:", 0) == 0) {
            const std::string m = c.substr(7);
            on = m == "run" ? botSet_.run : m == "stomp" ? botSet_.stomp : m == "swim" ? botSet_.swim : m == "vines" ? botSet_.vines : m == "pipes" ? botSet_.pipes
               : m == "doors" ? botSet_.doors : m == "spin" ? botSet_.spin : m == "pound" ? botSet_.pound : m == "wall" ? botSet_.wall : botSet_.cardsOnly;
            label = m == "run" ? "Run" : m == "stomp" ? "Jump enemies" : m == "swim" ? "Swim" : m == "vines" ? "Climb vines" : m == "pipes" ? "Use pipes"
                  : m == "doors" ? "Use doors" : m == "spin" ? "Spin jump" : m == "pound" ? "Ground pound" : m == "wall" ? "Wall jump" : "Only use ability cards";
        }
        else if (c == "bot:goals") { on = botSet_.goals; label = "Must meet clear conditions"; }
        else if (c == "bot:collect:watch") { on = botSet_.collectWatch; label = "When watching"; }
        else if (c == "bot:collect:check") { on = botSet_.collectCheck; label = "When checking"; }
        else if (c == "bot:show:path") { on = botSet_.showPath; label = "Show path trail"; }
        else if (c == "bot:show:ghost") { on = botSet_.ghost; label = "Ghost"; }
        else if (c == "bot:check") { label = "Can this be beaten?"; on = true; }
        else if (c == "bot:watch") { label = "Watch bot play"; }
        if (c == "bot:close") return;
        const float rad = h.rc.h / 2.0f;
        if (big && on) kit::roundFill(r_, F(h.rc), rad, hover ? kit::mix(K().accent, K().text, 0.15f) : K().accent);
        else kit::roundFill(r_, F(h.rc), rad, on && !off ? kit::mix(K().bg, K().accent, 0.28f) : hover && !off ? K().hover : K().button);
        if (on && !big && !off) kit::roundFrame(r_, F(h.rc), rad, 1.0f, K().accent);
        if (static_cast<int>(idx) == botFocus_) kit::focusRing(r_, F(h.rc), rad);
        kit::textMid(r_, kit::fit(label, kSmall, h.rc.w - 4.0f), h.rc.x + h.rc.w / 2.0f, static_cast<float>(h.rc.y), static_cast<float>(h.rc.h), kSmall,
                     big && on ? K().accentText : off ? K().textDim : K().text, kit::Align::Center, on || big ? kit::Weight::Bold : kit::Weight::Regular);
    };
    for (size_t i = 0; i < hits.size(); ++i)
        if (hits[i].tab >= 0 && hits[i].tab < kFootRow && hits[i].rc.y + hits[i].rc.h > body.y && hits[i].rc.y < body.y + body.h) drawChip(hits[i], i);
    SDL_RenderSetClipRect(r_, nullptr);
    if (maxScroll > 0) {  // slim scrollbar, and a hint that there is more
        const float track = static_cast<float>(body.h - 6), th = std::max(10.0f, track * body.h / static_cast<float>(botContentH()));
        const float ty = body.y + 3.0f + (track - th) * botScroll_ / static_cast<float>(maxScroll);
        kit::roundFill(r_, {w.x + w.w - 6.0f, body.y + 3.0f, 2.0f, track}, 1, K().button);
        kit::roundFill(r_, {w.x + w.w - 6.0f, ty, 2.0f, th}, 1, K().textDim);
    }
    // ---- footer: the last answer, then the two run buttons
    kit::divider(r_, w.x + 1.0f, static_cast<float>(foot.y), w.w - 2.0f);
    if (botRes_.verdict) {
        const bool ok = botRes_.verdict == 1;
        kit::textMid(r_, kit::fit("Last check: " + botRes_.text, kSmall, w.w - 20.0f), w.x + 10.0f, static_cast<float>(foot.y + 2), 13, kSmall, ok ? K().ok : K().warn);
    } else {
        kit::textMid(r_, kit::fit("Pick the settings, then press a button below.", kSmall, w.w - 20.0f), w.x + 10.0f, static_cast<float>(foot.y + 2), 13, kSmall, K().textDim);
    }
    for (size_t i = 0; i < hits.size(); ++i)
        if (hits[i].tab == kFootRow) drawChip(hits[i], i);
    // ---- the one shared Back (the app turns a click on it, the mouse's back button, Esc / pad B into Esc)
    {
        const UiRect b = botBackRect();
        kit::backButton(r_, {b.contains(mouseX_, mouseY_), false, false, false}, uiW() < 340);
    }
}

void Editor::botPress(const std::string& id) {
    const BotSettings before = botSet_;
    if (id.rfind("bot:char:", 0) == 0 && !viewer_.characterAllowedHere(id.substr(9))) {
        toast("This level's style or character list does not allow that character");
        sfx(UiSfx::Back);
        return;
    }
    if (id.rfind("bot:skill:", 0) == 0) botSet_.skill = std::clamp(std::stoi(id.substr(10)), 0, 2);
    else if (id.rfind("bot:effort:", 0) == 0) { botSet_.effort = std::clamp(std::stoi(id.substr(11)), 0, 2); botSet_.tries = kBotEfforts[static_cast<size_t>(botSet_.effort)].tries; }
    else if (id.rfind("bot:time:", 0) == 0) botSet_.timeLimit = std::clamp(std::stoi(id.substr(9)), 0, 2);
    else if (id.rfind("bot:speed:", 0) == 0) botSet_.speed = std::clamp(std::stof(id.substr(10)), 0.5f, 4.0f);
    else if (id.rfind("bot:char:", 0) == 0) botSet_.character = id.substr(9);
    else if (id.rfind("bot:power:", 0) == 0) botSet_.power = std::clamp(std::stoi(id.substr(10)), 0, static_cast<int>(kBotPowers.size()) - 1);
    else if (id == "bot:mv:run") botSet_.run = !botSet_.run;
    else if (id == "bot:mv:stomp") botSet_.stomp = !botSet_.stomp;
    else if (id == "bot:mv:swim") botSet_.swim = !botSet_.swim;
    else if (id == "bot:mv:vines") botSet_.vines = !botSet_.vines;
    else if (id == "bot:mv:pipes") botSet_.pipes = !botSet_.pipes;
    else if (id == "bot:mv:doors") botSet_.doors = !botSet_.doors;
    else if (id == "bot:mv:spin") botSet_.spin = !botSet_.spin;
    else if (id == "bot:mv:pound") botSet_.pound = !botSet_.pound;
    else if (id == "bot:mv:wall") botSet_.wall = !botSet_.wall;
    else if (id == "bot:mv:cards") botSet_.cardsOnly = !botSet_.cardsOnly;
    else if (id == "bot:goals") botSet_.goals = !botSet_.goals;
    else if (id == "bot:collect:watch") botSet_.collectWatch = !botSet_.collectWatch;
    else if (id == "bot:collect:check") botSet_.collectCheck = !botSet_.collectCheck;
    else if (id == "bot:show:path") botSet_.showPath = !botSet_.showPath;
    else if (id == "bot:show:ghost") botSet_.ghost = !botSet_.ghost;
    else if (id == "bot:check") botStart(false);
    else if (id == "bot:watch") botStart(true);
    else if (id == "bot:close") botOpen_ = false;
    const BotSettings& a = botSet_;
    const bool levelChanged = a.character != before.character || a.power != before.power || a.skill != before.skill || a.effort != before.effort ||
                              a.timeLimit != before.timeLimit || a.run != before.run || a.stomp != before.stomp || a.swim != before.swim ||
                              a.vines != before.vines || a.pipes != before.pipes || a.doors != before.doors || a.spin != before.spin ||
                              a.pound != before.pound || a.wall != before.wall || a.cardsOnly != before.cardsOnly || a.goals != before.goals ||
                              a.collectWatch != before.collectWatch || a.collectCheck != before.collectCheck;
    if (levelChanged) {  // saved with the level: one undo step, the level counts as changed, any old verdict is stale
        undoWhat_ = "Bot settings";
        pushUndo();
        botSaveToLevel();
    }
    if (a.speed != before.speed || a.showPath != before.showPath || a.ghost != before.ghost) saveUiPrefs();  // the player's own, not the level's
    if (id == "bot:check" || id == "bot:watch" || id == "bot:close") sfx(UiSfx::Ok);
    else sfx(UiSfx::Tab);
}

bool Editor::handleBotEvent(const SDL_Event& e) {
    const UiRect body = botBody();
    const int maxScroll = std::max(0, botContentH() - body.h);
    if (e.type == SDL_KEYDOWN) {
        const SDL_Keycode k = e.key.keysym.sym;
        const std::vector<DockHit> hits = botHits();
        const int n = static_cast<int>(hits.size()) - 1;  // the Back is last and not in the focus order
        auto rowOf = [&](int i) { return hits[static_cast<size_t>(i)].tab; };
        if (k == SDLK_ESCAPE) { botOpen_ = false; return true; }
        if (k == SDLK_PAGEDOWN || k == SDLK_PAGEUP) { botScroll_ = std::clamp(botScroll_ + (k == SDLK_PAGEDOWN ? 1 : -1) * (body.h - 10), 0, maxScroll); return true; }
        if (k == SDLK_LEFT || k == SDLK_RIGHT || k == SDLK_UP || k == SDLK_DOWN) {
            if (botFocus_ < 0 || botFocus_ >= n) botFocus_ = 0;
            else if (k == SDLK_LEFT || k == SDLK_RIGHT) {
                const int to = botFocus_ + (k == SDLK_RIGHT ? 1 : -1);
                if (to >= 0 && to < n && rowOf(to) == rowOf(botFocus_)) botFocus_ = to;
            } else {  // the nearest chip (by position along the row) in the row above / below
                const int want = rowOf(botFocus_) + (k == SDLK_DOWN ? 1 : -1);
                int target = want;
                if (k == SDLK_DOWN && want > kBotRows - 1) target = kFootRow;
                if (k == SDLK_UP && rowOf(botFocus_) == kFootRow) target = kBotRows - 1;
                const int cx = hits[static_cast<size_t>(botFocus_)].rc.x + hits[static_cast<size_t>(botFocus_)].rc.w / 2;
                int best = -1, bd = 1 << 30;
                for (int i = 0; i < n; ++i)
                    if (rowOf(i) == target) {
                        const int d = std::abs(hits[static_cast<size_t>(i)].rc.x + hits[static_cast<size_t>(i)].rc.w / 2 - cx);
                        if (d < bd) { bd = d; best = i; }
                    }
                if (best >= 0) botFocus_ = best;
            }
            botReveal(botFocus_);
            sfx(UiSfx::Move);
            return true;
        }
        if ((k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE) && botFocus_ >= 0 && botFocus_ < n) botPress(hits[static_cast<size_t>(botFocus_)].cmd);
        return true;
    }
    if (e.type == SDL_MOUSEWHEEL) { botScroll_ = std::clamp(botScroll_ - e.wheel.y * kBotRow, 0, maxScroll); return true; }
    if (e.type == SDL_MOUSEMOTION) {
        mouseX_ = e.motion.x;
        mouseY_ = e.motion.y;
        if (botDragging_) {  // a finger / mouse drag in the body scrolls it
            const int dy = mouseY_ - botDragY0_;
            if (std::abs(dy) > 3) botDragMoved_ = true;
            if (botDragMoved_) botScroll_ = std::clamp(botScroll0_ - dy, 0, maxScroll);
        }
        return true;
    }
    if (e.button.button != SDL_BUTTON_LEFT) return true;
    const int x = e.button.x, y = e.button.y;
    if (e.type == SDL_MOUSEBUTTONDOWN) {
        if (botBackRect().contains(x, y)) { botPress("bot:close"); return true; }
        if (!botRect().contains(x, y)) { botOpen_ = false; return true; }
        botDragging_ = body.contains(x, y);
        botDragMoved_ = false;
        botDragY0_ = y;
        botScroll0_ = botScroll_;
        if (!botDragging_)  // the footer buttons act at once
            for (const DockHit& h : botHits())
                if (h.tab == kFootRow && h.rc.contains(x, y)) { botPress(h.cmd); break; }
        return true;
    }
    if (e.type == SDL_MOUSEBUTTONUP) {  // a body chip acts on release, unless the press turned into a scroll
        const bool moved = botDragMoved_;
        const bool was = botDragging_;
        botDragging_ = botDragMoved_ = false;
        if (was && !moved && body.contains(x, y)) {
            const std::vector<DockHit> hits = botHits();
            for (size_t i = 0; i < hits.size(); ++i)
                if (hits[i].tab >= 0 && hits[i].tab < kFootRow && hits[i].rc.contains(x, y)) { botFocus_ = static_cast<int>(i); botPress(hits[i].cmd); break; }
        }
    }
    return true;
}

// ================================================================ running the bot

void Editor::botStart(bool watch) {
    if (mode_ != Mode::Edit || botBusy()) return;
    if (!modern()) {
        toast("The level bot is in the new layout (Window > Classic off)");
        return;
    }
    botOpen_ = false;
    botLoadFromLevel();  // the level's own bot settings decide the run (what the panel showed, or what was saved with it)
    ctx_.open = false;
    const int editStage = viewer_.stage();
    if (editStage != 0) switchStage(0);
    botRun_ = BotRun{};
    botRun_.kind = watch ? BotRun::Kind::Watch : BotRun::Kind::Check;
    botRun_.editStage = editStage;
    botRun_.character = viewer_.chosenCharacter();
    botSet_.tries = std::clamp(botSet_.tries, 1, 8);
    botSet_.collect = watch ? botSet_.collectWatch : botSet_.collectCheck;  // Collect: on for watching, off for the fast verdict (defaults)
    viewer_.setCharacter(botSet_.character);
    viewer_.setIgnoreClearConditions(!botSet_.goals);
    togglePlaytest(false);  // the normal play-test entry: from the TEST flag, else the START point
    if (!watch) {
        fx_.clear();  // no circle: the check runs at once
        Audio::get().setSeMuted(true);
    } else if (botSet_.speed >= 2.0f) {
        Audio::get().setSeMuted(true);  // sped up, the sound effects would only be noise
    }
    botBeginAttempt();
}

// One try starts: a fresh play-test, the chosen power-up, a new bot with its own jump timings.
void Editor::botBeginAttempt() {
    BotRun& r = botRun_;
    if (r.attempt > 0) {
        float x = -1, y = -1;
        if (auto d = viewer_.levelData().find("Design"); d != viewer_.levelData().end() && d->is_object())
            if (auto p = d->find("PlayBot"); p != d->end() && p->is_object() && p->contains("X")) {
                x = p->value("X", -1.0f);
                y = p->value("Y", -1.0f);
            }
        if (viewer_.stage() != 0) viewer_.switchStage(0);
        viewer_.stopPlaytest();
        viewer_.setStopAtGoal(true);
        viewer_.startPlaytest(x, y);
        fx_.clear();
    }
    const BotPower& pw = kBotPowers[static_cast<size_t>(std::clamp(botSet_.power, 0, static_cast<int>(kBotPowers.size()) - 1))];
    viewer_.setPowerState(pw.big, pw.form);
    r.bot.begin(botSet_, r.attempt);
    r.tick = 0;
    r.idle = 0;
    r.prog = 0;
    r.bestX = -1e9f;
    r.path.clear();
    r.cause.clear();
    r.goalBlocked = false;
    r.blockText.clear();
    r.curPX = viewer_.playerX();
    r.curPY = viewer_.playerY();
    r.lives0 = viewer_.lives();
    r.lastX = viewer_.playerX();
    r.lastY = viewer_.playerY();
}

void Editor::botTick() {
    BotRun& r = botRun_;
    if (r.endDelay > 0) return;  // the fade back to the editor is running
    using Clock = std::chrono::steady_clock;
    const bool check = r.kind == BotRun::Kind::Check;
    const auto t0 = Clock::now();
    int steps = 1000000;
    if (!check) {  // watching: 0.5x is one tick every second frame, 4x is four a frame
        r.accum += std::clamp(botSet_.speed, 0.5f, 4.0f);
        steps = static_cast<int>(r.accum);
        r.accum -= static_cast<float>(steps);
    }
    const int maxTicks = kBotTimes[static_cast<size_t>(std::clamp(botSet_.timeLimit, 0, 2))].ticks;
    const int idleTicks = kBotEfforts[static_cast<size_t>(std::clamp(botSet_.effort, 0, 2))].idleTicks;
    const float levelW = static_cast<float>(viewer_.level().widthTiles * Level::kTileSize);
    for (int i = 0; i < steps; ++i) {
        // (checked every 4 ticks: a map rebuild slice costs a few ms, so 64 ticks between looks could run far past the 12 ms)
        if (check && (i & 3) == 3 && std::chrono::duration<double, std::milli>(Clock::now() - t0).count() > 12.0) break;
        viewer_.setTestInput(r.bot.think(viewer_, r.tick));
        const float x0 = viewer_.playerX(), y0 = viewer_.playerY();
        const bool main = viewer_.stage() == 0;
        viewer_.tick();
        ++r.tick;
        if (r.cause.empty() && viewer_.lives() < r.lives0) r.cause = LevelBot::deathCause(viewer_, x0, y0);
        r.lastX = viewer_.playerX();
        r.lastY = viewer_.playerY();
        const float prog = viewer_.stage() == 0 ? r.lastX : levelW + r.lastX;  // a sub-stage counts as further
        if (prog > r.prog + 1.0f) { r.prog = prog; r.idle = 0; if (viewer_.stage() == 0) { r.curPX = r.lastX; r.curPY = r.lastY; } }
        else if (!viewer_.goalSequenceRunning()) ++r.idle;
        if (main && viewer_.stage() == 0 && (r.tick & 1) == 0) r.path.push_back({r.lastX, r.lastY});
        if (viewer_.clearNotMetTicks() > 0) { r.goalBlocked = true; r.blockText = viewer_.clearNotMetText(); }  // it reached a goal the conditions block
        switch (viewer_.takeEvent()) {
            case LevelViewer::Event::Cleared: botEndAttempt(true, false); return;
            case LevelViewer::Event::Died: case LevelViewer::Event::TimeUp: case LevelViewer::Event::GameOver: botEndAttempt(false, true); return;
            default: break;
        }
        if (r.tick >= maxTicks || r.idle >= idleTicks) { botEndAttempt(false, false); return; }
    }
}

void Editor::botEndAttempt(bool cleared, bool dead) {
    BotRun& r = botRun_;
    std::string why;
    if (!cleared) {
        if (dead) {
            std::string c = r.cause;
            if (c.empty()) {
                const size_t k = r.path.size() > 12 ? r.path.size() - 12 : 0;  // a little before the end of the death animation
                if (!r.path.empty()) c = LevelBot::deathCause(viewer_, r.path[k][0], r.path[k][1]);
                else c = "something it couldn't see";
            }
            why = "it died to " + c;
        } else if (r.goalBlocked && !r.blockText.empty()) why = "the goal is blocked. " + r.blockText;  // it got to the goal; a clear condition says no
        else why = LevelBot::stuckCause(viewer_, r.curPX, r.curPY);
    }
    if (cleared || r.prog > r.bestProg) {
        r.bestProg = cleared ? 1e9f : r.prog;
        r.bestPath = r.path;
        r.bestCause = why;
        r.bestPX = r.curPX;
        r.bestPY = r.curPY;
    }
    ++r.attempt;
    if (cleared) { botFinish(true); return; }
    if (r.attempt >= botSet_.tries) { botFinish(false); return; }
    botBeginAttempt();
}

void Editor::botFinish(bool cleared) {
    BotRun& r = botRun_;
    BotResult res;
    res.tries = r.attempt;
    res.ticks = r.tick;
    res.path = r.bestPath;
    if (cleared) {
        res.verdict = 1;
        const int secs = r.tick / 60;
        res.text = "Yes! The bot beat it in " + std::to_string(secs) + " s (try " + std::to_string(r.attempt) + " of " + std::to_string(botSet_.tries) + ").";
        if (!res.path.empty()) { res.stuckX = res.path.back()[0]; res.stuckY = res.path.back()[1]; }
    } else {
        res.verdict = 2;
        res.text = "The bot got stuck: " + r.bestCause + " (" + std::to_string(r.attempt) + (r.attempt == 1 ? " try)." : " tries).");
        res.stuckX = r.bestPX;
        res.stuckY = r.bestPY;
    }
    botRes_ = res;
    if (r.kind == BotRun::Kind::Check) {
        if (mode_ == Mode::Playtest) togglePlaytest();  // back to the editor at once (togglePlaytest also hands the character back)
        botRestore();
        fx_.clear();
        botShowResult();
    } else {  // Watch: a fade back, like the end of any play-test
        r.endDelay = 1;
        fx_.start(SceneTransition::Kind::FadeOut, 20);
        afterFx_ = [this] {
            if (mode_ == Mode::Playtest) togglePlaytest();
            botRestore();
            botShowResult();
            fx_.start(SceneTransition::Kind::FadeIn, 20);
        };
    }
    trail_.clear();
    trailStage_ = 0;
    if (botSet_.showPath) trail_ = botRes_.path;  // the player's own Show-trail switch decides if it is drawn
    toast(botRes_.text);
}

// Back in the editor after a check: the view jumps to where the bot ended (stuck spot or the flag), so the marker is on screen.
void Editor::botShowResult() {
    if (botRes_.verdict == 0 || viewer_.stage() != 0) return;  // the marker lives on stage 0
    const ScreenLayout& s = screenLayout();
    camX_ = botRes_.stuckX - s.worldW / 2.0;
    camY_ = botRes_.stuckY - s.worldH * 0.6;
    viewer_.setCamera(camX_, camY_);
    camX_ = viewer_.cameraX();
    camY_ = viewer_.cameraY();
}

void Editor::botStop() {
    if (!botBusy() || botRun_.endDelay > 0) return;
    BotRun& r = botRun_;
    if (r.kind == BotRun::Kind::Check) {
        if (mode_ == Mode::Playtest) togglePlaytest();
        botRestore();
        fx_.clear();
        toast("Bot stopped");
        return;
    }
    r.endDelay = 1;
    fx_.start(SceneTransition::Kind::FadeOut, 15);
    afterFx_ = [this] {
        if (mode_ == Mode::Playtest) togglePlaytest();
        botRestore();
        fx_.start(SceneTransition::Kind::FadeIn, 15);
    };
}

void Editor::botRestore() {
    if (!botBusy()) return;
    Audio::get().setSeMuted(false);
    viewer_.setIgnoreClearConditions(false);
    if (viewer_.chosenCharacter() != botRun_.character) viewer_.setCharacter(botRun_.character);
    const int back = botRun_.editStage;
    botRun_ = BotRun{};
    if (mode_ == Mode::Edit && back != 0 && viewer_.stage() != back) switchStage(back);
}

std::string Editor::botStatusLine() const {
    const BotRun& r = botRun_;
    const float levelW = static_cast<float>(std::max(1, viewer_.level().widthTiles * Level::kTileSize));
    const int pct = static_cast<int>(std::clamp(100.0f * std::max(0.0f, r.prog) / levelW, 0.0f, 100.0f));
    const std::string tries = "try " + std::to_string(std::min(r.attempt + 1, botSet_.tries)) + " of " + std::to_string(botSet_.tries);
    if (r.endDelay > 0) return botRes_.text;
    return std::string(r.kind == BotRun::Kind::Check ? "Checking: " : "Watching the bot: ") + tries + ", " + std::to_string(std::min(pct, 100)) + "%";
}

// ================================================================ drawing

UiRect Editor::botStopRect() const {
    const int w = 52;
    return {uiW() / 2 + 110 - w - 4, 8 + 3, w, 16};
}

void Editor::drawBotHud() {
    const kit::Canvas cv = kit::beginScaled(r_, static_cast<float>(screenLayout().uiScale));
    (void)cv;
    const UiRect box{uiW() / 2 - 110, 8, 220, 22};
    kit::shadow(r_, F(box), 5, 3);
    kit::roundFill(r_, F(box), box.h / 2.0f, kit::withAlpha(K().window, 0.92f));
    kit::roundFrame(r_, F(box), box.h / 2.0f, 0.6f, K().rim);
    kit::textMid(r_, kit::fit(botStatusLine(), kSmall, box.w - 70.0f), box.x + 10.0f, static_cast<float>(box.y), static_cast<float>(box.h - 5), kSmall, K().text);
    const float levelW = static_cast<float>(std::max(1, viewer_.level().widthTiles * Level::kTileSize));
    const float f = std::clamp(botRun_.prog / levelW, 0.0f, 1.0f);
    kit::roundFill(r_, {box.x + 10.0f, box.y + box.h - 6.0f, box.w - 70.0f, 2.0f}, 1, K().button);
    kit::roundFill(r_, {box.x + 10.0f, box.y + box.h - 6.0f, (box.w - 70.0f) * f, 2.0f}, 1, K().accent);
    const UiRect st = botStopRect();
    const bool hover = st.contains(mouseX_, mouseY_);
    kit::roundFill(r_, F(st), st.h / 2.0f, hover ? K().danger : K().button);
    kit::textMid(r_, "Stop", st.x + st.w / 2.0f, static_cast<float>(st.y), static_cast<float>(st.h), kSmall, K().text, kit::Align::Center, kit::Weight::Bold);
    kit::end(r_);
}

// World pass (Edit mode): where the last check ended, and the ghost walking its path.
void Editor::drawBotOverlay(int cx, int cy) {
    if (botRes_.verdict == 0 || !botSet_.showPath) return;
    const bool ok = botRes_.verdict == 1;
    const unsigned col = ok ? 0x2ECC71u : 0xFF4D4Du;
    SDL_SetRenderDrawBlendMode(r_, SDL_BLENDMODE_BLEND);
    const int px = static_cast<int>(botRes_.stuckX) - cx, py = static_cast<int>(botRes_.stuckY) - cy;
    if (!ok) {  // a red cross over the spot, a box around where Mario stood, and the reason
        SDL_SetRenderDrawColor(r_, (col >> 16) & 255, (col >> 8) & 255, col & 255, 230);
        const SDL_Rect box{px - 8, py - 16, 16, 16};
        SDL_RenderDrawRect(r_, &box);
        SDL_RenderDrawLine(r_, px - 8, py - 16, px + 8, py);
        SDL_RenderDrawLine(r_, px - 8, py, px + 8, py - 16);
        const std::string label = "STUCK";
        const int w = skin_.font().textWidth(label) + 4;
        SDL_SetRenderDrawColor(r_, (col >> 16) & 255, (col >> 8) & 255, col & 255, 235);
        const SDL_Rect tag{px - w / 2, py - 30, w, 10};
        SDL_RenderFillRect(r_, &tag);
        skin_.text(r_, label, px, py - 29, 0xFFFFFFFF, BitmapFont::Align::Center, BitmapFont::Style::Plain);
    } else {  // a green tag where it cleared
        const std::string label = "BEATEN";
        const int w = skin_.font().textWidth(label) + 4;
        SDL_SetRenderDrawColor(r_, (col >> 16) & 255, (col >> 8) & 255, col & 255, 235);
        const SDL_Rect tag{px - w / 2, py - 30, w, 10};
        SDL_RenderFillRect(r_, &tag);
        skin_.text(r_, label, px, py - 29, 0xFFFFFFFF, BitmapFont::Align::Center, BitmapFont::Style::Plain);
    }
    if (botSet_.ghost && botRes_.path.size() > 1) {  // the ghost: a see-through Mario-sized box walking the path again and again
        const size_t i = static_cast<size_t>(ticks_ / 2) % botRes_.path.size();
        const int gx = static_cast<int>(botRes_.path[i][0]) - cx, gy = static_cast<int>(botRes_.path[i][1]) - cy;
        SDL_SetRenderDrawColor(r_, 255, 255, 255, 90);
        const SDL_Rect g{gx - 6, gy - 16, 12, 16};
        SDL_RenderFillRect(r_, &g);
        SDL_SetRenderDrawColor(r_, 255, 255, 255, 220);
        SDL_RenderDrawRect(r_, &g);
        skin_.text(r_, "BOT", gx, gy - 28, 0xFFFFFFFF, BitmapFont::Align::Center, BitmapFont::Style::Outline);
    }
}

}  // namespace mvr
