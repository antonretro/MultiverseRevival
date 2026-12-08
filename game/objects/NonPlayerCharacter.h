#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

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
    void setPixelArtIds(std::vector<std::string> ids) { pixelArtIds_ = std::move(ids); }
    const std::string& pixelArtId(int tick) const {
        static const std::string kEmpty;
        if (pixelArtIds_.empty()) return kEmpty;
        return pixelArtIds_[static_cast<size_t>((tick / 12) % static_cast<int>(pixelArtIds_.size()))];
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
    // Characters turn to face Mario; a Sign Board and the picture NPC (6052) keep their drawn facing (Anthony: "NPCs
    // face you, but signs shouldn't") [I]. Split out of the 1.1 LookAt work (changelog-features b84e04e).
    // Per NPC (ours, b6 #31): the editor's "Face the player" (key "MVRFacePlayer", default on) turns it off for one NPC.
    bool facesPlayer() const { return facePlayer_ && npcType_ != kNpcSignBoard && !pixelArt_; }
    void setFacePlayer(bool on) { facePlayer_ = on; }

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
    }

    // Checks proximity and trigger condition against Mario
    // pressToTalk (Options > Game > Dialogue, ours): a Touch NPC waits for a press like an Up NPC; the author's Up stays Up.
    bool checkTrigger(float mx, float my, float mw, float mh, bool pressUp, bool pressToTalk = false) {
        if (talking_) return false;
        const Trigger trigger = pressToTalk ? Trigger::UpButton : trigger_;
        const float nx1 = x_ - 12.0f, nx2 = x_ + 12.0f;
        const float ny1 = y_ - 24.0f, ny2 = y_;
        const float mx1 = mx - mw * 0.5f, mx2 = mx + mw * 0.5f;
        const float my1 = my - mh, my2 = my;

        const bool isNear = mx2 > nx1 && mx1 < nx2 && my2 > ny1 && my1 < ny2;
        // Touch talks when Mario walks up (not again and again while he still stands there after closing it) [ours: the
        // box used to reopen at once, Anthony: "it never wants to leave"]; Up talks on each press.
        const bool enter = isNear && !wasNear_;
        wasNear_ = isNear;
        if (isNear && ((trigger == Trigger::Touch && enter) || (trigger == Trigger::UpButton && pressUp && !upHeld_))) {
            upHeld_ = pressUp;
            startTalk();
            return true;
        }
        upHeld_ = pressUp;
        return false;
    }
    // Mario stands in the talk area (as of the last checkTrigger): the press-to-talk prompt shows over this NPC.
    bool inRange() const { return wasNear_; }
    bool waitsForPress(bool pressToTalk) const { return pressToTalk || trigger_ == Trigger::UpButton; }

private:
    float x_ = 0;
    float y_ = 0;
    int npcType_ = 0;
    Trigger trigger_ = Trigger::Touch;
    std::string message_;
    int itemAfter_ = 0;
    bool pixelArt_ = false;
    bool facePlayer_ = true;
    std::vector<std::string> pixelArtIds_;
    TextOptions text_;

    bool talking_ = false;
    bool wasNear_ = false;  // Mario was in the talk area last check (Touch talks on entering it)
    bool upHeld_ = false;   // Up was held last check (Up talks on a fresh press)
    bool talkedOnce_ = false;
    int revealedChars_ = 0;
    int charTimer_ = 0;
};

}  // namespace mvr
