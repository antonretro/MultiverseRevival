// LevelViewer: "batch 3 & batch 4" objects:
//   Events & Maze: Enemy Generator (6012), Object Generator (6035), Bowser Fire Generator (6004), Loop Handler (6014), Loop Flag (6015), Camera Boundary (6053).
//   Stops & Finishes: Enemy Stop (1017), Goal Box (6028), Magic Orb (2050).
//   Interactive Gizmos: Conveyor Belt (6030), Cannon (6024), Cannon Ball (3037), Skewer (3045), Burner (6033), Banzai Bill Blaster (6054), Banzai Bill (3069), Message Block (1022).
//   Decorations & Switches: Animated Pixel Art (6044), Pixel Art Wall (6063), Magnet (6059), Crate (6065), Music Block Tuner (6061), On/Off Button (6062), Wind (6038), Rain (6039).
//   Items & Blocks: POW Block (6026, 6047, 6048), Light Block (6041), Weird Mushroom (2026, 2103).
//   Bosses: Bowser Jr. (3032), Boom Boom (3042), Dry Bowser (3082).
//   Extended Enemies: Wiggler (3039), Bob-omb (3022), Boo (3033), Stretch (3044), Eerie (3085), Monty Mole (3035), Rocky Wrench (3036), Magikoopa (3041), Fish Bone (3034), Rex (3083), Chargin' Chuck (3031), RugbyBall (3076), Boulder (3075), Pokey (3080).
//   Custom Enemy (3068): built from the level's CustomEnemyTemplate, every key run (game/objects/CustomEnemy.h; the level side is LevelViewerCustomEnemy.cpp).
//   Classic Variants: Goombrat (3060), Goombud (3074), Aggressive Piranha (3051), Jumping Piranha (3084).
//   Vehicles & Helmets: Yoshi (8001, 8005, 8006, 8007), Shoe (8004), Clown Car (8003), Buzzy Helmet (9001), Spiny Helmet (9002).
//   NPCs: NonPlayerCharacter (6032), NPC PixelArt (6052).
#include "game/editor/Palette.h"
#include "game/states/LevelViewer.h"
#include "game/objects/HitRules.h"
#include "game/objects/PipePlant.h"
#include "game/ui/LevelText.h"
#include "game/ui/MessageBox.h"
#include <SDL.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include "engine/audio/Audio.h"
#include "engine/platform/Vfs.h"
#include "engine/platform/Window.h"
#include "engine/render/TextureCache.h"
#include "engine/ui/Kit.h"
#include "game/render/LightMask.h"
#include "game/ui/DialoguePacing.h"

namespace mvr {

namespace {
// True when `dir`'s Vehicle.png has Yoshi pixels where Vehicle.sprite puts body frame 8 and head frame 14 (NSMBU's
// sheet lists those frames but the picture holds only Lakitu's cloud there).
bool vehicleHasYoshi(const std::string& dir, const SpriteSheet& sheet) {
    if (sheet.frames.size() <= 24) return false;
    SDL_Surface* raw = vfs::loadSurface((std::filesystem::path(dir) / ((sheet.image.empty() ? std::string("Vehicle") : sheet.image) + ".png")).string());
    if (!raw) return false;
    SDL_Surface* s = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_RGBA32, 0);
    SDL_FreeSurface(raw);
    if (!s) return false;
    auto opaque = [&](const SpriteFrame& f) {
        for (int y = std::max(0, f.y); y < std::min(s->h, f.y + f.h); ++y)
            for (int x = std::max(0, f.x); x < std::min(s->w, f.x + f.w); ++x)
                if (static_cast<const uint8_t*>(s->pixels)[y * s->pitch + x * 4 + 3] > 0) return true;
        return false;
    };
    const bool ok = opaque(sheet.frames[8]) && opaque(sheet.frames[14]);
    SDL_FreeSurface(s);
    return ok;
}
// The styles whose Yoshi stands in when a style has none, nearest look first: the HD NSMB family borrows the NSMB Wii /
// NSMB R / NSMB one, every other style the SMW one (ours; the original has a Yoshi in every sheet it uses).
std::vector<std::string> yoshiFamily(const std::string& style) {
    std::string u;
    for (const char c : style) u += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    if (u.find("NSMB") != std::string::npos || u == "SMO" || u == "SMBS") return {"NSMBWii", "NSMBR", "NSMB", "SMW"};
    return {"SMW", "SMWv3", "NSMB"};
}
// The 8-bit (NES) styles whose own Yoshi is the shared Demo 2.1 V_Yoshi sheets (Resources/Sprite/V_Yoshi*.png: an NES Yoshi,
// the art the Demo 2.1 SMB style draws [C sheet names D:28702-28711; that the default style reads them from Resources/Sprite
// is [I]]). They must not borrow the SMW family's 16-bit two-part Yoshi: Anthony's shot 13 (b6-smb1fix) was that SMW Yoshi
// under an 8-bit Mario, its body hidden by the rider and the tongue (placed for the V_Yoshi mouth, y - 10) hanging below
// the raised SMW head.
bool nesYoshiStyle(const std::string& style) {
    std::string u;
    for (const char c : style) u += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return u.empty() || u == "SMB" || u == "SMBLL" || u == "SMB1E";
}
}  // namespace

bool LevelViewer::yoshiVehicleArt(const SpriteSheet*& sheet, SDL_Texture*& tex) {
    sheet = nullptr;
    tex = nullptr;
    const std::string key = level_.gameTheme + "|" + level_.theme;
    if (key != yoshiArtKey_) {
        yoshiArtKey_ = key;
        yoshiArtDir_.clear();
        std::vector<std::string> dirs = styleSpriteDirs_;
        // SMB1 / NES (raw or resolved style): 2.1's own folders only, never the SMW family's 16-bit Yoshi (the baby was SMW art).
        const bool nes = nesYoshiStyle(level_.gameTheme) || nesYoshiStyle(catalog_.real(level_.gameTheme, level_.theme).style);
        for (const std::string& fam : nes ? std::vector<std::string>{} : yoshiFamily(level_.gameTheme))
            for (const std::string& root : dataDirs_) dirs.push_back((std::filesystem::path(root) / "Resources" / "GameThemes" / fam / "Sprite").string());
        if (nes) for (const std::string& d : spriteDirs_) if (vfs::exists(std::filesystem::path(d) / "V_Yoshi.sprite")) dirs.push_back(d);  // 2.1's Resources/Sprite first
        for (const std::string& d : spriteDirs_) dirs.push_back(d);
        for (const std::string& d : dirs) {
            if (!vfs::exists(std::filesystem::path(d) / "Vehicle.sprite")) continue;
            SpriteSheet s;
            try { s = loadSprite(d, "Vehicle"); } catch (...) { continue; }
            if (vehicleHasYoshi(d, s)) { yoshiArtDir_ = d; break; }
        }
    }
    if (yoshiArtDir_.empty()) return false;
    const std::string wkey = "yoshi|" + yoshiArtDir_;
    auto it = wideSheets_.find(wkey);
    if (it == wideSheets_.end()) {
        WideSheet w;
        try { w.sheet = loadSprite(yoshiArtDir_, "Vehicle"); } catch (...) {}
        w.tex = std::make_unique<TextureCache>(renderer_);
        w.tex->setHd(hdTextures_);
        w.tex->setSearchPaths({yoshiArtDir_});
        it = wideSheets_.emplace(wkey, std::move(w)).first;
    }
    WideSheet& w = it->second;
    sheet = &w.sheet;
    tex = w.tex->get(w.sheet.image.empty() ? std::string("Vehicle") : w.sheet.image);
    return tex != nullptr && w.sheet.frames.size() > 24;
}

// Message Blocks, signs / NPCs and the princess's thanks share one box (game/ui/MessageBox.h): style by the level's game
// style, placed away from Mario, a tail to the source (sx, sy on screen; -1 = none), popping in when `owner` first shows.
void LevelViewer::drawLevelMessage(const void* owner, const std::string& text, int sx, int sy, bool prompt, DialogueView::Kind kind,
                                   std::string speaker, bool blocking) {
    // Only queued here: flushLevelMessage() at the very end of render() hands it to the UI pass (the kit box, drawn above
    // every layer, enemy, Mario and the darkness mask), or draws the Classic pixel box there.
    pendingMsg_ = {true, owner, fillTextTokens(text), sx, sy, prompt, kind, std::move(speaker), blocking};
}

std::string LevelViewer::fillTextTokens(const std::string& text) const {
    if (text.find_first_of("{$") == std::string::npos) return text;  // tokens, or '$' (the coin icon)
    DialogueTokens t;
    t.name = costume_ >= 0 ? std::string(costume::name(costume_)) : character_;  // the costume's own name, as the demo [C]
    t.userName = playerName_.empty() ? std::string("Player") : playerName_;
    t.fps = 60.0;  // the game's fixed tick rate (ours: the demo showed its measured frame rate)
    t.spriteCount = static_cast<int>(enemies_.size() + items_.size());
    return fillDialogueTokens(text, t);
}

void LevelViewer::flushLevelMessage() {
    classicText_.lines.clear();
    if (!pendingMsg_.on) {
        dlg_.on = false;
        return;
    }
    const PendingMessage m = pendingMsg_;
    pendingMsg_.on = false;
    if (m.owner != msgOwner_ || tick_ > msgSeenTick_ + 2) {  // a new box, or the same one shown again: from its first page
        msgOwner_ = m.owner;
        msgOpenTick_ = tick_;
        dlgTw_.reset();
        dlgPages_ = 1;
        dlgPageChars_ = 1 << 20;  // until the UI has laid it out, nothing counts as fully typed
        dlgPageText_.clear();
        dlgPageFlags_.clear();
        dlgShake_ = 0;
        dlgReleased_ = false;
    }
    msgSeenTick_ = tick_;
    const size_t revealed = static_cast<size_t>(std::max(0, dlgTw_.reveal));
    if (classicDialogue_) {  // Options > Menu look: Classic: the Beta 4 pixel box in the world pass, typed out, one page
        dlg_.on = false;
        dlg_.kind = m.kind;  // not drawn, but the typewriter's pace follows the speaker
        dlg_.speaker = m.speaker;
        dlg_.effect = m.effect;
        dlgPages_ = 1;
        const std::string text = stripDialogueTags(m.text);  // the pixel box has no effects: {shake}..{/} tags never show as text
        dlgPageChars_ = static_cast<int>(text.size());
        dlgPageText_ = text;  // the original's stops look at it (Classic has no emphasis / line-end flags)
        dlgPageFlags_.clear();
        MessageBoxParams p;
        p.screenW = screenLayout().worldW;
        p.screenH = screenLayout().worldH;
        p.playerY = playing_ ? static_cast<int>(player_.y() - camY_) - 16 : -1;
        p.sourceX = m.sx;
        p.sourceY = m.sy;
        p.openFrames = static_cast<int>(tick_ - msgOpenTick_);
        p.reduceMotion = reduceMotion_;
        size_t cut = std::min(text.size(), revealed);
        while (cut > 0 && cut < text.size() && (static_cast<unsigned char>(text[cut]) & 0xC0) == 0x80) --cut;  // whole characters (the coin)
        const std::string shown = m.blocking ? text.substr(0, cut) : text;
        p.prompt = m.prompt && (!m.blocking || revealed >= text.size());
        p.tick = static_cast<int>(tick_);
        if (!m.wordWrap) p.maxTextWidth = 1 << 16;  // WordWrap off: only the text's own new lines break it
        const BitmapFont& font = !m.proportional && speechFontMono_.loaded() ? speechFontMono_ : speechFont_;
        // Beta 6 #29 (Anthony: "make sure the text is smooth as well"): where a world pixel is 2+ screen pixels the text leaves
        // the world's pixel grid and the UI pass draws it smooth on the same lines (the 3DS's 1:1 screen keeps the pixel font).
        std::vector<MessageBoxParams::Line> lines;
        const bool smoothText = screenLayout().worldPx >= 2.0 && kit::smoothTextAvailable();
        if (smoothText) p.textOut = &lines;
        const MessageBoxStyle st = messageBoxStyle(level_.gameTheme);
        if (font.loaded()) drawMessageBox(renderer_, *textures_, font, shown, st, p);
        classicText_.argb = st.text;
        classicText_.outline = st.outline;
        for (const MessageBoxParams::Line& l : lines) classicText_.lines.push_back({l.text, l.x, l.y, l.w});
        return;
    }
    dlg_.on = true;
    dlg_.kind = m.kind;
    dlg_.speaker = m.speaker;
    dlg_.text = m.text;
    dlg_.srcX = m.sx;
    dlg_.srcY = m.sy;
    dlg_.blocking = m.blocking;
    dlg_.page = dlgTw_.page;
    dlg_.reveal = m.blocking ? dlgTw_.reveal : 1 << 20;
    dlg_.openTicks = static_cast<int>(tick_ - msgOpenTick_);
    dlg_.style = level_.gameTheme;
    dlg_.textScale = m.textScale;
    dlg_.wordWrap = m.wordWrap;
    dlg_.effect = m.effect;  // TextEffect (DialogueBox.h)
    // Beta 6 #29: the name / portrait hop as a page starts, the pop of the last letters, the shake, emphasis words, the portrait.
    dlg_.pageTicks = m.blocking ? dlgTw_.pageTicks : static_cast<int>(tick_ - msgOpenTick_);
    dlg_.idleTicks = m.blocking ? dlgTw_.idle : 1 << 20;
    dlg_.shake = static_cast<float>(dlgShake_) / 8.0f;
    dlg_.charTicks = dlgpace::voiceFor(static_cast<int>(m.kind), m.speaker, false).charTicks;
#ifdef __WII__
    dlg_.emphasis = false;  // the Wii keeps the smooth text but skips the per-letter pop and the box shake (speed)
#else
    dlg_.emphasis = m.effect == static_cast<int>(TextEffect::Typewriter);
#endif
    dlg_.portrait = m.portrait;
    dlg_.portraitX = m.portraitSrc.x;
    dlg_.portraitY = m.portraitSrc.y;
    dlg_.portraitW = m.portraitSrc.w;
    dlg_.portraitH = m.portraitSrc.h;
    dlg_.portraitFlip = m.portraitFlip;
    dlg_.playerX = playing_ ? static_cast<int>(player_.x() - camX_) : -1;  // the bubble keeps off Mario (variant 3)
    dlg_.playerY = playing_ ? static_cast<int>(player_.y() - camY_) : -1;
}

bool LevelViewer::dialogueBlocking() const {
    if (messagePopupOpen()) return true;
    return std::any_of(b3_.npcs.begin(), b3_.npcs.end(), [](const NonPlayerCharacter& n) { return n.isTalking() && !n.message().empty(); });
}

// While a box waits for you (a Message Block's popup, GameStateMessageBlock; an NPC's talk, GameStateNpcTalk [C]) play
// waits. The text types out with the style's "Text" sound (game/ui/DialoguePacing.h): Classic at the original's pace (v7.8
// [C]: a Message Block 1 character every 5 frames, 25 after "."; an NPC / sign every 2 frames, 10 after "." "," "!"), Modern
// with each speaker's own voice (pace, stops after . ! ? , and line ends, a pitched blip at most every few ticks, a shake on
// ALL-CAPS / "!" words). Holding the button types one per frame. A press (a fresh Jump / A, Enter, a click or a tap) shows the
// whole page, then the next page; the last one closes it (Anthony, docs/QUEUE.md item 51; the original waits for the end of
// the text, then closes on the press).
void LevelViewer::tickDialogue() {
    const bool press = (input_.jump && !msgJumpHeld_) || dlgClick_;
    if (!input_.jump) dlgReleased_ = true;  // the jump that hit the block does not count as holding
    const bool held = input_.jump && msgJumpHeld_ && dlgReleased_;
    dlgClick_ = false;
    msgJumpHeld_ = input_.jump;
    if (dlgShake_ > 0) --dlgShake_;
    const int kind = static_cast<int>(dlg_.kind);
    const dlgpace::Voice voice = dlgpace::voiceFor(kind, dlg_.speaker, classicDialogue_);
    const dlgpace::Page page{&dlgPageText_, &dlgPageFlags_, dlgPageChars_, dlgPages_};
    const bool instant = dlg_.effect == static_cast<int>(TextEffect::Instant);
    const dlgpace::Step s = dlgTw_.tick(voice, kind, page, press, held, instant, classicDialogue_);
    // VoiceType / VoiceOctave (6032; FUN_006321e0 -> FUN_0060be00) [C]: every letter sounds as a note, letter code % 48 semitones,
    // plus whole octaves; space , . and line ends are silent. The original plays it on MIDI instrument VoiceType; we have no
    // instruments, so the talk sound itself is tuned to that melody (ours).
    const NonPlayerCharacter* voiced = nullptr;
    for (const NonPlayerCharacter& n : b3_.npcs)
        if (n.isTalking() && n.voiceType() >= 0) voiced = &n;
    if (voiced) {
        if (s.typed >= 0 && s.typed < static_cast<int>(dlgPageText_.size()))
            if (const int pct = NonPlayerCharacter::voicePitch(dlgPageText_[static_cast<size_t>(s.typed)], voiced->voiceOctave()); pct > 0)
                playSEPitched("Text", pct);
    } else if (s.blip) {
        if (classicDialogue_) playSE("Text");
        else playSEPitched("Text", voice.pitchPct);
    }
#ifndef __WII__  // the Wii: no box shake (speed)
    if (s.emphasis && !reduceMotion_) dlgShake_ = 8;
#endif
    if (s.action == dlgpace::Action::NextPage) {
        dlgPageChars_ = 1 << 20;  // until the UI lays the new page out
        dlgPageText_.clear();
        dlgPageFlags_.clear();
    } else if (s.action == dlgpace::Action::Close) {
        closeDialogue();
    }
}

bool LevelViewer::showFirstDialogueForShots() {
    for (size_t i = 0; i < b3_.npcs.size(); ++i) {
        if (b3_.npcs[i].message().empty()) continue;
        const float x = b3_.npcs[i].x(), y = b3_.npcs[i].y();
        // MVR_SHOT_DLG_SIDE=left / right (dialogue proof shots): Mario starts 120 px right / left of the speaker, so the
        // camera puts the speaker on the left / right of the screen.
        const char* side = std::getenv("MVR_SHOT_DLG_SIDE");
        const float off = !side ? -40.0f : (side[0] == 'l' || side[0] == 'L') ? 120.0f : -120.0f;
        startPlaytest(std::max(8.0f, x + off), y);
        if (i < b3_.npcs.size()) b3_.npcs[i].startTalk();
        // MVR_SHOT_INVINCIBLE=<ticks> (blink proof shots, Beta 6): the talk opens during the after-hit invincibility (3 = an
        // "off" blink frame).
        if (const char* inv = std::getenv("MVR_SHOT_INVINCIBLE")) invincibleTicks_ = std::max(0, std::atoi(inv));
        return true;
    }
    for (size_t i = 0; i < b3_.messageBlocks.size(); ++i) {
        if (b3_.messageBlocks[i].message().empty()) continue;
        const MessageBlock& mb = b3_.messageBlocks[i];
        startPlaytest(static_cast<float>(mb.tileX() * 16 + 8), static_cast<float>((mb.tileY() + 4) * 16));
        if (i < b3_.messageBlocks.size()) b3_.messageBlocks[i].bonkFromBelow();
        return true;
    }
    return false;
}

void LevelViewer::closeDialogue() {
    for (MessageBlock& mb : b3_.messageBlocks) mb.closePopup();
    for (NonPlayerCharacter& n : b3_.npcs)
        if (n.isTalking()) n.finishTalk();
    dlgTw_.reset();
    dlgPages_ = 1;
    dlgPageChars_ = 1 << 20;  // the next box starts untyped even before the UI lays it out (tests, a box with no frame drawn)
    dlgPageText_.clear();
    dlgPageFlags_.clear();
    dlgShake_ = 0;
    dlgReleased_ = false;
    swallowJump_ = true;  // the closing press does not make Mario jump
}
static constexpr int T = Level::kTileSize;

bool enemyKind(int type, Enemy::Kind& kind);  // LevelViewer.cpp: the enemies the game can make

bool LevelViewer::isBatch3Object(const std::string& group, int type) {
    if (group == "MapObject") return type == 1017 || type == 1022;
    if (group == "Enemy") {
        return type == 3039 || type == 3022 || type == 3045 || type == 3037 ||
               type == 3032 || type == 3042 || type == 3082 || type == 3033 ||
               type == 3044 || type == 3085 || type == 3035 || type == 3036 ||
               type == 3041 || type == 3034 || type == 3083 || type == 3031 ||
               type == 3076 || type == 3075 || type == 3080 || type == 3068 ||
               type == 3060 || type == 3074 || type == 3051 || type == 3084 || type == 3069;
    }
    if (group == "Item") {
        return type == 6026 || type == 6047 || type == 6048 || type == 6041 ||
               type == 2050 || type == 2026 || type == 2103;
    }
    if (group == "Vehicle") {
        return type == 8001 || type == 8005 || type == 8006 || type == 8007 ||
               type == 8004 || type == 8003;
    }
    if (group == "Helmet") {
        return ShellHelmet::supported(type);
    }
    return group == "EventObject" && (type == 6012 || type == 6035 || type == 6004 || type == 6014 ||
                                      type == 6015 || type == 6028 || type == 6030 || type == 6024 ||
                                      type == 6026 || type == 6047 || type == 6048 || type == 6041 ||
                                      type == 6032 || type == 6052 || type == 6053 || type == 6033 ||
                                      type == 6054 || type == 6044 || type == 6063 || type == 6059 ||
                                      type == 6065 || type == 6061 || type == 6062 || type == 6038 ||
                                      type == 6039 || type == 2050);
}

// Demo 2.1's POW (FUN_004d1c30 + the stage quake FUN_005836d0 case 5) [C]: what the POW's box grown by 16 px touches is
// knocked out; then every enemy on screen that stands on something (vf 0x408) is knocked out for the combo score
// (FUN_005cb060), airborne ones are not; coins on screen fall.
void LevelViewer::powQuake(float x, float feetY) {
    playSE("Cannon");
    b3_.quakeTimer = 24;  // the POW's state lasts 0x18 ticks [C]
    const float l = static_cast<float>(camX_), t = static_cast<float>(camY_);
    const float r = l + screenLayout().worldW, b = t + screenLayout().worldH;
    const auto onScreen = [&](float ex, float ey) { return ex > l - 8.0f && ex < r + 8.0f && ey > t && ey < b + 16.0f; };
    int combo = 0;
    for (Enemy& e : enemies_) {
        if (!e.active() || e.state() == Enemy::State::Gone) continue;
        const bool touched = std::fabs(e.x() - x) < 32.0f && e.y() > feetY - 32.0f && e.y() < feetY + 32.0f;
        if (!touched && !(e.standing() && onScreen(e.x(), e.y()))) continue;
        e.knockAway(x);
        const int points = PowBlock::comboScore(combo++);
        score_ += points;
        if (points == 10000) { ++lives_; playSE("1UP"); }
    }
    for (Item& it : items_)
        if (it.state() == Item::State::Active && onScreen(it.x(), it.y())) it.shakeLoose();
}

// 6059 Magnet, Demo 2.1 FUN_00591a00 (stage setup) [C]: every enemy and crate whose box touches a magnet's hold box gets
// "HeldByMagnet" (state 0x8a), then the magnets are gone (not drawn in play). Mario is never held. Items would be held too
// in 2.1 (their vf 0x468 says yes); no level puts one on a magnet, so ours does not hold items [I].
void LevelViewer::holdByMagnets() {
    std::vector<std::pair<float, float>> magnets;
    for (const StageGizmo& g : b3_.gizmos)
        if (g.type == 6059) magnets.emplace_back(g.x, g.y);
    if (magnets.empty()) return;
    auto held = [&](float l, float t, float r, float b) {
        for (const auto& [mx, my] : magnets)
            if (StageGizmo::magnetHolds(mx, my, l, t, r, b)) return true;
        return false;
    };
    for (Enemy& e : enemies_) {
        const float hw = e.halfWidth();
        if (held(e.x() - hw, e.y() - e.height() + 1.0f, e.x() + hw - 1.0f, e.y())) e.holdByMagnet();
    }
    for (StageGizmo& c : b3_.gizmos)
        // 2.1 box (FUN_00483ed0): X - w/2 .. X + w/2 - 1, Y - h + 1 .. Y with X the centre, Y the bottom (c.y + h here).
        if (c.type == 6065 && held(c.x, c.y + 1.0f, c.x + c.width() - 1.0f, c.y + c.height())) {
            c.magnetHeld = true;
            c.magnetHp = c.crateHp;
        }
}

