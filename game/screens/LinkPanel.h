#pragma once
// "Open this link on your phone" (N-21, TV box test: the Discord button did nothing on a TV box with no browser).
// engine/platform/OpenLink.h hands it a link the browser could not take (or every link on a TV box): a kit window with a QR
// code (engine/ui/QrCode.h, black on white with its quiet zone) to scan with a phone, the link as text to type, and Close.
// An overlay over any screen like BugReportDialog: the screen behind waits while it is open. Back / B / Close close it.
#include <SDL.h>
#include <string>
#include "engine/ui/Kit.h"
#include "engine/ui/QrCode.h"
#include "engine/ui/UiKit.h"
#include "game/ui/MenuPane.h"

namespace mvr {

class UiSkin;

class LinkPanel {
public:
    void open(const std::string& url);
    void close() { active_ = false; }
    bool active() const { return active_; }
    const std::string& url() const { return url_; }
    const qr::Code& code() const { return code_; }
    void pointer(int x, int y, bool click);  // window-UI coordinates
    void update(const UiInput& in);
    void draw(SDL_Renderer* r, const UiSkin& skin) const;
    // A key press for an overlay (this panel, BugReportDialog) as menu input. Takes a TV remote's keys too (review: they
    // arrive before the Android remap): Back (AC_BACK) = cancel, OK / Menu / Play (SELECT, KP_ENTER, MENU, AUDIOPLAY) = confirm.
    // `action` = GameConfig::actionForKey(sym) (the player's own arrow keys); kUp..kRight are passed in to keep this free of it.
    static void keyToUi(SDL_Keycode sym, int action, int kUp, int kDown, int kLeft, int kRight, UiInput& ui);

private:
    bool active_ = false;
    std::string url_;
    qr::Code code_;
    int ptrX_ = -1, ptrY_ = -1;
    bool pendingClick_ = false;
    mutable kit::FRect closeR_{};
    mutable pane::Chrome chrome_;
    mutable kit::FocusRim rim_;
    mutable float px_ = -1, py_ = -1;
};

}  // namespace mvr
