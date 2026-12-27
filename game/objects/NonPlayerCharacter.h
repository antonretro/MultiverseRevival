#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include "game/physics/TileCollision.h"

namespace mvr {

// 6032 NPC / 6052 NPC (PixelArt): interactive friendly character with dialogue box.
// Original: NonPlayerCharacter (v7.8 class name; EventObjectFactory case 0x1790 / 0x17a4).
// ctor @ 0x006a8000, vf2 (properties) @ 0x0045be00, dialogue @ 0x005ff680 (GameStateNpcTalk).
// Status: confirmed unless marked.
//   NpcType     costume / character model index                                      (confirmed)
//   Trigger     0: touch to talk, 1: press Up to talk                                (confirmed)
//   Message     text string displayed in speech bubble / dialog box                  (confirmed)
//   Dialogue    typewriter text character reveal with "Text" sound                   (confirmed)
class NonPlayerCharacter {
public:
    enum class Trigger { Touch = 0, UpButton = 1 };

    NonPlayerCharacter(float x, float y, int npcType = 0, Trigger trigger = Trigger::Touch,
                       std::string message = "", int itemAfter = 0, bool pixelArt = false)
        : x_(x), y_(y), npcType_(npcType), trigger_(trigger),
          message_(std::move(message)), itemAfter_(itemAfter), pixelArt_(pixelArt) {}

    float x() const { return x_; }
    float y() const { return y_; }
    int npcType() const { return npcType_; }
    Trigger trigger() const { return trigger_; }
    const std::string& message() const { return message_; }
    int itemAfterEvent() const { return itemAfter_; }
    bool isPixelArt() const { return pixelArt_; }
    // 6052 pictures (Demo 2.1 PixelArtNPC, factory case 0x17a4 [C]): its PixelArtAttachable is in list mode 2 ([0xf] = 2: a
    // list per state; the ctor names "PixelArtID-Talk" and "PixelArtID-ThrowItem") at Scale 1 ([9] = 1), so the picture is
    // drawn at its own size. PixelArtID is the idle list, PixelArtID-Talk the list while talking. One picture every
    // PixelArtDelay ticks (property default 0x10, _global.c l.15643; attachable vf8 (t % (n * d)) / d) [C].
    // A talk list whose pictures are missing falls back to the idle list (ours: the original shows nothing; TV Land's
    // "Flower 3,Flower 5" names pictures the file does not have). PixelArtID-ThrowItem is not used: ItemAfterEvent is not built.
    static constexpr int kDefaultPixelArtDelay = 16;
    void setPixelArtIds(std::vector<std::string> ids) { pixelArtIds_ = std::move(ids); }
    void setTalkPixelArtIds(std::vector<std::string> ids) { talkIds_ = std::move(ids); }
    // Clamped to 1..0x7fff: a level from the internet can hold any number (a huge delay made n * delay overflow to 0).
    static constexpr int kMaxPixelArtDelay = 0x7fff;
    void setPixelArtDelay(int d) { pixelArtDelay_ = std::clamp(d, 1, kMaxPixelArtDelay); }
    int pixelArtDelay() const { return pixelArtDelay_; }
    // The picture now: the talk list while talking (when it has one), else the idle list. idleOnly: the idle list always.
    // (t / delay) % n is the same frame as the attachable's (t % (n * delay)) / delay, without the product.
    const std::string& pixelArtId(int tick, bool idleOnly = false) const {
        static const std::string kEmpty;
        const std::vector<std::string>& list = (!idleOnly && talking_ && !talkIds_.empty()) ? talkIds_ : pixelArtIds_;
        if (list.empty()) return kEmpty;
        const std::int64_t n = static_cast<std::int64_t>(list.size());
        const std::int64_t t = tick < 0 ? 0 : tick;
        const std::int64_t d = std::clamp(pixelArtDelay_, 1, kMaxPixelArtDelay);
        return list[static_cast<size_t>((t / d) % n)];
    }
    // A comma list ("a, b") as IDs, spaces trimmed, empty parts dropped.
    static std::vector<std::string> splitIds(const std::string& list) {
        std::vector<std::string> ids;
        size_t pos = 0;
        while (pos <= list.size()) {
            const size_t c = list.find(',', pos);
            std::string part = list.substr(pos, c == std::string::npos ? std::string::npos : c - pos);
            const size_t a = part.find_first_not_of(" \t"), b = part.find_last_not_of(" \t");
            if (a != std::string::npos) ids.push_back(part.substr(a, b - a + 1));
            if (c == std::string::npos) break;
            pos = c + 1;
        }
        return ids;
    }