void LevelViewer::spawnBatch3() {
    b3_.reset();
    // Level keys are numbers or booleans (the shipped maps store Ignited / Winged / IsAnger / CanFire / CanThrowHammer / PowerUp
    // as true / false): a boolean reads as 1 / 0. It used to read only numbers, so every boolean key fell back to its default.
    auto num = [](const nlohmann::json& o, const char* key, int def) {
        auto f = o.find(key);
        if (f == o.end()) return def;
        if (f->is_boolean()) return f->get<bool>() ? 1 : 0;
        if (!f->is_number()) return def;
        // Clamped before the cast: a double outside int (an internet level) is undefined behaviour in static_cast<int>.
        const double d = f->get<double>();
        return d != d ? def : static_cast<int>(std::clamp(d, -1.0e9, 1.0e9));
    };
    auto str = [](const nlohmann::json& o, const char* key, const char* def) {
        auto f = o.find(key);
        return f != o.end() && f->is_string() ? f->get<std::string>() : std::string(def);
    };

    if (auto it = level_.raw.find("MapObject"); it != level_.raw.end() && it->is_array()) {
        for (const auto& o : *it) {
            if (!o.is_object()) continue;
            const int type = o.value("Type", 0);
            if (type == 1017) {
                b3_.enemyStops.emplace_back(num(o, "X", 0), num(o, "Y", 0), num(o, "Width", 1), num(o, "Height", 1));
            } else if (type == 1022) {
                b3_.messageBlocks.emplace_back(num(o, "X", 0), num(o, "Y", 0), unescapeLevelText(str(o, "Message", "")));  // "\n" [C]
                b3_.messageBlocks.back().setEffect(num(o, "MVRTextEffect", 0));
            }
        }
    }

    // 3068: the template list is the open stage's own, then the main stage's (a sub-stage's objects name templates the level keeps
    // with the main stage) [I]. Kept as one shared list for the enemies' transforms.
    {
        nlohmann::json merged = nlohmann::json::array();
        auto addList = [&merged](const nlohmann::json& raw) {
            if (!raw.is_object()) return;
            if (auto ct = raw.find("CustomEnemyTemplate"); ct != raw.end() && ct->is_array())
                for (const auto& t : *ct) merged.push_back(t);
        };
        addList(level_.raw);
        if (stage_ != 0) addList(mainStage_.raw);
        b3_.customTemplates = std::make_shared<const nlohmann::json>(std::move(merged));
    }
    const nlohmann::json* customTemplates = b3_.customTemplates.get();

    if (auto it = level_.raw.find("Enemy"); it != level_.raw.end() && it->is_array()) {
        for (const auto& o : *it) {
            if (!o.is_object()) continue;
            const int type = o.value("Type", 0);
            const float x = static_cast<float>(pipeplant::centredX(level_.raw, o)), y = static_cast<float>(o.value("Y", 0.0));
            if (isHiddenInContainerBlock(x, y, type)) continue;  // #53: inside ?/brick block
            switch (type) {
                case 3037: b3_.cannons.push_back(Cannon::placedBall(x, y, num(o, "Direction", 0))); break;
                case 3039: b3_.wigglers.emplace_back(x, y, num(o, "IsAnger", 0) != 0); break;
                case 3022: b3_.bobombs.emplace_back(x, y, num(o, "Ignited", 0) != 0); break;
                case 3045: b3_.skewers.emplace_back(x, y, num(o, "Direction", 0), num(o, "Length", 6)); break;  // no key = Direction 0 (Down), [C] Demo 2.1 data
                case 3032:
                    b3_.bowserJrs.emplace_back(x, y);
                    b3_.bowserJrs.back().setAttacks(num(o, "CanFire", 1) != 0, num(o, "CanThrowHammer", 0) != 0, num(o, "PowerUp", 0) != 0);
                    break;
                case 3042: b3_.boomBooms.emplace_back(x, y, num(o, "Winged", 0) != 0, num(o, "PowerUp", 0) != 0); break;
                case 3082:  // Dry Bowser: the Bowser class, bones as hammers, fire breath [guess]
                    b3_.dryBowsers.emplace_back(x, y, true, true, false, 8, true, 3082u);
                    b3_.dryBowsers.back().setLevelBottom(static_cast<float>(level_.heightTiles * T));
                    break;
                case 3033:
                    if (num(o, "CirclingBuddies", 0) != 0) {  // ring of 10, 30 degrees apart (ExtendedEnemies.h)
                        for (int i = 0; i < 10; ++i) b3_.boos.emplace_back(x, y, num(o, "Winged", 0) != 0, i * 30.0f);
                    } else b3_.boos.emplace_back(x, y);
                    break;
                case 3044: b3_.stretches.emplace_back(x, y); break;
                case 3085: b3_.eeries.emplace_back(x, y, static_cast<int>(num(o, "MoveType", 0)), static_cast<int>(num(o, "Direction", 0)), num(o, "Winged", 0) != 0); break;
                case 3035: b3_.montyMoles.emplace_back(x, y, num(o, "Winged", 0) != 0); break;  // Winged: the hopping mole [C]
                case 3036: b3_.rockyWrenches.emplace_back(x, y); break;
                case 3041: b3_.magikoopas.emplace_back(x, y); break;
                case 3034: b3_.fishBones.emplace_back(x, y, num(o, "Winged", 0) != 0); break;
                case 3083: b3_.rexes.emplace_back(x, y, true, num(o, "IsSquished", 0) != 0); break;
                case 3031:  // properties: Demo 2.1 FUN_0049e7a0 (PowerUp, Winged, SubType, BallMaxCount, BallFrequency) [C]
                    b3_.chucks.emplace_back(x, y, num(o, "SubType", 0), num(o, "Winged", 0) != 0, num(o, "PowerUp", 0) != 0,
                                            num(o, "BallMaxCount", 3), num(o, "BallFrequency", 2));
                    b3_.chucks.back().setBallAliveTime(num(o, "BallAliveTime", 10));
                    break;
                case 3076: b3_.rugbyBalls.emplace_back(x, y); break;
                case 3075: b3_.boulders.emplace_back(x, y, static_cast<int>(num(o, "InitialDirection", 0))); break;
                case 3080: b3_.pokeys.emplace_back(x, y, num(o, "Length", PokeyEnemy::kDefaultSegments)); break;
                case 3069: b3_.banzaiBills.emplace_back(x, y); break;
                case 3060:
                case 3074:
                case 3051:
                case 3084:
                    b3_.variants.emplace_back(type, x, y);
                    b3_.variants.back().big = num(o, "PowerUp", 0) != 0;  // the big (2x) enemy, as Enemy::setBig (bug #75)
                    break;
                case 3068: {
                    // The pictures (Texture) are read here when Batch 2 did not read them; drawn by drawCustomEnemyArt.
                    if (b2_.images.empty()) {
                        auto texList = [&](const nlohmann::json& raw) {
                            if (!b2_.images.empty() || !raw.is_object()) return;
                            if (auto tx = raw.find("Texture"); tx != raw.end() && tx->is_array()) {
                                b2_.setImages(loadPixelArtImages(*tx));
                            }
                        };
                        texList(level_.raw);
                        if (stage_ != 0) texList(mainStage_.raw);
                    }
                    b3_.customEnemies.emplace_back(x, y, resolveCustomEnemy(o, customTemplates), b3_.customTemplates);
                    b3_.customEnemies.back().setArtFlip(o.value("FlipH", false), o.value("FlipV", false));
                    break;
                }
                default: break;
            }
        }
    }

    if (auto it = level_.raw.find("Vehicle"); it != level_.raw.end() && it->is_array()) {
        for (const auto& o : *it) {
            if (!o.is_object()) continue;
            const int type = o.value("Type", 0);
            const float x = static_cast<float>(o.value("X", 0.0)), y = static_cast<float>(o.value("Y", 0.0));
            if (isHiddenInContainerBlock(x, y, type)) continue;  // #53: inside ?/brick block
            switch (type) {
                case 8001: b3_.yoshis.emplace_back(x, y, YoshiVehicle::Color::Green); break;
                case 8005: b3_.yoshis.emplace_back(x, y, YoshiVehicle::Color::Red); break;
                case 8006: b3_.yoshis.emplace_back(x, y, YoshiVehicle::Color::Yellow); break;
                case 8007: b3_.yoshis.emplace_back(x, y, YoshiVehicle::Color::Blue); break;
                case 8004: {  // keys "ShoeType", "Winged", "PowerUp" (Vehicles.h)
                    auto flag = [&](const char* k) { auto f = o.find(k); return f != o.end() && (f->is_boolean() ? f->get<bool>() : f->is_number() && f->get<double>() != 0); };
                    auto st = o.find("ShoeType");
                    const bool stiletto = st != o.end() && st->is_number() && st->get<int>() == 1;
                    b3_.shoes.emplace_back(x, y, stiletto ? GoombaShoe::Type::Stiletto : GoombaShoe::Type::Goomba, flag("Winged"), flag("PowerUp"));
                    break;
                }
                case 8003: {
                    const auto f = o.find("IsFireClownCar");
                    b3_.clownCars.emplace_back(x, y, f != o.end() && f->is_boolean() && f->get<bool>());
                    break;
                }
                default: break;
            }
            // Yoshi "IsBaby" (Mario78 Yoshi.c [C]): a Baby Yoshi (1-1 Goomba Plains), see YoshiVehicle::baby().
            if ((type == 8001 || type == 8005 || type == 8006 || type == 8007) && o.contains("IsBaby") && o["IsBaby"].is_boolean())
                b3_.yoshis.back().setBaby(o["IsBaby"].get<bool>());
            // "Hatched" absent or false: he waits in his egg (YoshiVehicle::tickHatch). The editor shows the Yoshi himself.
            if (type == 8001 || type == 8005 || type == 8006 || type == 8007) {
                const auto h = o.find("Hatched");
                if (!(h != o.end() && h->is_boolean() && h->get<bool>())) b3_.yoshis.back().startAsEgg();
            }
        }
    }

    if (auto it = level_.raw.find("Helmet"); it != level_.raw.end() && it->is_array()) {
        for (const auto& o : *it) {
            if (!o.is_object()) continue;
            const int type = o.value("Type", 0);
            const float x = static_cast<float>(o.value("X", 0.0)), y = static_cast<float>(o.value("Y", 0.0));
            if (isHiddenInContainerBlock(x, y, type)) continue;  // #53: inside ?/brick block
            if (ShellHelmet::supported(type)) b3_.helmets.emplace_back(x, y, static_cast<ShellHelmet::Kind>(type));
        }
    }

    if (auto it = level_.raw.find("Item"); it != level_.raw.end() && it->is_array()) {
        for (const auto& o : *it) {
            if (!o.is_object()) continue;
            const int type = o.value("Type", 0);
            const float x = static_cast<float>(o.value("X", 0.0)), y = static_cast<float>(o.value("Y", 0.0));
            if (type == 2050) b3_.magicOrbs.emplace_back(x, y);
            else if (type == 2026 || type == 2103) b3_.weirdForm.active = true;
        }
    }

    if (auto it = level_.raw.find("EventObject"); it != level_.raw.end() && it->is_array()) {
        for (const auto& o : *it) {
            if (!o.is_object()) continue;
            const int type = o.value("Type", 0);
            const float x = static_cast<float>(o.value("X", 0.0)), y = static_cast<float>(o.value("Y", 0.0));
            if (isHiddenInContainerBlock(x, y, type)) continue;  // #53: inside ?/brick block
            switch (type) {
                case 6012:
                case 6035: {
                    EnemyGenerator::Params p;
                    p.enemyType = num(o, "EnemyType", -1);
                    p.generateType = num(o, "GenerateType", -1);
                    p.interval = num(o, "Interval", 1);
                    p.chance = num(o, "Chance", 100);
                    p.maxCount = num(o, "MaxCount", 3);
                    p.range = num(o, "Range", 0);
                    p.position = num(o, "GeneratePosition", 0);
                    b3_.generators.emplace_back(x, y, p, type == 6035 ? EnemyGenerator::Source::Object : EnemyGenerator::Source::Enemy);
                    break;
                }
                case 6004: {
                    EnemyGenerator::Params p;
                    // BowserFireShooter tries every 120 ticks, with a one-in-four roll.
                    p.interval = num(o, "Interval", 5);
                    p.chance = 24;  // tick accepts 0..24 inclusive
                    b3_.generators.emplace_back(x, y, p, EnemyGenerator::Source::Fire);
                    break;
                }
                case 6014:
                    b3_.handlers.emplace_back(x, y, num(o, "NextPage", -1), num(o, "RequiredCorrectWayCount", 0), num(o, "Index", 0));
                    break;
                case 6015:
                    b3_.flags.emplace_back(x, y, num(o, "GateIndex", 0));
                    break;
                case 6028:
                    b3_.goalBoxes.emplace_back(x, y);
                    break;
                case 2050:
                    b3_.magicOrbs.emplace_back(x, y);
                    break;
                case 6030:
                    // an absent Length is 3: such belts sit with X on a tile centre, like every odd length [measured on 504 shipped belts]
                    b3_.conveyors.emplace_back(x, y, num(o, "Length", 3),num(o, "Direction", 0), num(o, "Speed", 1), num(o, "Design", 0));
                    break;
                case 6024:  // an absent Chance is 30 (v5.22 Cannon ctor: offset 0x18 = 0x1e [C]; 109 shipped cannons leave it out)
                    b3_.cannons.emplace_back(x, y, num(o, "Direction", 4), num(o, "Interval", 3), num(o, "Chance", 30), num(o, "FireType", 1),
                                             o.value("Ignited", false));
                    b3_.cannons.back().setFaster(num(o, "FasterProjectile", 0) != 0);
                    break;
                case 6033:
                    b3_.burners.emplace_back(x, y, num(o, "Direction", BurnerHazard::kDefaultDirection), 180, num(o, "Action", 0), num(o, "Bullet", 0));
                    // The 16x16 base is solid on every side (#38) [C]: the 2019 Burner ctor @ 0x005a56e0 sets EventObjectBase +0x0 = 1
                    // and Burner doesn't override slot 175, "solid from side N" (EventObjectBase::vfunction175 returns +0x0;
                    // OneWayWall overrides it per side, CraftedCloud returns side == 1 only, i.e. a top-only cloud).
                    // Every column the 16 px base covers (x is its centre, so an off-grid burner spans two); a cell that is already
                    // semi-solid (2) keeps that value.
                    {
                        const int by = static_cast<int>(std::floor((y - 1.0f) / Level::kTileSize));
                        const int bx0 = static_cast<int>(std::floor((x - 8.0f) / Level::kTileSize));
                        const int bx1 = static_cast<int>(std::floor((x + 7.99f) / Level::kTileSize));
                        for (int bx = bx0; bx <= bx1; ++bx) {
                            if (bx < 0 || by < 0 || bx >= level_.widthTiles || by >= level_.heightTiles) continue;
                            const size_t i = static_cast<size_t>(by) * level_.widthTiles + bx;
                            if (i < structureSolid_.size() && structureSolid_[i] == 2) continue;
                            setStructureSolid(bx, by, true);
                        }
                    }
                    break;
                case 6054:
                    b3_.banzaiBlasters.emplace_back(x, y, num(o, "Interval", BanzaiBillBlaster::kDefaultIntervalSeconds));
                    break;
                case 6026:
                    b3_.powBlocks.emplace_back(x, y, PowBlock::Color::Blue);
                    break;
                case 6047:
                    b3_.powBlocks.emplace_back(x, y, PowBlock::Color::Red);
                    break;
                case 6048:
                    b3_.powBlocks.emplace_back(x, y, PowBlock::Color::Yellow);
                    break;
                case 6041:
                    b3_.lightBlocks.emplace_back(x, y);
                    b3_.lightBlocks.back().setCycle(num(o, "LightingCycle", 0));
                    b3_.lightBlocks.back().setBig(num(o, "SubType", 0) == 1);
                    break;
                case 6032:
                case 6052: {
                    const auto trig = num(o, "Trigger", 0) == 1 ? NonPlayerCharacter::Trigger::UpButton
                                                                : NonPlayerCharacter::Trigger::Touch;
                    b3_.npcs.emplace_back(x, y, num(o, "NpcType", 0), trig, unescapeLevelText(str(o, "Message", "")),
                                          num(o, "ItemAfterEvent", 0), type == 6052);
                    NonPlayerCharacter::TextOptions to;  // TextRendering group (NonPlayerCharacter.h)
                    to.font = num(o, "TextFont", 1);
                    to.effect = num(o, "MVRTextEffect", 0);
                    if (auto f = o.find("ProportionalPitch"); f != o.end() && f->is_boolean()) to.proportional = f->get<bool>();
                    if (auto f = o.find("WordWrap"); f != o.end() && f->is_boolean()) to.wordWrap = f->get<bool>();
                    b3_.npcs.back().setTextOptions(to);
                    b3_.npcs.back().setAfterAction(num(o, "ActionAfterEvent", 0));
                    if (const auto cg = o.find("MVRCardGame"); cg != o.end() && cg->is_boolean()) b3_.npcs.back().setCardGame(cg->get<bool>());
                    b3_.npcs.back().setVoice(num(o, "VoiceType", -1), num(o, "VoiceOctave", 0));
                    b3_.npcs.back().setFacing(npcFacingOf(o));  // MVRFacing, else the old MVRFacePlayer, else LookAt (NonPlayerCharacter.h)
                    if (type == 6052) {  // idle and talk picture lists, PixelArtDelay (NonPlayerCharacter.h)
                        NonPlayerCharacter& n = b3_.npcs.back();
                        n.setPixelArtIds(NonPlayerCharacter::splitIds(str(o, "PixelArtID", "")));
                        n.setTalkPixelArtIds(NonPlayerCharacter::splitIds(str(o, "PixelArtID-Talk", "")));
                        n.setPixelArtDelay(num(o, "PixelArtDelay", NonPlayerCharacter::kDefaultPixelArtDelay));
                    }
                    break;
                }
                case 6038:
                    b3_.weather.windActive = true;
                    {  // blows only inside its own box: Width tiles centred on X, Height tiles up from Y [C: Mario78 Wind.c vf50 editor box; I: draw check]
                        // Defaults Width 10 / Height 16 / Force 0.5 (2.1 ctor [C]; ours had 1 / 1 / 0.6, so Tree Valley's Winds with no
                        // Height key were a 16 px strip at the stage bottom that froze a falling Mario in the pit).
                        const float wx = num(o, "Width", 10) * 8.0f, wh = num(o, "Height", 16) * 16.0f;
                        WeatherEffect::WindArea w;
                        w.box = {x - wx, y - wh, x + wx, y};
                        if (auto f = o.find("Force"); f != o.end() && f->is_number()) w.force = f->get<float>();
                        w.force = std::clamp(w.force, 0.01f, 3.0f);
                        w.subType = num(o, "SubType", 0);
                        b3_.weather.windAreas.push_back(w);
                    }
                    break;
                case 6039:
                    b3_.weather.rainActive = true; addRainArea(o);
                    break;
                case 6044:
                case 6063:
                case 6059:
                case 6065:
                case 6061:
                case 6062:
                case 6053: {
                    StageGizmo g{type, x, y, true};
                    // Animated Pixel Art 6044 reads IsFront into the same PixelArt field as Pixel Art 6040 (PixelArtAnimation /
                    // PixelArt loaders, Mario78 decomp [C]): without it, behind the tiles like 6040 (Anthony: waterfalls drew
                    // over the cliffs). Pixel Art Wall 6063 too: across every level the original game reports IsFront false for
                    // every wall whose file has no IsFront key (3,686 of 3,686; files only store true) [C, parity dumps
                    // 2026-12-08]. A front default drew Splunkin Groveyard's bushes over Mario. The others keep their old default.
                    g.front = type != 6044 && type != 6063;
                    if (auto f = o.find("IsFront"); f != o.end() && f->is_boolean()) g.front = f->get<bool>();
                    g.layer = num(o, "Layer", 0);
                    g.opacity = num(o, "Opacity", 100);
                    g.scale = std::max(1, num(o, "Scale", type == 6063 ? 2 : 1));
                    g.scale = std::min(16, g.scale);  // 1..16 for 6044 and 6063 (the attachable's clamp, GizmosBatch4.h). For 6063 an ABSENT Scale is 2 (8x8 art fills a tile), an explicit 1 is 1: a minimum of 2 doubled Into the Nether's 16x16 obsidian / planks (the author's picture shows 16 px tiles)
                    if (auto f = o.find("FlipH"); f != o.end() && f->is_boolean()) g.flipH = f->get<bool>();
                    if (auto f = o.find("FlipV"); f != o.end() && f->is_boolean()) g.flipV = f->get<bool>();
                    g.behavior = num(o, "Behavior", 0);
                    g.crateKind = std::clamp(num(o, "SubType", 0), 0, 4);
                    g.crateDamage = std::clamp(num(o, "DamageState", 0), 0, 2);
                    g.crateHp = 6 - 2 * g.crateDamage;  // HP 6 / 4 / 2 (GizmosBatch4.h crateHp)
                    g.delay = std::clamp(num(o, "Delay", 16), 1, 0x7fff);  // Demo 2.1 default 0x10 (GizmosBatch4.h); < 1 counts as 1
                    g.animBase = num(o, "AnimationBase", 0);
                    g.wTiles = std::max(1, num(o, "Width", 1));
                    g.hTiles = std::max(1, num(o, "Height", 1));
                    // The Pixel Art Wall and the Crate draw (and collide) tile by tile: 1..256 tiles each way, so a level
                    // from the internet cannot make every frame loop over millions of tiles (ours, review).
                    constexpr int kMaxGizmoTiles = 256;
                    if (type == 6063) {
                        g.wTiles = std::min(g.wTiles, kMaxGizmoTiles);
                        g.hTiles = std::min(g.hTiles, kMaxGizmoTiles);
                    }
                    if (type == 6053) {  // CameraBoundary [C keys]: Direction 0 Right / 1 Left / 2 Bottom, UnlockCondition 0 any / 1 all / 2 touch
                        g.camDir = std::clamp(num(o, "Direction", 0), 0, 2);
                        g.unlockCond = std::clamp(num(o, "UnlockCondition", 0), 0, 2);
                    }
                    if (type == 6065) {  // Demo 2.1 Crate [C] (factory case 0x17b1, box FUN_00503f80): Width x Height tiles,
                        // default 3 x 3; X is the box's centre, Y its bottom. Kept here as the top-left corner.
                        g.wTiles = std::clamp(num(o, "Width", 3), 1, kMaxGizmoTiles);
                        g.hTiles = std::clamp(num(o, "Height", 3), 1, kMaxGizmoTiles);
                        g.x = x - g.wTiles * 8.0f;
                        g.y = y - g.hTiles * 16.0f;
                    }
                    const std::string list = str(o, "PixelArtID", "");
                    for (size_t s = 0; s <= list.size();) {
                        size_t e = list.find(',', s);
                        if (e == std::string::npos) e = list.size();
                        std::string id = list.substr(s, e - s);
                        const size_t a = id.find_first_not_of(" \t"), b = id.find_last_not_of(" \t");
                        if (a != std::string::npos) g.ids.push_back(id.substr(a, b - a + 1));
                        s = e + 1;
                    }
                    b3_.gizmos.push_back(std::move(g));
                    break;
                }
                default: break;
            }
        }
    }
}

// Crate (6065) contents, Demo 2.1 [C] (docs/accuracy/work/crate_contents_21.md).
// At play start FUN_0058ff30 goes through every crate and, for each, scans the item list, then the enemy list, then the events and
// the 8000 list (FUN_00590150). An object whose box, shrunk 2 px each side (DAT_00c326e0 = 2.0), lies completely inside the crate's
// own box (vf328) and that answers vf272 (0x440) "can go in a crate" yes is taken in: its state is saved and set to 0x4f, its
// position becomes relative to the crate's X centre / Y bottom, it goes on the crate's vector (@00503c10) and is erased from the
// stage list (FUN_004d3b00), so it neither ticks nor collides. One that is not inside but whose shrunk box overlaps the crate's
// box shrunk 4 px (DAT_00c327b8 = 4.0) is hit with message 0x4a, attack kind 0x10, when its vf254(0x10) allows it: every
// EnemyObjectBase enemy (@00568be0, yes while its hurt timers are 0) is knocked away; items say no (@0044e2b0) and stay.
// (The call site at 0059002b builds {crate, &full box, &box - 4} for FUN_00590150: its param_1[1] is the full box, [2] the shrunk
// one; the first version had them the other way round, and the coins in the top and bottom rows of Splunkin Groveyard's first
// Pumpkin crate stayed out. The 2.1 draw dump of that level has all four at priority 44, the crate's contents [C].)
// An item's box (vf328 @005b8120 with vf332 @005b8260 at scale 1): 13 x 16, x - 6 .. x + 5, y - 15 .. y [C].
// Here: items_ (every item, coins included, vf272 yes for all of them), enemies_ (the EnemyObjectBase walkers), then Revival's
// other lists whose classes say yes: the Bros, Blooper, Cheep Cheep, Rex, Bob-omb (enemies, +0x84), the POW Block, Spring and
// Light Block (events, +0xb4) and Yoshi, the Goomba's Shoe and the Clown Car (vehicles, +0xc0). Those are kept inside a
// CrateOther and come back at crate origin + offset on the break; their box is 16 x 16 above their (x, y) point [I: each class's
// own vf328 box is not read], and the crate does not draw them (a see-through Ice / Crystal crate shows only items and enemies_)
// [ours: their draw code lives in the per-list band loops]. Not taken in: PSwitch (a door-system list, no position setter), the
// Cloud vehicle, Frozen Ice and the Chain Chomp stake (no such list objects at play start in Revival) [ours: not done].
// Which classes say yes, from the 2.1 vtables [C]: vf272 @0044e2d0 calls vf270 (0x438); vf270 @0044e220 returns 1, @0044e200
// returns 0; a few classes have vf272 = @0044e220 itself. Yes: every item, the EnemyObjectBase walkers, CustomEnemy (3068: vf272
// @0044e2d0 -> vf270 @0044e220), DryBone, Thwomp, the Hammer / Fire / Boomerang / Sledge / Ice Bros and the three Heavy Bros,
// Lakitu, Blooper, Cheep Cheep, Bob-omb, Chain Chomp, Bill Blaster, Bowser, Dry Bowser, Bowser Junior, Boom Boom, Boo, Stretch,
// Eerie, Monty Mole, MagiKoopa, Fish Bone, Wiggler, Rex, Goombrat / Goombud / Jumping Piranha (Revival's VariantEnemy), Cannon,
// Banzai Bill, Banzai Bill Blaster, POW Block, Spring, Light Block, PSwitch, FrozenIce, ChainChompStake, Yoshi, Goomba's Shoe,
// Clown Car, Cloud. No (vf270 @0044e200): Rocky Wrench, Rugby Ball, Boulder, Pokey, Skewer, Fire Bar, Roto Disc, Ball 'n'
// Chain, Grinder, Bumper, Burner, Conveyor Belt, Donut / Flip blocks, NPCs, Pixel Art, signs, the goal objects. Unread (the
// export has only 13 slots of their vtables): Chargin' Chuck, Podoboo; Revival's Angry Sun is ours: those stay out [I].
// Box: 16 x 16 above the (x, y) point for the classes whose vf328 is not read [I]; CustomEnemy's vf328 @00483ed0 is
// X - W/2 .. X + W/2 - 1, Y - H + 1 .. Y with vf332 @004afe10's size (16 x 16, else HitBoxWidth / Height) [C].
namespace {
template <class T> float crateObjX(const T& o) { return o.x(); }
template <class T> float crateObjY(const T& o) { return o.y(); }
template <class T> void crateObjPlace(T& o, float x, float y) { o.setPosition(x, y); }
template <class T> int crateObjType(const T&, int type) { return type; }
template <class T> void crateObjBox(const T& o, float& l, float& t, float& r, float& b) {
    l = crateObjX(o) - 8.0f; r = crateObjX(o) + 8.0f; t = crateObjY(o) - 16.0f; b = crateObjY(o);
}
// Revival's VariantEnemy keeps its position in public fields.
float crateObjX(const VariantEnemy& o) { return o.x; }
float crateObjY(const VariantEnemy& o) { return o.y; }
void crateObjPlace(VariantEnemy& o, float x, float y) { o.x = x; o.y = y; }
int crateObjType(const VariantEnemy& o, int) { return o.type; }
void crateObjBox(const VariantEnemy& o, float& l, float& t, float& r, float& b) {
    l = o.x - 8.0f; r = o.x + 8.0f; t = o.y - 16.0f; b = o.y;
}
// A Heavy Bro is a Sledge Bro body plus its stomp count.
float crateObjX(const HeavyBrothers& o) { return o.body.x(); }
float crateObjY(const HeavyBrothers& o) { return o.body.y(); }
void crateObjPlace(HeavyBrothers& o, float x, float y) { o.body.setPosition(x, y); }
void crateObjBox(const HeavyBrothers& o, float& l, float& t, float& r, float& b) {
    l = o.body.x() - 8.0f; r = o.body.x() + 8.0f; t = o.body.y() - 16.0f; b = o.body.y();
}
void crateObjBox(const Thwomp& o, float& l, float& t, float& r, float& b) { o.box(l, t, r, b); }
void crateObjBox(const CustomEnemy& o, float& l, float& t, float& r, float& b) {
    l = o.x() - o.halfWidth(); r = o.x() + o.halfWidth() - 1.0f; t = o.y() - o.height() + 1.0f; b = o.y();
}

template <class T>
void takeIntoCrate(std::vector<T>& list, int type, size_t ci, float ox, float oy,
                   const std::function<bool(float, float, float, float)>& inside, std::vector<Batch3State::CrateOther>& out) {
    for (size_t k = 0; k < list.size();) {
        const T& o = list[k];
        float l, t, r, b;
        crateObjBox(o, l, t, r, b);
        if (!inside(l, t, r, b)) { ++k; continue; }
        std::vector<T>* home = &list;
        out.push_back({ci, crateObjType(o, type), crateObjX(o) - ox, crateObjY(o) - oy, [held = o, home](float x, float y) mutable {
                           crateObjPlace(held, x, y);
                           home->push_back(held);
                       }});
        list.erase(list.begin() + static_cast<std::ptrdiff_t>(k));
    }
}
}  // namespace

void LevelViewer::captureCrateContents() {
    cratesCaptured_ = true;
    auto& gz = b3_.gizmos;
    b3_.crateItems.clear();
    b3_.crateEnemies.clear();
    b3_.crateOthers.clear();
    for (size_t ci = 0; ci < gz.size(); ++ci) {
        const StageGizmo& c = gz[ci];
        if (!c.active || c.type != 6065) continue;
        // The crate's box as vf328 @00503f80 gives it: X - W/2 .. X + W/2 - 1, Y - 16 H .. Y [C].
        const float cl = c.left(), ct = c.top(), cr = c.right() - 1.0f, cb = c.bottom();
        const float il = cl + 4.0f, itop = ct + 4.0f, ir = cr - 4.0f, ib = cb - 4.0f;
        const float ox = c.originX(), oy = c.originY();
        const auto inside = [&](float l, float t, float r, float b) {
            return l + 2.0f >= cl && t + 2.0f >= ct && r - 2.0f <= cr && b - 2.0f <= cb;
        };
        const auto overlaps = [&](float l, float t, float r, float b) {
            return l + 2.0f <= ir && r - 2.0f >= il && t + 2.0f <= ib && b - 2.0f >= itop;
        };
        for (size_t k = 0; k < items_.size();) {  // items first (the stage list +0x90)
            const Item& m = items_[k];
            if (m.state() == Item::State::Active && inside(m.x() - 6.0f, m.y() - 15.0f, m.x() + 5.0f, m.y())) {
                b3_.crateItems.push_back({ci, m, m.x() - ox, m.y() - oy});
                items_.erase(items_.begin() + static_cast<std::ptrdiff_t>(k));
            } else {
                ++k;
            }
        }
        for (size_t k = 0; k < enemies_.size();) {  // then enemies (+0x84)
            Enemy& e = enemies_[k];
            if (e.state() == Enemy::State::Gone) { ++k; continue; }
            const float l = e.x() - e.halfWidth(), r = e.x() + e.halfWidth(), b = e.y(), t = b - e.height();
            if (inside(l, t, r, b)) {
                b3_.crateEnemies.push_back({ci, e, e.x() - ox, e.y() - oy});
                enemies_.erase(enemies_.begin() + static_cast<std::ptrdiff_t>(k));
                continue;
            }
            if (overlaps(l, t, r, b)) e.knockAway(ox);  // hit 0x4a / kind 0x10; the base reaction knocks it away [I: per-class refusals]
            ++k;
        }
        const std::function<bool(float, float, float, float)> in = inside;
        auto& o = b3_.crateOthers;
        takeIntoCrate(b1_.hammerBros, 3015, ci, ox, oy, in, o);
        takeIntoCrate(b1_.fireBros, 3030, ci, ox, oy, in, o);
        takeIntoCrate(b1_.boomerangBros, 3029, ci, ox, oy, in, o);
        takeIntoCrate(b1_.sledgeBros, 3023, ci, ox, oy, in, o);
        takeIntoCrate(b1_.bloopers, 3010, ci, ox, oy, in, o);
        takeIntoCrate(b1_.cheepCheeps, 3011, ci, ox, oy, in, o);
        takeIntoCrate(b3_.rexes, 3083, ci, ox, oy, in, o);
        takeIntoCrate(b3_.bobombs, 3022, ci, ox, oy, in, o);
        takeIntoCrate(b3_.customEnemies, 3068, ci, ox, oy, in, o);
        takeIntoCrate(b1_.dryBones, 3025, ci, ox, oy, in, o);
        takeIntoCrate(b1_.thwomps, 3024, ci, ox, oy, in, o);
        takeIntoCrate(b1_.heavyBros, 3077, ci, ox, oy, in, o);
        takeIntoCrate(iceBros_, 3054, ci, ox, oy, in, o);
        takeIntoCrate(b1_.lakitus, 3016, ci, ox, oy, in, o);
        takeIntoCrate(b2_.chomps, 3021, ci, ox, oy, in, o);
        takeIntoCrate(b2_.blasters, 1018, ci, ox, oy, in, o);
        takeIntoCrate(b2_.bowsers, 3008, ci, ox, oy, in, o);
        takeIntoCrate(b3_.dryBowsers, 3082, ci, ox, oy, in, o);
        takeIntoCrate(b3_.bowserJrs, 3032, ci, ox, oy, in, o);
        takeIntoCrate(b3_.boomBooms, 3042, ci, ox, oy, in, o);
        takeIntoCrate(b3_.boos, 3033, ci, ox, oy, in, o);
        takeIntoCrate(b3_.stretches, 3044, ci, ox, oy, in, o);
        takeIntoCrate(b3_.eeries, 3085, ci, ox, oy, in, o);
        takeIntoCrate(b3_.montyMoles, 3035, ci, ox, oy, in, o);
        takeIntoCrate(b3_.magikoopas, 3041, ci, ox, oy, in, o);
        takeIntoCrate(b3_.fishBones, 3034, ci, ox, oy, in, o);
        takeIntoCrate(b3_.wigglers, 3039, ci, ox, oy, in, o);
        takeIntoCrate(b3_.variants, 3060, ci, ox, oy, in, o);
        takeIntoCrate(b3_.cannons, 6024, ci, ox, oy, in, o);
        takeIntoCrate(b3_.banzaiBills, 3069, ci, ox, oy, in, o);
        takeIntoCrate(b3_.banzaiBlasters, 6054, ci, ox, oy, in, o);
        takeIntoCrate(b3_.powBlocks, 6026, ci, ox, oy, in, o);
        takeIntoCrate(b2_.springs, 6017, ci, ox, oy, in, o);
        takeIntoCrate(b3_.lightBlocks, 6041, ci, ox, oy, in, o);
        takeIntoCrate(b3_.yoshis, 8001, ci, ox, oy, in, o);
        takeIntoCrate(b3_.shoes, 8004, ci, ox, oy, in, o);
        takeIntoCrate(b3_.clownCars, 8003, ci, ox, oy, in, o);
    }
}

// The contents ride with their crate: crate origin + the offset they were taken in at (FUN_00503c10 / the draw @005015f0) [C].
void LevelViewer::moveCrateContents() {
    auto& gz = b3_.gizmos;
    for (auto& h : b3_.crateItems) {
        if (h.crate >= gz.size()) continue;
        const float tx = gz[h.crate].originX() + h.rx, ty = gz[h.crate].originY() + h.ry;
        h.item.carry(tx - h.item.x(), ty);
    }
    for (auto& h : b3_.crateEnemies) {
        if (h.crate >= gz.size()) continue;
        const float tx = gz[h.crate].originX() + h.rx, ty = gz[h.crate].originY() + h.ry;
        h.enemy.shiftBy(tx - h.enemy.x(), ty - h.enemy.y());  // y() stays the placed y (not carry: that subtracts sink_)
    }
}

// Breaking lets everything out, in the order it was taken in (FUN_005037c0) [C]: the old state comes back and the position becomes
// absolute again (crate origin + offset). A Coin 0x7d1 (2001) is collected on the spot (vf63 0xfc(0xaa)) and an object 0x7e7 is
// spawned where it was (the coin popping up: here the block coin, [I]); it does not come back. Other items (2000-2999) get vf64
// (the pending state is applied, @00565ed0), vx = 0 and state 0x29, whose enter (@005b6f20) sets vx 0, vy -4.0: they jump
// straight up (Item::popFromCrate) [C]; no sound of its own [C: FUN_005037c0 plays none]. Enemies and the rest come back as they
// were.
// Ours: the break can come from inside a loop over enemies_, items_, b3_.bobombs... (a kicked shell, a block bumped by a shell,
// a Bob-omb blast), so nothing is pushed onto a stage list here: the returns wait in b3_.crateOut and flushCrateReleases() adds
// them once, at the end of the tick (a guard in tick()). They show from the next frame.
void LevelViewer::flushCrateReleases() {
    auto out = std::move(b3_.crateOut);
    b3_.crateOut.clear();
    for (auto& f : out) f();
}

void LevelViewer::releaseCrate(size_t index) {
    moveCrateContents();
    const float ox = index < b3_.gizmos.size() ? b3_.gizmos[index].originX() : 0.0f;
    for (auto& h : b3_.crateItems) {
        if (h.crate != index) continue;
        Item m = h.item;
        if (m.type() == 2001) {
            ++coins_;
            ++cc_.coins;  // clear conditions
            score_ += 200;
            playSE("Coin");
            if (coins_ >= 100) { coins_ -= 100; ++lives_; playSE("1UP"); }
            const int tx = static_cast<int>(std::floor(m.x() / T));
            const int ty = static_cast<int>(std::lround(m.y() / T)) - 1;
            b3_.crateOut.push_back([this, tx, ty] { items_.emplace_back(Item::Kind::Coin, tx, ty); });  // pops up and goes, like a block's coin
            continue;
        }
        m.popFromCrate();
        b3_.crateOut.push_back([this, m] { items_.push_back(m); });
    }
    for (auto& h : b3_.crateEnemies)
        if (h.crate == index) b3_.crateOut.push_back([this, e = h.enemy] { enemies_.push_back(e); });
    if (index < b3_.gizmos.size()) {
        const float oy = b3_.gizmos[index].originY();
        for (auto& h : b3_.crateOthers)
            if (h.crate == index) b3_.crateOut.push_back([give = h.giveBack, x = ox + h.rx, y = oy + h.ry]() mutable { give(x, y); });
    }
    b3_.crateOthers.erase(std::remove_if(b3_.crateOthers.begin(), b3_.crateOthers.end(), [&](const auto& h) { return h.crate == index; }),
                          b3_.crateOthers.end());
    b3_.crateItems.erase(std::remove_if(b3_.crateItems.begin(), b3_.crateItems.end(), [&](const auto& h) { return h.crate == index; }),
                         b3_.crateItems.end());
    b3_.crateEnemies.erase(std::remove_if(b3_.crateEnemies.begin(), b3_.crateEnemies.end(), [&](const auto& h) { return h.crate == index; }),
                           b3_.crateEnemies.end());
}

