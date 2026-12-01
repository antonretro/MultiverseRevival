#pragma once
#include <string>
#include <vector>
#include "engine/ui/UiKit.h"
#include "game/levels/ServerList.h"
#include "game/states/MenuScreens.h"

namespace mvr {

// Options > Server: which level server the game uses. A short list of known servers (the official one first, then the ones in
// servers.json), "Custom address..." to type any server (paste works), "Test connection" and Back. The caller applies the choice
// (Action::Use + chosen()), runs the test (Action::Test) and shows its outcome with setStatus().
// Typing: while editing() the caller routes text input, Backspace, Enter, Esc and Ctrl+V here (SDL text input is switched on by open
// of the box). Without a keyboard (Wii U, 3DS) pick from the list; a servers.json next to the game adds more entries.
// D13: a kit window (server rows with a check on the one in use, an info card with the address, a security note and the test result,
// footer buttons, the glide rim). Pointer coordinates are window-UI units (menu-area units + the menu offset).
class ServerScreen : public MenuScreenBase {
public:
    enum class Action { None, Use, Test, Back };

    void open(std::vector<KnownServer> servers, const std::string& current);
    void setCurrent(const std::string& url);
    void setStatus(std::string text) { status_ = std::move(text); }
    void pointer(int x, int y, bool click);
    Action update(const UiInput& in);
    void draw(SDL_Renderer* r, const UiSkin& skin) const;

    // The address picked by the last Action::Use (a known server or a typed one, already normalised).
    const std::string& chosen() const { return chosen_; }
    const std::string& current() const { return current_; }

    // The address box.
    bool editing() const { return editing_; }
    const std::string& status() const { return status_; }
    void setDraft(std::string s) { if (editing_) draft_ = std::move(s); }  // the on-screen keyboard's text
    void typeText(const std::string& utf8);   // printable ASCII only, at most 200 characters; spaces and line breaks are dropped
    void backspace();
    Action submitEdit();                       // Use when the draft is a valid address, else stays open with the reason as status
    void cancelEdit();
    const std::string& draft() const { return draft_; }

    const UiMenu& menu() const { return menu_; }
    const std::vector<KnownServer>& servers() const { return servers_; }

private:
    void rebuild();
    std::vector<KnownServer> servers_;
    std::string current_, chosen_, status_, draft_;
    UiMenu menu_;
    bool editing_ = false;
    int ptrX_ = -1, ptrY_ = -1;
    bool pendingMove_ = false, pendingClick_ = false, pendingSubmit_ = false, pendingCancel_ = false;
    mutable pane::Chrome chrome_;
    mutable kit::FocusRim rim_;
    mutable float px_ = -1, py_ = -1, top_ = 0;  // top_: first shown server row
    struct Hits {
        bool valid = false;
        kit::FRect win, rows;
        std::vector<kit::FRect> row, btn;  // server rows; footer buttons (Custom, Test, Back - or Cancel, Use while typing)
        float rowH = 17;
    };
    mutable Hits hits_;
};

}  // namespace mvr
