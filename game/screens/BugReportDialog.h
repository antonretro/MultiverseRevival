#pragma once
// "Bug report saved" (Beta 6, Anthony): the kit window shown after Report a bug (Pause, the title, Shift+F12) wrote its zip
// (game/screens/BugReport.h). Same shell as the yes / no ConfirmDialog (pane::Chrome, kit buttons, the gliding focus rim):
// the zip's name and folder with "Open folder", where to send it ("Open Anthony's Discord", from GameConfig
// "BugReportDiscordUrl"; empty = the button is hidden and the link is "coming soon"), neoarc's community Discord
// ("CommunityDiscordUrl") and Close. Every action is a real button; arrows / pad move, Confirm presses, Back closes.
// An overlay over any screen (like the on-screen keyboard): the screen behind waits while it is open.
#include <SDL.h>
#include <string>
#include <vector>
#include "engine/ui/Kit.h"
#include "engine/ui/UiKit.h"
#include "game/ui/MenuPane.h"

namespace mvr {

class UiSkin;

class BugReportDialog {
public:
    // `zip`: the saved file's full path. A URL that is empty or not https:// hides its button.
    void open(const std::string& zip, const std::string& ownDiscordUrl, const std::string& communityUrl);
    void close() { active_ = false; }
    bool active() const { return active_; }
    void pointer(int x, int y, bool click);  // window-UI coordinates (as ConfirmDialog::pointer)
    void update(const UiInput& in);
    void draw(SDL_Renderer* r, const UiSkin& skin) const;

private:
    enum class Act { Folder, OwnDiscord, Community, Close };
    struct Button {
        std::string label;
        kit::Icon icon;
        Act act;
    };
    void press(Act a);

    bool active_ = false;
    std::string zip_, file_, folder_, ownUrl_, communityUrl_;
    std::vector<Button> buttons_;
    int focus_ = 0;
    int ptrX_ = -1, ptrY_ = -1;
    bool pendingClick_ = false;
    mutable std::vector<kit::FRect> hit_;
    mutable pane::Chrome chrome_;
    mutable kit::FocusRim rim_;
    mutable float px_ = -1, py_ = -1;
};

}  // namespace mvr