// Damage, and the break at HP < 1: state 0x97 -> vf189 @005021f0 [C]: (only at age 0 of that state) the pieces (FUN_00502ee0), the
// contents out (FUN_005037c0), the crate removed (vf61 0xaa), then SE "CrateBreak%s" with %s by SubType: Wooden, Pumpkin, Metal,
// Ice, Crystal (the format string at 00c02518 and the names at 00c02534 / 00c024b4 / 00c024d8 / 00c024d0 / 00c024f0, read from the
// disassembly: Ghidra dropped them).
// The pieces, FUN_00502ee0(crate, 0) [C]: one EffectCrateDebris 0x13cf per 16 px tile of the crate (x = X - w/2 + 8 + 16 col,
// y = Y - h + 16 + 16 row), then 10 more from its middle (X, Y - h/2 + 8). Each: Crate.png frame = the crate's picture base
// (vf4fc) + {3, 0x13, 0x23}[rand % 3] (a Pumpkin re-rolls 0 into 1 + rand % 2: no stems), vx = rand%400/100 - 2,
// vy = rand%300/100 - 5, spin = rand%1000/100 - 5 (tile pieces) or rand%500/100 - 2.5 (middle ones), angle = rand%36000/100. A
// Pumpkin also throws its stem (frame base + 3) with spin rand%2800/100 - 14 [C]. (rand here is rand() * rand(), as the original.)
void LevelViewer::damageCrate(size_t index, int damage) {
    if (index >= b3_.gizmos.size()) return;
    StageGizmo& c = b3_.gizmos[index];
    if (!c.active || c.type != 6065) return;
    c.crateTakeDamage(damage);
    if (c.crateHp >= 1) return;
    const int kind = std::clamp(c.crateKind, 0, 4);
    const int base = kind <= 2 ? kind * 4 : (kind == 3 ? 0x30 : 0x60) + 4 * std::clamp(c.crateDamage, 0, 2);
    auto roll = [](int n) { return static_cast<float>((static_cast<long long>(std::rand()) * std::rand()) % n) / 100.0f; };
    auto piece = [&](float x, float y, float spinRange, float spinOff, int frame) {
        Batch3State::CratePiece p{};
        p.x = x;
        p.y = y;
        p.vx = roll(400) - 2.0f;
        p.vy = roll(300) - 5.0f;
        p.spin = roll(static_cast<int>(spinRange * 100.0f)) - spinOff;
        p.angle = roll(36000);
        p.frame = frame;
        p.bounce = (std::rand() & 1) == 0;  // the constructor: byte +0x138 = ~rand() & 1 [C]
        b3_.cratePieces.push_back(p);
    };
    auto offset = [&]() {
        int i = std::rand() % 3;
        if (kind == 1 && i == 0) i = 1 + std::rand() % 2;
        static const int kOff[3] = {3, 0x13, 0x23};
        return base + kOff[i];
    };
    const float ox = c.originX(), oy = c.originY();
    const int w = std::max(1, c.wTiles), h = std::max(1, c.hTiles);
    const float x0 = ox - w * 8.0f + 8.0f, y0 = oy - h * 16.0f + 16.0f;
    for (int row = 0; row < h; ++row)
        for (int col = 0; col < w; ++col) piece(x0 + col * 16.0f, y0 + row * 16.0f, 10.0f, 5.0f, offset());
    for (int k = 0; k < 10; ++k) piece(x0 + w * 8.0f - 8.0f, y0 + h * 8.0f - 8.0f, 5.0f, 2.5f, offset());
    if (kind == 1) piece(x0 + w * 8.0f - 8.0f, y0 + h * 8.0f - 8.0f, 28.0f, 14.0f, base + 3);
    releaseCrate(index);
    c.active = false;
    static const char* const kBreakSE[5] = {"CrateBreakWooden", "CrateBreakPumpkin", "CrateBreakMetal", "CrateBreakIce", "CrateBreakCrystal"};
    playSE(kBreakSE[kind]);
}

// EffectCrateDebris tick @004ccf40 [C]: gravity (vf78) 0.75 a tick while rising, 0.5 while falling, falling at most 4.0; while it
// falls its vx is multiplied by min(age x 0.001 + 0.975, 1.0); landing with the bounce byte set (cratePieceBounces): vy x -0.75 and a new spin
// rand%4000/100 - 20. A wall turns vx round (vf70 @004cd1e0: vx x -1). Drawn at 0x51 (81) turned by its angle (vf55). It goes when
// it leaves the screen (vf3a4) [I: the turn rate is the spin added to the angle each tick; the box is 12 x 12 (vf332)].
void LevelViewer::tickCratePieces() {
    auto& ps = b3_.cratePieces;
    for (auto& p : ps) {
        ++p.age;
        const bool falling = p.vy > 0.0f;
        p.vy = std::min(p.vy + (falling ? 0.5f : 0.75f), 4.0f);
        if (falling) p.vx *= std::min(p.age * 0.001f + 0.975f, 1.0f);
        const float nx = p.x + p.vx;
        if (collisionAt(static_cast<int>(std::floor(nx / T)), static_cast<int>(std::floor((p.y - 6.0f) / T))) == TileCollision::Solid)
            p.vx = -p.vx;
        else
            p.x = nx;
        const float ny = p.y + p.vy;
        const int ty = static_cast<int>(std::floor((ny + 6.0f) / T));
        // Landing (@004ccf40 l.147340-147355 [C]): only a piece with its bounce byte bounces (the first time, or on ground higher
        // than its last bounce); every other one is not stopped by the ground: it falls through and off the screen, where it ends
        // (Anthony, Beta 6: pieces that stopped on the floor lay there for 10 s and covered things; the original has no rest).
        const float groundY = ty * T - 6.0f;
        if (p.vy > 0.0f && collisionAt(static_cast<int>(std::floor(p.x / T)), ty) == TileCollision::Solid &&
            cratePieceBounces(p.bounce, p.bounced, p.lastBounceY, groundY, p.vy)) {
            p.y = groundY;
            p.bounced = true;
            p.lastBounceY = groundY;
            p.vy *= -0.75f;
            p.spin = static_cast<float>((static_cast<long long>(std::rand()) * std::rand()) % 4000) / 100.0f - 20.0f;
        } else {
            p.y = ny;
        }
        p.angle += p.spin;  // every tick, as the original (param_1[0x28] += param_1[0x4b])
    }
    // Gone off the screen (vf3a4 [C]); the original has no age limit (ours keeps 600 ticks only as a safety net).
    const float bottom = camY_ + screenLayout().worldH + 32.0f;
    const float left = camX_ - 32.0f, right = camX_ + screenLayout().worldW + 32.0f;
    ps.erase(std::remove_if(ps.begin(), ps.end(), [&](const auto& p) { return p.y > bottom || p.x < left || p.x > right || p.age > 600; }),
             ps.end());
}

int LevelViewer::countOut(int id) const {
    int n = 0;
    if (id == 3022 || id == 3047) {
        for (const auto& b : b3_.bobombs) n += b.state() != Bobomb::State::Dead ? 1 : 0;
    } else if (id >= 2000 && id < 3000) {
        for (const Item& i : items_) n += i.type() == id && !i.isStageItem() && i.state() != Item::State::Gone ? 1 : 0;
    } else {
        for (const Enemy& e : enemies_) n += e.type() == id && e.state() != Enemy::State::Gone ? 1 : 0;
    }
    return n;
}

bool LevelViewer::spawnThrown(int id, float x, float y, float vx, float vy, bool left) {
    const float bottom = static_cast<float>(level_.heightTiles * T);
    if (id == 3022 || id == 3047) {
        b3_.bobombs.emplace_back(x, y, id == 3047, left);
        return true;
    }
    if (id >= 2000 && id < 3000) {
        items_.push_back(Item::gift(itemKindFor(id), x, y, id, vx, vy));
        items_.back().setLevelBottom(bottom);
        return true;
    }
    Enemy::Kind kind;
    if (!enemyKind(id, kind)) return false;
    enemies_.emplace_back(kind, x, y);
    Enemy& e = enemies_.back();
    e.setType(id);
    e.setLevelBottom(bottom);
    if (id == 3009) e.setWinged(true);
    e.toss(vx, vy, left);
    return true;
}

// BonusType on a checkpoint's first touch (CheckPointFlag.h) [C].
void LevelViewer::checkpointBonus(int bonus) {
    switch (bonus) {
        case CheckPointFlag::Mushroom:
            if (player_.big() || hasForm()) break;
            playSE("PowerUp");
            beginShapeChange(true, form_);
            break;
        case CheckPointFlag::OneHp:
            if (hp_.enabled) { hp_.heart(); playSE("HPGet"); }
            break;
        case CheckPointFlag::FullHp:
            if (hp_.enabled) { hp_.hp = hp_.max; playSE("HPGet"); }
            break;
        case CheckPointFlag::Star: invincibleTicks_ = starTicks_ = contact::kStarTicks; break;
        default: break;
    }
}

// The base knocked-away reaction (Demo 2.1 FUN_005ab5e0: vy = -3.0, pushed away from the source) for the Batch 3 enemies, whose own
// classes just flipped a "gone" flag on a bump: they vanished on the spot (Anthony, rows 56 / 73). One shared path: the body keeps the
// frame it had, turned upside down, flies up and falls off the screen; the kick sound and 100 points (the stage's combo chain).
void LevelViewer::spawnDeathGhost(int type, const char* anim, int frame, float x, float feetY, bool faceLeft, float fromX) {
    b3_.deathGhosts.push_back({type, anim, frame, x, feetY, x >= fromX ? 1.0f : -1.0f, -3.0f, !faceLeft, 0});
    playSE("Kicked");
    awardKill(100);
}

// Demo 2.1 FUN_00472c50 (his state 0x4a) [C]: the body at (-2, -2) with vx -0.7 and vy -2.23, the head at (4, -16) and the bone at
// (1, 0) with vx 0.2 and vy -2.0, x mirrored by his facing; "BreakBlock", and he is no longer drawn.
void LevelViewer::burstDryBowser(Bowser& boss) {
    const float dir = boss.facing() < 0 ? -1.0f : 1.0f;
    const bool left = boss.facing() < 0;
    b3_.dryBones.push_back({0, boss.x() - 2 * dir, boss.y() - 2, -0.7f * dir, -2.23f, left});
    b3_.dryBones.push_back({1, boss.x() + 4 * dir, boss.y() - 16, 0.2f * dir, -2.0f, left});
    b3_.dryBones.push_back({2, boss.x() + dir, boss.y(), 0.2f * dir, -2.0f, left});
    playSE("BreakBlock");
    boss.vanish();
}

void LevelViewer::tickDeathGhosts() {
    auto& bones = b3_.dryBones;
    for (auto& d : bones) {
        d.x += d.vx;
        d.y += d.vy;
        if (d.vy < 4.0f) d.vy += 0.125f;  // FUN_004c8290 [C]
    }
    const float below = camY_ + screenLayout().worldH + 48.0f;
    bones.erase(std::remove_if(bones.begin(), bones.end(), [&](const auto& d) { return d.y > below; }), bones.end());
    auto& gs = b3_.deathGhosts;
    for (auto& g : gs) {
        ++g.age;
        g.x += g.vx;
        g.vy = std::min(g.vy + 0.3f, 4.0f);
        g.y += g.vy;
    }
    const float bottom = camY_ + screenLayout().worldH + 48.0f;
    gs.erase(std::remove_if(gs.begin(), gs.end(), [&](const auto& g) { return g.y > bottom || g.age > 600; }), gs.end());
}

void LevelViewer::drawDeathGhosts(int cx, int cy) {
    for (const auto& d : b3_.dryBones) {
        const SpriteSheet* fx = nullptr;
        SDL_Texture* fxTex = nullptr;
        if (sheetWithFrame("Effect", 0x98 + d.kind, fx, fxTex)) drawFrame(fx, fxTex, 0x98 + d.kind, d.x, d.y, cx, cy, d.flip, 0.0);
    }
    for (const auto& g : b3_.deathGhosts) {
        if (g.type != 3036) {
            drawEnemyTypeFrame(g.type, g.anim, g.frame, g.x, g.y, g.flip, cx, cy, 180.0, g.scale);
            continue;
        }
        // Start at the stomp, independent of the global animation clock.
        if (const ESheet* es = enemySheet(g.type)) {
            const auto* a = es->sheet.animation("Die");
            const bool dying = a && !a->frames.empty();
            if (!dying) a = es->sheet.animation("Idle");
            if (a && !a->frames.empty()) {
                const int delay = a->delay > 0 ? a->delay : 6;
                const int frame = a->frames[(g.age / delay) % a->frames.size()];
                if (frame >= 0 && frame < static_cast<int>(es->sheet.frames.size())) {
                    drawFrame(&es->sheet, es->tex, frame, g.x, g.y, cx, cy, g.flip, dying ? 0.0 : 180.0, g.scale);
                    continue;
                }
            }
        }
        // Shared sheet faces the opposite way. Original death cycle is 9 + 7 ticks.
        const SpriteSheet* sheet = nullptr;
        SDL_Texture* tex = nullptr;
        int frame = (g.age % 16 > 8) ? 135 : 134;
        if (!sheetWithFrame("Enemy", frame, sheet, tex)) {
            frame = 134;
            if (!sheetWithFrame("Enemy", frame, sheet, tex)) frame = 131;
        }
        if (sheetWithFrame("Enemy", frame, sheet, tex))
            drawFrame(sheet, tex, frame, g.x, g.y, cx, cy, !g.flip, frame == 131 ? 180.0 : 0.0, g.scale);
    }
}

void LevelViewer::drawCratePieces(int cx, int cy) {
    if (b3_.cratePieces.empty()) return;
    SDL_Texture* ct = textures_ ? themedTexture("Crate", nullptr) : nullptr;  // Crate<theme>.png, else Crate.png
    if (!ct) return;
    for (const auto& p : b3_.cratePieces) {
        const SDL_Rect src{(p.frame % 16) * 16, (p.frame / 16) * 16, 16, 16};
        drawTextureEx(renderer_, ct, &src, worldDst(p.x - 8.0f, p.y - 8.0f, 16, 16, cx, cy), p.angle, 0);
    }
}

// A hit block sends message 0x33 to what stands on it (the stage's block hit FUN_0058a210, used by every block hitter) [C]; a crate
// on it takes 1 (Wooden / Pumpkin), 0 (Metal) or 3 (Ice / Crystal) (StageGizmo::crateBumpDamage), only while its landing-hit wait
// +0x138 is over (case 0x33 tests it < 1) [C].
void LevelViewer::bumpCratesOnBlock(int tx, int ty) {
    const float bl = static_cast<float>(tx * T), br = bl + T, top = static_cast<float>(ty * T);
    for (size_t i = 0; i < b3_.gizmos.size(); ++i) {
        const StageGizmo& c = b3_.gizmos[i];
        if (!c.active || c.type != 6065 || std::fabs(c.bottom() - top) > 2.0f || c.right() <= bl || c.left() >= br) continue;
        if (c.crateLandWait > 0) continue;
        damageCrate(i, StageGizmo::crateBumpDamage(c.crateKind));
    }
}

void LevelViewer::tickCrateWaits() {
    for (StageGizmo& c : b3_.gizmos) {
        if (c.type != 6065) continue;
        if (c.crateAttackWait > 0) --c.crateAttackWait;
        if (c.crateLandWait > 0) --c.crateLandWait;
    }
}

// Message 0x4a: Crate vf61 @005019e0 case 0x4a [C]. Ignored while +0x148 > 0; the kind must pass vf254 (crateCanBeHit; every sender
// asks it first, and a fireball turned down plays "HitBlock" instead); the kind becomes a hit class (crateAttackClass) and the
// damage is FUN_00502b60(class, SubType) (crateHitDamage). Unless it broke, +0x148 = 2. The boxes touch when their edges meet
// (the senders compare with <=).
bool LevelViewer::attackCrates(float l, float t, float r, float b, int kind, bool big, bool shoe) {
    bool took = false;
    const int form = form_ == powerup::Form::Giant ? 0xe : player_.big() ? 2 : 1;
    for (size_t i = 0; i < b3_.gizmos.size(); ++i) {
        StageGizmo& c = b3_.gizmos[i];
        if (!c.active || c.type != 6065 || c.crateHp < 1) continue;
        if (c.left() > r || c.right() < l || c.top() > b || c.bottom() < t) continue;
        if (!StageGizmo::crateCanBeHit(kind, c.crateKind)) continue;
        took = true;
        if (c.crateAttackWait > 0) continue;
        const int cls = StageGizmo::crateAttackClass(kind, big, form, shoe);
        damageCrate(i, cls < 0 ? 0 : StageGizmo::crateHitDamage(cls, c.crateKind));
        if (c.active) c.crateAttackWait = 2;
    }
    return took;
}

// Message 0x48 from a ground pound (Demo FUN_005d6fb0: Mario in state 0xe / 0x10 falling faster than 1.0, his lower half down to
// 2 px under his feet; the Crate's vf250 @00503d50 lets kind 3 through for those two states) -> case 0x48 -> FUN_00502e00 [C]: only
// while +0x138 < 1 and with at least 1 px of sideways overlap; class crateLandClass (6 for the Goomba's Shoe, 4 small Mario, 5
// otherwise); then +0x138 = 4.
void LevelViewer::poundCrates(float l, float t, float r, float b) {
    bool shoe = false;
    for (const GoombaShoe& s : b3_.shoes) shoe = shoe || s.mounted();
    for (size_t i = 0; i < b3_.gizmos.size(); ++i) {
        StageGizmo& c = b3_.gizmos[i];
        if (!c.active || c.type != 6065 || c.crateHp < 1 || c.crateLandWait > 0) continue;
        if (c.top() > b || c.bottom() < t) continue;
        if (std::min(c.right(), r) - std::max(c.left(), l) < 1.0f) continue;
        c.crateLandWait = 4;
        damageCrate(i, StageGizmo::crateHitDamage(StageGizmo::crateLandClass(!player_.big(), shoe), c.crateKind));
    }
}

// Yoshi (8001 / 8005 / 8006 / 8007), see Vehicles.h for what is confirmed and what is a guess.
// Landing on his back mounts; Up + Jump gets off; Run = tongue (or spit when the mouth is full); Red spits fire,
// Yellow shakes the ground on landing and Blue flutters, both while holding an enemy (Demo 2.1 rules, Vehicles.h).
void LevelViewer::updateYoshi() {
    auto& ys = b3_.yoshis;
    const bool runEdge = input_.run && !b3_.yoshiPrevRun;
    b3_.yoshiPrevRun = input_.run;
    b3_.yoshiPrevDown = input_.down;
    const float stageH = static_cast<float>(level_.heightTiles * T);
    const YoshiVehicle::SolidFn solid = [this](int tx, int ty) {
        const TileCollision c = collisionAt(tx, ty);
        return c == TileCollision::Solid || c == TileCollision::SemiSolid;
    };
    const float winL = camX_ - 128.0f, winR = camX_ + screenLayout().worldW + 32.0f;
    const float winT = camY_ - 256.0f, winB = camY_ + screenLayout().worldH + 128.0f;
    for (YoshiVehicle& yv : ys) {
        // An egg hatches from the object window on (updateEnemies, FUN_00588d40 [C]).
        if (yv.hatching() && yv.x() > winL && yv.x() < winR && yv.y() > winT && yv.y() < winB && yv.tickHatch()) {
            playSE("YoshiEggBreak");  // FUN_00506290 [C]
            scatterEggshell(yv.x(), yv.y());
        }
        yv.tick(stageGravity_, stageH, solid);
    }
    if (b3_.yoshiRider >= static_cast<int>(ys.size())) b3_.yoshiRider = -1;
    placeTongueCatch();  // the caught thing follows the tip; gone (eaten) once the tongue is in
    if (dyingTicks_ > 0) return;

    if (b3_.yoshiRider < 0) {
        if (b3_.shoeRider >= 0 || b3_.clownRider >= 0) return;  // already riding the shoe or car
        for (size_t i = 0; i < ys.size(); ++i) {
            if (ys[i].canMount(player_.x(), player_.y(), player_.vy())) {
                // FUN_00506bc0 / FUN_005ea9e0: Mario stops, takes Yoshi's facing, "YoshiRide" [C]. Feet on Yoshi's feet:
                // the combined 12 x 28 body stands where Yoshi stood (see the ride box in the main tick).
                ys[i].mount();
                stats::bump(stats::YoshiRides);
                b3_.yoshiRider = static_cast<int>(i);
                player_.setFacing(ys[i].facing());
                player_.spawn(ys[i].x() - static_cast<float>(ys[i].facing()), ys[i].y());
                b3_.yoshiPrevJump = input_.jump;
                b3_.yoshiWasOnGround = true;
                playSE("YoshiRide");
                break;
            }
        }
        return;
    }

    YoshiVehicle& yv = ys[b3_.yoshiRider];
    if (!yv.mounted()) { b3_.yoshiRider = -1; return; }
    yv.syncRider(player_.x(), player_.y(), player_.facing());
    const bool jumpEdge = input_.jump && !b3_.yoshiPrevJump;
    b3_.yoshiPrevJump = input_.jump;

    // Up held + Jump pressed: Mario jumps off with Yoshi's speed (Mario state 7); Yoshi stays (FUN_005e0890) [C].
    if (input_.up && jumpEdge) {
        yv.dismount();
        player_.bounce(true);  // Mario's own jump [I: state 7 through the bounce helper]
        b3_.yoshiRider = -1;
        return;
    }
    // Blue: jumping (or Jump again after 12 ticks of it) while holding an enemy flutters (state 0x58) [C].
    if (jumpEdge && yv.canFlutter() && (!yv.fluttering() || yv.flutterRestartable())) {
        player_.push(player_.vx(), yv.startFlutter(player_.vy()));
        ++b3_.yoshiFlightLift;
    } else if (yv.fluttering()) {
        const float vy = yv.flutterStep(player_.onGround());
        if (yv.fluttering()) { player_.push(player_.vx(), vy); ++b3_.yoshiFlightLift; }
    }
    // Yellow: landing while holding an enemy: two shock waves along the ground and a 24-tick shake (FUN_00509e10) [C].
    // The waves (object 0x178b) are not built as objects: each knocks the grounded enemies it reaches, travelling
    // 2 px a tick for the shake's length [I].
    const bool onGround = player_.onGround();
    if (onGround && !b3_.yoshiWasOnGround && yv.shocksOnLanding()) {
        b3_.quakeTimer = YoshiVehicle::kShockShake;
        playSE("Thwomp");
        const float reach = YoshiVehicle::kShockSpeed * YoshiVehicle::kShockShake + YoshiVehicle::kRideWidth * 0.5f;
        for (Enemy& e : enemies_) {
            if (e.state() == Enemy::State::Gone || e.state() == Enemy::State::KnockedAway) continue;
            if (std::fabs(e.x() - player_.x()) < reach && std::fabs(e.y() - player_.y()) < 8.0f) {
                e.knockAway(player_.x());
                score_ += 200;
            }
        }
    }
    b3_.yoshiWasOnGround = onGround;

    // Run: the tongue with an empty mouth, a spit with a full one (FUN_005091f0) [C]. Mario's own fireball is off while
    // he rides Yoshi (FUN_005d5170; updateFireballs checks yoshiMounted()).
    if (runEdge) {
        if (yv.hasMouthItem()) {
            const int kind = yv.mouthKind();
            const int held = yv.spit();
            const int dir = yv.facing();
            const float sx = yv.x() + dir * YoshiVehicle::kTongueX, sy = yv.y() - YoshiVehicle::kTongueY;
            if (yv.spitsFire(held)) {  // YoshiFire 0xfa5: one, three in a spread for a Fire Mario rider (Demo 2.1) [C] (LevelViewerBubbles.cpp)
                spitYoshiFire(sx, sy + 8.0f, dir, form_ == powerup::Form::Fire);
                playSE("YoshiFire");
            } else if (YoshiVehicle::isEnemyType(held)) {  // state 0x69 / 0x6a (Down): a kicked / placed shell [I]
                enemies_.emplace_back(static_cast<Enemy::Kind>(kind), sx, yv.y());
                Enemy& sh = enemies_.back();
                sh.setType(held);
                sh.activate(player_.x());
                sh.stomp(0.0f);
                if (!input_.down) sh.kick(sx - dir * 5.0f);
                playSE("YoshiSpit");
            } else {
                playSE("YoshiSpit");
            }
        } else if (yv.startTongue()) {
            playSE("YoshiTongue");
        }
    }

    // The tip catches the first catchable thing (vtable +0x418): every enemy kind here; of the plants (PiranhaPlant /
    // JumpingPiranhaPlant FUN_0046cd50 [C]) all but 0xbcc = 3020 Muncher, so the Piranha Plant 3003, Fire Piranha 3026,
    // Aggressive 3051 and Jumping 3084 are all eaten, in every style. Items are taken through yoshiTongueReaches (updateItems).
    // Koopas, Buzzy and Spiny stay in the mouth; the rest is swallowed [C]. The caught one rides the tip back (placeTongueCatch).
    if (yv.tongueCatching()) {
        const float tx = yv.tongueTipX(), ty = yv.tongueTipY();
        bool caught = false;
        for (Enemy& e : enemies_) {
            if (e.state() == Enemy::State::Gone || e.state() == Enemy::State::KnockedAway) continue;
            if (e.kind() == Enemy::Kind::Piranha && e.type() == 0xbcc) continue;
            // A plant: only the part out of its pipe / wall / ceiling can be reached (Enemy::piranhaOutBox, along the plant's own
            // axis: vertical for Direction 0 / 2, horizontal for 1 / 3); one fully inside is not touched, so the tongue never
            // takes it through the tiles (ours [I]: they are in the way). Other enemies: their whole box.
            const Enemy::Box ob = e.piranhaOutBox();
            if (ob.empty()) continue;
            if (tx > ob.l - YoshiVehicle::kTongueReach && tx < ob.r + YoshiVehicle::kTongueReach && ty > ob.t - 2.0f && ty < ob.b + 2.0f) {
                const bool hold = e.kind() == Enemy::Kind::GreenKoopa || e.kind() == Enemy::Kind::RedKoopa ||
                                  e.kind() == Enemy::Kind::Buzzy || e.kind() == Enemy::Kind::Spiny;
                // RedKoopa 0xbc1 is held as 0xbba (FUN_005087a0) [C]; it comes back out as a red shell here [I].
                yv.catchWithTongue(e.type(), static_cast<int>(e.kind()), hold);
                tongueEnemies_.push_back(e);
                e.remove();
                score_ += 100;
                caught = true;
                break;
            }
        }
        // Aggressive / Jumping Piranha Plants: the same rule as the plain plant above, on the part of the 16 x 24 body that is
        // out of the pipe (bodyTop() down to the mouth y, or to the feet drawY() while a Jumping one is above the mouth). This box
        // used to sit 24 px above the drawn plant and skipped a plant with rise <= 4, so the tongue went through it on screen.
        for (VariantEnemy& v : b3_.variants) {
            if (caught) break;
            if (v.gone() || !v.isPiranha() || v.rise() <= 0.0f) continue;
            if (std::fabs(v.x - tx) < v.halfWidth() + YoshiVehicle::kTongueReach && ty > v.bodyTop() - 2.0f &&
                ty < std::min(v.drawY(), v.y) + 2.0f) {
                yv.catchWithTongue(v.type, 0, false);
                tongueVariants_.push_back(v);
                v.remove();
                score_ += 100;
                caught = true;
            }
        }
        if (caught) placeTongueCatch();
    }
    if (yv.takeSwallow()) playSE("YoshiSwallow");
}

// Demo 2.1 FUN_004532f0 [C]: while the tongue holds something, it is put at (tongue x +-(length + 4), tongue y + 4) every tick; at
// tick 0x15 it is destroyed and Yoshi has it. That the point set (vtable +0x4b8) is the feet / bottom centre is [I].
void LevelViewer::placeTongueCatch() {
    if (tongueEnemies_.empty() && tongueVariants_.empty()) return;
    const YoshiVehicle* holder = nullptr;
    for (const YoshiVehicle& yv : b3_.yoshis)
        if (yv.tongueHolding()) { holder = &yv; break; }
    if (!holder) { tongueEnemies_.clear(); tongueVariants_.clear(); return; }  // the tongue is in: eaten
    const float x = holder->tongueBaseX() + holder->facing() * (holder->tongueLength() + 4.0f);
    const float feet = holder->tongueBaseY() + 4.0f;
    for (Enemy& e : tongueEnemies_) {
        e.bubbleAt(x, feet);
        e.bubbleAt(x, feet - (e.y() - feet));  // y() adds a plant's sink: keep the drawn feet on the point
    }
    for (VariantEnemy& v : tongueVariants_) { v.x = x; v.setFeet(feet); }
}

// A Yoshi still in his egg (YoshiVehicle::tickHatch) [C]. A V_Yoshi sheet has the names (Demo 2.1 FUN_0050aa70: "Egg" to tick 8,
// "Hatch" 8 ticks a frame to 28, "BabyIdle" 12 a frame to 44, then "Crouch"); a style with only the Vehicle sheet its frames
// (v7.8 FUN_005a7c50: 1, 2, 4, 3, then the body 7). False: no such art, the caller draws what it always drew.
bool LevelViewer::drawYoshiEgg(float x, float y, int t, bool baby, const char* sheetName, int cx, int cy, bool left) {
    const SpriteSheet* s = nullptr;
    SDL_Texture* tex = nullptr;
    bool own = nesYoshiStyle(level_.gameTheme) || nesYoshiStyle(catalog_.real(level_.gameTheme, level_.theme).style);
    for (const std::string& d : styleSpriteDirs_) own = own || vfs::exists(std::filesystem::path(d) / (std::string(sheetName) + ".sprite"));
    if (!own && yoshiVehicleArt(s, tex)) {
        const int fi = t < YoshiVehicle::kCrackAt ? 1 : t < YoshiVehicle::kShellAt ? 2 : t < 36 ? 4 : t < YoshiVehicle::kGrowAt || baby ? 3 : 7;
        if (fi == 7) {  // crouching: body and head, as he is drawn grown
            const YoshiParts p = yoshiParts(YoshiPose::Crouch, false, t, t / 6, false, false);
            drawFrame(s, tex, p.body, x, y, cx, cy, left);
            drawFrame(s, tex, p.head, x + (left ? -p.hx : p.hx), y + p.hy, cx, cy, left);
        } else if (fi < static_cast<int>(s->frames.size())) {
            drawFrame(s, tex, fi, x, y, cx, cy, left);
        } else {
            return false;
        }
        return true;
    }
    s = objectSheet(sheetName);
    tex = s ? sheetTexture(sheetName, s) : nullptr;
    if (!s || !tex) return false;
    const bool idle = t >= YoshiVehicle::kShellAt && (baby || t < YoshiVehicle::kGrowAt);
    const char* name = t < YoshiVehicle::kCrackAt ? "Egg" : t < YoshiVehicle::kShellAt ? "Hatch" : idle ? "BabyIdle" : "Crouch";
    const SpriteAnimation* a = s->animation(name);
    if (!a || a->frames.empty()) return false;
    const int n = static_cast<int>(a->frames.size());
    const int fi = t < YoshiVehicle::kCrackAt ? 0 : t < YoshiVehicle::kShellAt ? std::min((t - YoshiVehicle::kCrackAt) / 8, n - 1)
                   : idle ? (t - YoshiVehicle::kShellAt) / 12 % n : 0;
    drawFrame(s, tex, a->frames[static_cast<size_t>(fi)], x, y, cx, cy, left);
    return true;
}

// Yoshi's tongue (Demo 2.1 YoshiTongue draw FUN_00453eb0 [C]): Bullet.sprite frame 10 (a 4 x 2 strip) every 4 px from the
// tongue's point out to its length, then frame 11 (the 8 x 6 tip) at the length, all at priority 0x46 = 70 (over Yoshi 61 and
// his rider 67), mirrored when he faces left. The frames' own offsets (7, 1) / (7, 3) put the root 7 px back, inside his open
// "Attack" mouth, so the tongue comes out of the mouth. It used to be a pink box drawn by us, from x +-19 out, under Mario.
void LevelViewer::drawYoshiTongues(int cx, int cy) {
    for (const YoshiVehicle& yv : b3_.yoshis) {
        if (yv.gone() || !yv.tongueOut() || yv.baby()) continue;
        const auto lerpHere = lerpScope(b3_.yoshis, yv);
        const bool left = yv.facing() < 0;
        const float x0 = yv.tongueBaseX(), y0 = yv.tongueBaseY();
        const int len = static_cast<int>(yv.tongueLength());
        const SpriteSheet* sh = nullptr;
        SDL_Texture* tex = nullptr;
        if (sheetWithFrame("Bullet", 11, sh, tex)) {
            for (int i = 0; i < len; i += 4) drawFrame(sh, tex, 10, x0 + (left ? -i : i), y0, cx, cy, left);
            drawFrame(sh, tex, 11, x0 + (left ? -len : len), y0, cx, cy, left);
            continue;
        }
        // No Bullet sheet with the tongue frames in this style: the same pieces as plain red boxes (ours).
        if (playing_) noteFallback("STANDIN", "Yoshi's tongue: no Bullet.sprite frames 10 / 11 in this style, red boxes instead");
        SDL_SetRenderDrawColor(renderer_, 224, 48, 40, 255);
        const float root = left ? x0 + 3.0f : x0 - 7.0f, tip = left ? x0 - len - 1.0f : x0 + len - 7.0f;
        const WorldDst stem = worldDst(std::min(root, tip), y0 - 1.0f, std::fabs(tip - root) + 4.0f, 2.0f, cx, cy);
        const SDL_Rect s{stem.ix, stem.iy, stem.iw, stem.ih};
        SDL_RenderFillRect(renderer_, &s);
        const WorldDst head = worldDst(tip, y0 - 3.0f, 8.0f, 6.0f, cx, cy);
        const SDL_Rect h{head.ix, head.iy, head.iw, head.ih};
        SDL_RenderFillRect(renderer_, &h);
    }
}

// Items the tongue touches are picked up as if Mario touched them (updateItems).
bool LevelViewer::yoshiTongueReaches(float x, float y) const {
    if (b3_.yoshiRider < 0 || b3_.yoshiRider >= static_cast<int>(b3_.yoshis.size())) return false;
    const YoshiVehicle& yv = b3_.yoshis[b3_.yoshiRider];
    return yv.mounted() && yv.tongueOut() && std::fabs(x - yv.tongueTipX()) < 8.0f && std::fabs(y - yv.tongueTipY()) < 10.0f;
}

