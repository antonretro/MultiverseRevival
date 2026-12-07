// The level bot in the editor (Beta 5.5): Play > "Can this be beaten?" (the bot plays the level at full speed, then the path it
// took is drawn, or a marker shows where it got stuck), "Watch bot play" (the same bot drives a live play-test at 1x / 2x / 4x)
// and "Bot settings" (skill, speed, character, power-up, allowed moves, tries, show path / ghost). Every one is a real button.
// The bot itself is game/editor/LevelBot.cpp (the runner from tests/beat_bot.cpp). It plays the same engine the play-test uses,
// inside Mode::Playtest, so it sees exactly what a player would: nothing about the level is faked or skipped.
#include <SDL.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include "engine/audio/Audio.h"
#include "engine/platform/Screen.h"
#include "game/editor/Editor.h"

namespace mvr {

namespace {
constexpr int kTitleH = 20;
constexpr int kRow = 17;
constexpr float kTxt = 6.0f, kSmall = 5.0f, kTiny = 4.5f;
constexpr int kMaxTicks = 7200;   // one try: two minutes of play
constexpr int kIdleTicks = 600;   // ...or ten seconds without getting any further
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

UiRect Editor::botRect() const {
    const int w = std::min(340, uiW() - 16), h = std::min(218, uiH() - kTitleH - 12);
    return {(uiW() - w) / 2, kTitleH + std::max(4, (uiH() - kTitleH - h) / 2), w, h};
}

void Editor::openBotSettings() {
    if (mode_ != Mode::Edit || botBusy()) return;
    if (!modern()) { toast("Bot settings are in the new layout (Window > Classic off)"); return; }
    botOpen_ = true;
}

std::vector<Editor::DockHit> Editor::botHits() const {
    std::vector<DockHit> out;
    const UiRect w = botRect();
    const int lx = w.x + 10, cx = w.x + 78, cw = w.w - 78 - 10;
    auto add = [&](UiRect rc, std::string cmd) {
        DockHit h;
        h.rc = rc;
        h.cmd = std::move(cmd);
        out.push_back(std::move(h));
    };
    (void)lx;
    int y = w.y + 26;
    auto chips = [&](const std::vector<std::string>& ids) {
        const int n = static_cast<int>(ids.size()), gap = 3;
        const int each = (cw - gap * (n - 1)) / n;
        for (int i = 0; i < n; ++i) add({cx + i * (each + gap), y, each, kRow - 3}, ids[static_cast<size_t>(i)]);
        y += kRow;
    };
    chips({"bot:skill:0", "bot:skill:1", "bot:skill:2"});
    chips({"bot:speed:1", "bot:speed:2", "bot:speed:4"});
    {
        std::vector<std::string> ids;
        for (const CharChoice& c : kChars) ids.push_back(std::string("bot:char:") + c.id);
        chips(ids);
    }
    {
        std::vector<std::string> ids;
        for (size_t i = 0; i < kBotPowers.size(); ++i) ids.push_back("bot:power:" + std::to_string(i));
        chips(ids);
    }
    add({cx, y, 18, kRow - 3}, "bot:tries-");
    add({cx + 18 + 3 + 30 + 3, y, 18, kRow - 3}, "bot:tries+");
    y += kRow;
    chips({"bot:mv:run", "bot:mv:stomp", "bot:mv:swim"});
    chips({"bot:mv:vines", "bot:mv:pipes", "bot:mv:doors"});
    chips({"bot:show:path", "bot:show:ghost"});
    // the three big buttons along the bottom
    const int by = w.y + w.h - 26, bw = (w.w - 20 - 6) / 3;
    add({w.x + 10, by, bw + 24, 18}, "bot:check");
    add({w.x + 10 + bw + 24 + 3, by, bw + 6, 18}, "bot:watch");
    add({w.x + w.w - 10 - (w.w - 20 - (bw + 24 + 3 + bw + 6 + 3)), by, w.w - 20 - (bw + 24 + 3 + bw + 6 + 3), 18}, "bot:close");
    return out;
}

void Editor::drawBotSettings() {
    kit::scrim(r_, 0.45f);
    const UiRect w = botRect();
    kit::window(r_, F(w), 1);
    kit::textMid(r_, "Level bot", w.x + 10.0f, w.y + 5.0f, 14, kTxt + 1.0f, K().text, kit::Align::Left, kit::Weight::Heavy);
    kit::textMid(r_, "Can it beat this level?", w.x + w.w - 10.0f, w.y + 5.0f, 14, kTiny, K().textDim, kit::Align::Right);
    static const char* const kLabels[] = {"Skill", "Speed", "Character", "Power-up", "Tries", "Moves", "", "Show"};
    for (int i = 0; i < 8; ++i)
        if (*kLabels[i]) kit::textMid(r_, kLabels[i], w.x + 10.0f, w.y + 26.0f + i * kRow, kRow - 3, kSmall, K().textDim);
    for (const DockHit& h : botHits()) {
        const std::string& c = h.cmd;
        const bool hover = h.rc.contains(mouseX_, mouseY_);
        bool on = false;
        std::string label;
        bool big = false;
        if (c.rfind("bot:skill:", 0) == 0) { const int i = std::stoi(c.substr(10)); on = botSet_.skill == i; label = kBotSkills[static_cast<size_t>(i)]; }
        else if (c.rfind("bot:speed:", 0) == 0) { const int i = std::stoi(c.substr(10)); on = botSet_.speed == i; label = std::to_string(i) + "x"; }
        else if (c.rfind("bot:char:", 0) == 0) {
            const std::string id = c.substr(9);
            on = botSet_.character == id;
            for (const CharChoice& cc : kChars) if (id == cc.id) label = cc.label;
        }
        else if (c.rfind("bot:power:", 0) == 0) { const size_t i = std::stoul(c.substr(10)); on = static_cast<size_t>(botSet_.power) == i; label = kBotPowers[i].label; }
        else if (c == "bot:tries-") label = "-";
        else if (c == "bot:tries+") label = "+";
        else if (c.rfind("bot:mv:", 0) == 0) {
            const std::string m = c.substr(7);
            on = m == "run" ? botSet_.run : m == "stomp" ? botSet_.stomp : m == "swim" ? botSet_.swim : m == "vines" ? botSet_.vines : m == "pipes" ? botSet_.pipes : botSet_.doors;
            label = m == "run" ? "Run" : m == "stomp" ? "Jump enemies" : m == "swim" ? "Swim" : m == "vines" ? "Climb vines" : m == "pipes" ? "Use pipes" : "Use doors";
        }
        else if (c == "bot:show:path") { on = botSet_.showPath; label = "Show path"; }
        else if (c == "bot:show:ghost") { on = botSet_.ghost; label = "Ghost"; }
        else if (c == "bot:check") { label = "Can this be beaten?"; big = true; on = true; }
        else if (c == "bot:watch") { label = "Watch bot play"; big = true; }
        else if (c == "bot:close") { label = "Close"; big = true; }
        const float rad = h.rc.h / 2.0f;
        if (big && on) kit::roundFill(r_, F(h.rc), rad, hover ? kit::mix(K().accent, K().text, 0.15f) : K().accent);
        else kit::roundFill(r_, F(h.rc), rad, on ? kit::mix(K().bg, K().accent, 0.28f) : hover ? K().hover : K().button);
        if (on && !big) kit::roundFrame(r_, F(h.rc), rad, 1.0f, K().accent);
        kit::textMid(r_, kit::fit(label, kSmall, h.rc.w - 4.0f), h.rc.x + h.rc.w / 2.0f, static_cast<float>(h.rc.y), static_cast<float>(h.rc.h), kSmall,
                     big && on ? K().accentText : K().text, kit::Align::Center, on || big ? kit::Weight::Bold : kit::Weight::Regular);
    }
    // the tries number sits between - and +
    {
        const UiRect t = {w.x + 78 + 18 + 3, w.y + 26 + 4 * kRow, 30, kRow - 3};
        kit::textMid(r_, std::to_string(botSet_.tries), t.x + t.w / 2.0f, static_cast<float>(t.y), static_cast<float>(t.h), kTxt, K().text, kit::Align::Center, kit::Weight::Bold);
        kit::textMid(r_, "each try uses different jump timings", static_cast<float>(t.x + t.w + 3 + 18 + 6), static_cast<float>(t.y), static_cast<float>(t.h), kTiny, K().textDim);
    }
    // the last answer
    const int ly = w.y + w.h - 26 - 14;
    if (botRes_.verdict) {
        const bool ok = botRes_.verdict == 1;
        kit::textMid(r_, kit::fit("Last check: " + botRes_.text, kSmall, w.w - 20.0f), w.x + 10.0f, static_cast<float>(ly), 12, kSmall, ok ? K().ok : K().warn);
    } else {
        kit::textMid(r_, "Pick the settings, then press a button below.", w.x + 10.0f, static_cast<float>(ly), 12, kSmall, K().textDim);
    }
}

void Editor::botPress(const std::string& id) {
    if (id.rfind("bot:skill:", 0) == 0) botSet_.skill = std::clamp(std::stoi(id.substr(10)), 0, 2);
    else if (id.rfind("bot:speed:", 0) == 0) botSet_.speed = std::stoi(id.substr(10));
    else if (id.rfind("bot:char:", 0) == 0) botSet_.character = id.substr(9);
    else if (id.rfind("bot:power:", 0) == 0) botSet_.power = std::clamp(std::stoi(id.substr(10)), 0, static_cast<int>(kBotPowers.size()) - 1);
    else if (id == "bot:tries-") botSet_.tries = std::max(1, botSet_.tries - 1);
    else if (id == "bot:tries+") botSet_.tries = std::min(8, botSet_.tries + 1);
    else if (id == "bot:mv:run") botSet_.run = !botSet_.run;
    else if (id == "bot:mv:stomp") botSet_.stomp = !botSet_.stomp;
    else if (id == "bot:mv:swim") botSet_.swim = !botSet_.swim;
    else if (id == "bot:mv:vines") botSet_.vines = !botSet_.vines;
    else if (id == "bot:mv:pipes") botSet_.pipes = !botSet_.pipes;
    else if (id == "bot:mv:doors") botSet_.doors = !botSet_.doors;
    else if (id == "bot:show:path") botSet_.showPath = !botSet_.showPath;
    else if (id == "bot:show:ghost") botSet_.ghost = !botSet_.ghost;
    else if (id == "bot:check") botStart(false);
    else if (id == "bot:watch") botStart(true);
    else if (id == "bot:close") botOpen_ = false;
    if (id == "bot:check" || id == "bot:watch" || id == "bot:close") sfx(UiSfx::Ok);
    else sfx(UiSfx::Tab);
}

bool Editor::handleBotEvent(const SDL_Event& e) {
    if (e.type == SDL_KEYDOWN) {
        if (e.key.keysym.sym == SDLK_ESCAPE) botOpen_ = false;
        return true;
    }
    if (e.type == SDL_MOUSEMOTION) { mouseX_ = e.motion.x; mouseY_ = e.motion.y; return true; }
    if (e.type != SDL_MOUSEBUTTONDOWN || e.button.button != SDL_BUTTON_LEFT) return true;
    const int x = e.button.x, y = e.button.y;
    if (!botRect().contains(x, y)) { botOpen_ = false; return true; }
    for (const DockHit& h : botHits())
        if (h.rc.contains(x, y)) { botPress(h.cmd); break; }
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
    ctx_.open = false;
    const int editStage = viewer_.stage();
    if (editStage != 0) switchStage(0);
    botRun_ = BotRun{};
    botRun_.kind = watch ? BotRun::Kind::Watch : BotRun::Kind::Check;
    botRun_.editStage = editStage;
    botRun_.character = viewer_.chosenCharacter();
    botSet_.tries = std::clamp(botSet_.tries, 1, 8);
    viewer_.setCharacter(botSet_.character);
    togglePlaytest(false);  // the normal play-test entry: from the TEST flag, else the START point
    if (!watch) {
        fx_.clear();  // no circle: the check runs at once
        Audio::get().setSeMuted(true);
    } else if (botSet_.speed >= 2) {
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
    const int steps = check ? 1000000 : std::clamp(botSet_.speed, 1, 4);
    const float levelW = static_cast<float>(viewer_.level().widthTiles * Level::kTileSize);
    for (int i = 0; i < steps; ++i) {
        if (check && (i & 63) == 63 && std::chrono::duration<double, std::milli>(Clock::now() - t0).count() > 12.0) break;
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
        switch (viewer_.takeEvent()) {
            case LevelViewer::Event::Cleared: botEndAttempt(true, false); return;
            case LevelViewer::Event::Died: case LevelViewer::Event::TimeUp: case LevelViewer::Event::GameOver: botEndAttempt(false, true); return;
            default: break;
        }
        if (r.tick >= kMaxTicks || r.idle >= kIdleTicks) { botEndAttempt(false, false); return; }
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
        } else why = LevelBot::stuckCause(viewer_, r.curPX, r.curPY);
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