    // TextRendering (the editor's property group, devlog screenshot npc_textfont-*.png [doc]): TextFont 1 Small / 2 Tiny /
    // 3 ThemeFont, ProportionalPitch, WordWrap. Key names and values from the devlog [doc]; how each draws is ours [I]:
    // Tiny = 0.75x the text, ThemeFont = 1.25x; ProportionalPitch off = the fixed-width font (Classic box); WordWrap off =
    // lines break only at the message's own new lines.
    struct TextOptions { int font = 1; bool proportional = true, wordWrap = true; int effect = 0; /* TextEffect, ours */ };
    const TextOptions& textOptions() const { return text_; }
    void setTextOptions(const TextOptions& t) { text_ = t; text_.font = std::clamp(t.font, 1, 3); }
    float textScale() const { return text_.font == 2 ? 0.75f : text_.font == 3 ? 1.25f : 1.0f; }

    // NpcType values, the editor's list in Demo 2.1 (Mario.exe, the option array after the ActionAfterEvent one) [C]:
    // 0 neoarc, 1 Toad, 2 Sign Board. Only the Sign Board is not a character.
    static constexpr int kNpcSignBoard = 2;
    // Facing (Beta 6, per NPC; the editor's "Facing" row, key "MVRFacing" = 0 / 1 / 2):
    //   Auto          always turns to face Mario
    //   When talking  faces Mario only while talking, otherwise its own facing
    //   Off           never turns (its own facing)
    // A Sign Board never turns, whatever is set (v7.8 draw vf48 / vf50 pass the flip only when NpcType != 2 [C]; Anthony:
    // "NPCs face you, but signs shouldn't"). The picture NPC (6052) is Off unless MVRFacing / MVRFacePlayer says otherwise:
    // 2.1 PixelArtNPC is built on the NPC (factory case 0x17a4 calls the NPC ctor FUN_004ebc80 [C]), but nothing found
    // shows its attachable picture taking the NPC's flip, and mirroring would mirror text drawn in the pictures [unknown].
    // Sprites face right; turned to the left = mirrored (v7.8 vf58 sets the flip when Mario.x < NPC.x [C]).
    enum class Facing { Auto = 0, WhenTalking = 1, Off = 2 };
    // Where an NPC's facing comes from, in this order (facingFrom):
    //   1. "MVRFacing" (ours, Beta 6).
    //   2. the old "MVRFacePlayer" (ours, b6 #31; true = Auto, false = Off) - migrated to MVRFacing (migrateFacingKey).
    //   3. the original's "LookAt" (Demo 2.1 property, 4 options at Mario.exe 0x00c9cf00, default 0 [C]; v7.8 vf58 @
    //      0x00448f80 [C]): 0 "Player, if have message" = Auto when it has a message, else Off; 1 "Player, everytime" =
    //      Auto; 2 "Left" = Off facing left; 3 "Right" = Off facing right; 4..6 (v7.8 random looks) = Off, a random side
    //      once ; 5 / 6 also turn at random (turnEvery).
    // Off and When talking keep LookAt's side (2 = left), else right.
    // A picture NPC (6052) with neither of our keys: Off, facing right (its pictures as drawn; see above).
    // turnEvery (v7.8's LookAt 5 / 6 [C]): every 30th / every tick there is a 1 in 50 chance that it picks a side anew.
    struct FacingSetup { Facing mode = Facing::Auto; bool left = false; int turnEvery = 0; unsigned seed = 0; };
    // mvrFacing / facePlayer / lookAt: -1 when the key is missing (facePlayer 0 / 1). seed: any number for LookAt 4..6.
    static FacingSetup facingFrom(int mvrFacing, int facePlayer, int lookAt, bool hasMessage, unsigned seed = 0,
                                  bool picture = false) {
        FacingSetup f;
        f.left = lookAt == 2 || (lookAt >= 4 && lookAt <= 6 && (seed & 1u));
        if (mvrFacing >= 0 && mvrFacing <= 2) { f.mode = static_cast<Facing>(mvrFacing); return f; }
        if (facePlayer >= 0) { f.mode = facePlayer ? Facing::Auto : Facing::Off; return f; }
        if (picture) return {Facing::Off, false};
        if (lookAt == 5 || lookAt == 6) { f.turnEvery = lookAt == 5 ? 30 : 1; f.seed = seed; }
        switch (lookAt < 0 ? 0 : lookAt) {
            case 0: f.mode = hasMessage ? Facing::Auto : Facing::Off; break;
            case 1: f.mode = Facing::Auto; break;
            case 2: case 3: case 4: case 5: case 6: f.mode = Facing::Off; break;
            default: f.mode = Facing::Auto; break;
        }
        return f;
    }
    void setFacing(FacingSetup f) { facing_ = f; }
    Facing facing() const { return facing_.mode; }
    // One tick of looking about (LookAt 5 / 6).
    void tickLook() {
        if (facing_.turnEvery <= 0 || talking_ || ++lookTicks_ % facing_.turnEvery != 0) return;
        const auto roll = [this] { facing_.seed = facing_.seed * 214013u + 2531011u; return (facing_.seed >> 16) & 0x7fffu; };
        if (roll() % 50 == 7) facing_.left = (roll() & 1u) == 0;
    }
    // Drawn mirrored (facing left) with Mario at playerX.
    bool flipped(float playerX) const {
        if (npcType_ == kNpcSignBoard) return false;
        const bool towardMario = playerX < x_;
        switch (facing_.mode) {
            case Facing::Auto: return towardMario;
            case Facing::WhenTalking: return talking_ ? towardMario : facing_.left;
            default: return facing_.left;
        }
    }
    // Old name kept for callers: turns toward Mario at all (Auto / When talking, never a sign).
    bool facesPlayer() const { return npcType_ != kNpcSignBoard && facing_.mode != Facing::Off; }
    void setFacePlayer(bool on) { facing_.mode = on ? Facing::Auto : Facing::Off; }