// hurtPlayer hook: a mounted Yoshi takes the hit instead of Mario.
bool LevelViewer::yoshiAbsorbHit() {
    if (b3_.yoshiRider < 0 || b3_.yoshiRider >= static_cast<int>(b3_.yoshis.size())) return false;
    YoshiVehicle& yv = b3_.yoshis[b3_.yoshiRider];
    if (!yv.mounted()) return false;
    // FUN_005e5d30 -> FUN_00506c70 [C]: Mario takes no damage; Yoshi drops him (Mario stands about 20 px above Yoshi's
    // feet: the rider body was 28 high, so his feet stay put here) and runs off, "YoshiDamaged". The 90 grace ticks are
    // ours, so the same enemy does not hit Mario on the next tick [I].
    yv.hurtRunOff();
    b3_.yoshiRider = -1;
    invincibleTicks_ = 90;
    playSE("YoshiDamaged");
    return true;
}

// Goomba's Shoe (8004) and Clown Car (8003). Mounting by landing on them from above, Run + Down dismounts [guess]; a hit knocks
// the rider off and leaves them standing (Demo 2.1 [C]). Shoe: small hops while walking. Car: Left / Right steer, Up (or Jump)
// rises, Down sinks faster, and Mario sits in it.
void LevelViewer::updateVehicles() {
    const bool runEdge = input_.run && !b3_.vehPrevRun;
    const bool downEdge = input_.down && !b3_.vehPrevDown;
    b3_.vehPrevRun = input_.run;
    b3_.vehPrevDown = input_.down;
    auto& shoes = b3_.shoes;
    auto& cars = b3_.clownCars;
    for (GoombaShoe& gs : shoes) gs.tick();
    for (ClownCar& cc : cars) cc.tick();
    if (b3_.shoeRider >= static_cast<int>(shoes.size())) b3_.shoeRider = -1;
    if (b3_.clownRider >= static_cast<int>(cars.size())) b3_.clownRider = -1;
    {   // shoes, helmets and springs with nothing under them fall
        const std::vector<SolidBox>* boxes = crateBoxes();
        const auto at = [this](int tx, int ty) { return collisionAt(tx, ty); };
        const float bottom = static_cast<float>(level_.heightTiles * T);
        for (GoombaShoe& gs : shoes) gs.fall(at, boxes, stageGravity_, bottom);
        for (ShellHelmet& hm : b3_.helmets) hm.fall(at, boxes, stageGravity_, bottom);
        for (Spring& sp : b2_.springs) sp.fall(at, boxes, stageGravity_, bottom);
    }
    updateCarFlames();
    if (dyingTicks_ > 0) return;
    const float px = player_.x(), py = player_.y();
    const bool dismountInput = (input_.down && runEdge) || (input_.run && downEdge);

    // Goomba's Shoe
    if (b3_.shoeRider < 0 && b3_.yoshiRider < 0 && b3_.clownRider < 0) {
        for (size_t i = 0; i < shoes.size(); ++i) {
            if (shoes[i].canMount(px, py, player_.vy())) {
                shoes[i].mount();
                b3_.shoeRider = static_cast<int>(i);
                playSE("Stomp");
                break;
            }
        }
    } else if (b3_.shoeRider >= 0) {
        GoombaShoe& gs = shoes[b3_.shoeRider];
        if (!gs.mounted()) {
            b3_.shoeRider = -1;
        } else {
            gs.syncRider(px, py);
            if (dismountInput) {
                gs.dismount();
                player_.push(player_.vx(), -4.5f);  // hop off [guess]
                b3_.shoeRider = -1;
            } else if (gs.powerUp() && downEdge && !input_.run) {
                player_.push(0.0f, GoombaShoe::kPowerLeapVy);  // PowerUp shoe: Down leaps straight up (state 0xe; no SE there) [C numbers]
            } else if (const float fv = gs.flutter(player_.vy(), player_.onGround(), input_.jump); fv != player_.vy()) {
                player_.push(player_.vx(), fv);  // Winged shoe: Jump held slows the fall (state 0x46) [C numbers]
            } else if (gs.hopDue(player_.onGround(), input_.left != input_.right)) {
                player_.push(player_.vx(), GoombaShoe::kHopVy);  // the shoe hops with Mario; no sound there [C]
            }
        }
    }

    // Clown Car
    if (b3_.clownRider < 0 && b3_.yoshiRider < 0 && b3_.shoeRider < 0) {
        for (size_t i = 0; i < cars.size(); ++i) {
            if (cars[i].canMount(px, py, player_.vy())) {
                cars[i].mount();
                b3_.clownRider = static_cast<int>(i);
                playSE("Stomp");
                break;
            }
        }
    } else if (b3_.clownRider >= 0) {
        ClownCar& cc = cars[b3_.clownRider];
        if (!cc.mounted()) {
            b3_.clownRider = -1;
        } else if (dismountInput) {
            cc.dismount();
            player_.push(player_.vx(), -2.0f);  // Mario drops out of the car [guess]
            b3_.clownRider = -1;
        } else {
            const int dx = (input_.right ? 1 : 0) - (input_.left ? 1 : 0);
            const int dy = input_.jump || input_.up ? -1 : input_.down ? 1 : 0;  // Jump rises too (ours)
            const float carX = cc.x(), carY = cc.y();
            cc.setFacing(dx);
            fireClownCar(cc);
            cc.tickFlight(dx, dy, stageGravity_);
            if (cc.collide([this](int tx, int ty) { return collisionAt(tx, ty); }, carX, carY)) playSE("HitBlock");
            if (flagX_ >= 0 && !flagCanJumpOver_)  // the invisible walls over the flagpole stop the car too
                cc.setPosition(goalseq::poleWallX(carX, cc.x(), cc.y(), player_.halfWidth(), flagX_, flagBaseY_ - goalseq::kPoleHeight), cc.y());
            player_.shift(cc.x() - px, cc.y() - ClownCar::riderUp(player_.height()) - py);  // he looks out over the rim
            player_.push(0.0f, 0.0f);                  // no fall of his own while he is in it
        }
    }
}

// The Fire Clown Car's shots (Demo 2.1 FUN_0050d260, the same in v7.8) [C]: from 6 px ahead and 10 px up at speed 4, level; with a
// Fire Mario in it two more, 1 px a tick up and down. The big one (BowserFire 0xfa2 with source 0xfae) is Bowser's flame picture.
void LevelViewer::fireClownCar(ClownCar& cc) {
    const int shot = cc.tickFire(input_.run);
    if (shot == 0) return;
    const bool three = form_ == powerup::Form::Fire;
    const int most = ClownCar::kShotsOut * (three ? 3 : 1);
    const int out = shot == 2 ? static_cast<int>(b3_.carFlames.size())
                              : static_cast<int>(std::count_if(fireballs_.begin(), fireballs_.end(), [](const Fireball& f) { return f.carShot(); }));
    if (out >= most) return;
    const float x = cc.x() + cc.facing() * ClownCar::kShotX, y = cc.y() - ClownCar::kShotY, vx = cc.facing() * ClownCar::kShotSpeed;
    for (int i = 0; i < (three ? 3 : 1); ++i) {
        const float vy = i == 1 ? -1.0f : i == 2 ? 1.0f : 0.0f;
        if (shot == 2) b3_.carFlames.push_back({x, y, vx, vy});
        else fireballs_.push_back(Fireball::fromCar(x, y, vx, vy));
    }
    playSE("ThrowFireball");
}

// The big shot in flight: goes on through enemies (attack kind 0, FUN_00450680), stops at a wall and there breaks the bricks in the
// 3 x 3 blocks round it and flips an ON/OFF switch (BowserFire::vfunction60 / FUN_00451150) [C].
void LevelViewer::updateCarFlames() {
    auto& fl = b3_.carFlames;
    if (fl.empty()) return;
    const float l = camX_ - 32.0f, r = camX_ + screenLayout().worldW + 32.0f, t = camY_ - 32.0f, b = camY_ + screenLayout().worldH + 32.0f;
    for (Batch3State::CarFlame& f : fl) {
        ++f.age;
        f.px += f.vx;
        f.py += f.vy;
        if (f.px < l || f.px > r || f.py < t || f.py > b) { f.alive = false; continue; }
        const float hw = BowserFire::kHalfWidth, h = BowserFire::kHeight;
        attackEnemies(f.px - hw, f.py - h, f.px + hw, f.py, 0, f.px - f.vx);
        const auto tile = [](float v) { return static_cast<int>(std::floor(v / T)); };
        const int front = tile(f.px + (f.vx > 0 ? hw : -hw));
        const bool wall = collisionAt(front, tile(f.py - 1.0f)) == TileCollision::Solid || collisionAt(front, tile(f.py - h)) == TileCollision::Solid;
        const bool edge = f.vy != 0.0f && collisionAt(tile(f.px), tile(f.vy > 0 ? f.py : f.py - h)) == TileCollision::Solid;
        if (!wall && !edge) continue;
        const int cx = tile(f.px), cy = tile(f.py - 8.0f);
        for (int ty = cy - 1; ty <= cy + 1; ++ty)
            for (int tx = cx - 1; tx <= cx + 1; ++tx) {
                if (tx < 0 || ty < 0 || tx >= level_.widthTiles || ty >= level_.heightTiles) continue;
                const uint16_t id = level_.tileAt(tx, ty);
                const CustomBlockDef* cb = custom_.def(id);
                if (id == 1 || (cb && cb->strength == 1)) hitBlock(tx, ty, true);
                else if (id == 0xB0) pressOnOff();
            }
        spawnEffect(FxKind::FireBoom, f.px, f.py);
        f.alive = false;
    }
    fl.erase(std::remove_if(fl.begin(), fl.end(), [](const Batch3State::CarFlame& f) { return !f.alive; }), fl.end());
}

// Helmets (9001 Buzzy, 9002 Spiny): touching one wears it. Only one helmet is worn at a time [guess].
void LevelViewer::updateHelmets() {
    if (dyingTicks_ > 0 || b3_.helmetWorn >= 0) return;
    const float px = player_.x(), py = player_.y();
    for (size_t i = 0; i < b3_.helmets.size(); ++i) {
        ShellHelmet& hm = b3_.helmets[i];
        if (hm.worn() || hm.broken()) continue;
        if (std::fabs(hm.x() - px) < 12.0f && std::fabs(hm.y() - py) < 16.0f) {
            hm.equip();
            b3_.helmetWorn = static_cast<int>(i);
            playSE(hm.kind() == ShellHelmet::Kind::Spiny ? "HelmetWearSpike" : "HelmetWear");  // HelmetObjectBase FUN_0059de20, FUN_0055e160 [C]
            break;
        }
    }
}

bool LevelViewer::wearingSpinyHelmet() const {
    return b3_.helmetWorn >= 0 && b3_.helmetWorn < static_cast<int>(b3_.helmets.size()) &&
           b3_.helmets[b3_.helmetWorn].spikesOverhead();
}

// hurtPlayer hook (after yoshiAbsorbHit): one hit is taken by the car, else the shoe (both stay), else the helmet. Mario keeps his
// power-up and is invincible for a moment [guess]. Returns true when the hit was absorbed.
bool LevelViewer::wearableAbsorbHit() {
    if (b3_.clownRider >= 0 && b3_.clownRider < static_cast<int>(b3_.clownCars.size())) {
        b3_.clownCars[b3_.clownRider].dismount();
        player_.push(player_.vx(), -2.0f);  // as getting out [guess]
        b3_.clownRider = -1;
        invincibleTicks_ = 90;
        playSE("Kicked");
        return true;
    }
    if (b3_.shoeRider >= 0 && b3_.shoeRider < static_cast<int>(b3_.shoes.size())) {
        b3_.shoes[b3_.shoeRider].dismount();
        player_.push(player_.vx(), -4.5f);  // as getting out [guess]
        b3_.shoeRider = -1;
        invincibleTicks_ = 90;
        playSE("Kicked");
        return true;
    }
    if (b3_.helmetWorn >= 0 && b3_.helmetWorn < static_cast<int>(b3_.helmets.size())) {
        b3_.helmets[b3_.helmetWorn].breakOff();
        b3_.helmetWorn = -1;
        player_.setPropeller(propellerEquipped());
        invincibleTicks_ = 90;
        playSE("PowerDownHelmet");
        return true;
    }
    return false;
}

// Light Blocks (6041). The small ones are carried, kicked and thrown like the POW block and the P-Switch, and Mario stands on
// both kinds (LightBlock.h). N-15: they land on solid and one-way tiles and stack on each other and on crates.
void LevelViewer::updateLightBlocks() {
    auto& lbs = b3_.lightBlocks;
    const float stageH = static_cast<float>(level_.heightTiles * Level::kTileSize);
    const auto wall = [&](int tx, int ty) { return collisionAt(tx, ty) == TileCollision::Solid; };
    const auto ground = [&](int tx, int ty) {
        const TileCollision c = collisionAt(tx, ty);
        return c == TileCollision::Solid || c == TileCollision::SemiSolid;
    };
    const auto over = [](const LightBlock& a, float x, float y, const LightBlock& b) {
        return x - a.half() < b.right() - 0.01f && x + a.half() > b.left() + 0.01f && y - a.half() * 2 < b.bottom() - 0.01f && y > b.top() + 0.01f;
    };
    if (heldLight_ >= static_cast<int>(lbs.size()) || (heldLight_ >= 0 && !lbs[static_cast<size_t>(heldLight_)].isCarried())) heldLight_ = -1;
    if (heldLight_ >= 0) {
        LightBlock& hb = lbs[static_cast<size_t>(heldLight_)];
        float x, y;
        carryAnchor(x, y);  // the same hand spot for everything he carries [C]
        if (canCarry()) {
            hb.setPosition(x, y);
        } else {
            const float f = static_cast<float>(player_.facing());
            x = player_.x() + f * (player_.halfWidth() + 8.0f);
            if (input_.down) y = player_.y();
            // Never let go inside a wall: back out to its near side.
            const auto cell = [](float v) { return static_cast<int>(std::floor(v / T)); };
            const int side = cell(x + (f > 0 ? 7.99f : -8.0f));
            if (wall(side, cell(y - 1.0f)) || wall(side, cell(y - 15.0f))) x = f > 0 ? side * T - 8.0f : (side + 1) * T + 8.0f;
            // ...nor inside another block: on top of it.
            for (int tries = 0; tries < 4; ++tries)
                for (const LightBlock& o : lbs)
                    if (&o != &hb && over(hb, x, y, o)) y = o.top();
            hb.setPosition(x, y);
            if (input_.down) hb.release(0.0f, 0.0f);              // 0x6c put down
            else if (input_.up) hb.release(f * 1.0f, -8.0f);      // 0x6d thrown up
            else { hb.release(f * 3.3f, -2.0f); kickPoseTicks_ = 8; }  // 0x37 kicked
            playSE("Kicked");
            heldLight_ = -1;
            carryCooldown_ = 16;
        }
    }
    for (size_t i = 0; i < lbs.size(); ++i) {
        LightBlock& lb = lbs[i];
        const float prevY = lb.y();
        if (lb.vx() != 0.0f)  // a kicked block stops against the next one
            for (size_t j = 0; j < lbs.size(); ++j)
                if (j != i && !lbs[j].isCarried() && !over(lb, lb.x(), lb.y(), lbs[j]) && over(lb, lb.x() + lb.vx(), lb.y(), lbs[j])) lb.stopX();
        lb.tick(stageGravity_, stageH, ground, wall);
        for (size_t j = 0; j < lbs.size(); ++j)
            if (j != i && !lbs[j].isCarried()) lb.settleOn(prevY, lbs[j].left(), lbs[j].top(), lbs[j].right(), lbs[j].bottom());
        for (const StageGizmo& g : b3_.gizmos)
            if (StageGizmo::isCrate(g)) lb.settleOn(prevY, g.left(), g.top(), g.right(), g.bottom());
        lb.tickLight(static_cast<int64_t>(playClock_));  // 2.1's stage frame counter (+0x36c), from 0 each run
    }
    if (dyingTicks_ > 0) return;
    // Pick up: run held, the block at his side in front of him; the top one of a stack.
    if (!holding() && carryCooldown_ == 0 && canCarry()) {
        int best = -1;
        for (size_t i = 0; i < lbs.size(); ++i) {
            const LightBlock& lb = lbs[i];
            const float gap = (lb.x() - player_.x()) * static_cast<float>(player_.facing());
            if (lb.big() || gap <= 0.0f || gap > player_.halfWidth() + 9.0f) continue;
            if (player_.y() <= lb.top() + 2.0f || player_.y() - player_.height() >= lb.bottom() - 4.0f) continue;
            if (best < 0 || lb.y() < lbs[static_cast<size_t>(best)].y()) best = static_cast<int>(i);
        }
        if (best >= 0) {
            heldLight_ = best;
            LightBlock& lb = lbs[static_cast<size_t>(best)];
            float x, y;
            carryAnchor(x, y);
            lb.setCarried(true);
            lb.setPosition(x, y);
        }
    }
    int rideNow = -1;
    for (size_t i = 0; i < lbs.size(); ++i) {
        const LightBlock& lb = lbs[i];
        if (lb.isCarried()) continue;
        const float x = player_.x(), y = player_.y(), hw = player_.halfWidth();
        const bool above = player_.vy() >= 0.0f && x + hw > lb.left() && x - hw < lb.right();
        const SolidHit h = resolveAgainstRect(x - hw, y - player_.height(), x + hw, y, player_.vy(), lb.left(), lb.top(), lb.right(), lb.bottom());
        if (h.landOn || (!h.hit && above && (std::fabs(y - lb.top()) <= 0.01f || (lightRide_ == static_cast<int>(i) && y <= lb.top() && lb.top() - y <= 6.0f)))) {
            player_.standOn(lb.top());
            rideNow = static_cast<int>(i);
        } else if (h.headHit) {
            player_.bumpHead(h.headY);
        } else if (h.hit) {
            player_.shift(h.dx, 0.0f);
            if (h.dx != 0 && (player_.vx() > 0) == (h.dx < 0)) player_.slide(0.0f);
        }
    }
    lightRide_ = rideNow;
}

