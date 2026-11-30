#pragma once
#include <string>
#include <vector>
#include "engine/ui/Anim.h"
#include "engine/ui/Kit.h"
#include "engine/ui/UiKit.h"
#include "game/editor/PixelArtEditor.h"

struct SDL_Renderer;

namespace mvr {

// Chat and Friends (title icon row, ours): the two screens that need the online service. They are real screens, never a dead
// button: what the feature will do, your own player card, and why it is not available yet, with a way to the Online settings.
// One class, two kinds. The text here is ours (the original's friend / message screens are server-driven).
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

    // Text for each kind (tests, screenshots).
    static const char* title(Kind k);
    static const char* tagline(Kind k);
    static const std::vector<std::pair<kit::Icon, const char*>>& features(Kind k);

private:
    bool active_ = false, online_ = false, pendingBack_ = false, pendingSettings_ = false;
    Kind kind_ = Kind::Friends;
    int focus_ = 0;  // 0 Back, 1 Online settings
    float px_ = -1, py_ = -1;
    kit::FRect back_{}, settings_{};
    pixelart::Bitmap fallback_;
};

}  // namespace mvr
