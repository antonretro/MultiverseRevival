#pragma once
#include <string>
#include <vector>
#include "engine/ui/Anim.h"
#include "engine/ui/Kit.h"
#include "engine/ui/UiKit.h"
#include "game/editor/PixelArtEditor.h"
#include "game/profile/MessageComposer.h"

struct SDL_Renderer;

namespace mvr {

// Chat and Friends (title icon row, ours): the two screens that need the online service. They are real screens, never a dead
// button: what the feature will do, your own player card, and why it is not available yet, with a way to the Online settings.
// One class, two kinds. The text here is ours (the original's friend / message screens are server-driven).
// Messages (Chat) is a composer: you build a message from pick-lists (a phrase, its words, or a stamp), never by typing. Sending needs
// the online service, so Send says so for now. Keys: Up / Down change the group (phrases, words, stamps, buttons), Left / Right choose
// inside it, Enter picks (on a word: the next slot).
class SocialScreen {
public:
    enum class Kind { Chat, Friends };
    enum class Action { None, Back, OnlineSettings };

    void open(Kind kind);
    bool active() const { return active_; }
    void close() { active_ = false; }
    Kind kind() const { return kind_; }
    // "Offline" / "Online" shown on the player card chip (from the online probe).
    void setOnline(bool online) { online_ = online; }
    // The player card: the current profile (name, painted avatar on its colour) and the face shown when none is painted.
    void setFallbackAvatar(pixelart::Bitmap face) { fallback_ = std::move(face); }

    Action update(const UiInput& in);
    void pointer(int uiX, int uiY, bool click);
    void draw(SDL_Renderer* r, const UiSkin& skin);

    // The composer (Chat), for tests and screenshots.
    enum Group { kPhrases, kWords, kStamps, kFoot, kGroupCount };
    presets::Composer& composer() { return composer_; }
    int group() const { return group_; }
    bool sendToast() const { return toast_ > 0; }  // "needs the online service" was just shown
    // Pictures for stamps 9+ (our profile icons): name -> 16 x 16 bitmap, matched to the stamp's name. Stamps 1-8 are kit icons.
    void setStampPictures(std::vector<std::pair<std::string, pixelart::Bitmap>> pics) { stampPics_ = std::move(pics); }

    // Text for each kind (tests, screenshots).
    static const char* title(Kind k);
    static const char* tagline(Kind k);
    static const std::vector<std::pair<kit::Icon, const char*>>& features(Kind k);

private:
    bool active_ = false, online_ = false, pendingBack_ = false, pendingSettings_ = false;
    Kind kind_ = Kind::Friends;
    int focus_ = 0;  // 0 Back, 1 Online settings (Chat: the foot buttons are Back, Online settings, Send)
    float px_ = -1, py_ = -1;
    kit::FRect back_{}, settings_{}, send_{};
    presets::Composer composer_;
    int group_ = kPhrases, slotFocus_ = 0, stampFocus_ = 0, toast_ = 0;
    int pendingPhrase_ = -1, pendingSlot_ = -1, pendingStamp_ = -1;
    bool pendingSend_ = false;
    std::vector<kit::FRect> phraseRects_, slotRects_, stampRects_;
    std::vector<std::pair<std::string, pixelart::Bitmap>> stampPics_;
    std::vector<SDL_Texture*> stampTex_;  // per stamp index, made on first draw (nullptr: none)
    bool stampTexMade_ = false;
    void drawStamp(SDL_Renderer* r, int index, float cx, float cy, float size, kit::Argb c, bool on);
    void sendPressed();
    void drawFoot(SDL_Renderer* r, const kit::Canvas& cv, float footH);
    void drawComposer(SDL_Renderer* r, const kit::FRect& card, const kit::Canvas& cv);
    pixelart::Bitmap fallback_;
};

}  // namespace mvr