void LevelViewer::updateBatch3() {
    if (dyingTicks_ > 0) return;
    const float px = player_.x(), py = player_.y(), ph = player_.height();
    const float ml = px - player_.halfWidth(), mr = px + player_.halfWidth(), mt = py - ph, mb = py;
    // Star Mario: every Batch 3 enemy he touches is knocked away, before its contact can hurt him. These lists had no star code.
    // [I]: the rule the other lists use (Batch1 / Batch2: knocked away
    // on touch); 2.1's star sender was not found in ProcessOverlappedEnemy (FUN_005cfa00), so the kind is Giant Mario's 0x10,
    // the touch nearly every class takes (HitRules.h). Bosses keep their own rules (not in this call).
    if (starTicks_ > 0) attackEnemies(ml - 1.0f, mt - 1.0f, mr + 1.0f, mb + 1.0f, hit::Giant, px, AttackLists::Batch3);
    const float camL = static_cast<float>(camX_), camT = static_cast<float>(camY_);
    const float camR = camL + screenLayout().worldW, camB = camT + screenLayout().worldH;
    const float stageW = static_cast<float>(level_.widthTiles * T);
    const float stageH = static_cast<float>(level_.heightTiles * T);
    const bool isFalling = player_.vy() > 0;

    if (b3_.quakeTimer > 0) --b3_.quakeTimer;

    tickRain();  // Weather Rain (6039) areas: the counters follow Mario in / out of them
    // Weather Wind (6038).
    if (b3_.weather.windActive) {
        const float px = player_.x(), py = player_.y();
        for (const auto& w : b3_.weather.windAreas) {
            const auto& a = w.box;
            if (!(px >= a[0] && px <= a[2] && py >= a[1] && py <= a[3])) continue;  // only inside a Wind's box (stage-wide before: Mario drifted from tick 1 in 30 stages)
            // X only, like the original (7.8 FUN_0044b450 [C]): speed, jump and fall carry on. It called spawn() here, which zeroed
            // the speeds and the ground flag every tick: a Mario who fell into a Wind hung there, unable to move (Tree Valley, Beta 6).
            const float dx = WeatherEffect::windStep(w, px);
            if (dx == 0.0f) break;
            const float edge = px + (dx > 0 ? player_.halfWidth() : -player_.halfWidth()) + dx;
            const int tx = static_cast<int>(std::floor(edge / T));
            bool wall = false;  // the original skips the push when Mario is against a wall on that side (vfunc +0x48)
            for (const float yy : {py - 1.0f, py - player_.height() * 0.5f, py - player_.height() + 1.0f})
                if (collisionAt(tx, static_cast<int>(std::floor(yy / T))) == TileCollision::Solid) wall = true;
            if (!wall) player_.setFeetX(px + dx);
            break;
        }
    }

    // Enemy & Object Generators (6012, 6035, 6004).
    for (EnemyGenerator& g : b3_.generators) {
        if (g.fireShooter()) {
            // Trigger once the marker enters the view, then follow the camera
            // until the boss enters. The activation bounds are inferred.
            if (g.finished() || (g.age() == 0 && (g.x() < camL || g.x() >= camR || g.y() < camT || g.y() > camB))) continue;
            for (const Bowser& boss : b2_.bowsers)
                if (!boss.gone() && boss.x() >= camL && boss.x() < camR && boss.y() >= camT && boss.y() <= camB) {
                    g.finish();
                    break;
                }
            if (g.finished() || !g.tick(static_cast<int>(objRand() % 100), 0)) continue;
            // The original selects an open tile row and sends a left-moving
            // flame from 30 pixels beyond the right edge. Avoid allocating a
            // list every shot, and limit candidates to the visible stage.
            int rows[16], count = 0;
            const int col = std::min(level_.widthTiles - 1, static_cast<int>((camR - 1) / T));
            const int first = std::max(0, static_cast<int>(std::ceil(camT / T)));
            for (int row = first; row < first + 16 && row < level_.heightTiles && (row + 1) * T <= camB; ++row)
                if (collisionAt(col, row) == TileCollision::None) rows[count++] = row;
            if (count) {
                const float y = static_cast<float>((rows[objRand() % count] + 1) * T);
                b2_.flames.emplace_back(camR + 30.0f, y, -1, y);
                playSE("BowserFire");
            }
            continue;
        }
        const int id = g.spawnId();
        Enemy::Kind kind;
        const bool isItem = (id >= 2002 && id <= 2005) || id == 2018 || id == 2021 || g.objectChoice(29, 41);
        // 2023: the generator's coin (the original swaps 2001 for 0x7e7 at spawn, vf49 [C]); a loose coin that falls and is
        // picked up by touch (Item::placed) [I: its class was not traced].
        const bool isCoin = id == 2023;
        // Enemies that live in the batch lists, made here the way the level loader makes them (LevelViewerBatch1 / 3).
        const bool isBatch = id == 3007 || (id >= 3010 && id <= 3015) || id == 3022 || id == 3023 || id == 3025 ||
                             id == 3008 || id == 3021 || id == 8002 || id == 6017 || id == 6020 || id == 2019 ||
                             g.objectChoice(28, 28) || g.objectChoice(44, 49) || g.objectChoice(52, 54);
        if (!isItem && !isCoin && !isBatch && !enemyKind(id, kind)) { g.tick(1 << 20, 99); continue; }
        const int pos = g.params().position;
        if ((pos == 0 || pos == 3) && g.params().range != 1 && (g.x() < camL - 256 || g.x() > camR + 256)) continue;
        // Preserve the roll sequence and camera tracking on every tick. Only
        // walk the live lists once interval and chance permit a spawn.
        const auto countAlive = [&] {
            int alive = 0;
            if (isItem || isCoin) {
                for (const Item& it : items_)
                    if (it.type() == id && it.state() != Item::State::Gone) ++alive;
            } else if (isBatch) {
                const auto live = [](const auto& list) {
                    return static_cast<int>(std::count_if(list.begin(), list.end(), [](const auto& e) { return !e.gone(); }));
                };
                switch (id) {
                    case 2019: alive = static_cast<int>(fin_.eggs.size()) + live(b3_.yoshis); break;
                    case 6041: alive = static_cast<int>(b3_.lightBlocks.size()); break;
                    case 3029: alive = live(b1_.boomerangBros); break;
                    case 3030: alive = live(b1_.fireBros); break;
                    case 3033: alive = static_cast<int>(b3_.boos.size()); break;
                    case 3034: alive = live(b3_.fishBones); break;
                    case 3035: alive = live(b3_.montyMoles); break;
                    case 3041: alive = live(b3_.magikoopas); break;
                    case 3054: alive = live(iceBros_); break;
                    case 3060: case 3074:
                        for (const auto& v : b3_.variants)
                            if (v.type == id && !v.gone()) ++alive;
                        break;
                    case 3007: alive = static_cast<int>(b1_.podoboos.size()); break;
                    case 3010: alive = static_cast<int>(b1_.bloopers.size()); break;
                    case 3011: case 3012: case 3013: case 3014:
                        for (const auto& fish : b1_.cheepCheeps)
                            if (fish.type() == id && !fish.gone()) ++alive;
                        break;
                    case 3015: alive = static_cast<int>(b1_.hammerBros.size()); break;
                    case 3022:
                        for (const auto& bomb : b3_.bobombs)
                            if (bomb.state() != Bobomb::State::Dead) ++alive;
                        break;
                    case 3023: alive = static_cast<int>(b1_.sledgeBros.size()); break;
                    case 3008: alive = static_cast<int>(b2_.bowsers.size()); break;
                    case 3021: alive = static_cast<int>(b2_.chomps.size()); break;
                    case 8002: alive = static_cast<int>(b1_.clouds.size()); break;
                    case 6017:
                        for (const auto& s : b2_.springs)
                            if (s.kind() == Spring::Kind::Spring) ++alive;
                        break;
                    case 6020: alive = static_cast<int>(pSwitches_.size()); break;
                    default: alive = static_cast<int>(b1_.dryBones.size()); break;  // 3025
                }
            } else {
                for (const Enemy& e : enemies_) {
                    if (e.type() != id || e.state() == Enemy::State::Gone) continue;
                    if (g.wingedKoopa() && !e.winged()) continue;
                    if (g.movingShell() && !e.isShell()) continue;
                    ++alive;
                }
            }
            return alive;
        };
        const int rollA = static_cast<int>(objRand()), rollB = static_cast<int>(objRand());
        const bool spawn = g.tickWithCount(static_cast<int>(objRand()), countAlive);
        g.place(camL, camT, camR, camB, stageW, rollA, rollB);
        if (!spawn) continue;
        if (isItem) {
            // Evaluate style compatibility only when a spawn succeeds.
            const Item::Kind itemKind = itemKindFor(id);
            items_.emplace_back(itemKind, static_cast<int>(g.spawnX() / 16.0f), static_cast<int>(g.spawnY() / 16.0f) + 1);  // [guess] emerges at the spot
            items_.back().setType(id);
            items_.back().setWinged(id == 2049);
            playSE("ItemPop");
            continue;
        }
        if (isCoin) {
            items_.push_back(Item::placed(Item::Kind::Coin, static_cast<int>(g.spawnX() / 16.0f), static_cast<int>(g.spawnY() / 16.0f) - 1, id));
            continue;
        }
        if (isBatch) {
            const float sx = g.spawnX(), sy = g.spawnY();
            const unsigned seed = static_cast<unsigned>(objRand());
            switch (id) {
                case 2019: spawnYoshiEgg(static_cast<int>(std::floor(sx / T)), static_cast<int>(std::floor(sy / T)) + 1); break;
                case 6041: b3_.lightBlocks.emplace_back(sx, sy); break;
                case 3029: b1_.boomerangBros.emplace_back(sx, sy, 3029 + seed); b1_.boomerangBros.back().setLevelBottom(stageH); break;
                case 3030: b1_.fireBros.emplace_back(sx, sy, 3030 + seed); b1_.fireBros.back().setLevelBottom(stageH); break;
                case 3033: b3_.boos.emplace_back(sx, sy); break;
                case 3034: b3_.fishBones.emplace_back(sx, sy); break;
                case 3035: b3_.montyMoles.emplace_back(sx, sy, false); break;
                case 3041: b3_.magikoopas.emplace_back(sx, sy); break;
                case 3054: iceBros_.emplace_back(sx, sy, seed); iceBros_.back().setLevelBottom(stageH); break;
                case 3060: case 3074: b3_.variants.emplace_back(id, sx, sy); break;
                case 3007: b1_.podoboos.emplace_back(sx, sy, player_.classicPack(), seed); break;
                case 3010: b1_.bloopers.emplace_back(sx, sy); b1_.bloopers.back().setLevelBottom(stageH); break;
                case 3011: case 3012: case 3013: case 3014: {
                    // Demo 2.1 EnemyGenerator positions 0/3 specify the top left of the box.
                    // BonusUnderwater2: (128,80) draws there, with feet at (136,96).
                    const bool atBox = g.params().position == 0 || g.params().position == 3;
                    // Classic 2-3 and 7-3: position 1 leapers start at y 344 below a 240 px view.
                    const bool below = (id == 3013 || id == 3014) && g.params().position == 1;
                    b1_.cheepCheeps.emplace_back(sx + (atBox ? 8 : 0), below ? camB + 104 : sy + (atBox ? 16 : 0), id);
                    b1_.cheepCheeps.back().setLevelBottom(stageH);
                    break;
                }
                case 3015: b1_.hammerBros.emplace_back(sx, sy, 3015 + seed); b1_.hammerBros.back().setLevelBottom(stageH); break;
                case 3022: b3_.bobombs.emplace_back(sx, sy, g.objectChoice(51, 51)); break;
                case 3023: b1_.sledgeBros.emplace_back(sx, sy, 3023 + seed); b1_.sledgeBros.back().setLevelBottom(stageH); break;
                case 3008:  // Bowser with the loader's defaults (no fire, no hammers, no power-up, RealType 8)
                    b2_.bowsers.emplace_back(sx, sy, false, false, false, 8, player_.classicPack(), seed);
                    b2_.bowsers.back().setLevelBottom(stageH);
                    break;
                case 3021:  // a Chain Chomp on its stake (the loader's default ChainedToStake)
                    b2_.chomps.emplace_back(sx, sy, true, false, 3021 + seed);
                    b2_.chomps.back().setLevelBottom(stageH);
                    break;
                case 8002: b1_.clouds.emplace_back(sx, sy); break;           // Lakitu's Cloud (a vehicle)
                case 6017: {
                    // A fixed spring persists. Never stack copies or replace an
                    // occupied tile when the generator fires again.
                    const int tx = static_cast<int>(std::floor(sx / T)), ty = static_cast<int>(std::floor(sy / T));
                    if (tx < 0 || ty < 0 || tx >= level_.widthTiles || ty >= level_.heightTiles ||
                        collisionAt(tx, ty) != TileCollision::None) break;
                    const float x = tx * T + T * 0.5f, y = static_cast<float>((ty + 1) * T);
                    if (std::fabs(px - x) < T * 0.5f + player_.halfWidth() &&
                        player_.y() > y - T && player_.y() - player_.height() < y) break;
                    b2_.springs.emplace_back(Spring::Kind::Spring, x, y, false);
                    setStructureSolid(tx, ty, true);
                    break;
                }
                case 6020: pSwitches_.push_back(PSwitchInfo::at(sx, sy)); break;  // a P-Switch
                default: b1_.dryBones.emplace_back(sx, sy); b1_.dryBones.back().setLevelBottom(stageH); break;  // 3025
            }
            continue;
        }
        if (id == 3019) playSE("Cannon");  // spawning enemy 0xbcb (Bullet Bill) plays "Cannon" (vf49 @0x00598e40) [C]
        enemies_.emplace_back(kind, g.spawnX(), g.spawnY());
        enemies_.back().setType(id);
        enemies_.back().setLevelBottom(stageH);
        enemies_.back().activate(px);
        if (g.wingedKoopa()) enemies_.back().setWinged(true);
        // A moving shell starts sliding toward the player, without a thrown shell's upward impulse.
        if (g.movingShell()) enemies_.back().kick(px < g.spawnX() ? g.spawnX() + 1 : g.spawnX() - 1);
    }

    // Loop Flags (6015) and Loop Handlers (6014).
    for (size_t i = 0; i < b3_.flags.size(); ++i) {
        LoopFlag& f = b3_.flags[i];
        if (!f.tick(f.touches(ml, mt, mr, mb))) continue;
        const int h = f.findHandler(b3_.handlers);
        if (h >= 0) b3_.handlers[static_cast<size_t>(h)].addFlag(static_cast<int>(i));
    }
    for (LoopHandler& h : b3_.handlers) {
        if (!h.tick(h.touches(ml, mt, mr, mb))) continue;
        ++b3_.loops;
        const float dx = h.shift();
        player_.spawn(px + dx, py);
        camX_ = prevCamX_ = std::clamp(camX_ + dx, 0.0, std::max(0.0, static_cast<double>(stageW - screenLayout().worldW)));
        camStepX_ = 0;
        break;
    }

    // Goal Boxes (6028) & Magic Orbs (2050). A clear condition not met (ours): the box / orb stays, goalAllowed() buzzes.
    const bool goalBlocked = !clearConditionsMet();
    const float goalMw = player_.halfWidth() * 2.0f;
    for (GoalBox& gb : b3_.goalBoxes) {
        gb.tick(stageTick_);
        if (goalBlocked) {
            if (!gb.hit() && px + goalMw * 0.5f > gb.x() - 8.0f && px - goalMw * 0.5f < gb.x() + 8.0f && py > gb.y() - 16.0f && py - ph < gb.y())
                goalAllowed();
            continue;
        }
        if (gb.checkHit(px, py, goalMw, ph)) {
            goalAllowed();  // met: keeps Mario's state for the STAGE CLEAR rows
            playSE("Goal");
            beginGoalEnd("HitGoalBox", true);
            goalBoxEnd_ = true;
            goalClearEnemies();  // GameStateHitGoalBox entry (7.8)
            score_ += gb.cardPoints();
            ScoreFx s;
            s.x = gb.x() + 12.0f;
            s.y = gb.y() - 16.0f;
            s.points = gb.cardPoints();
            scoreFx_.push_back(s);
        }
    }
    for (MagicOrb& orb : b3_.magicOrbs) {
        if (goalBlocked) {
            if (std::fabs(px - orb.x()) < goalMw * 0.5f + 8.0f && std::fabs((py - ph * 0.5f) - (orb.y() - 8.0f)) < ph * 0.5f + 8.0f) goalAllowed();
            continue;
        }
        if (orb.checkCollect(px, py, goalMw, ph)) {
            goalAllowed();  // met: keeps Mario's state for the STAGE CLEAR rows
            playSE("Goal");
            // BGM\HitGoalOrb.ogg exists in the Demo 2.1 data only [C: Data/*/Resources/BGM]; a style without it plays the Goal Box jingle [guess].
            beginGoalEnd(Audio::get().bgmPath("HitGoalOrb").empty() ? "HitGoalBox" : "HitGoalOrb", true);
        }
    }

    // Conveyor Belts (6030).
    // Solid top (ConveyorBelt.h "Collision", confirmed): Mario lands on it when his feet cross its top, then it carries him. It used
    // to carry only a Mario already on the ground (the belt was no floor), and moved him with player_.spawn, which reset his state
    // every tick (#99).
    for (const ConveyorBelt& cb : b3_.conveyors) {
        const float py = player_.y(), px = player_.x(), hw = player_.halfWidth();
        if (player_.vy() >= 0.0f && px + hw > cb.left() && px - hw < cb.right() && py >= cb.top() - 0.01f &&
            py - player_.vy() <= cb.top() + 4.0f && py <= cb.top() + 8.0f)
            player_.standOn(cb.top());
        float nx = player_.x();
        if (player_.onGround() && cb.applyMotion(nx, player_.y())) player_.shift(nx - player_.x(), 0.0f);
    }

    // POW Blocks (6026, 6047, 6048). Carried like a shell (card CarryObject 0x1): PowBlock answers the "can be carried" query
    // (vf181 true for params 5 / 9 [C]; that the carry asks one of those is [I]); a throw lands and slams. Hand spot ours.
    if (heldPow_ >= static_cast<int>(b3_.powBlocks.size()) || (heldPow_ >= 0 && !b3_.powBlocks[static_cast<size_t>(heldPow_)].isCarried()))
        heldPow_ = -1;
    if (heldPow_ >= 0) {
        PowBlock& hp = b3_.powBlocks[static_cast<size_t>(heldPow_)];
        const float handX = player_.x() + player_.facing() * (player_.halfWidth() + 8.0f);
        if (!canCarry()) {
            const float f = static_cast<float>(player_.facing());
            // Only the kick (0x37) sets the POW's throw flag; 0x6b clears it (PowBlock::vfunction53 [C]), so a put-down or
            // a throw up lands without slamming (PowBlock.h).
            if (input_.down) { hp.setPosition(handX, player_.y()); hp.throwBlock(0.0f, 0.0f, false); }  // 0x6a place
            else if (input_.up) hp.throwBlock(f * 1.0f, -8.0f, false);                                     // 0x6b kick up
            else { hp.throwBlock(f * 3.3f, -2.0f); kickPoseTicks_ = 8; }                           // 0x37 kick
            playSE("Kicked");
            heldPow_ = -1;
            carryCooldown_ = 16;
        } else {
            hp.setPosition(handX, player_.y());
        }
    }
    const PowBlock::SolidFn powSolid = [this](int tx, int ty) {
        const TileCollision c = collisionAt(tx, ty);
        return c == TileCollision::Solid || c == TileCollision::SemiSolid;
    };
    for (PowBlock& pow : b3_.powBlocks) {
        if (!holding() && carryCooldown_ == 0 && !pow.isCarried() && !pow.isAirborne() && !pow.isSpent() && canCarry() &&
            std::fabs(pow.x() - px) < player_.halfWidth() + 8.0f && pow.y() > py - ph - 2.0f && pow.y() - 16.0f < py) {
            pow.setCarried(true);
            heldPow_ = static_cast<int>(&pow - b3_.powBlocks.data());
            continue;
        }
        if (pow.tick(stageGravity_, stageH, powSolid)) powQuake(pow.x(), pow.y());
    }

    updateLightBlocks();

    // Cannons (6024) and Cannon Balls (3037).
    for (Cannon& c : b3_.cannons) {
        c.cullBalls(stageW, stageH);
        // A placed ball wakes in the object window every enemy wakes in (updateEnemies, FUN_00588d40).
        if (c.tick(c.x() > camL - 128.0f && c.x() < camR + 32.0f && c.y() > camT - 256.0f && c.y() < camB + 128.0f)) {
            playSE(c.faster() ? "CannonFast" : "Cannon");  // [I]: the launcher's own pair of sounds (BillBlaster.h) [C]
            if (const int shot = c.pendingShot()) {  // FireType 2 / 3 / 4: an item or a Bob-omb instead of a ball (Cannon.h)
                c.clearPending();
                const float dirX = Cannon::sideOf(c.direction());
                b3_.bobombs.emplace_back(c.x() + dirX * 12.0f, c.y(), shot == 3047, dirX <= 0);  // 3047 is ignited [C]
            }
        }
        for (CannonBall& ball : const_cast<std::vector<CannonBall>&>(c.balls())) {
            bool stomp = false;
            if (ball.checkMario(px, py, player_.halfWidth() * 2.0f, ph, isFalling, stomp)) {
                if (stomp) {
                    player_.bounce(input_.jump);
                    playSE("Stomp");
                } else {
                    hurtPlayer();
                }
            }
        }
    }

    // Burners (6033) & Banzai Bills (3069 / 6054).
    for (BurnerHazard& br : b3_.burners) {
        br.tick();
        if (br.hurtsMario(px, py, player_.halfWidth() * 2.0f, ph)) {
            hurtPlayer();
        }
    }
    // Banzai Bill Blasters (6054) fire while on screen; Banzai Bills (3069 and fired ones) hurt on a side touch and are
    // knocked out by a falling stomp (bounce). Rules and evidence in game/objects/GizmosBatch4.h (B13).
    for (BanzaiBillBlaster& bl : b3_.banzaiBlasters) {
        const bool onScreen = bl.x() > camL - 64.0f && bl.x() < camR + 64.0f;
        if (bl.tick(onScreen)) {
            b3_.banzaiBills.push_back(bl.fire(px));
            playSE("Cannon");
        }
    }
    for (BanzaiBill& bb : b3_.banzaiBills) {
        bool stomp = false, hurt = false;
        if (bb.checkMario(px, py, player_.halfWidth() * 2.0f, ph, isFalling, stomp, hurt)) {
            if (stomp) {
                player_.bounce(input_.jump);
                playSE("Stomp");
            } else if (hurt) {
                hurtPlayer();
            }
        }
        bb.tick(stageGravity_);
        // Crates: Banzai Bill vf68 (@0049c670) sends attack kind 0xf to the events list objects its box meets [C]: class 0x11, 6
        // damage, every kind of crate. Box: BanzaiBill::kHalfWidth x kHeight [guess sizes].
        attackCrates(bb.x() - BanzaiBill::kHalfWidth, bb.y() - BanzaiBill::kHeight, bb.x() + BanzaiBill::kHalfWidth, bb.y(), 0xf);
    }
    b3_.banzaiBills.erase(std::remove_if(b3_.banzaiBills.begin(), b3_.banzaiBills.end(),
                                         [&](const BanzaiBill& bb) { return bb.gone(stageW, stageH); }),
                          b3_.banzaiBills.end());

    // Bosses (3032 Bowser Jr., 3042 Boom Boom, 3082 Dry Bowser): stomp or fireball to hurt them, a touch hurts Mario.
    // Rules and evidence labels in game/objects/Bosses.h and Bowser.h. Their deaths do not end the level (the Bowser rule).
    {
        const float bossW = player_.halfWidth() * 2.0f;
        auto fireballHit = [&](float ex, float ey, float halfW, float h) -> bool {
            for (Fireball& f : fireballs_)
                if (f.alive() && std::fabs(ex - f.x()) < halfW + 4 && f.y() > ey - h - 4 && f.y() < ey + 4) { f.pop(); return true; }
            return false;
        };
        const BowserJr::CollisionFn bossGround = [this](int tx, int ty) {
            for (const auto& es : b3_.enemyStops)
                if (es.contains(tx, ty)) return TileCollision::Solid;
            return collisionAt(tx, ty);  // solid, semi-solid, slopes; lifts carry him in updatePlatforms
        };
        for (BowserJr& bj : b3_.bowserJrs) {
            const float prevX = bj.x();
            bj.tick(px, stageGravity_, stageH);
            bj.collide(bossGround, stageGravity_, prevX);  // falls and lands (2019 BowserJunior [C]); he floated before
            if (bj.defeated()) continue;
            // His throws go in the shared enemy projectile lists (moved, drawn and hurting Mario in LevelViewerBatch1.cpp).
            // 0xfa1 is the FireBall class, the same bouncing fireball a Fire Bro throws [C]; the decomp aims it at Mario's
            // height (one of 4 rows at random), here only toward his side [I]. "ThrowFireball" [C].
            if (bj.takeSpinSound()) playSE("BoomerangSpin");
            const int toMario = px < bj.x() ? -1 : 1;
            if (bj.takeFireball()) {
                b1_.fireBalls.emplace_back(bj.x() + toMario * 8.0f, bj.y() - BowserJr::kHeight * 0.6f, toMario);
                playSE("ThrowFireball");
            }
            if (bj.takeHammer()) b1_.hammers.emplace_back(bj.x(), bj.y() - BowserJr::kHeight, toMario);  // 0xfa3 ThrowingHammer [C]
            if (fireballHit(bj.x(), bj.y(), BowserJr::kHalfWidth, BowserJr::kHeight)) {
                if (bj.hurt(BowserJr::kFireDamage)) { score_ += 5000; playSE("Kicked"); } else playSE("HitBlock");
                continue;
            }
            bool stomp = false;
            if (bossTouch(bj.x(), bj.y(), BowserJr::kHalfWidth, BowserJr::kHeight, px, py, bossW, ph, isFalling, stomp)) {
                if (stomp) {
                    const bool counted = bj.stomp();
                    player_.bounce(input_.jump);
                    if (counted) playSE(bj.defeated() ? "Kicked" : "Stomp");  // then he hops into his shell and spins after Mario
                    if (counted && bj.defeated()) score_ += 5000;
                } else {
                    hurtPlayer();
                }
            }
        }
        for (BoomBoom& bm : b3_.boomBooms) {
            if (!bm.awake()) {  // the object window every enemy wakes in (updateEnemies, FUN_00588d40 [C]): he used to cross the level
                if (bm.x() <= camL - 128.0f || bm.x() >= camR + 32.0f || bm.y() <= camT - 256.0f || bm.y() >= camB + 128.0f) continue;
                bm.wake();
            }
            const float prevX = bm.x();
            bm.tick(px, stageGravity_, stageH);
            bm.collide(bossGround, stageGravity_, prevX, stageH);  // he floated at his placed height before
            if (bm.takeBurst()) {  // the last stomp: he stays flat for 160 ticks, then he is beaten with a bang (_global.c l.101917 [C])
                score_ += BoomBoom::kKillPoints;
                playSE("Cannon");
                b3_.quakeTimer = std::max(b3_.quakeTimer, 24);
            }
            if (bm.defeated() || bm.gone()) continue;
            // A fireball: his damage call takes 8 of 75 (FUN_00491550 / FUN_005acda0) [C]; "HitBlock" while he lives.
            if (fireballHit(bm.x(), bm.y(), BoomBoom::kHalfWidth, BoomBoom::kHeight)) {
                if (bm.hurt(hit::bossDamage(hit::Fireball, false))) { score_ += BoomBoom::kKillPoints; playSE("Kicked"); }
                else playSE("HitBlock");
                continue;
            }
            bool stomp = false;
            if (bossTouch(bm.x(), bm.y(), BoomBoom::kHalfWidth, BoomBoom::kHeight, px, py, bossW, ph, isFalling, stomp)) {
                if (stomp && !bm.spiked()) {
                    const bool counted = bm.stomp();
                    player_.bounce(input_.jump);
                    if (counted) {
                        score_ += BoomBoom::kStompPoints;
                        playSE("Pressed");
                    }
                } else {
                    hurtPlayer();  // side touch, or the spiked shell
                }
            }
        }
        const auto bossCollide = [this](int tx, int ty) { return collisionAt(tx, ty); };
        for (Bowser& db : b3_.dryBowsers) {
            if (db.dying()) { burstDryBowser(db); continue; }
            const Bowser::Output out = db.tick(bossCollide, stageGravity_, px);
            if (out.fire) {
                b3_.dryFlames.emplace_back(db.fireX(), db.fireY(), db.facing(), db.nextFireTarget());
                b3_.dryFlames.back().dry = true;
                playSE("BowserFire");
            }
            if (out.hammer) {
                b1_.hammers.emplace_back(db.handX(), db.handY(), db.facing());
                b1_.hammers.back().bone = true;
            }
            if (db.dying() || db.gone()) continue;
            // Dry Bowser refuses fireballs: canBeHit FUN_00473160 says no to kinds 2 and 0xc [C]; the fireball bounces off.
            if (fireballHit(db.x(), db.y(), db.halfWidth(), db.height())) {
                playSE("HitBlock");
                continue;
            }
            bool stomp = false;
            if (bossTouch(db.x(), db.y(), db.halfWidth(), db.height(), px, py, bossW, ph, isFalling, stomp)) {
                if (stomp) {
                    player_.bounce(input_.jump);
                    if (db.flash() == 0) {
                        playSE("Stomp");
                        if (db.hurt(Bowser::kHitDamage)) score_ += 5000;  // [guess] stomp damage: Mario's own hit, 17 of 100 (x100)
                    }
                } else {
                    hurtPlayer();
                }
            }
        }
        for (BowserFire& f : b3_.dryFlames) {
            f.tick();
            if (!f.alive()) continue;
            if (f.x() < camL - 96 || f.x() > camR + 96) { f.pop(); continue; }
            if (ml < f.x() + BowserFire::kHalfWidth && mr > f.x() - BowserFire::kHalfWidth && mt < f.y() && mb > f.y() - BowserFire::kHeight) {
                f.pop();
                hurtPlayer();
            }
        }
        b3_.dryFlames.erase(std::remove_if(b3_.dryFlames.begin(), b3_.dryFlames.end(), [](const BowserFire& f) { return !f.alive(); }),
                            b3_.dryFlames.end());
        b3_.dryBowsers.erase(std::remove_if(b3_.dryBowsers.begin(), b3_.dryBowsers.end(), [](const Bowser& w) { return w.gone(); }),
                             b3_.dryBowsers.end());
        b3_.bowserJrs.erase(std::remove_if(b3_.bowserJrs.begin(), b3_.bowserJrs.end(), [](const BowserJr& w) { return w.gone(); }),
                            b3_.bowserJrs.end());
        b3_.boomBooms.erase(std::remove_if(b3_.boomBooms.begin(), b3_.boomBooms.end(), [](const BoomBoom& w) { return w.gone(); }),
                            b3_.boomBooms.end());
    }

    // Ghost House & Extended Enemies.
    for (BooEnemy& boo : b3_.boos) boo.tick(px, py, player_.facing() >= 0);
    for (EerieEnemy& ee : b3_.eeries) ee.tick();
    for (FishBone& fb : b3_.fishBones) {
        fb.tick(px, py);
        // Shot forward, it breaks on the first wall (FUN_0048ed70's tick: past tick 72, any solid side) [C].
        if (!fb.gone() && fb.aimed() && collisionAt(static_cast<int>(std::floor(fb.x() / T)), static_cast<int>(std::floor(fb.y() / T))) == TileCollision::Solid)
            fb.knockOut();
        if (fb.takeScatter()) scatterBones(fb.x(), fb.y() + 8.0f, fb.x() < px, true);
    }
    // Chargin' Chuck: ticked with the walkers below (it needs solidCheck: gravity and walls).
    {   // Rolling and walking on the floor, awake from the object window on (updateEnemies, FUN_00588d40 [C])
        const auto ground = [this](int tx, int ty) {
            for (const auto& es : b3_.enemyStops)
                if (es.contains(tx, ty)) return TileCollision::Solid;
            return collisionAt(tx, ty);
        };
        const auto roll = [&](auto& list) {
            for (auto& o : list) {
                if (!o.awake()) {
                    if (o.x() <= camL - 128.0f || o.x() >= camR + 32.0f || o.y() <= camT - 256.0f || o.y() >= camB + 128.0f) continue;
                    o.wake(px);
                }
                o.tick(ground, crateBoxes(), stageGravity_, stageH);
            }
        };
        roll(b3_.rugbyBalls);
        roll(b3_.boulders);
        roll(b3_.pokeys);
    }
    b3_.rugbyBalls.erase(std::remove_if(b3_.rugbyBalls.begin(), b3_.rugbyBalls.end(),
                                        [](const RugbyBallEnemy& rb) { return rb.gone(); }), b3_.rugbyBalls.end());
    b3_.boulders.erase(std::remove_if(b3_.boulders.begin(), b3_.boulders.end(),
                                      [](const BoulderEnemy& bl) { return bl.gone(); }), b3_.boulders.end());

    // B9 chuck group: Chargin' Chuck (3031) takes three stomps (bounce + Kicked) and hurts on a side touch. Rugby Balls (3076)
    // and Boulders (3075) hurt on any touch and are never stomped. Pokey (3080) hurts on a side touch; a stomp removes its top segment.
    for (ChargingChuck& cc : b3_.chucks) {
        bool stomp = false, hurt = false;
        const int hpBefore = cc.hp();
        if (cc.checkMario(px, py, player_.halfWidth() * 2.0f, ph, isFalling, stomp, hurt)) {
            if (stomp) {
                player_.bounce(input_.jump);
                if (cc.hp() < hpBefore && !cc.defeated()) playSE("ChargingChuckHit");  // [C] FUN_0049ec10 case 0x48
                else if (cc.hp() < hpBefore) playSE("Kicked");
            } else if (hurt) {
                hurtPlayer();
            }
        }
    }
    for (RugbyBallEnemy& rb : b3_.rugbyBalls) {
        bool stomp = false, hurt = false;
        if (rb.checkMario(px, py, player_.halfWidth() * 2.0f, ph, isFalling, stomp, hurt) && hurt) hurtPlayer();
    }
    for (BoulderEnemy& bl : b3_.boulders) {
        bool stomp = false, hurt = false;
        if (bl.checkMario(px, py, player_.halfWidth() * 2.0f, ph, isFalling, stomp, hurt) && hurt) hurtPlayer();
    }
    for (PokeyEnemy& pk : b3_.pokeys) {
        bool stomp = false, hurt = false;
        if (pk.checkMario(px, py, player_.halfWidth() * 2.0f, ph, isFalling, stomp, hurt)) {
            if (stomp) {
                player_.bounce(input_.jump);
                playSE("Kicked");
            } else if (hurt) {
                hurtPlayer();
            }
        }
    }

    // Stage gizmos: Animated Pixel Art (6044, real), Pixel Art Wall (6063), Magnet (6059), Crate (6065), Camera Boundary
    // (6053): the last four are Revival-only guesses, see GizmosBatch4.h.
    {
        auto& gz = b3_.gizmos;
        const float pcx = px, pcy = py - ph * 0.5f;
        for (StageGizmo& g : gz) {
            g.tick();
            // Wall piece size = its FIRST picture times Scale, 16 x 16 without one (Demo 2.1 vf332 @00500f70 [C]); the block is
            // Width x Height pieces (StageGizmo::width / height).
            if (g.type == 6063 && g.wPx <= 0) {
                g.wPx = g.hPx = 16.0f;
                if (const auto* im = g.ids.empty() ? nullptr : b2_.imageFor(g.ids.front())) {
                    g.wPx = static_cast<float>(im->width * g.scale);
                    g.hPx = static_cast<float>(im->height * g.scale);
                }
            }
            if (g.type == 6063 && g.active && playing_) {
                // Behavior (fade / smoke / blink / appear), Demo 2.1 @004f6720 [C]: Mario's distance to the wall's box.
                const float pw = player_.halfWidth() * 2.0f;
                const float l = g.left(), t = g.top(), r = g.right(), b = g.bottom();
                const bool overlap = px + pw * 0.5f > l && px - pw * 0.5f < r && py > t && py - ph < b;
                float d = 0.0f;
                if (!overlap) {
                    const float dx = (l + r) * 0.5f - pcx, dy = (t + b) * 0.5f - pcy;
                    d = std::max(0.0f, std::sqrt(dx * dx + dy * dy) - (g.width() + g.height()) * 0.25f - (pw + ph) * 0.25f);
                }
                if (g.behavior == 1 && !g.trollChecked) {  // once: is some tile under the wall empty? (@004f6bd0)
                    g.trollChecked = true;
                    for (int ty = static_cast<int>(std::floor(t / T)); ty * T < b && !g.trollable; ++ty)
                        for (int tx = static_cast<int>(std::floor(l / T)); tx * T < r && !g.trollable; ++tx)
                            if (collisionAt(tx, ty) == TileCollision::None) g.trollable = true;
                }
                g.tickWallBehavior(d, g.trollable);
                if (g.vanish) {
                    g.active = false;
                    dustPuff((l + r) * 0.5f, (t + b) * 0.5f, 4);  // smoke stand-in for effect 0x13bf / 0x1391 [I for the art]
                }
            }
        }
        // Pixel Art Walls (6063) are pictures, not solids (Demo 2.1: no collision key, visibility-only Behaviors; GizmosBatch4.h).
        const StageGizmo::SolidFn crateSolid = [&](int tx, int ty) {
            const TileCollision c = collisionAt(tx, ty);
            return c == TileCollision::Solid || c == TileCollision::SemiSolid;
        };
        // Magnets (6059) do nothing while playing: they held their objects at stage start and left (holdByMagnets).
        // Crates fall and get pushed; walls and crates are solid for Mario. Crates are solid to each other too, every side
        // (StageGizmo::settleOnCrates / crateRoomX) [C: Demo 2.1 Crate FUN_00503db0].
        for (StageGizmo& c : gz) {
            if (!c.active || c.type != 6065) continue;
            // Held by a Magnet (state 0x8a): the Crate's slot for it is empty (0044d450), so it hangs where it is until a hit
            // moves it (FUN_00568440: moved while held -> state 9, falling) [C; the hit as the mover: I].
            if (c.magnetHeld) {
                if (c.crateHp >= c.magnetHp) continue;
                c.magnetHeld = false;
            }
            const float prevY = c.y;
            c.tickCrate(stageGravity_, stageH, crateSolid, objectInWater(c.x + c.width() * 0.5f, c.y + c.height() * 0.5f), floatRand());
            c.settleOnCrates(gz, prevY);
        }
        moveCrateContents();  // what a crate holds rides with it (no tick of its own)
        tickCrateWaits();
        tickCratePieces();
        // Giant Mario (form +0xb0 == 0xe) hits what he touches with attack kind 0x10 (Demo FUN_005cfa00 / FUN_005e58b0) [C]: a
        // crate takes class 0x11, 6 damage, Metal too. His box grown 1 px: the crate is solid to him, so he only ever meets its
        // edge (the original's int boxes count a shared edge) [I].
        if (form_ == powerup::Form::Giant)
            attackCrates(player_.x() - player_.halfWidth() - 1.0f, player_.y() - player_.height() - 1.0f,
                         player_.x() + player_.halfWidth() + 1.0f, player_.y() + 1.0f, 0x10);
        crateRideNow_ = nullptr;
        for (StageGizmo& g : gz) {
            if (!g.active || g.type != 6065) continue;  // only Crates are solid for Mario (6063 is a picture layer)
            const float cx0 = player_.x(), cy0 = player_.y();
            const SolidHit h = resolveAgainstRect(cx0 - player_.halfWidth(), cy0 - ph, cx0 + player_.halfWidth(), cy0, player_.vy(), g.left(), g.top(), g.right(), g.bottom());
            // Riding a crate that moves (sinks, bobs in water, gets pushed): while Mario stood on it last tick and his feet are still
            // within 6 px above its top with no jump, he stays ON it. Without this the grounded flag flickered between ground and air
            // each time the top slipped away from him, and idle / walk / run flickered with it. Ours.
            const bool over = cx0 + player_.halfWidth() > g.left() && cx0 - player_.halfWidth() < g.right();
            const bool rode = crateRide_ == &g && player_.vy() >= 0.0f && over;
            // Feet exactly on a crate's top count as standing on it, even if it is not the crate of last tick: walking from one
            // crate onto the next (same height) left Mario on neither for a tick (the box test is strict), so he showed JumpDown
            // at the seam (N-2). The original's int boxes count a shared edge (see the Giant Mario note above) [I].
            const bool onTop = player_.vy() >= 0.0f && over && std::fabs(cy0 - g.top()) <= 0.01f;
            if (!h.hit) {
                if ((rode && cy0 <= g.top() + 0.01f && g.top() - cy0 <= 6.0f) || onTop) { player_.standOn(g.top()); crateRideNow_ = &g; }
                continue;
            }
            if (h.landOn) { player_.standOn(h.landY); crateRideNow_ = &g; continue; }
            if (h.headHit) { player_.bumpHead(h.headY); continue; }
            float dx = h.dx;
            float moved = 0;
            if (g.type == 6065) {  // pushed at most 1 px a tick [guess]; what it cannot move blocks Mario
                const float want = g.crateRoomX(std::clamp(-dx, -1.0f, 1.0f), gz);  // never into the next crate
                moved = g.pushX(want, crateSolid);
                if (moved != 0.0f) g.magnetHeld = false;  // moved while held: falls (Demo 2.1 FUN_00568440 -> state 9 [C])
                dx += moved;
            }
            player_.shift(dx, 0);
            // Blocked from the side: his speed becomes what really moved (the crate's push, or 0), so the run
            // animation and the P-meter follow the real movement instead of spinning at full speed (Beta 5.1). [guess]
            if (dx != 0 && (player_.vx() > 0) == (dx < 0)) player_.slide(moved);
        }
        crateRide_ = crateRideNow_;
        // Camera Boundary: clamp the camera while Mario is inside (applied again after the camera follows, see followCamera).
    }

    // Vehicles (8001, 8005, 8006, 8007, 8004, 8003) and Helmets (9001, 9002).
    updateYoshi();
    updateVehicles();
    updateHelmets();
    rollHelmetTilt();

    tickDeathGhosts();

    // Wigglers (3039).
    // Crates are solid to enemies (Demo 2.1 Crate FUN_00503db0; the plain Enemy already takes them as SolidBox): the Batch 3 walkers
    // (Wiggler, Rex, Goombud...) walked straight through them (row 64). A tile counts as solid while a crate box covers it.
    const std::vector<SolidBox>* crateBx = crateBoxes();
    auto solidCheck = [this, crateBx](int tx, int ty) {
        for (const auto& es : b3_.enemyStops)
            if (es.contains(tx, ty)) return true;
        if (crateBx)
            for (const SolidBox& sb : *crateBx)
                if (sb.r > tx * T + 2.0f && sb.l < (tx + 1) * T - 2.0f && sb.b > ty * T + 2.0f && sb.t < (ty + 1) * T - 2.0f) return true;
        return collisionAt(tx, ty) == TileCollision::Solid;
    };
    for (Wiggler& w : b3_.wigglers) {
        w.tick(solidCheck, stageGravity_, stageH);
        bool stomp = false, hurt = false;
        if (w.checkMario(px, py, player_.halfWidth() * 2.0f, ph, isFalling, stomp, hurt)) {
            if (stomp) {
                player_.bounce(input_.jump);
                playSE("Kicked");
            } else if (hurt) {
                hurtPlayer();
            }
        }
    }

    // Bob-ombs (3022).
    // Carrying a lit Bob-omb (card CarryObject 0x1): Bobomb handles the carry messages 0x37 / 0x6a / 0x6b (Bobomb.c:285, 431 [C])
    // and a lit one may be carried (Bobomb.h [C]); same pick-up / release rules as a shell (LevelViewerAbilities.cpp).
    if (heldBobomb_ >= static_cast<int>(b3_.bobombs.size()) || (heldBobomb_ >= 0 && !b3_.bobombs[static_cast<size_t>(heldBobomb_)].isCarried()))
        heldBobomb_ = -1;
    if (heldBobomb_ >= 0) {
        Bobomb& hb = b3_.bobombs[static_cast<size_t>(heldBobomb_)];
        const float handX = player_.x() + player_.facing() * (player_.halfWidth() + 7.0f);
        if (hb.isExploding() || hb.isDead()) {
            hb.throwBomb(0, 0);
            heldBobomb_ = -1;
        } else if (!canCarry()) {
            const float f = static_cast<float>(player_.facing());
            if (input_.down) { hb.setPosition(handX, player_.y()); hb.throwBomb(0.0f, 0.0f); }  // 0x6a place
            else if (input_.up) hb.throwBomb(f * 1.0f, -8.0f);                                    // 0x6b kick up
            else { hb.throwBomb(f * 3.3f, -2.0f); kickPoseTicks_ = 8; }                          // 0x37 kick
            playSE("Kicked");
            heldBobomb_ = -1;
            carryCooldown_ = 16;
        } else {
            hb.setPosition(handX, player_.y());
        }
    }
    for (Bobomb& b : b3_.bobombs) {
        if (b.tick(solidCheck, stageGravity_, stageH)) {
            playSE("Cannon");
            // The blast, Demo FUN_0047dd70 [C]: its box (vf328) grown 16 px (DAT_00c32834) each side; a crate (or POW) in it gets
            // attack kind 0xc -> class 0xd: Metal 0, Ice 6, others 3. The Bob-omb's box is 16 x 16 above its feet [I].
            attackCrates(b.x() - 8.0f - 16.0f, b.y() - 16.0f - 16.0f, b.x() + 8.0f + 16.0f, b.y() + 16.0f, 0xc);
            // Enemies in the same box: every type 3000-3999 but itself that says yes gets message 0x4a with attack kind 0x10
            // (uStack_3c, set just before the send, FUN_0047dd70 l.87584) [C]. The canBeHit argument is lost in the decompile; it is
            // 0xc [I]: nothing else sends 0xc, yet Bowser, Dry Bowser, Bowser Jr, Boom Boom and Thwomp refuse exactly 0xc. So hit::
            // Explosion gates it, and what takes it is knocked away / zeroed like a 0x10 hit. It used to pass through enemies.
            attackEnemies(b.x() - 8.0f - 16.0f, b.y() - 16.0f - 16.0f, b.x() + 8.0f + 16.0f, b.y() + 16.0f, hit::Explosion, b.x());
        }
        if (heldBobomb_ < 0 && heldEnemy_ < 0 && carryCooldown_ == 0 && b.isIgnited() && !b.isCarried() && canCarry() &&
            std::fabs(b.x() - px) < player_.halfWidth() + 8.0f && b.y() > py - ph - 2.0f && b.y() - 16.0f < py) {
            b.setCarried(true);
            heldBobomb_ = static_cast<int>(&b - b3_.bobombs.data());
            continue;
        }
        bool stomp = false, hurt = false;
        if (b.checkMario(px, py, player_.halfWidth() * 2.0f, ph, isFalling, stomp, hurt)) {
            if (stomp) {
                player_.bounce(input_.jump);
                playSE("Stomp");
            } else if (hurt) {
                hurtPlayer();
            }
        }
    }

    // Monty Mole (3035), Rocky Wrench (3036), Magikoopa (3041), Rex (3083): a stomp kills (Rex needs two), side touches and
    // their shots hurt. Same stomp rule as the Wiggler.
    const float mw = player_.halfWidth() * 2.0f;
    for (MontyMole& mm : b3_.montyMoles) {
        mm.tick(solidCheck, stageH, px);
        bool stomp = false, hurt = false;
        if (mm.checkMario(px, py, mw, ph, isFalling, stomp, hurt)) {
            if (stomp) {
                player_.bounce(input_.jump);
                playSE("Kicked");
            } else if (hurt) {
                hurtPlayer();
            }
        }
    }
    for (RockyWrench& rw : b3_.rockyWrenches) {
        rw.tick(px);  // no throw sound: the lookup finds none in the Rocky Wrench code
        for (EnemyShot& w : rw.wrenches())  // gone off the view, not after a time [C]
            if (w.x < camL - 16.0f || w.x > camR + 16.0f) w.alive = false;
        bool stomp = false, hurt = false;
        if (rw.checkMario(px, py, mw, ph, isFalling, stomp, hurt)) {
            if (stomp) {
                player_.bounce(input_.jump);
                // Visual only. Preserve stomp scoring, bounce and the single kick sound.
                b3_.deathGhosts.push_back({3036, "Die", 134, rw.x(), rw.y(), rw.x() >= px ? 1.f : -1.f,
                                            -3.f, px > rw.x(), 0});
                playSE("Kicked");
            } else if (hurt) {
                hurtPlayer();
            }
        }
        if (rw.hurtsMario(px, py, mw, ph)) hurtPlayer();
    }
    for (Magikoopa& mk : b3_.magikoopas) {
        const size_t shotsBefore = mk.blasts().size();
        const bool wasFlashing = mk.flashing();
        mk.tick(px, py);
        if (mk.blasts().size() > shotsBefore)  // the ring at the wand as it fires (0x13ac, twice the size) [C]
            spawnPiece(FxKind::MagicRing, std::trunc(mk.blasts().back().x), std::trunc(mk.blasts().back().y), 0, 0);
        if (mk.flashing() && !wasFlashing) spawnPiece(FxKind::MagicFlash, std::trunc(mk.x()), std::trunc(mk.y()), 0, 0);
        for (EnemyShot& b : mk.blasts()) {  // a solid tile stops it ("HitBlock"), and it is gone outside the level [C]
            if (!b.alive) continue;
            const int tx = static_cast<int>(std::floor(b.x / T)), ty = static_cast<int>(std::floor(b.y / T));
            if (b.x < 0 || b.x >= stageW || b.y < 0 || b.y >= stageH) b.alive = false;
            else if (collisionAt(tx, ty) == TileCollision::Solid) { b.alive = false; playSE("HitBlock"); }
        }
        bool stomp = false, hurt = false;
        if (mk.checkMario(px, py, mw, ph, isFalling, stomp, hurt)) {
            if (stomp) {
                player_.bounce(input_.jump);
                playSE("Kicked");
            } else if (hurt) {
                hurtPlayer();
            }
        }
        if (mk.hurtsMario(px, py, mw, ph)) hurtPlayer();
    }
    // Chargin' Chuck (3031): the Demo 2.1 state machine (ExtendedEnemies.h). Only a Passin' Chuck (SubType 2) kicks footballs
    // (Rugby Ball 0xc04) and only a Diggin' Chuck (SubType 1) throws rocks (Boulder 0xc03), each capped by BallMaxCount over
    // every ball of that type out in the stage (FUN_0058e290 counts by type) [C]. Ball speed and start point [guess].
    for (ChargingChuck& cc : b3_.chucks) {
        const ChargingChuck::Throw th =
            cc.tick(solidCheck, stageH, px, py, static_cast<int>(b3_.rugbyBalls.size()), static_cast<int>(b3_.boulders.size()));
        const float dir = cc.faceLeft() ? -1.0f : 1.0f;
        if (th == ChargingChuck::Throw::Football) b3_.rugbyBalls.emplace_back(cc.x() + dir * 14.0f, cc.y() - 12.0f, dir * 2.5f, cc.ballLife());
        else if (th == ChargingChuck::Throw::Rock) b3_.boulders.push_back(BoulderEnemy::thrown(cc.x() + dir * 14.0f, cc.y() - 2.0f, dir * 1.5f, cc.ballLife()));
        if (cc.takeRunSound()) playSE("ChargingChuckRun");
        if (cc.takeClapSound()) playSE("ChargingChuckClap");
    }
    for (RexEnemy& rx : b3_.rexes) {
        rx.tick(solidCheck, stageH);
        bool stomp = false, hurt = false;
        if (rx.checkMario(px, py, mw, ph, isFalling, stomp, hurt)) {
            if (stomp) {
                player_.bounce(input_.jump);
                playSE("Kicked");
            } else if (hurt) {
                hurtPlayer();
            }
        }
    }

    // Classic variants (B6): Goombrat (3060) and Goombud (3074) are stomped (bounce + Kicked) and hurt on side touch; the
    // Aggressive (3051) and Jumping (3084) Piranha Plants are never stomped and hurt while out of the pipe. Custom Enemy
    // (3068 is CustomEnemy now, updateCustomEnemies below.)
    for (VariantEnemy& v : b3_.variants) {
        v.gravity = stageGravity_;
        if (v.isPiranha()) v.inPipe = plantInPipe(v.x, v.y, 0);
        v.tick(solidCheck, stageH, px);
        // Fireballs (row 78): the Goombud is built on the Galoomba base (ctor FUN_00491d70), so fire knocks it away like a Galoomba
        // (200 points, "Kicked", FireBoom at the fireball); the Goombrat takes it the same way [guess, verify vs 2.1].
        if (v.walks() && !v.gone()) {
            bool burnt = false;
            for (Fireball& f : fireballs_) {
                if (!f.alive() || std::fabs(v.x - f.x()) >= v.halfWidth() + 4 || f.y() <= v.y - v.boxHeight() - 4 || f.y() >= v.y + 4) continue;
                spawnEffect(FxKind::FireBoom, f.x(), f.y());
                spawnDeathGhost(v.type, "Walk", v.type == 3074 ? 208 : 203, v.x, v.y, v.faceLeft(), f.x());
                score_ += 100;  // spawnDeathGhost awards 100; fire gives the Galoomba's 200
                f.pop();
                v.remove();
                burnt = true;
                break;
            }
            if (burnt) continue;
        }
        // A stunned Goombud (Galoomba base) is kicked away by a touch: it flies off upside down with the kick sound and points.
        // Once: a kicked (gone) Goombud is skipped. Before, its stun count stayed set after remove(), so every tick Mario stood
        // on the spot spawned another flying copy and +100 (Pebble Path / New Adventure 2-3: a long green arc, "can't kill it").
        if (v.gone()) continue;
        if (v.type == 3074 && v.stomped() && !isFalling && std::fabs(px - v.x) < mw * 0.5f + v.halfWidth() && py > v.y - v.boxHeight() && py - ph < v.y) {
            spawnDeathGhost(3074, "Walk", 210, v.x, v.y, v.faceLeft(), px);
            v.remove();
            continue;
        }
        bool stomp = false, hurt = false;
        if (v.checkMario(px, py, mw, ph, isFalling, stomp, hurt)) {
            if (stomp) {
                player_.bounce(input_.jump);
                // Goombrat goes flat like a Goomba ("Stomped" frame [C], "Pressed" + 100 like the Goomba stomp [I]); Goombud keeps
                // its base class's Kicked [I].
                if (v.type == 3060) { awardKill(100); playSE("Pressed"); }
                else playSE("Kicked");
            } else if (hurt) {
                hurtPlayer();
            }
        }
    }

    updateCustomEnemies();  // 3068 (LevelViewerCustomEnemy.cpp)

    // Ghosts: Boo (3033) and Eerie (3085) hurt on touch and cannot be stomped [C for Boo, guess for Eerie]. Stretch (3044) below.
    // Fish Bone (3034) dies to a stomp, else hurts [inferred].
    const float gw = player_.halfWidth() * 2.0f;
    for (const BooEnemy& boo : b3_.boos) {
        if (boo.checkMario(px, py, gw, ph)) hurtPlayer();
    }
    // Stretch (3044, E3, Stretch.c): hides, pops up, walks, sinks; over a hole it becomes a Boo (factory 0xbd9) [C].
    // Its stomp is the base rule: 100 points, Pressed, bounce [C]. Touch hurts only while it walks [C gating].
    for (StretchEnemy& st : b3_.stretches) {
        st.tick(solidCheck, stageH);
        if (st.spawnedBoo()) b3_.boos.emplace_back(st.x(), st.y());
        bool stomp = false, hurt = false;
        if (st.checkMario(px, py, gw, ph, isFalling, stomp, hurt)) {
            if (stomp) {
                player_.bounce(input_.jump);
                score_ += 100;
                playSE("Pressed");
            } else if (hurt) {
                hurtPlayer();
            }
        }
    }
    b3_.stretches.erase(std::remove_if(b3_.stretches.begin(), b3_.stretches.end(),
                                       [](const StretchEnemy& st) { return st.gone(); }),
                        b3_.stretches.end());
    for (const EerieEnemy& ee : b3_.eeries) {
        if (ee.checkMario(px, py, gw, ph)) hurtPlayer();
    }
    for (FishBone& fb : b3_.fishBones) {
        bool stomp = false, hurt = false;
        if (fb.checkMario(px, py, gw, ph, isFalling, stomp, hurt)) {
            if (stomp) {
                player_.bounce(input_.jump);
                playSE("Kicked");
            } else if (hurt) {
                hurtPlayer();
            }
        }
    }

    // Skewers (3045).
    for (Skewer& sk : b3_.skewers) {
        // Beta 6.5 #39 (Demo 2.1 FUN_00497050 / FUN_004975c0 [C]): while thrusting, the tiles the tip's face is about to enter
        // are hit first (a brick / ? block / weak custom block breaks or gives its contents, as a shell's side hit: attack 7
        // there), and a solid tile left in the way stops the pillar against it with the slam (sound + pause). Only tiles past
        // the face's rest line count, so the wall it is mounted in never stops it. The tile kinds it may break are ours [I].
        // Hidden blocks (id 3) are passed through on purpose: FUN_004975c0 switches on FUN_00599e90(tile), which puts 3 in
        // the "return 0" group with empty space, so 2.1's skewer never reveals them [C] (#39 review).
        const bool thrusting = sk.state() == Skewer::State::Thrust;
        const int sdir = sk.direction();
        const float sgn = sdir == 0 || sdir == 3 ? 1.0f : -1.0f;  // Down / Right grow the face's coordinate
        // The face's coordinate (along the thrust) and its span (across it), from the box that hurts Mario.
        auto face = [&](float& along, float& a0, float& a1) {
            float l = 0, t = 0, r = 0, b = 0;
            sk.getBounds(l, t, r, b);
            along = sdir == 0 ? b : sdir == 2 ? t : sdir == 3 ? r : l;
            a0 = sdir == 0 || sdir == 2 ? l + 1.0f : t + 1.0f;
            a1 = sdir == 0 || sdir == 2 ? r - 1.0f : b - 1.0f;
        };
        auto cellAt = [&](float along, float across, int& tx, int& ty) {
            const float wx = sdir == 0 || sdir == 2 ? across : along, wy = sdir == 0 || sdir == 2 ? along : across;
            tx = static_cast<int>(std::floor(wx / T));
            ty = static_cast<int>(std::floor(wy / T));
        };
        float restAlong = 0;  // the face at rest (no extension): cells up to it are the wall the pillar comes out of
        {
            float a0 = 0, a1 = 0;
            face(restAlong, a0, a1);
            restAlong -= sgn * sk.extension();
        }
        auto beyondRest = [&](float along) { return sgn > 0 ? std::floor(along / T) > std::floor((restAlong - 0.01f) / T)
                                                            : std::floor(along / T) < std::floor((restAlong + 0.01f) / T); };
        if (thrusting) {
            float along = 0, a0 = 0, a1 = 0;
            face(along, a0, a1);
            // The step this tick really takes: the last one is clamped at the full length, so probe no further than that.
            const float step = std::min(Skewer::kThrustStep, sk.maxExtension() - sk.extension());
            const float next = along + sgn * std::max(0.0f, step - 0.01f);
            if (step > 0.0f && beyondRest(next))  // at full length there is nothing ahead to hit
                for (float s = a0; s <= a1 + 0.01f; s += std::min(static_cast<float>(T), std::max(1.0f, a1 - s))) {
                    int tx = 0, ty = 0;
                    cellAt(next, s, tx, ty);
                    if (tx < 0 || ty < 0 || tx >= level_.widthTiles || ty >= level_.heightTiles) { if (s >= a1) break; continue; }
                    const uint16_t id = level_.tileAt(tx, ty);
                    const CustomBlockDef* cb = custom_.def(id);
                    if (id == 1 || id == 2 || (cb && cb->strength == 1)) hitBlock(tx, ty, true);
                    // An ON/OFF switch in its way is pressed, once a slam ("Skewer Activates On/Off Block": Shadow Puppets, v7.23 [C]).
                    if (id == 176) { hitBlock(tx, ty, true); break; }
                    if (s >= a1) break;
                }
        }
        bool slam = sk.tick();
        if (thrusting && sk.extension() > 0.0f) {
            auto blocked = [&]() {
                float along = 0, a0 = 0, a1 = 0;
                face(along, a0, a1);
                const float inside = along - sgn * 0.01f;
                if (!beyondRest(inside)) return false;
                for (float s = a0;; s += std::min(static_cast<float>(T), std::max(1.0f, a1 - s))) {
                    int tx = 0, ty = 0;
                    cellAt(inside, s, tx, ty);
                    if (tx >= 0 && ty >= 0 && tx < level_.widthTiles && ty < level_.heightTiles &&
                        collisionAt(tx, ty) == TileCollision::Solid)
                        return true;
                    if (s >= a1) return false;
                }
            };
            if (blocked()) {
                float e = sk.extension();
                while (e > 0.0f && blocked()) { e = std::floor(e - 1.0f); sk.stopAt(e); }
                sk.stopAt(e);
                slam = true;
            }
        }
        if (slam) {
            playSE("Thwomp");
        }
        // Crates: the Skewer (FUN_00498050 from vf146) asks the stage for every object in its spike's box (FUN_0058e170) and
        // sends attack kind 0xd [C]: class 0xf, 3 damage, not Metal. Box: the pillar's own box (Skewer::getBounds, the same one
        // that hurts Mario). Beta 6.5 (#39): this used the old direction table (0 right, 1 down ...), so a Down / Up skewer hit
        // crates beside it and never the one under its tip.
        if (sk.extension() > 4.0f) {
            float l = 0, t = 0, r = 0, b = 0;
            sk.getBounds(l, t, r, b);
            attackCrates(l, t, r, b, 0xd);
            // Enemies too: FUN_00498050 sends kind 0xd to every type 3000-3999 in the box that says yes [C] (Boo, Thwomp, Banzai
            // Bill, a Chain Chomp on its stake ... refuse it: HitRules.h). It used to pass through every enemy.
            attackEnemies(l, t, r, b, hit::Skewer, sk.x());
        }
        if (sk.checkMario(px, py, player_.halfWidth() * 2.0f, ph)) {
            hurtPlayer();
        }
    }

    // NPCs (6032, 6052).
    // Talking: the box, its typewriter, pages and closing are the shared dialogue (tickDialogue); play waits meanwhile.
    // Only the nearest NPC that would talk starts (startNearestTalk). A talk with a person (not a Sign Board; Message Blocks
    // are not NPCs) turns Mario to face them (Beta 6, ours).
    // Falling: one that stood on something falls when it is gone, with the items' gravity (NonPlayerCharacter::tickFall).
    {
        const std::vector<SolidBox>* npcBoxes = crateBoxes();
        auto npcCollide = [this](int tx, int ty) { return collisionAt(tx, ty); };
        const float npcBottom = static_cast<float>(level_.heightTiles * T);  // fell into a pit: gone (not drawn / talked to)
        for (NonPlayerCharacter& n : b3_.npcs) { n.tickFall(npcCollide, stageGravity_, npcBoxes, npcBottom); n.tickLook(); }
    }
    // After a talk: the gift and the way out (NonPlayerCharacter::tickAfter). New items go in once the loop is done.
    {
        auto npcTiles = [this](int tx, int ty) { return collisionAt(tx, ty); };
        const std::vector<NonPlayerCharacter>::size_type count = b3_.npcs.size();
        for (size_t i = 0; i < count; ++i) {
            NonPlayerCharacter& n = b3_.npcs[i];
            const NonPlayerCharacter::AfterOut out = n.tickAfter(npcTiles, camT, camB);
            const float nx = n.x(), ny = n.y();
            if (out.cardGame) startCardGame(nx);
            if (out.gift) {
                const int id = n.giftId();
                items_.push_back(Item::gift(itemKindFor(id), nx, ny, id));
                items_.back().setLevelBottom(stageH);
                playSE("ItemPop");
            }
            if (out.poof) { dustPuff(nx, ny - 8.0f, 4); playSE("PowerUpSmoke"); }
            if (out.ceiling) spawnEffect(FxKind::Hit, nx, ny - NonPlayerCharacter::kLeaveHeight);
            if (out.explode) {  // blocks within a tile, then everyone in its box grown by 16 px [C]; NPC box 16 x 24 [I]
                const int tx = static_cast<int>(std::floor(nx / T)), ty = static_cast<int>(std::floor((ny - 1.0f) / T));
                for (int yy = ty - 1; yy <= ty + 1; ++yy)
                    for (int xx = tx - 1; xx <= tx + 1; ++xx)
                        if (xx >= 0 && yy >= 0 && xx < level_.widthTiles && yy < level_.heightTiles)
                            if (const int id = level_.tileAt(xx, yy); id == 1 || id == 2 || id == 3) hitBlock(xx, yy, true);
                const float l = nx - 24.0f, t = ny - 40.0f, r = nx + 24.0f, b = ny + 16.0f;
                attackCrates(l, t, r, b, 0xc);
                attackEnemies(l, t, r, b, hit::Explosion, nx);
                spawnEffect(FxKind::FireBoom, nx, ny - 8.0f);
                dustPuff(nx, ny - 8.0f, 4);
                b3_.quakeTimer = std::max(b3_.quakeTimer, 24);
                playSE("Cannon");
                if (px + player_.halfWidth() > l && px - player_.halfWidth() < r && py > t && py - ph < b) hurtPlayer();
            }
        }
    }
    if (const int who = startNearestTalk(b3_.npcs, px, py, talkHeld_, pressToTalk_); who >= 0) {
        const NonPlayerCharacter& npc = b3_.npcs[static_cast<size_t>(who)];
        if (npc.npcType() != NonPlayerCharacter::kNpcSignBoard && npc.x() != px) player_.setFacing(npc.x() > px ? 1 : -1);
    }
    for (MessageBlock& mb : b3_.messageBlocks) {  // the popup opens after the block's hop, with the "MessageBlock" sound [C]
        const bool was = mb.activePopup();
        mb.tick();
        if (!was && mb.activePopup() && !mb.message().empty()) playSE("MessageBlock");
    }
    if (input_.jump && !prevJumpHeld_) {
        for (MessageBlock& mb : b3_.messageBlocks) {
            if (mb.activePopup()) mb.closePopup();
        }
    }
}