    bool isTalking() const { return talking_; }
    int revealedChars() const { return revealedChars_; }
    bool isTextComplete() const { return revealedChars_ >= static_cast<int>(message_.size()); }

    // Initiates talk dialogue
    void startTalk() {
        talking_ = true;
        revealedChars_ = 0;
        charTimer_ = 0;
    }

    // Advances typewriter text. Returns true when a new character was revealed (triggers "Text" sound).
    bool tickTalk() {
        if (!talking_) return false;
        if (revealedChars_ >= static_cast<int>(message_.size())) return false;

        if (++charTimer_ >= 2) {  // reveal character every 2 ticks
            charTimer_ = 0;
            revealedChars_++;
            return true;
        }
        return false;
    }

    // Dismisses dialogue
    void finishTalk() {
        talking_ = false;
        talkedOnce_ = true;
        if (afterClock_ < 0 && hasAfterEvent()) afterClock_ = 0;
    }

    // After the talk (Demo 2.1 FUN_004ed0e0's clock +0x19c, 0 when the box closes) [C]: at 4 the gift comes out (ItemAfterEvent),
    // at 8 the ActionAfterEvent starts. In the original every NPC talks once only; ours stays talkable when it has neither a gift
    // nor an action, so a plain character can be read again.
    enum class After { Stay = 0, Blink = 1, Shrink = 2, Explode = 3, Poof = 4, Dead = 5, Rocket = 6 };
    static constexpr int kGiftTick = 4, kActionTick = 8, kGiftPictureTicks = 0x48, kLeaveTicks = 120;
    static constexpr float kLeaveTurn = 14.0f;  // degrees a tick while it falls off
    // ItemAfterEvent -> item id (table at 0x00c081c8) [C]; 0 = none.
    static int giftId(int itemAfter) {
        static constexpr int kGifts[15] = {0,    2001, 2002, 2003, 2004, 2005, 2021, 2022,
                                           2024, 2025, 2026, 2027, 2028, 2040, 2041};
        return itemAfter > 0 && itemAfter < 15 ? kGifts[itemAfter] : 0;
    }
    int giftId() const { return giftId(itemAfter_); }
    // VoiceType (-1 = the plain talk sound, else a MIDI instrument 0..127) and VoiceOctave (-3..3) [C].
    void setVoice(int type, int octave) { voiceType_ = type < 0 ? -1 : std::min(type, 127); voiceOctave_ = std::clamp(octave, -3, 3); }
    int voiceType() const { return voiceType_; }
    int voiceOctave() const { return voiceOctave_; }
    // The talk sound's pitch in percent for a letter, 0 = silent. Semitone = letter code % 48 [C]; the middle of the small letters
    // (14) is the sound as recorded [ours].
    static int voicePitch(char letter, int octave) {
        const int c = static_cast<unsigned char>(letter);
        if (c == 0 || c == 10 || c == 0x20 || c == 0x2c || c == 0x2e) return 0;
        const double pct = 100.0 * std::pow(2.0, (c % 48 - 14 + 12 * octave) / 12.0);
        return static_cast<int>(std::lround(std::clamp(pct, 20.0, 500.0)));
    }
    void setAfterAction(int a) { afterAction_ = a >= 0 && a <= 6 ? static_cast<After>(a) : After::Stay; }
    After afterAction() const { return afterAction_; }
    bool hasAfterEvent() const { return giftId() != 0 || afterAction_ != After::Stay || cardGame_; }
    void setCardGame(bool on) { cardGame_ = on; }  // "MVRCardGame": it offers the card game after talking (PictureMatch.h, ours)
    bool spent() const { return afterClock_ >= 0; }   // it talked and gave / left: not talked to again
    bool leaving() const { return leave_ != After::Stay; }
    int afterClock() const { return afterClock_; }
    int leaveTicks() const { return leaveTicks_; }
    // What the viewer has to do this tick.
    struct AfterOut { bool cardGame = false, gift = false, poof = false, explode = false, ceiling = false; };
    // One tick of the after-talk clock and the way out. c(tx, ty): the tiles; top / bottom: the screen's edges (world y).
    template <class Collide>
    AfterOut tickAfter(const Collide& c, float top, float bottom) {
        AfterOut out;
        if (afterClock_ < 0 || gone_) return out;
        ++afterClock_;
        if (afterClock_ == kGiftTick && giftId() != 0) out.gift = true;
        if (afterClock_ == kGiftTick && cardGame_) out.cardGame = true;
        if (afterClock_ == kActionTick && afterAction_ != After::Stay) {
            leave_ = afterAction_;
            leaveTicks_ = 0;
            if (leave_ == After::Poof) { out.poof = true; gone_ = true; return out; }
            if (leave_ == After::Explode) out.explode = true;
            if (leave_ == After::Dead) { leaveVx_ = 1.0f; vy_ = -3.0f; }
            if (leave_ == After::Rocket) vy_ = -7.0f;
            return out;
        }
        if (leave_ == After::Stay) return out;
        ++leaveTicks_;
        switch (leave_) {
            case After::Blink:
            case After::Shrink: if (leaveTicks_ >= kLeaveTicks) gone_ = true; break;
            case After::Explode: if (leaveTicks_ >= 4) gone_ = true; break;
            case After::Dead:
                if (leaveTicks_ == 2 || leaveTicks_ == 7 || leaveTicks_ == 11 || leaveTicks_ == 15 || leaveTicks_ == 19 || leaveTicks_ == 23)
                    vy_ += 1.0f;
                x_ += leaveVx_;
                y_ += vy_;
                if (y_ > bottom + 64.0f) gone_ = true;
                break;
            case After::Rocket: {
                y_ += vy_;
                const int tx = static_cast<int>(std::floor(x_ / 16.0f)), ty = static_cast<int>(std::floor((y_ - kLeaveHeight) / 16.0f));
                if (c(tx, ty) == TileCollision::Solid) {  // hits a ceiling: squashed for a tick, then knocked off
                    y_ = (ty + 1) * 16.0f + kLeaveHeight;
                    out.ceiling = true;
                    leave_ = After::Dead;
                    leaveTicks_ = 0;
                    leaveVx_ = 1.0f;
                    vy_ = -3.0f;
                    squashed_ = true;
                    return out;
                }
                if (y_ < top - 16.0f) gone_ = true;
                break;
            }
            default: break;
        }
        squashed_ = false;
        return out;
    }
    static constexpr float kLeaveHeight = 24.0f;  // [I] where its head meets a ceiling
    // How it is drawn on the way out: hidden on a blink's off ticks, scaled, turned.
    bool drawnNow() const { return !gone_ && !(leave_ == After::Blink && (leaveTicks_ & 3) < 2) && leave_ != After::Explode; }
    float drawScaleX() const { return squashed_ ? 1.25f : shrinkScale(); }
    float drawScaleY() const { return squashed_ ? 0.75f : shrinkScale(); }
    double drawAngle() const { return leave_ == After::Dead && !squashed_ ? leaveTicks_ * static_cast<double>(kLeaveTurn) : 0.0; }
    // The hand-over picture (sheet frame NpcType * 5 + 4) from the end of the talk until tick 0x48.
    bool givingPicture() const { return giftId() != 0 && afterClock_ >= 0 && afterClock_ < kGiftPictureTicks; }

