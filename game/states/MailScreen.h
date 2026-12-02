#pragma once
#include <SDL_keycode.h>
#include <string>
#include <vector>
#include "engine/ui/Anim.h"
#include "engine/ui/Kit.h"
#include "engine/ui/UiKit.h"
#include "game/profile/Mailbox.h"

struct SDL_Renderer;

namespace mvr {

// Mail (title Mail icon, ours): the local inbox (game/profile/Mailbox.h). Left: the mails, newest first, with an unread dot,
// sender, subject and date. Right: the selected mail. Showing a mail marks it read (saved in the settings file).
// Keys / pad: up / down choose, Enter / right focus the reader, Esc back (reader -> list -> title), Delete removes the mail,
// U marks it unread, A marks everything read, Y restores deleted mail. Mouse / touch: click a mail or a button, the wheel
// scrolls the list or the reader.
class MailScreen {
public:
    enum class Action { None, Back };
    enum Column { kList, kReader };

    void open(std::vector<mail::Mail> all);  // all = mail::build(...), deleted mails are hidden by the mailbox state
    bool active() const { return active_; }
    void close() { active_ = false; }

    Action update(const UiInput& in);
    void key(SDL_Keycode key);
    void pointer(int uiX, int uiY, bool click);
    void wheel(int dy);
    void draw(SDL_Renderer* r, const UiSkin& skin);

    // State (tests, screenshots).
    int selected() const { return sel_; }
    int count() const { return static_cast<int>(vis_.size()); }
    int column() const { return column_; }
    const mail::Mail* current() const { return sel_ >= 0 && sel_ < count() ? &vis_[static_cast<size_t>(sel_)] : nullptr; }

private:
    void refresh();         // visible list from the mailbox state, keeping the selection in range
    void show(int index);   // select + mark read
    void removeCurrent();
    bool active_ = false;
    std::vector<mail::Mail> all_, vis_;
    int sel_ = 0, column_ = kList;
    bool pendingBack_ = false;
    float px_ = -1, py_ = -1;
    float scroll_[2] = {0, 0};
    kit::FocusRim rim_;
    struct Hit {
        std::vector<kit::FRect> rows;
        std::vector<int> idx;
        kit::FRect back, markAll, del, restore;
    } hit_;
};

}  // namespace mvr