// Rocky Wrench (3036) in play: priority 14, behind the main tile layer (15) in every state of its hole cycle [C] (2019 vfunction224
// @ 0x0057fc90). The ground covers it while it is sunk and while it rises; only the part above the surface shows.
void LevelViewer::drawBatch3Back(int cx, int cy) {
    if (!playing_) return;  // the editor draws the placed object in drawBatch3
    for (const RockyWrench& rw : b3_.rockyWrenches) { const auto lerpHere = lerpScope(b3_.rockyWrenches, rw);
        if (rw.gone()) continue;
        // GH-15: the style's E_RockyWrench first ("AimWeapon" with the wrench in hand, else "Idle"; 7.8 RockyWrench.c:617-631 [C]).
        if (const ESheet* es = enemySheet(3036))
            if (const SpriteAnimation* a = es->sheet.animation(rw.holdingWrench() ? "AimWeapon" : "Idle"); a && !a->frames.empty()) {
                drawEnemyTypeFrame(3036, rw.holdingWrench() ? "AimWeapon" : "Idle", rw.frame(), rw.x(), rw.y(), player_.x() < rw.x(), cx, cy, 0.0, 1.0f);  // every sheet looks right
                continue;
            }
        const SpriteSheet* sheet = nullptr;
        SDL_Texture* tex = nullptr;
        const int legacy = rw.frame();
        // The shared Enemy sheet's Rocky Wrench faces right at rest.
        if (sheetWithFrame("Enemy", legacy, sheet, tex)) drawFrame(sheet, tex, legacy, rw.x(), rw.y(), cx, cy, player_.x() < rw.x());
        else noteFallback("MISSING_ART", "Enemy 3036 (no Enemy frame " + std::to_string(legacy) + ")");
    }
}

// Aggressive (3051) / Jumping (3084) Piranha Plants come up out of their pipe like the plain plant: Demo 2.1 draws the plants at
// 32, behind the tile layer 33 (FUN_0046d530 [C]); render calls this right after drawEnemies(Back), so liquids, back structures
// and the rest under 32 stay behind them and the part still in the pipe is hidden. In play only (the editor shows them in
// drawBatch3); one riding Yoshi's tongue is drawn by drawBatch3 too (in front: it is out of the pipe).
void LevelViewer::drawVariantPiranhas(int cx, int cy) {
    if (!playing_) return;
    for (const VariantEnemy& v : b3_.variants) {
        if (v.gone() || !v.isPiranha()) continue;
        drawEnemyTypeFrame(v.type, "Idle", v.plantFrame(tick_), v.x, v.drawY(), false, cx, cy, 0.0, v.scale());
    }
}

const SpriteAnimation* LevelViewer::sheetAnim(int type, const char* sharedKey, const char* anim, const ESheet** sheetOut) {
    // Last the data folders' own sheet: a style's sheet can lack one animation (NSMB DS has no PassinBall), and
    // sharedSheet() looks in the style first.
    for (const ESheet* s : {enemySheet(type), sharedSheet(sharedKey), baseSheet(sharedKey)}) {
        const SpriteAnimation* a = s ? s->sheet.animation(anim) : nullptr;
        if (a && !a->frames.empty()) {
            const int first = a->frames.front();
            if (!s->tex || first < 0 || first >= static_cast<int>(s->sheet.frames.size())) continue;
            const auto& f = s->sheet.frames[first];
            if (!spriteHasPixels(s->tex, f.x, f.y, f.w, f.h)) continue;
            if (sheetOut) *sheetOut = s;
            return a;
        }
    }
    return nullptr;
}

bool LevelViewer::sheetAnimResolvesForTests(int type, const char* sharedKey, const char* anim) {
    const ESheet* s = nullptr;
    const SpriteAnimation* a = sheetAnim(type, sharedKey, anim, &s);
    if (!a || !s || !s->tex) return false;
    for (int f : a->frames) {
        if (f < 0 || f >= static_cast<int>(s->sheet.frames.size())) return false;
        const SpriteFrame& fr = s->sheet.frames[static_cast<size_t>(f)];
        if (!spriteHasPixels(s->tex, fr.x, fr.y, fr.w, fr.h)) return false;
    }
    return true;
}

void LevelViewer::drawEnemyTypeFrame(int type, const char* anim, int legacy, float x, float y, bool flip, int cx, int cy,
                                     double angle, float scale) {
    // Chuck's rock and football: Enemy.sprite 214 / 215 (FUN_004a39d0, 004a48c0 [C]); a style with sheets of its own has them on
    // Chuck's.
    if (enemySpriteVersion_ == 2 && (type == 3075 || type == 3076)) {
        const ESheet* cs = nullptr;
        const auto* a = sheetAnim(type, "E_CharginChuck", type == 3075 ? "DigginRock" : "PassinBall", &cs);
        if (a && cs) {
            drawFrame(&cs->sheet, cs->tex, a->frames[(tick_ / 4) % a->frames.size()], x, y, cx, cy, flip, angle, scale);
            return;
        }
    }
    // Chargin' Chuck (row 57): its sheet (E_CharginChuck) has no "Run" animation, and legacy Enemy.sprite frame 0x5c is the Thwomp's.
    // Always the Chuck's own "LookoutRun" (frames 1, 2): the style's sheet, else the shared one (Demo 2.1), never another enemy's
    // frames. [guess, verify vs 2.1: the run animation name]
    // The state's own animation first (ChargingChuck::anim: Idle, LookoutTurn, Stomped, ClappinJump...), per animation: the
    // style's sheet, else the shared one; then "LookoutRun" the same way. A style sheet without that animation (NSMB DS has 12
    // frames and no Clappin / Passin set) no longer hides him.
    if (type == 3031) {
        const ESheet* cs = nullptr;
        const SpriteAnimation* ca = anim ? sheetAnim(type, "E_CharginChuck", anim, &cs) : nullptr;
        if (!ca) ca = sheetAnim(type, "E_CharginChuck", "LookoutRun", &cs);
        if (ca && cs) {
            const uint64_t delay = ca->delay > 0 ? static_cast<uint64_t>(ca->delay) : 6, n = ca->frames.size();
            drawFrame(&cs->sheet, cs->tex, ca->frames[static_cast<size_t>((tick_ % (n * delay)) / delay)], x, y, cx, cy, flip, angle, scale);
        } else if (playing_) noteFallback("MISSING_ART", "Enemy 3031 Chargin' Chuck: no E_CharginChuck 'LookoutRun' animation in the style or the data");
        return;
    }
    if (const ESheet* es = enemySheet(type)) {
        const SpriteAnimation* a = es->sheet.animation(anim);
        // GH-15 review: a sheet without the asked-for animation draws its "Idle" before the 8-bit Enemy.sprite frame, so the
        // enemy never flickers between its HD art and the 8-bit sheet ("" still means: Enemy.sprite only).
        if ((!a || a->frames.empty()) && anim && *anim) a = es->sheet.animation("Idle");
        if (a && !a->frames.empty()) {
            const uint64_t delay = a->delay > 0 ? static_cast<uint64_t>(a->delay) : 6, n = a->frames.size();
            drawFrame(&es->sheet, es->tex, a->frames[static_cast<size_t>((tick_ % (n * delay)) / delay)], x, y, cx, cy, flip, angle, scale);
            return;
        }
    }
    const SpriteSheet* sheet = nullptr;
    SDL_Texture* tex = nullptr;
    if (sheetWithFrame("Enemy", legacy, sheet, tex)) drawFrame(sheet, tex, legacy, x, y, cx, cy, flip, angle, scale);
    else if (playing_) noteFallback("MISSING_ART", "Enemy " + std::to_string(type) + " (no '" + anim + "' animation, no Enemy frame " + std::to_string(legacy) + ")");
}