    // Talk range (v7.8 NonPlayerCharacter vf38 @ 0x00448310 [C]; Demo 2.1's NPC range function is not located): Mario's feet
    // point (centre x, bottom y) less than 24 px above / below the NPC's (DAT_008ca554 = 24.0) and less than 32 px to the
    // side for a Touch NPC (Trigger 0), 24 px for an Up NPC (Trigger 1). So Mario talks from the tile beside the NPC (his
    // centre 16 px away), not only when the boxes overlap. By the author's Trigger, also with press-to-talk on.
    static constexpr float kTalkRangeY = 24.0f, kTalkRangeTouch = 32.0f, kTalkRangeUp = 24.0f;
    bool inTalkRange(float mx, float my) const {
        if (gone_ || spent()) return false;  // fell out of the stage (tickFall), or done talking (tickAfter)
        const float side = trigger_ == Trigger::Touch ? kTalkRangeTouch : kTalkRangeUp;
        return std::fabs(y_ - my) < kTalkRangeY && std::fabs(x_ - mx) < side;
    }

    // Checks proximity and trigger condition against Mario (mx, my: his feet point; mw, mh unused, kept for callers).
    // pressToTalk (Options > Game > Dialogue, ours): a Touch NPC waits for a press like an Up NPC; the author's Up stays Up.
    // start false: only says whether it would talk (startNearestTalk picks one of several and starts it).
    bool checkTrigger(float mx, float my, float mw, float mh, bool pressUp, bool pressToTalk = false, bool start = true) {
        (void)mw;
        (void)mh;
        if (talking_) return false;
        const Trigger trigger = pressToTalk ? Trigger::UpButton : trigger_;
        const bool isNear = inTalkRange(mx, my);
        // Touch talks when Mario walks up (not again and again while he still stands there after closing it) [ours: the
        // box used to reopen at once, Anthony: "it never wants to leave"]; Up talks on each press.
        const bool enter = isNear && !wasNear_;
        wasNear_ = isNear;
        if (isNear && ((trigger == Trigger::Touch && enter) || (trigger == Trigger::UpButton && pressUp && !upHeld_))) {
            upHeld_ = pressUp;
            if (start) startTalk();
            return true;
        }
        upHeld_ = pressUp;
        return false;
    }
    // A Touch NPC that wanted to talk in the same tick as a nearer one: it tries again once that talk is over (its walk-up
    // is not used up). An Up NPC's press is used up.
    void deferTalk() { wasNear_ = false; }

