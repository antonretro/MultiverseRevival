#pragma once
#include <SDL_keycode.h>
#include <string>
#include <vector>
#include "engine/ui/Anim.h"
#include "engine/ui/Kit.h"
#include "engine/ui/UiKit.h"
#include "game/states/GalleryData.h"

struct SDL_Renderer;
struct SDL_Texture;

namespace mvr {

// Screenshots (title Screenshots icon, ours): the pictures F12 saved (<user dir>/Screenshots), newest first, as a grid of
// thumbnails. Opening only lists the folder; thumbnails load one per frame and are kept at card size. Enter / a click views one
// full size (Left / Right, Q / E, L / R step through them); Delete (the Delete key, or the button) asks first, the answer
// starts on No. "Open folder" shows the folder on the PC. Esc / B goes back a step. Nothing else on disk is touched.
class GalleryScreen {
public:
    enum class Action { None, Back };

    void open(const std::string& shotsDir);
    bool active() const { return active_; }
    void close();  // frees every texture

    Action update(const UiInput& in);
    void pointer(int uiX, int uiY, bool click);
    void wheel(int dy);
    void draw(SDL_Renderer* r, const UiSkin& skin);
    void askDelete();  // the Delete key; no-op when nothing is chosen

    // State (tests, screenshots).
    const std::vector<gallery::ShotEntry>& shots() const { return shots_; }
    int selected() const { return sel_; }
    bool viewing() const { return viewing_; }
    bool confirming() const { return confirm_; }
    int thumbsLoaded() const;
    static bool canOpenFolder();

private:
    enum Btn { kBtnNone = -1, kBtnDelete, kBtnFolder, kBtnCount };
    void select(int index);
    void openFolder() const;
    void deleteSelected();
    void freeThumbs();
    SDL_Texture* thumb(SDL_Renderer* r, int index, bool allowLoad);

    bool active_ = false, pendingBack_ = false, viewing_ = false, confirm_ = false, confirmYes_ = false;
    std::string dir_;
    std::vector<gallery::ShotEntry> shots_;
    int sel_ = 0, btn_ = kBtnNone, cols_ = 1, pendingClick_ = -1, pendingBtn_ = -2;
    float scroll_ = 0, cardH_ = 40, viewH_ = 100, px_ = -1, py_ = -1;
    bool loadedThisFrame_ = false;
    std::vector<SDL_Texture*> thumbs_;  // parallel to shots_, null until loaded
    std::vector<char> thumbTried_;
    SDL_Texture* full_ = nullptr;
    std::string fullPath_;
    int fullW_ = 0, fullH_ = 0;
    std::vector<kit::FRect> cardRects_;
    std::vector<int> cardIdx_;
    kit::FRect back_{}, delete_{}, folder_{}, yes_{}, no_{}, prev_{}, next_{};
};

}  // namespace mvr