void LevelViewer::drawBatch3(int cx, int cy) {
    auto enemyFrame = [&](int type, const char* anim, int legacy, float x, float y, bool flip, double angle = 0.0, float scale = 1.0f) {
        drawEnemyTypeFrame(type, anim, legacy, x, y, flip, cx, cy, angle, scale);
    };

    const SpriteSheet* mo = objectSheet("MapObject");
    SDL_Texture* moTex = mo ? sheetTexture("MapObject", mo) : nullptr;
    const SpriteSheet* itemSheet = objectSheet("Item");
    SDL_Texture* itemTex = itemSheet ? themedTexture("Item", itemSheet) : nullptr;

    // Each list draws in its Demo 2.1 band only (objBand_, LevelViewer.h): gizmos Low, enemies Enemy, Yoshi Yoshi, vehicles /
    // helmets / projectiles High, Boo Top.
    // Goal Boxes (6028) & Magic Orbs (2050).
    for (const GoalBox& gb : band(b3_.goalBoxes, ObjBand::Low)) {
        const SpriteSheet* s = mo;
        SDL_Texture* t = moTex;
        if (sheetWithFrame("MapObject", 0x4b, s, t)) drawFrame(s, t, 0x4b, gb.x(), gb.y(), cx, cy);
        if (itemSheet && itemTex) {  // the card flips see-through while it flies, then stays at twice the size (7.8)
            SDL_SetTextureAlphaMod(itemTex, gb.cardAlpha());
            drawFrame(itemSheet, itemTex, gb.cardFrame(), gb.x(), gb.cardY(), cx, cy, false, 0, gb.cardScaleX(), gb.cardScaleY());
            SDL_SetTextureAlphaMod(itemTex, 255);
        }
    }
    for (const MagicOrb& orb : band(b3_.magicOrbs, ObjBand::Low)) { const auto lerpHere = lerpScope(b3_.magicOrbs, orb);
        if (orb.collected()) continue;
        const SpriteSheet* s = itemSheet;
        SDL_Texture* t = itemTex;
        const int orbFi = 76 + static_cast<int>((tick_ / 6) % 4);  // Item.sprite 76~79 (neoarc devlog 2023-12-31)
        if (sheetWithFrame("Item", orbFi, s, t)) drawFrame(s, t, orbFi, orb.x(), orb.y(), cx, cy);
        else if (sheetWithFrame("Item", 0x36, s, t)) drawFrame(s, t, 0x36, orb.x(), orb.y(), cx, cy);
        else if (itemSheet && itemTex) drawFrame(itemSheet, itemTex, 4, orb.x(), orb.y(), cx, cy);
    }

    // Conveyor Belts (6030).
    for (const ConveyorBelt& cb : band(b3_.conveyors, ObjBand::Low)) {
        const int len = cb.length();
        // MapObject.sprite belt art (every style, 2.1 and the 2019 / 7.x sheets alike: 16x16 at these slots): three rows of 8 turning
        // frames, left cap 0x59-0x60, middle 0x61-0x68, right cap 0x69-0x70. (Before: 0x56 + 4 phases, which are the checkpoint
        // flag frames, so a belt drew an "M" flag at its left end.) Measured on 2.1's MapObject.png: each next frame moves the top
        // tread 1 px LEFT (bottom tread 1 px right), so frames in order = a left-carrying belt; a right belt plays them backwards.
        // One frame per px of carry, so the treads move exactly as fast as what rides on them. Caps are not mirrored.
        const int steps = static_cast<int>(std::fabs(cb.velocityX()) * static_cast<float>(tick_));
        const int phase = cb.direction() == 1 ? (8 - steps % 8) % 8 : steps % 8;
        for (int i = 0; i < len; ++i) {
            const float tx = cb.left() + i * T + T / 2.0f;
            const float ty = cb.bottom();
            const int baseFi = (i == 0) ? 0x59 : (i == len - 1) ? 0x69 : 0x61;
            const SpriteSheet* s = mo;
            SDL_Texture* t = moTex;
            if (sheetWithFrame("MapObject", baseFi + phase, s, t)) {
                drawFrame(s, t, baseFi + phase, tx, ty, cx, cy, false);
            } else {
                drawTile(5, static_cast<int>(cb.left()) + i * T - cx, static_cast<int>(cb.top()) - cy);
            }
        }
    }

    // POW Blocks (6026, 6047, 6048) & Light Blocks (6041).
    for (const PowBlock& pow : band(b3_.powBlocks, ObjBand::Low)) { const auto lerpHere = lerpScope(b3_.powBlocks, pow);
        if (pow.isSpent()) continue;
        const SpriteSheet* s = mo;
        SDL_Texture* t = moTex;
        const int fi = pow.color() == PowBlock::Color::Red ? 0x86 : pow.color() == PowBlock::Color::Yellow ? 0x89 : 0x4a;
        if (sheetWithFrame("MapObject", fi, s, t)) drawFrame(s, t, fi, pow.x(), pow.y(), cx, cy);
        else if (sheetWithFrame("MapObject", 0x4a, s, t)) drawFrame(s, t, 0x4a, pow.x(), pow.y(), cx, cy);
    }
    const uint32_t tintBefore = worldTint();
    if (playing_ && environment() == 4) setWorldTint(0xFFFFFF);  // light stays light in a Silhouette stage [C: SFMB v7.23 video]
    for (const LightBlock& lb : band(b3_.lightBlocks, ObjBand::Low)) {
        const SpriteSheet* s = mo;
        SDL_Texture* t = moTex;
        // The glow (LightBlock.h): dark 0x83 under the lit 0x82 at alpha lit * 255 / 100 until fully lit [C].
        if (sheetWithFrame("MapObject", 0x82, s, t)) {
            // In the editor the block is not ticked, so it is drawn lit, matching its palette icon (0x82).
            const int lit = playing_ ? std::clamp(lb.lit(), 0, 100) : 100;
            if (lit < 100) {
                const SpriteSheet* ds = mo;
                SDL_Texture* dt = moTex;
                if (sheetWithFrame("MapObject", 0x83, ds, dt)) drawFrame(ds, dt, 0x83, lb.x(), lb.y(), cx, cy, false, 0, lb.big() ? 2.0f : 1.0f);
                SDL_SetTextureAlphaMod(t, static_cast<Uint8>(std::min(255, lit * 255 / 100)));
            }
            drawFrame(s, t, 0x82, lb.x(), lb.y(), cx, cy, false, 0, lb.big() ? 2.0f : 1.0f);
            SDL_SetTextureAlphaMod(t, 255);
        } else if (sheetWithFrame("MapObject", 0x4a, s, t)) drawFrame(s, t, 0x4a, lb.x(), lb.y(), cx, cy);
    }
    setWorldTint(tintBefore);

    // Cannons (6024) & Cannon Balls (3037).
    // Every E_Cannon sheet in the data (NSMB, NSMBU, NSMBWii, MarioInKA, CandyArcade, the packs) names its parts "Head",
    // "Body" and "CannonBall"; the old names "Cannon" / "Idle" matched none, so every style drew the shared Enemy frames
    // 0x89 / 0x88 / 0x99 (SMW-looking art in NSMBU, #117). The sheet's names first, the old names and frames as the fallback.
    // Placement and angle measured on running Demo 2.1 (SMB, pixel-exact template match of Enemy 0x88 / 0x89, #117) [T]: the
    // head (a picture pointing UP) turns Direction * 45 - 90 degrees clockwise around its middle (Direction 0 left, 2 up,
    // 4 right, 6 down: Cannon.h), its middle 9 px above the cannon's Y; the body stands on Y. Aiming down (5, 6, 7) the cannon
    // hangs: the body is mirrored upside down around Y - 8 and the head's middle is 7 px above Y. The head is drawn first, the
    // body over it. The old draw put the head's middle 15 px up (its bottom anchor 8 px up) and used the mirrored direction table.
    {
        const ESheet* ces = enemySheet(6024);
        auto has = [&](const char* n) { const SpriteAnimation* a = ces ? ces->sheet.animation(n) : nullptr; return a && !a->frames.empty(); };
        const char* headAnim = has("Head") ? "Head" : "Cannon";
        const char* bodyAnim = has("Body") ? "Body" : "Idle";
        const bool sheetBall = has("CannonBall");
        // The first picture a part draws with (the sheet's animation, else the shared Enemy frame): its offset and size place it.
        auto partFrame = [&](const char* anim, int legacy) -> const SpriteFrame* {
            if (ces)
                if (const SpriteAnimation* a = ces->sheet.animation(anim); a && !a->frames.empty() && a->frames[0] >= 0 &&
                                                                           a->frames[0] < static_cast<int>(ces->sheet.frames.size()))
                    return &ces->sheet.frames[a->frames[0]];
            const SpriteSheet* s = nullptr;
            SDL_Texture* t = nullptr;
            return sheetWithFrame("Enemy", legacy, s, t) ? &s->frames[legacy] : nullptr;
        };
        const SpriteFrame* hf = partFrame(headAnim, 0x89);
        const SpriteFrame* bf = partFrame(bodyAnim, 0x88);
        // Anchor (the frame's offset point) that puts the picture's middle at `mid`.
        // FasterProjectile: the red cannon, "HeadRed" / "BodyRed" in an E_ sheet, else Enemy frames 201 / 200 [C]. A sheet without them
        // keeps its own cannon.
        const bool redArt = ces ? has("HeadRed") && has("BodyRed") : partFrame("", Cannon::kRedHead) && partFrame("", Cannon::kRedBody);
        auto anchorFor = [](const SpriteFrame* f, float mid) { return f ? mid + f->oy - f->h * 0.5f : mid; };
        for (const Cannon& c : band(b3_.cannons, ObjBand::Low)) {
            if (!c.ballOnly()) {
                const int d = c.direction();
                const bool hang = Cannon::hangs(d);
                const bool red = c.faster() && redArt;
                enemyFrame(6024, red ? "HeadRed" : headAnim, red ? Cannon::kRedHead : 0x89, c.x(), anchorFor(hf, c.y() - (hang ? 7.0f : 9.0f)), false, Cannon::headDegrees(d));
                if (hang) {
                    // Upside down = turned 180 and mirrored left-right; its middle mirrored around Y - 8.
                    const float standMid = bf ? c.y() - bf->oy + bf->h * 0.5f : c.y() - 6.0f;
                    enemyFrame(6024, red ? "BodyRed" : bodyAnim, red ? Cannon::kRedBody : 0x88, c.x(), anchorFor(bf, 2.0f * (c.y() - 8.0f) - standMid), true, 180.0);
                } else {
                    enemyFrame(6024, red ? "BodyRed" : bodyAnim, red ? Cannon::kRedBody : 0x88, c.x(), c.y(), false, 0.0);
                }
            }
            for (const CannonBall& ball : c.balls()) {
                if (!ball.active()) continue;
                if (sheetBall) enemyFrame(6024, "CannonBall", 0x99, ball.x(), ball.y(), ball.vx() > 0);
                else enemyFrame(3037, "Idle", c.faster() && redArt ? 202 : 0x99, ball.x(), ball.y(), ball.vx() > 0);
            }
        }
    }

    // Burners (6033) & Banzai Bills (3069 / 6054).
    for (const BurnerHazard& br : band(b3_.burners, ObjBand::Low)) {
        const SpriteSheet* s = mo;
        SDL_Texture* t = moTex;
        const double ang = BurnerHazard::spriteAngle(br.direction());  // (Direction - 1) * 90 [C], 0 left, 1 up, 2 right, 3 down
        if (sheetWithFrame("MapObject", 0x71, s, t)) drawFrame(s, t, 0x71, br.x(), br.y(), cx, cy, false, ang);
        if (br.flaming()) {
            const SpriteSheet* bs = nullptr;
            SDL_Texture* bt = nullptr;
            // The flame cycles Bullet frames 0x1d..0x22 (BurnerFlame::vfunction223 [C]); 0x23, drawn before, is only Burner's
            // see-through preview (a black spike in the Demo 2.1 sheet), not the flame (Beta 6 installed-build check).
            int ffi = BurnerHazard::flameFrame(br.flameAge(), br.flameLength());
            if (!sheetWithFrame("Bullet", ffi, bs, bt)) ffi = 0x23;
            if (sheetWithFrame("Bullet", ffi, bs, bt)) {
                float fx = br.x(), fy = br.y();
                BurnerHazard::flameSpot(br.x(), br.y(), br.direction(), fx, fy);
                drawFrame(bs, bt, ffi, fx, fy, cx, cy, false, ang);
            }
        }
    }
    for (const BanzaiBillBlaster& bl : band(b3_.banzaiBlasters, ObjBand::Low)) {
        // MapObject.sprite 0x84 (the barrel) 16 px up, 0x85 (the stand) in front of it (FUN_004fe680 [C]).
        for (int k = 0; k < 2; ++k) {
            const SpriteSheet* s = mo;
            SDL_Texture* t = moTex;
            if (sheetWithFrame("MapObject", 0x84 + k, s, t)) drawFrame(s, t, 0x84 + k, bl.x(), bl.y() - (k == 0 ? 16.0f : 0.0f), cx, cy);
        }
    }
    // Banzai Bill: 0x46 = 70, a projectile's band (FUN_0049ce10 [C]).
    for (const BanzaiBill& bb : band(b3_.banzaiBills, ObjBand::High)) { const auto lerpHere = lerpScope(b3_.banzaiBills, bb);
        enemyFrame(3069, "Idle", 198, bb.x(), bb.y(), bb.vx() < 0);  // its own picture (FUN_0049cd50 [C]); it looks right
    }

    // Wigglers (3039).
    for (const Wiggler& w : band(b3_.wigglers, ObjBand::Enemy)) { const auto lerpHere = lerpScope(b3_.wigglers, w);
        if (!w.active()) continue;  // (a knocked-out one is inactive too: its death ghost is drawn instead)
        // Every Wiggler picture (2.1 Enemy sheet frames 0x8c.., NSMB / NSMBU / NSMBWii E_Wiggler) faces RIGHT: mirror it while it
        // walks left so the head leads (it was mirrored the other way: walked backwards, row 63).
        const bool flip = w.isFaceLeft();
        const auto& segs = w.segments();
        for (size_t i = segs.size(); i-- > 0;) {
            const int segFi = (w.isAngry() ? 0x92 : 0x8d) + static_cast<int>(((tick_ / 8) + i) & 1);
            // E_Wiggler names (every NSMB / NSMBWii / NSMBU sheet; 7.8 NaString.c:2994-3006 [C]): "Body" / "AngerBody"; GH-15:
            // the "Walk" / "AngryWalk" asked for before are in no sheet, so HD styles drew the 8-bit segments.
            enemyFrame(3039, w.isAngry() ? "AngerBody" : "Body", segFi, segs[i].x, segs[i].y, flip);
        }
        const int headFi = (w.isAngry() ? 0x91 : 0x8c);
        enemyFrame(3039, w.isAngry() ? "AngerHead" : "Head", headFi, w.x(), w.y(), flip);  // Wiggler.c:1247-1251 [C]
    }

    // Bob-ombs (3022).
    for (const Bobomb& b : band(b3_.bobombs, ObjBand::Enemy)) { const auto lerpHere = lerpScope(b3_.bobombs, b);
        if (b.isDead()) continue;
        if (b.isExploding()) {
            const SpriteSheet* fx = nullptr;
            SDL_Texture* fxTex = nullptr;
            if (sheetWithFrame("Effect", 0x16, fx, fxTex)) drawFrame(fx, fxTex, 0x16, b.x(), b.y(), cx, cy);
            continue;
        }
        const int fi = b.isIgnited() ? (0xa2 + static_cast<int>((tick_ / 4) & 1)) : (0x56 + static_cast<int>((tick_ / 8) & 1));
        // Every Bob-omb picture faces right (Enemy.sprite in SMW / SMB1, the E_Bobomb sheets of SMB3, SMB2, NSMB...):
        // mirrored while it moves left, like Enemy::flipX. It was mirrored moving right: walked backwards (Beta 5.1).
        // Knocked away (state 9, a fireball / a bump): upside down while it falls [I: the flipped picture].
        if (b.isKnockedAway()) enemyFrame(3022, "Walk", fi, b.x(), b.y(), b.vx() < 0, 180.0);
        else enemyFrame(3022, b.isIgnited() ? "Lit" : "Walk", fi, b.x(), b.y(), b.vx() < 0);
    }

    // Skewers (3045).
    for (const Skewer& sk : band(b3_.skewers, ObjBand::Low)) { const auto lerpHere = lerpScope(b3_.skewers, sk);
        // Demo 2.1 Skewer::vf55 FUN_00495bc0 @0x00495bc0 [C]: MapObject.sprite frames, not Enemy ones (0x75..0x77 on the Enemy sheet
        // are Bowser Jr.). The tip (0x77) sits at the pillar's end; the shaft is 0x76 / 0x75 alternating, one every 16 px behind it.
        const float ext = playing_ ? sk.extension() : 0.0f;
        const int dir = sk.direction();
        float dx = 0.0f, dy = 0.0f;
        Skewer::thrustVector(dir, dx, dy);
        const double ang = Skewer::angleDeg(dir);
        const float shiftY = Skewer::pictureShiftY(dir);
        auto piece = [&](int fi, float px, float py, bool flip) {
            const SpriteSheet* s = mo;
            SDL_Texture* t = moTex;
            // 2.1 mirrors the tip AFTER the turn (screen-horizontal); SDL mirrors before it, which for Left / Right points the cap
            // back at the body. Turning the mirrored picture a further 180 degrees gives the 2.1 result (Skewer only; drawFrame is shared).
            const double a = flip ? ang + 180.0 : ang;
            if (sheetWithFrame("MapObject", fi, s, t)) drawFrame(s, t, fi, px, py + shiftY, cx, cy, flip, a);
            else noteFallback("MISSING_ART", "MapObject 3045 Skewer (no MapObject frame " + std::to_string(fi) + ")");
        };
        float tipX = 0.0f, tipY = 0.0f;
        Skewer::tipAt(dir, sk.x(), sk.y(), ext, tipX, tipY);  // [C] 2.1 draw queue offsets, see Skewer.h
        const int pieces = Skewer::bodyPieces(ext + 48.0f);  // [C] 2.1 draw queue: 2 pieces at rest
        for (int i = 0; i < pieces; ++i) {  // 0x76 first, then 0x75 (local_11 starts at 1, ^= 1)
            const float back = Skewer::kSegmentStep * static_cast<float>(i + 1);
            piece((i & 1) ? Skewer::kBodyFrameA : Skewer::kBodyFrameB, tipX - dx * back, tipY - dy * back, false);
        }
        piece(Skewer::kTipFrame, tipX, tipY, Skewer::flipX(dir));
        // [C] 2.1's draw queue (FUN_00495f30 cases 1..3) draws the base plate 0x74 LAST: the shaft and tip sit BEHIND the pad.
        piece(Skewer::kPlateFrame, sk.x() + Skewer::plateOffsetX(dir), sk.y() + Skewer::plateOffsetY(dir), false);  // base plate, 0x74
    }

    // Bosses (3032 Bowser Jr., 3042 Boom Boom, 3082 Dry Bowser).
    // Blinks while hurt (placed by eye, as Bowser 3008); a defeated boss falls flipped until he leaves the level.
    for (const BowserJr& bj : band(b3_.bowserJrs, ObjBand::Enemy)) { const auto lerpHere = lerpScope(b3_.bowserJrs, bj);
        if (bj.gone() || (bj.flash() > 0 && (bj.flash() & 2))) continue;
        // Demo 2.1's frame pick FUN_00486460 [C]: Enemy.sprite 0x73.. (0x6c.. was the Boomerang Bro!), E_BowserJunior "Idle" /
        // "AimFire" / "ShellSpin".
        // Faces Mario: his art faces right (like every enemy: Enemy::flipX), so it is mirrored when
        // Mario is on his LEFT. It was mirrored when Mario was on his right: he always looked away (Anthony, "facing opposite ways").
        enemyFrame(3032, bj.anim(), bj.frame(), bj.x(), bj.y(), player_.x() < bj.x(), bj.flipY() ? 180.0 : 0.0);
    }
    for (const BoomBoom& bm : band(b3_.boomBooms, ObjBand::Enemy)) { const auto lerpHere = lerpScope(b3_.boomBooms, bm);
        if (bm.gone() || (bm.flash() > 0 && (bm.flash() & 2))) continue;
        // Demo 2.1's frame pick FUN_004917f0 [C]: E_BoomBoom "Walk" / "Crouch" (state 3, the spiked shell) / "Stomped" (0x48 / 0x4a);
        // with the shared Enemy.sprite (EnemySpriteVersion 1, e.g. SMB) walk 0x9c + (age % 32) / 8, shell 0x9a, stomped
        // 0xa0 + (age % 8) / 4. (It drew Goomba frames 0xa9.. and a Dry Bones frame 0xb1 before.)
        const bool shell = bm.spiked();
        const bool flat = bm.defeated() || bm.stomped();
        const char* anim = flat ? "Stomped" : shell ? "Crouch" : "Walk";
        const int fi = flat ? 0xa0 + static_cast<int>((tick_ % 8) / 4) : shell ? 0x9a : 0x9c + static_cast<int>((tick_ % 32) / 8);
        // He is mirrored only when the style says "BoomBoomSpriteShouldFlip" (draw FUN_004905f0, theme +0x189 [C]); a style without
        // the key (our own ones) keeps turning to Mario.
        const bool turn = themeSettings_.rawValue("BoomBoomSpriteShouldFlip", true) && player_.x() > bm.x();
        enemyFrame(3042, anim, fi, bm.x(), bm.y(), turn, bm.flipY() ? 180.0 : 0.0);
    }
    for (const Bowser& db : band(b3_.dryBowsers, ObjBand::Enemy)) { const auto lerpHere = lerpScope(b3_.dryBowsers, db);
        if (db.gone() || (db.flash() > 0 && (db.flash() & 2))) continue;
        if (db.dying()) continue;  // the next tick turns him into his pieces
        // The style's E_DryBowser "Idle" / "AimFire", else his own Enemy.sprite frames (2.1 FUN_004731e0 [C]). He was drawn as Bowser.
        enemyFrame(3082, db.breathing() ? "AimFire" : "Idle", db.dryFrame(), db.x(), db.y(), db.facing() < 0);
    }
    for (const BowserFire& f : band(b3_.dryFlames, ObjBand::High)) { const auto lerpHere = lerpScope(b3_.dryFlames, f);
        const SpriteSheet* fx = nullptr;
        SDL_Texture* fxTex = nullptr;
        if (sheetWithFrame("Bullet", f.frame(), fx, fxTex)) drawFrame(fx, fxTex, f.frame(), f.x(), f.y(), cx, cy, f.dir() < 0, 0.0);
    }

    // Ghost House & Extended Enemies.
    // Boo / Eerie: 0x4b = 75, over the pipes (FUN_00487f10 [C]).
    for (const BooEnemy& boo : band(b3_.boos, ObjBand::Top)) { const auto lerpHere = lerpScope(b3_.boos, boo);
        if (boo.defeated()) continue;
        // Frames (2019 Boo::vfunction223 @ 0x0057e680 [C]): chasing (state 0x43) = 0x7a, the tongue-out face; stopped and
        // shy (0x46) = 0x7b, hands over the face. They were swapped, so a Boo looked shy while it chased (Anthony, Beta 6).
        // Facing: Boo always turns toward Mario (+0xc0 face-left set while it is right of him, vf110 / vf115 [C]). The
        // classic Enemy.sprite Boo (frames 0x7a / 0x7b) and every E_Boo sheet both look right (checked in the installed build:
        // the SMB Boo looked away from Mario with the old per-sheet guess), so mirror when Mario is to the left.
        const bool marioRight = player_.x() > boo.x();
        enemyFrame(3033, boo.isHiding() ? "Shy" : "Idle", boo.isHiding() ? 0x7b : 0x7a, boo.x(), boo.y(), !marioRight);
    }
    for (const StretchEnemy& st : band(b3_.stretches, ObjBand::Enemy)) { const auto lerpHere = lerpScope(b3_.stretches, st);
        int frame = st.frame();  // 172 walk, 173..176 pop-up / sink [C]; -1 hidden
        if (frame < 0) {
            if (playing_) continue;
            frame = 172;  // the editor shows the hidden Stretch as its walk frame
        }
        enemyFrame(3044, st.phase() == StretchEnemy::Phase::Walk || !playing_ ? "Walk" : "Hiding", frame, st.x(), st.y(), st.faceLeft());  // looks where it walks [C]
    }
    for (const EerieEnemy& ee : band(b3_.eeries, ObjBand::Top)) { const auto lerpHere = lerpScope(b3_.eeries, ee);
        enemyFrame(3085, "Idle", ee.frame(), ee.x(), ee.y(), !ee.facingRight());
    }
    // Frame numbers are the B3 walkers lookup (Enemy.sprite indices); "" skips the named animations. Placeholders [guess] for
    // the Wrench and the Magikoopa blast (their sprites are not mapped yet).
    for (const MontyMole& mm : band(b3_.montyMoles, ObjBand::Enemy)) { const auto lerpHere = lerpScope(b3_.montyMoles, mm);
        if (mm.gone()) continue;
        if (mm.winged() && !mm.squashed()) {  // the Winged mole's wing (E_Wing, the same sheet the Custom Enemy wings use) [I placement]
            if (const ESheet* ws = sharedSheet("E_Wing"); ws && !ws->sheet.frames.empty()) {
                const int n = static_cast<int>(ws->sheet.frames.size());
                const int fi = static_cast<int>(tick_ / (n > 4 ? 3 : 6)) % n;
                drawFrame(&ws->sheet, ws->tex, fi, mm.x() + (mm.facingRight() ? -5.0f : 5.0f), mm.y() - 10.0f, cx, cy, !mm.facingRight());
            }
        }
        // GH-15: E_MontyMole "Die" when stomped, else "Idle" (7.8 MontyMole.c:446-449 [C]); Enemy.sprite frame without a sheet.
        enemyFrame(3035, mm.squashed() ? "Die" : "Idle", mm.frame(), mm.x(), mm.y(), !mm.facingRight());  // the art looks right: mirror when going left (installed-build check: it moonwalked)
    }
    for (const RockyWrench& rw : band(b3_.rockyWrenches, ObjBand::Enemy)) { const auto lerpHere = lerpScope(b3_.rockyWrenches, rw);
        if (rw.gone()) continue;
        // In play the mole itself is drawn BEHIND the ground by drawBatch3Back (priority 14 [C]); here only the editor shows it.
        // GH-15: E_RockyWrench "AimWeapon" with the wrench in hand, else "Idle" (7.8 RockyWrench.c:617-631 [C]).
        if (!playing_) {
            enemyFrame(3036, rw.holdingWrench() ? "AimWeapon" : "Idle", rw.frame(), rw.x(), rw.y(),
                       player_.x() < rw.x());
        }
        // The Wrench is its own bullet object: BULLET frames 0x11..0x14, spinning (Wrench::vfunction223 @ 0x005bbee0 [C]). Enemy
        // frame 17 (drawn before) is a Koopa shell; frame 135 (before that) was a second Rocky Wrench body.
        const SpriteSheet* wsh = nullptr;
        SDL_Texture* wtx = nullptr;
        if (sheetWithFrame("Bullet", 0x11, wsh, wtx)) {
            if (playing_ && rw.holdingWrench()) {
                const bool left = player_.x() < rw.x();
                // Align the sprite's tool with its hand. The projectile
                // still spawns at the original release offset in tick().
                const bool legacy = !enemySheet(3036);
                const float reach = legacy ? 8.f : 7.f;
                drawFrame(wsh, wtx, 0x11, rw.x() + (left ? -reach : reach), rw.y() - (legacy ? 10.f : 7.f), cx, cy, left);
            }
            for (const EnemyShot& w : rw.wrenches()) {
                int wf = 0x11 + static_cast<int>((tick_ / 4) % 4);
                if (wf >= static_cast<int>(wsh->frames.size())) wf = 0x11;
                drawFrame(wsh, wtx, wf, w.x, w.y, cx, cy, w.vx > 0);
            }
        }
    }
    for (const Magikoopa& mk : band(b3_.magikoopas, ObjBand::Enemy)) { const auto lerpHere = lerpScope(b3_.magikoopas, mk);
        if (mk.gone() || (playing_ && !mk.visible())) continue;
        // GH-15: E_MagiKoopa named animation by its cast count (7.8 MagiKoopa.c:486-532 [C]): "Teleport" while teleporting;
        // count 61+ "Aim", 37-60 "ThrowMagicBlast"; else "Idle" (below 37 [I]: that branch's name is not traced).
        const int mc = mk.castCounter();
        const char* manim = mk.teleporting() ? "Teleport" : mc >= 0x3d ? "Aim" : mc >= 0x25 ? "ThrowMagicBlast" : "Idle";
        enemyFrame(3041, manim, mk.frame(), mk.x(), mk.y(), mk.faceLeft());
        for (const EnemyShot& b : mk.blasts()) {  // the spell: Bullet.sprite 26-28, 4 ticks each (7.8 MagicBlast.c:393-400 [C]); 152 is his own body
            const SpriteSheet* bs = nullptr;
            SDL_Texture* bt = nullptr;
            const int bf = 0x1a + (b.age % 12) / 4;
            if (sheetWithFrame("Bullet", bf, bs, bt)) drawFrame(bs, bt, bf, b.x, b.y, cx, cy);
        }
    }
    for (const FishBone& fb : band(b3_.fishBones, ObjBand::Enemy)) { const auto lerpHere = lerpScope(b3_.fishBones, fb);
        if (fb.gone()) continue;
        enemyFrame(3034, fb.charging() ? "SwimDash" : "Idle", fb.frame(), fb.x(), fb.y(), fb.faceLeft(), fb.angle());
    }
    for (const RexEnemy& rx : band(b3_.rexes, ObjBand::Enemy)) { const auto lerpHere = lerpScope(b3_.rexes, rx);
        // Demo 2.1 Rex frame function FUN_004ac4e0 [C]: Enemy.sprite walk 233 / 234 by timer % 16 / 8, squished walk 235 / 236
        // by timer % 8 / 4, Stomped 237; named animations Walk / SquishedWalk / Stomped. Mirrored while facing left (every
        // enemy, Enemy::flipX). Before: the Red Koopa's 13 / 14 and its shell-with-feet 16, never mirrored, so in SMB a squashed
        // Rex looked like a red shell sliding back and forth "with its legs out" (shot 18, Forest of the Wild's Rex).
        // Which art (drawEnemyTypeFrame): a style's own E_Rex sheet first, then the style's Enemy.sprite when it has frames
        // 233-237, else the shared Demo 2.1 sheet (8-bit). Scan of the data (b6-smb1fix review): no style has an E_Rex sheet,
        // and only SMB (Demo 2.1) and SM64 (the same 244-frame layout) reach frame 233; Rex is a Demo 2.1 enemy (only its
        // decomp has SquishedWalk), the v7.25 / v7.8 / 2019 Enemy sheets stop at 173-216 frames. So every other style shows
        // the shared Rex: the only real Rex art there is.
        if (rx.defeated()) {
            if (rx.showingStomp()) enemyFrame(3083, "Stomped", 237, rx.x(), rx.y(), rx.faceLeft());
            continue;
        }
        if (rx.squashedOnce()) enemyFrame(3083, "SquishedWalk", 235 + static_cast<int>((tick_ % 8) / 4), rx.x(), rx.y(), rx.faceLeft());
        else enemyFrame(3083, "Walk", 233 + static_cast<int>((tick_ % 16) / 8), rx.x(), rx.y(), rx.faceLeft());
    }
    for (const ChargingChuck& cc : band(b3_.chucks, ObjBand::Enemy)) { const auto lerpHere = lerpScope(b3_.chucks, cc);
        if (cc.defeated()) continue;
        // His own facing (set by the turn state), not Mario's side: re-aiming the picture every frame was half of the shake.
        enemyFrame(3031, cc.anim(), 0x5c + static_cast<int>((tick_ / 6) % 3), cc.x(), cc.y(), cc.faceLeft());
    }
    for (const RugbyBallEnemy& rb : band(b3_.rugbyBalls, ObjBand::Enemy)) { const auto lerpHere = lerpScope(b3_.rugbyBalls, rb);
        // The football is on the Chargin' Chuck sheet (E_CharginChuck frames 20, 21: animation "PassinBall"), the one the engine already maps
        // 3076 to (Enemy::sheetKey) [I]: the style's own sheet, else the shared one (Demo 2.1), per animation: a style sheet without
        // "PassinBall" (NSMB DS) used to leave the ball invisible while it still hurt.
        if (enemySpriteVersion_ != 2) {
            enemyFrame(3076, "PassinBall", 215, rb.x(), rb.y(), false);
            continue;
        }
        const ESheet* es = nullptr;
        const SpriteAnimation* a = sheetAnim(3076, "E_CharginChuck", "PassinBall", &es);
        if (a && es) drawFrame(&es->sheet, es->tex, a->frames[static_cast<size_t>((tick_ / 4) % a->frames.size())], rb.x(), rb.y(), cx, cy, false);
        else if (playing_) noteFallback("MISSING_ART", "Enemy 3076 Rugby Ball: no E_CharginChuck 'PassinBall' animation in the style or the data");
    }
    for (const BoulderEnemy& bl : band(b3_.boulders, ObjBand::Enemy)) { const auto lerpHere = lerpScope(b3_.boulders, bl);
        enemyFrame(3075, "Idle", 214, bl.x(), bl.y(), false, std::fmod(bl.spin(), 360.0));
    }
    for (const PokeyEnemy& pk : band(b3_.pokeys, ObjBand::Enemy)) { const auto lerpHere = lerpScope(b3_.pokeys, pk);
        if (pk.defeated()) continue;
        for (int s = 0; s < pk.segments(); ++s) {
            const bool top = s == pk.segments() - 1;  // the head, Enemy.sprite 227 / "Head" (FUN_004a9e20 [C]); 228 / "Body" below it
            enemyFrame(3080, top ? "Head" : "Body", top ? 227 : 228, pk.x(), pk.y() - s * 16.0f, pk.vx() < 0);
        }
    }
    for (const std::vector<VariantEnemy>* list : {&b3_.variants, &tongueVariants_})  // the placed ones, then one on Yoshi's tongue
        for (const VariantEnemy& v : band(*list, ObjBand::Enemy)) {
            if (v.gone()) continue;
            // Goombrat / Goombud: their own Enemy.sprite frames (Demo 2.1 frame functions [C]: Goombrat FUN_00465660 walk 203 / 204
            // by timer / 16, Stomped 205; Goombud FUN_004949d0 walk 208 / 209), mirrored while facing left like every enemy
            // (Enemy::flipX). Before: the Galoomba's 168 / 169, never mirrored, so they slid back and forth facing one way.
            if (v.type == 3060 && v.stomped())
                enemyFrame(v.type, "Stomped", 205, v.x, v.drawY(), v.faceLeft(), 0.0, v.scale());
            else if (v.type == 3074 && v.stomped())  // the Galoomba base's stunned look: 210 / 211, upside down (FUN_004949d0 [C] frames; pose [I])
                enemyFrame(v.type, "Walk", 210 + static_cast<int>((tick_ % 60) / 30), v.x, v.drawY(), !v.faceLeft(), 180.0, v.scale());
            else if (v.type == 3060 || v.type == 3074)
                enemyFrame(v.type, "Walk", (v.type == 3060 ? 203 : 208) + static_cast<int>((tick_ / 16) & 1), v.x, v.drawY(), v.faceLeft(), 0.0, v.scale());
            else if (v.type == 3051 || v.type == 3084) {
                // In play a placed plant is drawn behind the tiles (drawBatch3Back); the editor shows it fully out, on the
                // pipe mouth; one on Yoshi's tongue is drawn here, in front.
                if (playing_ && list == &b3_.variants) continue;
                enemyFrame(v.type, "Idle", v.plantFrame(tick_), v.x, playing_ ? v.drawY() : v.y, false, 0.0, v.scale());
            }
            else
                enemyFrame(3001, "Walk", static_cast<int>((tick_ / 16) & 1), v.x, v.y, false);
        }
    for (const CustomEnemy& ce : band(b3_.customEnemies, ObjBand::Enemy)) {  // 3068: the template's picture; the Goomba placeholder frame when there is none
        const auto lerpHere = lerpScope(b3_.customEnemies, ce);
        if (ce.gone()) continue;
        // No template and no picture at all (found == false): Demo 2.1's CustomEnemy is a PixelArtMetaEnemy (enemy factory
        // FUN_00461130 case 0xbfc [C]) that draws only its pixel-art lists, so with none it shows nothing [I]. The Goomba
        // placeholder stays in the editor (something to select). Beta 6, "Bowser's Snow Base": a template-less 3068 placed
        // 6 rows deep in solid snow (X 368, Y 7136 = tile 23, 445, tile 121) showed as a Goomba stuck in the ground.
        if (playing_ && !ce.inPlay()) continue;
        if (!drawCustomEnemyArt(ce, cx, cy)) enemyFrame(3001, "Walk", static_cast<int>((tick_ / 16) & 1), ce.x(), ce.y(), ce.flipX());
        drawCustomEnemyExtras(ce, cx, cy);
    }

    // Vehicles (8001, 8005, 8006, 8007, 8004, 8003) & Helmets (9001, 9002).
    const bool needVehicle = (inBand(ObjBand::Yoshi) && !b3_.yoshis.empty()) ||
                             (inBand(ObjBand::High) && (!b3_.shoes.empty() || !b3_.clownCars.empty()));
    const SpriteSheet* vehSheet = needVehicle ? objectSheet("Vehicle") : nullptr;
    SDL_Texture* vehTex = vehSheet ? themedTexture("Vehicle", vehSheet) : nullptr;
    // Yoshi: 0x3d = 61, over the enemies (59) and under Mario (67) (FUN_0050b9c0 [C]); his tongue is drawn at 70 (drawYoshiTongues).
    for (const YoshiVehicle& yv : band(b3_.yoshis, ObjBand::Yoshi)) { const auto lerpHere = lerpScope(b3_.yoshis, yv);
        const SpriteSheet* s = vehSheet;
        SDL_Texture* t = vehTex;
        if (yv.gone()) continue;
        // The colour's own sheet and animation by state (Demo D:28702-28711 sheet names, FUN_0050aa70 animation names [C];
        // which state shows which animation here is [I]). A style without the sheet keeps the Vehicle frames.
        const char* sheetName = yv.color() == YoshiVehicle::Color::Red      ? "V_YoshiRed"
                                : yv.color() == YoshiVehicle::Color::Yellow ? "V_YoshiYellow"
                                : yv.color() == YoshiVehicle::Color::Blue   ? "V_YoshiBlue"
                                                                            : "V_Yoshi";
        // Which art: a V_Yoshi sheet in the style's own folder (custom styles, Demo-built ones); else the Vehicle sheet with
        // real Yoshi frames (the style's, its family's, the shared one: yoshiVehicleArt, drawn in two parts as v7.8 does);
        // else the shared Demo V_Yoshi sheets. Never Vehicle frames 0 / 1 (the cloud and the egg: Anthony, "why is Yoshi
        // a cloud?", ship 62).
        bool styleOwn = false;
        for (const std::string& d : styleSpriteDirs_) styleOwn = styleOwn || vfs::exists(std::filesystem::path(d) / (std::string(sheetName) + ".sprite"));
        styleOwn = styleOwn || nesYoshiStyle(level_.gameTheme) || nesYoshiStyle(catalog_.real(level_.gameTheme, level_.theme).style);  // SMB1 / NES: the shared 8-bit V_Yoshi is its own (nesYoshiStyle)
        const SpriteSheet* vs = nullptr;
        SDL_Texture* vt = nullptr;
        // Baby Yoshi still asks for the Vehicle frames 3 / 5 when the grown one uses the style's V_Yoshi (SMB styles' shared
        // 8-bit one has no baby frames): the review of a2971cdd, the baby lost its art there.
        const bool vehicleArt = (!styleOwn || yv.baby()) && yoshiVehicleArt(vs, vt);
        const bool twoPart = !styleOwn && vehicleArt;
        const SpriteSheet* ysh = twoPart ? nullptr : objectSheet(sheetName);
        SDL_Texture* ytex = ysh ? sheetTexture(sheetName, ysh) : nullptr;
        const bool ridden = yv.mounted() && yoshiMounted() && &yv == &b3_.yoshis[static_cast<size_t>(b3_.yoshiRider)];
        const float avx = ridden ? player_.vx() : yv.vx(), avy = ridden ? player_.vy() : yv.vy();
        const bool air = ridden ? !player_.onGround() : yv.vy() != 0.0f;
        std::string anim = yv.attackPose() ? (yv.tongueOut() ? "Attack" : "Spit")
                           : ridden && player_.crouching() ? "Crouch"
                           : air ? (avy < 0.0f ? "Jump" : "Fall")
                           : std::fabs(avx) > 0.05f ? "Walk" : ridden ? "Idle" : "IdleWait";
        // Demo FUN_0050aa70 [C]: with no rider (and nothing in the mouth) the walk / jump / fall frames are the "...Panic" ones, a
        // riderless Yoshi stands in "IdleWait" (his head bobs every 8 ticks); a full mouth or a swallow adds "SwallowN".
        if (yv.hatching() && playing_ && drawYoshiEgg(yv.x(), yv.y(), yv.hatchTicks(), yv.baby(), sheetName, cx, cy, yv.facing() < 0)) continue;
        const char* swallow = yv.swallowSuffix();
        if (!ridden && !*swallow && (anim == "Walk" || anim == "Jump" || anim == "Fall")) anim += "Panic";
        else if (*swallow && anim != "Attack" && anim != "Spit" && ysh && ysh->animation(anim + swallow)) anim += swallow;
        const SpriteAnimation* a = ysh ? ysh->animation(anim) : nullptr;
        if (ysh && ytex && !a) a = ysh->animation("Idle");
        if (yv.baby()) {
            // Baby Yoshi: one frame of a Vehicle sheet with real Yoshi art (Yoshi::vfunction238 [C]: 3 / 5 every 12 ticks, 5 while eating);
            // a style with only a V_Yoshi sheet shows its Idle at three quarters size [guess: those sheets have no baby frames].
            const bool left = yv.facing() < 0;
            if (vs && vt) drawFrame(vs, vt, yv.tongueOut() ? 5 : (tick_ % 24 < 12 ? 3 : 5), yv.x(), yv.y(), cx, cy, left);
            else if (ysh && ytex && a && !a->frames.empty()) drawFrame(ysh, ytex, a->frames.front(), yv.x(), yv.y(), cx, cy, left, 0.0, 0.75f);
            else if (playing_) noteFallback("PLACEHOLDER", "Baby Yoshi: no Yoshi art in this style, its family or the shared folders (nothing drawn)");
        } else if (twoPart) {
            const YoshiPose pose = ridden && player_.crouching() ? YoshiPose::Crouch
                                   : air ? (avy < 0.0f ? YoshiPose::Jump : YoshiPose::Fall)
                                   : std::fabs(avx) > 0.05f ? YoshiPose::Walk : YoshiPose::Idle;
            const YoshiParts p = yoshiParts(pose, ridden, static_cast<int>(tick_), static_cast<int>(tick_ / 6), yv.hasMouthItem(), yv.tongueOut());
            const bool left = yv.facing() < 0;
            drawFrame(vs, vt, p.body, yv.x(), yv.y(), cx, cy, left);
            drawFrame(vs, vt, p.head, yv.x() + (left ? -p.hx : p.hx), yv.y() + p.hy, cx, cy, left);
        } else if (ysh && ytex && a && !a->frames.empty()) {
            // Frame time (FUN_0050aa70 -> FUN_005a5c30: frame = (tick % (frames * time)) / time) [C]: IdleWait 8 ticks a frame, the walk
            // cycle 2 ticks a frame at any speed (no speed scaling), everything else is a single frame; a .sprite "Delay" wins.
            const int per = a->delay > 0 ? a->delay : anim.rfind("IdleWait", 0) == 0 ? 8 : anim.rfind("Walk", 0) == 0 ? 2 : 1;
            const int fi = a->frames[static_cast<size_t>((tick_ / per) % static_cast<int>(a->frames.size()))];
            drawFrame(ysh, ytex, fi, yv.x(), yv.y(), cx, cy, yv.facing() < 0);
        } else if (playing_) {
            noteFallback("PLACEHOLDER", "Yoshi: no Yoshi art in this style, its family or the shared folders (nothing drawn)");
        }
        (void)s;
        (void)t;
    }
    // Shoe / Clown Car / helmets: 0x45 = 69, over Mario (FUN_0059e880 [C]).
    for (const GoombaShoe& gs : band(b3_.shoes, ObjBand::High)) { const auto lerpHere = lerpScope(b3_.shoes, gs);
        const SpriteSheet* s = vehSheet;
        SDL_Texture* t = vehTex;
        if (sheetWithFrame("Vehicle", 0x20, s, t)) drawFrame(s, t, 0x20, gs.x(), gs.y(), cx, cy);
    }
    for (const ClownCar& cc : band(b3_.clownCars, ObjBand::High)) { const auto lerpHere = lerpScope(b3_.clownCars, cc);
        const SpriteSheet* s = vehSheet;
        SDL_Texture* t = vehTex;
        // Body, then the propeller 4 px under it (v7.8 ClownCar::vfunction48 [C]). It used to run through all four faces, the
        // blinking and the hurt one too, with no propeller.
        const int fi = cc.bodyFrame(static_cast<int>(tick_)), rotor = cc.rotorFrame(static_cast<int>(tick_));
        const float x = cc.x() + cc.shakeX();
        if (sheetWithFrame("Vehicle", fi, s, t) || (cc.fire() && sheetWithFrame("Vehicle", 0x19, s, t)))
            drawFrame(s, t, fi < static_cast<int>(s->frames.size()) ? fi : 0x19, x, cc.y(), cx, cy, cc.facing() < 0, 0.0, cc.scale());
        s = vehSheet;
        t = vehTex;
        if (sheetWithFrame("Vehicle", rotor, s, t)) drawFrame(s, t, rotor, x, cc.y() + 4.0f, cx, cy, false, 0.0, cc.scale());
    }
    for (const Batch3State::CarFlame& f : band(b3_.carFlames, ObjBand::High)) { const auto lerpHere = lerpScope(b3_.carFlames, f);
        const SpriteSheet* s = nullptr;
        SDL_Texture* t = nullptr;
        const int fi = 4 + (f.age & 3) / 2;  // BowserFire::vfunction238 [C]
        if (sheetWithFrame("Bullet", fi, s, t)) drawFrame(s, t, fi, f.px, f.py, cx, cy, f.vx < 0, 0.0);
    }
    const SpriteSheet* helmSheet = inBand(ObjBand::High) && !b3_.helmets.empty() ? objectSheet("Helmet") : nullptr;
    SDL_Texture* helmTex = helmSheet ? themedTexture("Helmet", helmSheet) : nullptr;
    for (const ShellHelmet& hm : band(b3_.helmets, ObjBand::High)) { const auto lerpHere = lerpScope(b3_.helmets, hm);
        if (hm.broken()) continue;
        const int fi = (hm.kind() == ShellHelmet::Kind::Spiny) ? 4
                     : (hm.kind() == ShellHelmet::Kind::Pumpkin) ? 8
                     : (hm.kind() == ShellHelmet::Kind::Santa) ? 12 : 0;  // Santa: Helmet.sprite frames 12..15
        const SpriteSheet* s = helmSheet;
        SDL_Texture* t = helmTex;
        if (hm.worn()) continue;  // drawn over the player (drawWornHelmet)
        if (hm.kind() == ShellHelmet::Kind::Propeller) {
            drawRotorBlock(hm.x(), hm.y(), cx, cy);
            continue;
        }
        if (sheetWithFrame("Helmet", fi, s, t)) drawFrame(s, t, fi, hm.x(), hm.y(), cx, cy);
    }

    // NPCs (6032, 6052) & Message Blocks (1022).
    for (const NonPlayerCharacter& npc : band(b3_.npcs, ObjBand::Low)) { const auto lerpHere = lerpScope(b3_.npcs, npc);
        if (!npc.drawnNow()) continue;  // fell into a pit (NonPlayerCharacter::tickFall), left after its talk, or a blink's off tick
        const float nsx = npc.drawScaleX(), nsy = npc.drawScaleY();
        const double nAngle = npc.drawAngle();
        if (nsx <= 0.0f || nsy <= 0.0f) continue;
        const SpriteSheet* s = nullptr;
        SDL_Texture* t = nullptr;
        int fi = std::clamp(npc.npcType(), 0, 10) * 5 + static_cast<int>((tick_ / 16) & 1);
        if (npc.givingPicture()) {  // handing its gift over: the fifth picture of its row [C]
            const int give = std::clamp(npc.npcType(), 0, 10) * 5 + 4;
            if (const SpriteSheet* own = objectSheet("NPC"); own && give < static_cast<int>(own->frames.size()) && own->frames[static_cast<size_t>(give)].w > 1) fi = give;
        }
        const bool flip = npc.flipped(player_.x());  // Facing Auto / When talking / Off; signs never flip (NonPlayerCharacter.h)
        // A 6052 draws its talk / idle picture; a talk list with no such pictures falls back to the idle one (NonPlayerCharacter.h).
        const bool drawnArt = npc.isPixelArt() && (drawPixelArtById(npc.pixelArtId(static_cast<int>(tick_)), npc.x(), npc.y(), cx, cy, flip, nAngle, nsx, nsy) ||
                                                   (npc.isTalking() && drawPixelArtById(npc.pixelArtId(static_cast<int>(tick_), true), npc.x(), npc.y(), cx, cy, flip)));
        SDL_Texture* portrait = nullptr;  // the frame drawn, for the dialogue box's portrait (Beta 6 #29)
        SDL_Rect portraitSrc{0, 0, 0, 0};
        float npcTop = npc.y() - 32.0f;  // top of the drawn picture (the talk hint sits over it)
        if (!drawnArt) {
            int drawn = -1;
            // hdOnly: NSMBU / Wonder have no NPC sheet: the sibling NSMBWii one before the shared 8-bit Toad (Beta 6).
            if (sheetWithFrame("NPC", fi, s, t, true)) { drawFrame(s, t, fi, npc.x(), npc.y(), cx, cy, flip, nAngle, nsx, nsy); drawn = fi; }
            else if (sheetWithFrame("MapObject", 3, s, t)) { drawFrame(s, t, 3, npc.x(), npc.y(), cx, cy); drawn = 3; }
            if (drawn >= 0 && s && t && drawn < static_cast<int>(s->frames.size())) {
                const SpriteFrame& f = s->frames[static_cast<size_t>(drawn)];
                portrait = t;
                portraitSrc = {f.x, f.y, f.w, f.h};
                npcTop = npc.y() - static_cast<float>(f.oy);
            }
        } else {
            const std::string& id = npc.pixelArtId(static_cast<int>(tick_));
            if (const auto* im = b2_.imageFor(id)) npcTop = npc.y() - static_cast<float>(im->height);
        }
        // Talk hint (Demo 2.1): a dark bubble over an NPC that has something to say, shown while it is not talking, Mario near
        // or not. Etc.sprite frame 0x2b ("!!") for a press-Up NPC (Trigger 1), 0x2a ("....") for a walk-up one (Trigger 0)
        // [C art: Demo 2.1 Etc.png; which bubble per Trigger is measured: Beginner Brothers 1 / Mushroomlion (Trigger 1) show
        // "!!", Rolla Koopa Lane (Trigger 0) shows "...."]. Drawn at 160/255 alpha, centred on X, its bottom (offset 8,13) 3 px
        // over a picture NPC's top and 4 px over a sheet NPC's frame top, bobbing up by 2 * sin(0.2 * tick) [I: fitted to 466
        // first-frame Demo 2.1 draws at ticks 1-35 (E:/mvr_tmp/parity/draw2/orig): 0.397 / 0.779 / 1.129 / 1.435 / 1.971 px up
        // at ticks 1 / 2 / 3 / 4 / 7; the old 4 / 6 were read off captures at the top of the bob].
        // Ours: hidden exactly while our press-to-talk prompt is over this NPC (no two bubbles): when talkPrompt() wants it
        // (same test: not dying, no dialogue open) and while that prompt is still fading out (talkSmooth_, ~0.27 s).
        const int npcIdx = static_cast<int>(&npc - b3_.npcs.data());
        const bool promptWanted = dyingTicks_ == 0 && !dlg_.on && npc.inRange() && npc.waitsForPress(pressToTalk_);
        const bool promptShown = talkSmooth_.id == npcIdx && (talkSmooth_.want || talkSmooth_.a > 0.0f);
        if (playing_ && !npc.isTalking() && !npc.spent() && !npc.message().empty() && !promptWanted && !promptShown) {
            const int hint = npc.trigger() == NonPlayerCharacter::Trigger::UpButton ? 0x2b : 0x2a;
            const SpriteSheet* etc = objectSheet("Etc");
            SDL_Texture* etcTex = etc ? textures_->get(etc->image) : nullptr;
            if (etcTex && hint < static_cast<int>(etc->frames.size()) && etc->frames[static_cast<size_t>(hint)].w == 17 &&
                etc->frames[static_cast<size_t>(hint)].h == 13) {  // the Demo 2.1 sheet's layout only
                SDL_SetTextureAlphaMod(etcTex, 160);
                const float bob = 2.0f * std::sin(0.2f * static_cast<float>(tick_));
                drawFrame(etc, etcTex, hint, npc.x(), npcTop - (drawnArt ? 3.0f : 4.0f) - bob, cx, cy);
                SDL_SetTextureAlphaMod(etcTex, 255);
            }
        }
        if (npc.isTalking() && !npc.message().empty()) {
            if (!speechFontTried_) {
                speechFontTried_ = true;
                try { speechFont_ = BitmapFont::load((std::filesystem::path(dataDir_) / "Resources" / "Sprite").string(), true); } catch (...) {}
            }
            if (!npc.textOptions().proportional && !speechFontMonoTried_) {  // ProportionalPitch off: the fixed-width font
                speechFontMonoTried_ = true;
                try { speechFontMono_ = BitmapFont::load((std::filesystem::path(dataDir_) / "Resources" / "Sprite").string(), false); } catch (...) {}
            }
            // The dialogue box (kit, UI pass; Classic: the pixel box): typed out, paged, a tail to the NPC, its name plate.
            // The plate names the sprite that talks (#96, Anthony): NPC sheet type 0 is neoarc's own character (frames 0-4 of NPC.png),
            // 1 Toad, 2 Sign; a picture NPC (6052) is named by its picture: a "Flower" picture is the Talking Flower, a neoarc picture
            // "neoarc", any other its own id without the frame number. No blanket fallback name; "neoarc" is always lower case.
            static const char* const kNpcNames[] = {"neoarc", "Toad", "Sign"};  // NpcType 0 / 1 / 2 (Demo 2.1's list [C])
            const bool sign = npc.npcType() == NonPlayerCharacter::kNpcSignBoard;
            std::string name;
            if (npc.isPixelArt()) {
                name = npc.pixelArtId(static_cast<int>(tick_), true);
                std::string low = name;
                for (char& ch : low) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
                if (low.find("flower") != std::string::npos) name = "Talking Flower";
                else if (low.find("neoarc") != std::string::npos) name = "neoarc";
                else while (!name.empty() && (std::isdigit(static_cast<unsigned char>(name.back())) || name.back() == ' ' || name.back() == '_' || name.back() == '-')) name.pop_back();
            } else if (npc.npcType() >= 0 && npc.npcType() <= 2) name = kNpcNames[npc.npcType()];
            drawLevelMessage(&npc, unescapeLevelText(npc.message()), static_cast<int>(npc.x()) - cx, static_cast<int>(npc.y()) - cy - 24, true,
                             sign ? DialogueView::Kind::Sign : DialogueView::Kind::Npc, name, true);
            pendingMsg_.textScale = npc.textScale();  // TextRendering (NonPlayerCharacter.h)
            pendingMsg_.wordWrap = npc.textOptions().wordWrap;
            pendingMsg_.effect = npc.textOptions().effect;
            pendingMsg_.proportional = npc.textOptions().proportional;
            pendingMsg_.portrait = portrait;
            pendingMsg_.portraitSrc = portraitSrc;
            pendingMsg_.portraitFlip = flip;
        }
    }
    for (const MessageBlock& mb : band(b3_.messageBlocks, ObjBand::Low)) {
        if (!mb.activePopup() || mb.message().empty()) continue;
        if (!speechFontTried_) {
            speechFontTried_ = true;
            try { speechFont_ = BitmapFont::load((std::filesystem::path(dataDir_) / "Resources" / "Sprite").string(), true); } catch (...) {}
        }
        drawLevelMessage(&mb, mb.message(), mb.tileX() * 16 + 8 - cx, mb.tileY() * 16 - cy, true);  // tail to the block
        pendingMsg_.effect = mb.effect();
    }

    // Stage Gizmos (6044, 6063, 6059, 6065, 6062).
    for (const StageGizmo& gz : band(b3_.gizmos, ObjBand::Low)) {
        if (!gz.active) continue;
        // Invisible in play: camera / tuner markers, and Magnets (2.1 takes every Magnet out of the stage at its start,
        // FUN_00591a00 [C]; authors mark them with pixel art).
        if (playing_ && (gz.type == 6053 || gz.type == 6061 || gz.type == 6059)) continue;
        if (gz.type == 6044 || gz.type == 6063) {  // the picture itself is drawn by drawGizmoArt; placeholder only if it is missing
            if (playing_ || b2_.imageFor(gz.currentId())) continue;
        }
        if (gz.type == 6065) {
            // Crate, Demo 2.1 draw FUN_005015f0 [C]: Width x Height pieces of 16 px at scale 1 from Crate.png (16 frames a row),
            // a 9-slice: piece frame = base + row part (0 top, 16 middle, 32 bottom) + column part (0 left, 1 middle, 2 right).
            // Base by kind (FUN_00503e80): Wooden 0, Pumpkin 4, Metal 8; Ice 0x30 / Crystal 0x60, + 4 at HP 3-4 and + 8 at HP <= 2
            // (DamageState None / Less / More = HP 6 / 4 / 2). A Pumpkin also gets its stem, frame base + 3, on top of the
            // middle. It used to be one 48 px cell squeezed into 16 px, a tile low and half a tile right (Anthony).
            // What it holds is drawn first, behind it: the draw @005015f0 draws each content at crate position + its offset with the
            // crate's priority - 2 (crate 0x2e = 46, contents 44; items are 47, enemies 59) [C].
            {
                const size_t ci = static_cast<size_t>(&gz - b3_.gizmos.data());
                std::vector<Item> heldItems;
                for (const auto& h : b3_.crateItems)
                    if (h.crate == ci) heldItems.push_back(h.item);
                if (!heldItems.empty()) {
                    heldItems.swap(items_);  // drawItems draws items_ (like the tongue list below: no interpolation for this list)
                    drawItems(cx, cy, false);
                    heldItems.swap(items_);
                }
                std::vector<Enemy> heldEnemies;
                for (const auto& h : b3_.crateEnemies)
                    if (h.crate == ci) heldEnemies.push_back(h.enemy);
                if (!heldEnemies.empty()) {
                    heldEnemies.swap(enemies_);
                    for (DrawPass p : {DrawPass::Back, DrawPass::Mid, DrawPass::Front}) drawEnemies(cx, cy, p);
                    heldEnemies.swap(enemies_);
                }
            }
            SDL_Texture* ct = textures_ ? themedTexture("Crate", nullptr) : nullptr;  // Crate<theme>.png, else Crate.png
            if (ct) {
                const int kind = std::clamp(gz.crateKind, 0, 4);
                const int base = kind <= 2 ? kind * 4 : (kind == 3 ? 0x30 : 0x60) + 4 * std::clamp(gz.crateDamage, 0, 2);
                auto piece = [&](int frame, float wx, float wy) {
                    const SDL_Rect src{(frame % 16) * 16, (frame / 16) * 16, 16, 16};
                    drawTexture(renderer_, ct, &src, worldDst(wx, wy, 16, 16, cx, cy));
                };
                const int w = std::max(1, gz.wTiles), h = std::max(1, gz.hTiles);
                for (int row = 0; row < h; ++row)
                    for (int col = 0; col < w; ++col) {
                        // The last row / column is tested first: a 1-tall crate is drawn with the bottom pieces and a 1-wide
                        // one with the right pieces (Demo 2.1 draw-queue dumps, crate sweep 12-16: Switch_Gutter, wechicles,
                        // Hoppos 1-tall -> src row 32; Zapzoo 1-wide -> src column 2) [T].
                        const int rowPart = row == h - 1 ? 32 : row == 0 ? 0 : 16;
                        const int colPart = col == w - 1 ? 2 : col == 0 ? 0 : 1;
                        piece(base + rowPart + colPart, gz.x + col * 16.0f, gz.y + row * 16.0f);
                    }
                if (kind == 1)  // the stem: bottom-centre at (X, Y - 44) for a 3 x 3 crate, i.e. 4 px into the top row
                    piece(base + 3, gz.x + w * 8.0f - 8.0f, gz.y - 12.0f);
            } else if (playing_) noteFallback("MISSING_ART", "EventObject 6065 Crate: no Crate.png in any data folder");
            continue;
        }
        if (gz.type == 6053) {  // editor only: outline of the area
            const WorldDst d = worldDst(gz.left(), gz.top(), gz.width(), gz.height(), cx, cy);
            SDL_Rect box{d.ix, d.iy, d.iw, d.ih};
            SDL_SetRenderDrawColor(renderer_, 255, 255, 0, 200);
            SDL_RenderDrawRect(renderer_, &box);
        }
        // Magnet 6059 (editor only), Music Block Tuner 6061, On/Off Button 6062: no original art is known, so they look like
        // their palette icon, on their own cell (X - 8 .. X + 8, Y - 16 .. Y, like every
        // event object placed by the editor). They used to draw MapObject frame 0x4B (a 28 px white outline square) or
        // 0x4A (the POW block) at an offset: Anthony's stray white squares.
        // The rest (editor only: Camera Boundary 6053, a pixel-art gizmo whose picture is missing) also show their palette
        // icon; never the 0x4B outline frame.
        if (const PaletteEntry* e = paletteEntry(gz.type); !e || !drawPaletteIcon(e->icon, gz.x - 8.0, gz.y - 16.0, cx, cy)) {
            if (playing_) noteFallback("MISSING_ART", "EventObject " + std::to_string(gz.type) + ": no palette icon in this style");
        }
    }

    // Weather Rain (6039).
    // The original's drops: world-space Effect.sprite frames 0x7a / 0x7b (both lean down-left) moving down-left at their
    // own velocity, and 0x7c / 0x7d splashes on the ground (GizmosBatch4.h RainDrop, LevelViewer::stepRainDrops). In the
    // editor (no play ticks) the drops are stepped here, once a draw.
    if (inBand(ObjBand::Low) && !playing_ && !b3_.weather.rains.empty()) stepRainDrops();
    for (const RainDrop& d : band(b3_.weather.drops, ObjBand::Low)) {
        const SpriteSheet* s = nullptr;
        SDL_Texture* t = nullptr;
        if (sheetWithFrame("Effect", d.frame(), s, t)) {
            drawFrame(s, t, d.frame(), d.x, d.y, cx, cy);
        } else if (!d.splash) {  // no Effect frame in this style: a streak along the drop's own velocity, so it still points the way it falls
            SDL_SetRenderDrawColor(renderer_, 170, 205, 255, 160);
            const int x1 = static_cast<int>(d.x) - cx, y1 = static_cast<int>(d.y) - cy;
            SDL_RenderDrawLine(renderer_, static_cast<int>(x1 - d.vx * 1.5f), static_cast<int>(y1 - d.vy * 1.5f), x1, y1);
        }
    }
}