    // Falling (Beta 6, Anthony: Toad stayed floating after the crate under him broke). v7.8 NonPlayerCharacter vf146
    // @00449170 [C] lands the NPC: on ground (vf19 mask 3) with vy >= 0 and the ground above its feet -> y = ground, vy = 0
    // (NonPlayerCharacter.c:633-640); its gravity comes from the base class [value not located]. Ours: the items' fall
    // (Item::tick: vy + stage gravity, at most 4 a tick), landing on Solid / SemiSolid tiles and solid boxes (crates).
    // Only an NPC that stood on something at the start falls once that is gone (ours, so a sign or person an author put
    // in mid-air stays put); one standing on ground never moves. Feet = (x, y); 7 px either side, as the items.
    static constexpr float kFallHalfWidth = 7.0f, kMaxFall = 4.0f;
    template <class Collide>
    static bool groundAt(const Collide& c, const std::vector<SolidBox>* boxes, float x, float y, float prevY) {
        const float half = kFallHalfWidth;
        if (boxes)
            for (const SolidBox& b : *boxes)
                if (x + half > b.l && x - half < b.r && prevY <= b.t + kSolidBoxStep && y >= b.t) return true;
        constexpr float T = 16.0f;
        const int ty = static_cast<int>(std::floor(y / T));
        for (int tx = static_cast<int>(std::floor((x - half) / T)); tx <= static_cast<int>(std::floor((x + half - 0.01f) / T)); ++tx) {
            const TileCollision k = c(tx, ty);
            if (k == TileCollision::Solid || (k == TileCollision::SemiSolid && prevY <= ty * T + 0.01f)) return true;
        }
        return false;
    }
    // Supported right now: a tile or box top at its feet (within half a pixel below them).
    template <class Collide>
    bool supported(const Collide& c, const std::vector<SolidBox>* boxes) const {
        return groundAt(c, boxes, x_, y_ + 0.5f, y_);
    }
    // A-131 (reopened, installed Beta 6): feet INSIDE a crate box (an NPC placed one tile above the ground with a 3-tall crate
    // over it: only its head shows above the crate). It is held there while the crate stands and falls once it is gone.
    bool insideBox(const std::vector<SolidBox>* boxes) const {
        if (!boxes) return false;
        for (const SolidBox& b : *boxes)
            if (x_ + kFallHalfWidth > b.l && x_ - kFallHalfWidth < b.r && y_ > b.t && y_ <= b.b) return true;
        return false;
    }
    // Once per tick in play. c(tx, ty) -> TileCollision; boxes: the crates' boxes (may be null). levelBottom: the stage's
    // bottom edge; one that falls 64 px past it (a pit) is gone, as the items (Item.h setLevelBottom): not moved or talked
    // to again (LevelViewer removes it).
    template <class Collide>
    void tickFall(const Collide& c, float gravity, const std::vector<SolidBox>* boxes, float levelBottom = 1.0e9f) {
        if (gone_ || leave_ == After::Dead || leave_ == After::Rocket) return;
        if (y_ > levelBottom + 64.0f) {
            gone_ = true;
            vy_ = 0.0f;
            talking_ = false;
            wasNear_ = false;  // no press-to-talk prompt over it
            return;
        }
        if (!fallChecked_) {  // the first tick: did it start on something?
            fallChecked_ = true;
            canFall_ = supported(c, boxes) || insideBox(boxes);
        }
        if (!canFall_) return;
        if (vy_ == 0.0f && (supported(c, boxes) || insideBox(boxes))) return;  // standing (or held in its crate): not moved
        vy_ = std::min(vy_ + gravity, kMaxFall);
        const float prevY = y_;
        const float ny = y_ + vy_;
        // Land on the first ground between the old and new feet (a box top, else the tile row the feet reach).
        if (boxes)
            for (const SolidBox& b : *boxes)
                if (x_ + kFallHalfWidth > b.l && x_ - kFallHalfWidth < b.r && prevY <= b.t + kSolidBoxStep && ny >= b.t) {
                    y_ = b.t;
                    vy_ = 0.0f;
                    return;
                }
        constexpr float T = 16.0f;
        const int ty = static_cast<int>(std::floor(ny / T));
        if (ty * T > prevY - 0.01f && groundAt(c, nullptr, x_, ny, prevY)) {
            y_ = static_cast<float>(ty) * T;
            vy_ = 0.0f;
            return;
        }
        y_ = ny;
    }
    float vy() const { return vy_; }
    bool gone() const { return gone_; }
    void setPosition(float x, float y) { x_ = x; y_ = y; }
    // Mario stands in the talk area (as of the last checkTrigger): the press-to-talk prompt shows over this NPC.
    bool inRange() const { return wasNear_; }
    bool waitsForPress(bool pressToTalk) const { return pressToTalk || trigger_ == Trigger::UpButton; }

private:
    float shrinkScale() const {  // FUN_004ef260: 1 - tick / 120 [C]
        return leave_ == After::Shrink ? std::max(0.0f, 1.0f - static_cast<float>(leaveTicks_) / kLeaveTicks) : 1.0f;
    }
    bool cardGame_ = false;
    After afterAction_ = After::Stay, leave_ = After::Stay;  // ActionAfterEvent; the way out it is on
    int afterClock_ = -1, leaveTicks_ = 0;
    float leaveVx_ = 0.0f;
    bool squashed_ = false;
    int voiceType_ = -1, voiceOctave_ = 0;