// Dark cave (ours): Environment 1 "Dark cave" and 6 "Dark cave (less)" (editor enum, confirmed) darken the play view,
// except for a lit disc round Mario and each Light Block (radius 96, confirmed). Strengths and Mario's radius [guess].
// Lighthouse (2) and the other environments are not drawn: the decomp has no lighthouse beam [C].
// A palette icon (the editor's DesignPalette cell, 32 x 32) drawn as a 16 x 16 world picture at (wx, wy). The sheet is
// found like Editor::paletteSheet: DesignPalette<Theme>, then DesignPalette, the style's folders first.
bool LevelViewer::drawPaletteIcon(int icon, double wx, double wy, int cx, int cy) {
    if (icon < 0) return false;
    SDL_Texture* sheet = paletteSheetSource_ ? paletteSheetSource_() : nullptr;
    if (!sheet) {
        std::string key = level_.theme;
        for (const auto& d : styleSpriteDirs_) key += "|" + d;
        if (!paletteTex_ || key != paletteTexKey_) {
            paletteTex_ = std::make_unique<TextureCache>(renderer_);
            std::vector<std::string> dirs = styleSpriteDirs_;
            for (const auto& d : spriteDirs_)
                if (std::find(dirs.begin(), dirs.end(), d) == dirs.end()) dirs.push_back(d);
            paletteTex_->setSearchPaths(dirs);
            paletteTexKey_ = key;
        }
        const std::string themed = "DesignPalette" + level_.theme;
        sheet = !level_.theme.empty() && paletteTex_->exists(themed) ? paletteTex_->get(themed) : paletteTex_->get("DesignPalette");
    }
    if (!sheet) return false;
    const SDL_Rect src{(icon % 16) * 32, (icon / 16) * 32, 32, 32};
    drawTexture(renderer_, sheet, &src, worldDst(wx, wy, 16, 16, cx, cy));
    return true;
}

// The worn helmet, over the player sprite, its anchor on the player frame's "Helmet" sub-position (Demo 2.1 player draw
// FUN_0061ca70: helmet x / y = player x / y + the point, x mirrored when facing left; the point is read by FUN_0061c450
// from the current frame [C]). Per frame, so small / big / crouch / every character have their own spot (MarioSmall
// mostly 0,-8; MarioBig 0,-21; LuigiBig 0,-23), and the same for every helmet type [C]. It used to sit 2 px above the
// box (floating) and behind Mario.
void LevelViewer::drawWornHelmet(int cx, int cy) {
    if (!playerSpriteDrawn_ || b3_.helmetWorn < 0 || b3_.helmetWorn >= static_cast<int>(b3_.helmets.size())) return;
    const ShellHelmet& hm = b3_.helmets[static_cast<size_t>(b3_.helmetWorn)];
    if (!hm.worn() || hm.broken()) return;
    if (hm.kind() == ShellHelmet::Kind::Propeller) {
        drawRotorBlock(helmetAtX_, helmetAtY_ - 2, cx, cy);
        return;
    }
    const bool pumpkin = hm.kind() == ShellHelmet::Kind::Pumpkin;
    // Frames base + 0 Right, + 1 Back, + 2 Left, + 3 Front (Demo FUN_006084a0 / FUN_00608780 [C]): the facing side's frame.
    const int fi = (hm.kind() == ShellHelmet::Kind::Spiny ? 4 : pumpkin ? 8 : hm.kind() == ShellHelmet::Kind::Santa ? 12 : 0) +
                   (player_.facing() < 0 ? 2 : 0);
    const SpriteSheet* s = nullptr;
    SDL_Texture* t = nullptr;
    if (sheetWithFrame("Helmet", fi, s, t)) drawFrame(s, t, fi, helmetAtX_, helmetAtY_, cx, cy, false, helmetTilt_);
}

// The worn helmet shakes while Mario walks on the ground: a new random tilt of -n .. n-1 degrees, n = (int)(speed * 3), upright in
// the air or standing (Demo 2.1 FUN_005d21b0, DAT_00c3275c = 3.0; drawn by FUN_0061c450, not while ducking) [C]. How often the
// original rolls it was not found: once a tick here [I]. ThemeSettings "DisableHelmetWobble" turns it off.
void LevelViewer::rollHelmetTilt() {
    helmetTilt_ = 0;
    if (b3_.helmetWorn < 0 || helmetWobbleOff_ || reduceMotion_ || !player_.onGround() || player_.crouching()) return;
    const int n = static_cast<int>(std::fabs(player_.vx()) * 3.0f);
    if (n > 0) helmetTilt_ = static_cast<int>(helmetRng_() % static_cast<unsigned>(n * 2)) - n;
}

// 9004 has no dedicated frames in the supplied helmet sheets. Use the same compact rotor
// on the ground and at the character's helmet anchor, without requiring another data pack.
void LevelViewer::drawRotorBlock(float x, float y, int cx, int cy) {
    Uint8 r, g, b, a;
    SDL_GetRenderDrawColor(renderer_, &r, &g, &b, &a);
    auto rect = [&](int dx, int dy, int w, int h, unsigned color) {
        const auto dst = worldDst(x + dx, y + dy, w, h, cx, cy);
        const SDL_Rect box{dst.ix, dst.iy, dst.iw, dst.ih};
        SDL_SetRenderDrawColor(renderer_, color >> 16, (color >> 8) & 255, color & 255, 255);
        SDL_RenderFillRect(renderer_, &box);
    };
    constexpr unsigned ink = 0x321c37, gold = 0xffca21, light = 0xffef94;
    // Rounded orange casing with a recessed face and a highlight on the upper left.
    rect(-7, -16, 14, 16, ink);
    rect(-8, -15, 16, 14, ink);
    rect(-7, -15, 14, 14, 0xad3c25);
    rect(-7, -15, 13, 13, 0xe95c17);
    rect(-6, -14, 11, 11, 0xff9022);
    rect(-6, -15, 12, 1, gold);
    rect(-6, -14, 3, 1, light);
    rect(-7, -14, 1, 10, gold);
    rect(-5, -3, 10, 1, 0xe95c17);
    for (int left : {-4, 2}) {
        rect(left, -11, 2, 6, ink);
        rect(left, -11, 1, 1, 0xffffff);
    }
    // Foreshorten both blades as they pass through the depth axis.
    static constexpr int radii[] = {10, 10, 8, 6, 4, 6, 8, 10};
    const int phase = (tick_ / (player_.spinning() ? 1 : 5)) % 8;
    const int radius = radii[phase];
    rect(-2, -20, 4, 4, ink);
    rect(-1, -19, 2, 3, 0x969bb7);
    rect(-radius, -22, radius * 2, 4, ink);
    rect(1 - radius, -21, radius * 2 - 2, 1, light);
    rect(1 - radius, -20, radius * 2 - 2, 1, gold);
    rect(-3, -22, 6, 4, ink);
    rect(-2, -23, 4, 6, ink);
    rect(-2, -21, 4, 2, 0xf77419);
    rect(-1, -22, 2, 2, gold);
    rect(-1, -22, 2, 1, light);
    SDL_SetRenderDrawColor(renderer_, r, g, b, a);
}

void LevelViewer::drawDarkness(int cx, int cy) {
    if (!playing_ || scenery_ || !error_.empty()) return;  // the title background stays lit, as before (no Mario to light)
    const int env = environment();
    const int alpha = (env == 1 || env == 2 || env == 6) ? 1 : 0;  // 1 Dark cave, 2 Lighthouse, 6 Dark cave (less): the strength is darknessAlpha()
    if (alpha == 0) return;
    constexpr float kMarioRadius = 80.0f;  // [guess]
    std::vector<LightSource> lights;
    lights.push_back({static_cast<float>(player_.x() - cx), static_cast<float>(player_.y() - player_.height() * 0.5f - cy), kMarioRadius});
    // The eased light radius (LightBlock.h); 2.1's light pass skips a block whose radius is 0 (FUN_005840b0 [C]).
    for (const LightBlock& lb : b3_.lightBlocks)
        if (lb.lightRadius() > 0) lights.push_back({lb.x() - cx, lb.y() - cy, static_cast<float>(lb.lightRadius())});
    // 6040 Pixel Art with Brightness > 0 glows in dark environments (radius in pixels, confirmed from devlog).
    for (const PixelArt& pa : b2_.arts) {
        if (!pa.visible() || pa.brightness() <= 0) continue;
        const auto* im = b2_.imageFor(pa.id());
        lights.push_back({pa.x() - cx, pa.centreY(im ? im->height : 16) - cy, static_cast<float>(pa.brightness())});
    }
    for (const CustomEnemy& ce : b3_.customEnemies)  // ours: MVR_Glow
        if (ce.alive() && ce.spec().glow > 0)
            lights.push_back({ce.x() - cx, ce.y() - ce.height() * 0.5f - cy, static_cast<float>(ce.spec().glow)});
    const ScreenLayout& s = screenLayout();
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
    const int dark = darknessAlpha(env, lights.size(), tick_);
    const auto layer = [&](const std::vector<LightSource>& discs, int layerAlpha) {
        if (layerAlpha <= 0) return;
        SDL_SetRenderDrawColor(renderer_, 0, 0, 0, static_cast<Uint8>(std::min(layerAlpha, 255)));
        constexpr int capacity = 64;
        SDL_Rect batch[capacity];
        int count = 0;
        darkRects(s.worldW, s.worldH, discs, [&](int x, int y, int w, int h) {
            batch[count++] = {x, y, w, h};
            if (count == capacity) {
                SDL_RenderFillRects(renderer_, batch, count);
                count = 0;
            }
        });
        if (count) SDL_RenderFillRects(renderer_, batch, count);
    };
    if (!themeSettings_.rawValue("GradationLightInDarkStage", false) && !themeSettings_.themeFlag(level_.theme, "GradationLightInDarkStage")) {
        layer(lights, dark);
        return;
    }
    std::vector<LightSource> discs = lights;
    for (const LightLayer& l : softLightLayers(dark)) {
        for (size_t i = 0; i < lights.size(); ++i) discs[i].radius = std::max(0.0f, lights[i].radius - l.inset);
        layer(discs, l.alpha);
    }
}

}  // namespace mvr