    float x_ = 0;
    float y_ = 0;
    int npcType_ = 0;
    Trigger trigger_ = Trigger::Touch;
    std::string message_;
    int itemAfter_ = 0;
    bool pixelArt_ = false;
    int lookTicks_ = 0;
    FacingSetup facing_;
    std::vector<std::string> pixelArtIds_, talkIds_;
    int pixelArtDelay_ = kDefaultPixelArtDelay;
    TextOptions text_;

    bool talking_ = false;
    bool wasNear_ = false;  // Mario was in the talk area last check (Touch talks on entering it)
    bool upHeld_ = false;   // Up was held last check (Up talks on a fresh press)
    bool talkedOnce_ = false;
    int revealedChars_ = 0;
    int charTimer_ = 0;
    float vy_ = 0.0f;          // falling speed (tickFall)
    bool fallChecked_ = false; // the start-of-play support check is done
    bool canFall_ = false;     // it stood on something at the start
    bool gone_ = false;        // fell out of the stage (tickFall)
};

// One talk at a time (ours: with the v7.8 range two NPCs side by side could both start in one tick and one message was
// lost). Every NPC checks its range (the prompt follows inRange); of those that would talk, only the nearest to Mario's
// feet starts, the others wait (deferTalk). Nothing starts while one is already talking. Returns the index started, or -1.
// An NPC with an empty Message never talks (no box opens for it: LevelViewer::dialogueBlocking needs a message, so nothing
// would ever close the talk); it does not block the others, and an old stuck talk of one is ended here.
inline int startNearestTalk(std::vector<NonPlayerCharacter>& npcs, float mx, float my, bool pressUp, bool pressToTalk) {
    for (NonPlayerCharacter& n : npcs) {
        if (!n.isTalking()) continue;
        if (n.message().empty()) n.finishTalk();  // never left talking without a box
        else return -1;
    }
    int best = -1;
    float bestD = 0.0f;
    for (size_t i = 0; i < npcs.size(); ++i) {
        NonPlayerCharacter& n = npcs[i];
        // Every NPC keeps its range state up to date; an empty one is never a candidate.
        if (!n.checkTrigger(mx, my, 0.0f, 0.0f, pressUp, pressToTalk, false) || n.message().empty()) continue;
        const float d = std::fabs(n.x() - mx) + std::fabs(n.y() - my);
        if (best < 0 || d < bestD) {
            if (best >= 0) npcs[static_cast<size_t>(best)].deferTalk();
            best = static_cast<int>(i);
            bestD = d;
        } else {
            n.deferTalk();
        }
    }
    if (best >= 0) npcs[static_cast<size_t>(best)].startTalk();
    return best;
}

// An NPC object's facing from its level keys (NonPlayerCharacter::facingFrom). Numbers or booleans are read; anything else
// counts as missing.
inline NonPlayerCharacter::FacingSetup npcFacingOf(const nlohmann::json& o) {
    auto intKey = [&](const char* key) -> int {
        const auto it = o.find(key);
        if (it == o.end()) return -1;
        if (it->is_boolean()) return it->get<bool>() ? 1 : 0;
        if (!it->is_number()) return -1;
        const double d = it->get<double>();  // range-checked before the cast (any number can be in a level)
        return d >= 0.0 && d <= 1.0e6 ? static_cast<int>(d) : -1;
    };
    // MVRFacePlayer: on when non-zero (like migrateFacingKey), so 0.5 is on.
    int facePlayer = intKey("MVRFacePlayer");
    if (const auto it = o.find("MVRFacePlayer"); it != o.end() && it->is_number()) facePlayer = it->get<double>() != 0.0 ? 1 : 0;
    const auto msg = o.find("Message");
    const bool hasMessage = msg != o.end() && msg->is_string() && !msg->get_ref<const std::string&>().empty();
    // The seed for LookAt 4..6: the tile column, through a signed 64-bit integer (a negative or huge float cast straight
    // to unsigned is undefined).
    double x = o.contains("X") && o["X"].is_number() ? o["X"].get<double>() : 0.0;
    if (!(x >= -1.0e9 && x <= 1.0e9)) x = 0.0;  // also NaN
    const unsigned seed = static_cast<unsigned>(static_cast<std::int64_t>(std::floor(x / 16.0)) & 0xffffffffLL);
    return NonPlayerCharacter::facingFrom(intKey("MVRFacing"), facePlayer, intKey("LookAt"), hasMessage, seed,
                                          intKey("Type") == 6052);
}

// The editor's Facing row: stores MVRFacing (0 Auto, 1 When talking, 2 Off) and drops the old MVRFacePlayer. The original's
// LookAt is changed only when the original would show something else, so its side (2 left / 3 right) and the random looks
// (4..6) stay:
//   Auto          LookAt 1, unless it is already 1, or 0 / missing with a message (the original turns then too)
//   When talking  a stored 2..6 stays (its side); a 1 becomes 0; 0 / missing stays
//   Off           a stored 2..6 stays (its side, random looks); else 3 (faces right, the way it is drawn)
inline void setNpcFacingKeys(nlohmann::json& o, int mode) {
    using F = NonPlayerCharacter::Facing;
    const int m = ((mode % 3) + 3) % 3;
    o["MVRFacing"] = m;
    o.erase("MVRFacePlayer");
    int look = -1;  // missing / not a number
    if (const auto it = o.find("LookAt"); it != o.end() && it->is_number()) {
        const double d = it->get<double>();
        look = d >= 0.0 && d <= 6.0 ? static_cast<int>(d) : -1;
    }
    const auto msg = o.find("Message");
    const bool hasMessage = msg != o.end() && msg->is_string() && !msg->get_ref<const std::string&>().empty();
    const bool sided = look >= 2 && look <= 6;
    switch (static_cast<F>(m)) {
        case F::Auto:
            if (!(look == 1 || (look <= 0 && hasMessage))) o["LookAt"] = 1;
            break;
        case F::WhenTalking:
            if (look == 1) o["LookAt"] = 0;
            break;
        case F::Off:
            if (!sided) o["LookAt"] = 3;
            break;
    }
}

// The old b6 #31 key "MVRFacePlayer" (true / false, or a number: non-zero = on, as npcFacingOf reads it) becomes "MVRFacing"
// (0 Auto / 2 Off); returns 1 when the object changed.
inline int migrateFacingKey(nlohmann::json& o) {
    if (!o.is_object()) return 0;
    const auto it = o.find("MVRFacePlayer");
    if (it == o.end()) return 0;
    if (!o.contains("MVRFacing")) {
        if (it->is_boolean()) o["MVRFacing"] = it->get<bool>() ? 0 : 2;
        else if (it->is_number()) o["MVRFacing"] = it->get<double>() != 0.0 ? 0 : 2;
    }
    o.erase("MVRFacePlayer");
    return 1;
}

}  // namespace mvr
