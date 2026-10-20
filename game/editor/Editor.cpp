#include "game/editor/Editor.h"
#include <SDL.h>
#include <algorithm>
#include <filesystem>
#include "engine/platform/Window.h"
#include "game/states/LevelViewer.h"

namespace mvr {

namespace fs = std::filesystem;

namespace {
constexpr int T = 16;
constexpr int W = Window::kVirtualWidth, H = Window::kVirtualHeight;
constexpr int kScrollSpeed = 4;  // pixels per frame while a direction key is held

// Tile picker layout (placed by eye).
constexpr UiRect kPicker{8, 8, W - 16, H - Editor::kToolbarH - 16};
constexpr int kPickerCols = 23, kCell = 17;
constexpr int kPickerX = kPicker.x + (kPicker.w - kPickerCols * kCell) / 2, kPickerY = kPicker.y + 22;
constexpr int kPickerRows = (kPicker.h - 26) / kCell;
}  // namespace

Editor::Editor(SDL_Renderer* r, LevelViewer& viewer, const UiSkin& skin, std::string saveDir)
    : r_(r), viewer_(viewer), skin_(skin), saveDir_(std::move(saveDir)) {
    menu_.add("Resume");
    menu_.add("Play test");
    menu_.add("Save");
    menu_.add("Exit editor");
    menu_.layoutCentered(skin_.font(), W / 2, 84);
}

void Editor::open() {
    viewer_.setPlaying(false);
    viewer_.releaseInput();
    camX_ = viewer_.cameraX();
    camY_ = viewer_.cameraY();
    viewer_.setCamera(camX_, camY_);
    mode_ = Mode::Edit;
    undo_.clear();
    redo_.clear();
    stroke_.clear();
    painting_ = erasing_ = false;
    scrollX_ = scrollY_ = 0;
    toast("Editing: " + viewer_.worldName());
}

void Editor::toast(std::string text) {
    toast_ = std::move(text);
    toastTicks_ = 150;
}

void Editor::paintAt(int sx, int sy, uint16_t id) {
    if (sx < 0 || sy < 0 || overToolbar(sy)) return;
    const int tx = static_cast<int>((sx + camX_) / T), ty = static_cast<int>((sy + camY_) / T);
    const Level& lv = viewer_.level();
    if (tx < 0 || ty < 0 || tx >= lv.widthTiles || ty >= lv.heightTiles) return;
    const uint16_t before = lv.tileAt(tx, ty);
    if (before == id) return;
    viewer_.editTile(tx, ty, id);
    stroke_.push_back({tx, ty, before, id});
}

void Editor::endStroke() {
    painting_ = erasing_ = false;
    if (stroke_.empty()) return;
    undo_.push_back(std::move(stroke_));
    stroke_.clear();
    redo_.clear();
    if (undo_.size() > 200) undo_.erase(undo_.begin());
}

void Editor::undo() {
    if (undo_.empty()) return;
    auto s = std::move(undo_.back());
    undo_.pop_back();
    for (auto it = s.rbegin(); it != s.rend(); ++it) viewer_.editTile(it->tx, it->ty, it->before);
    redo_.push_back(std::move(s));
}

void Editor::redo() {
    if (redo_.empty()) return;
    auto s = std::move(redo_.back());
    redo_.pop_back();
    for (const Edit& e : s) viewer_.editTile(e.tx, e.ty, e.after);
    undo_.push_back(std::move(s));
}

// Saves into the editor's own folder, never over the original game files. A level already there is overwritten.
void Editor::save() {
    try {
        fs::create_directories(saveDir_);
        const fs::path out = fs::path(saveDir_) / (viewer_.worldName() + ".sfmb_map");
        viewer_.saveLevelAs(out.string());
        viewer_.addLevelFile(out.string());
        toast("Saved " + out.filename().string());
    } catch (const std::exception& ex) {
        toast(std::string("Save failed: ") + ex.what());
    }
}

void Editor::togglePlaytest() {
    if (mode_ == Mode::Playtest) {
        viewer_.stopPlaytest();
        viewer_.setCamera(camX_, camY_);
        mode_ = Mode::Edit;
    } else {
        endStroke();
        camX_ = viewer_.cameraX();
        camY_ = viewer_.cameraY();
        viewer_.startPlaytest();
        mode_ = Mode::Playtest;
    }
}

int Editor::pickerHit(int sx, int sy) const {
    if (sx < kPickerX || sy < kPickerY) return -1;
    const int col = (sx - kPickerX) / kCell, row = (sy - kPickerY) / kCell;
    if (col >= kPickerCols || row >= kPickerRows) return -1;
    const int id = (row + pickerScroll_) * kPickerCols + col;
    return id < viewer_.tileSheetCount() ? id : -1;
}

void Editor::handleEvent(const SDL_Event& e) {
    const bool ctrl = (SDL_GetModState() & KMOD_CTRL) != 0;
    const bool shift = (SDL_GetModState() & KMOD_SHIFT) != 0;

    if (mode_ == Mode::Playtest) {
        if (e.type == SDL_KEYDOWN && !e.key.repeat && (e.key.keysym.sym == SDLK_p || e.key.keysym.sym == SDLK_ESCAPE)) {
            togglePlaytest();
            return;
        }
        viewer_.handleEvent(e);
        return;
    }

    if (mode_ == Mode::Menu) {
        if (e.type != SDL_KEYDOWN || e.key.repeat) {
            if (e.type == SDL_MOUSEMOTION) { if (int i = menu_.hit(e.motion.x, e.motion.y); i >= 0) menu_.setFocus(i); }
            if (e.type != SDL_MOUSEBUTTONDOWN || e.button.button != SDL_BUTTON_LEFT || menu_.hit(e.button.x, e.button.y) < 0) return;
        }
        UiInput in;
        if (e.type == SDL_KEYDOWN) {
            switch (e.key.keysym.sym) {
                case SDLK_UP: in.up = true; break;
                case SDLK_DOWN: in.down = true; break;
                case SDLK_RETURN: case SDLK_z: case SDLK_SPACE: in.confirm = true; break;
                case SDLK_ESCAPE: case SDLK_x: in.cancel = true; break;
                default: return;
            }
        } else {
            in.confirm = true;
        }
        switch (menu_.update(in)) {
            case UiMenu::Event::Cancelled: mode_ = Mode::Edit; break;
            case UiMenu::Event::Activated:
                mode_ = Mode::Edit;
                if (menu_.focus() == 1) togglePlaytest();
                else if (menu_.focus() == 2) save();
                else if (menu_.focus() == 3) exit_ = true;
                break;
            default: break;
        }
        return;
    }

    switch (e.type) {
        case SDL_MOUSEMOTION:
            mouseX_ = e.motion.x;
            mouseY_ = e.motion.y;
            if (mode_ == Mode::Edit && (painting_ || erasing_)) paintAt(mouseX_, mouseY_, erasing_ ? 0 : currentTile());
            break;
        case SDL_MOUSEBUTTONDOWN:
            mouseX_ = e.button.x;
            mouseY_ = e.button.y;
            if (mode_ == Mode::Picker) {
                if (e.button.button == SDL_BUTTON_LEFT) {
                    if (int id = pickerHit(mouseX_, mouseY_); id >= 0) {
                        slots_[slot_] = static_cast<uint16_t>(id);
                        mode_ = Mode::Edit;
                    }
                } else if (e.button.button == SDL_BUTTON_RIGHT) {
                    mode_ = Mode::Edit;
                }
                break;
            }
            if (overToolbar(mouseY_)) {  // toolbar slots
                const int i = (mouseX_ - 4) / 20;
                if (i >= 0 && i < static_cast<int>(slots_.size())) slot_ = i;
                else if (mouseX_ >= W - 70) mode_ = Mode::Picker;
                break;
            }
            if (e.button.button == SDL_BUTTON_LEFT) { painting_ = true; paintAt(mouseX_, mouseY_, currentTile()); }
            else if (e.button.button == SDL_BUTTON_RIGHT) { erasing_ = true; paintAt(mouseX_, mouseY_, 0); }
            else if (e.button.button == SDL_BUTTON_MIDDLE) {
                const int tx = static_cast<int>((mouseX_ + camX_) / T), ty = static_cast<int>((mouseY_ + camY_) / T);
                if (tx >= 0 && ty >= 0 && tx < viewer_.level().widthTiles && ty < viewer_.level().heightTiles)
                    slots_[slot_] = viewer_.level().tileAt(tx, ty);
            }
            break;
        case SDL_MOUSEBUTTONUP:
            if (e.button.button == SDL_BUTTON_LEFT || e.button.button == SDL_BUTTON_RIGHT) endStroke();
            break;
        case SDL_MOUSEWHEEL:
            if (mode_ == Mode::Picker) {
                const int rows = (viewer_.tileSheetCount() + kPickerCols - 1) / kPickerCols;
                pickerScroll_ = std::clamp(pickerScroll_ - e.wheel.y, 0, std::max(0, rows - kPickerRows));
            } else if (shift) {
                camY_ -= e.wheel.y * T * 2;
            } else {
                camX_ -= (e.wheel.y - e.wheel.x) * T * 2;
            }
            break;
        case SDL_KEYDOWN:
        case SDL_KEYUP: {
            const bool down = e.type == SDL_KEYDOWN;
            const SDL_Keycode k = e.key.keysym.sym;
            if (k == SDLK_LEFT || k == SDLK_a) scrollX_ = down ? -1 : (scrollX_ < 0 ? 0 : scrollX_);
            else if (k == SDLK_RIGHT || (k == SDLK_d && !ctrl)) scrollX_ = down ? 1 : (scrollX_ > 0 ? 0 : scrollX_);
            else if (k == SDLK_UP || k == SDLK_w) scrollY_ = down ? -1 : (scrollY_ < 0 ? 0 : scrollY_);
            else if ((k == SDLK_DOWN || k == SDLK_s) && !ctrl) scrollY_ = down ? 1 : (scrollY_ > 0 ? 0 : scrollY_);
            if (!down || e.key.repeat) break;
            if (k >= SDLK_1 && k <= SDLK_9 && k - SDLK_1 < static_cast<int>(slots_.size())) slot_ = k - SDLK_1;
            else if (k == SDLK_t) mode_ = mode_ == Mode::Picker ? Mode::Edit : Mode::Picker;
            else if (k == SDLK_g) grid_ = !grid_;
            else if (k == SDLK_p) togglePlaytest();
            else if (ctrl && k == SDLK_z) undo();
            else if (ctrl && k == SDLK_y) redo();
            else if (ctrl && k == SDLK_s) save();
            else if (k == SDLK_ESCAPE) {
                if (mode_ == Mode::Picker) mode_ = Mode::Edit;
                else { endStroke(); menu_.setFocus(0); mode_ = Mode::Menu; }
            }
            break;
        }
        default: break;
    }
}

Editor::Action Editor::tick() {
    ++ticks_;
    if (toastTicks_ > 0) --toastTicks_;
    if (exit_) {  // "Exit editor" chosen in the menu
        exit_ = false;
        return Action::Exit;
    }
    if (mode_ == Mode::Playtest) {
        viewer_.tick();
        return Action::None;
    }
    if (mode_ == Mode::Edit) {
        camX_ += scrollX_ * kScrollSpeed;
        camY_ += scrollY_ * kScrollSpeed;
    }
    viewer_.setCamera(camX_, camY_);
    camX_ = viewer_.cameraX();
    camY_ = viewer_.cameraY();
    if (mode_ == Mode::Edit && (painting_ || erasing_)) paintAt(mouseX_, mouseY_, erasing_ ? 0 : currentTile());
    return Action::None;
}

void Editor::drawToolbar() {
    SDL_SetRenderDrawColor(r_, 0, 0, 0, 0xD0);  // UiColor::Panel
    SDL_Rect bar{0, H - kToolbarH, W, kToolbarH};
    SDL_RenderFillRect(r_, &bar);
    for (size_t i = 0; i < slots_.size(); ++i) {
        const int x = 4 + static_cast<int>(i) * 20, y = H - kToolbarH + 3;
        if (static_cast<int>(i) == slot_) {
            SDL_SetRenderDrawColor(r_, 0xFF, 0xD8, 0x00, 255);
            SDL_Rect sel{x - 1, y - 1, T + 2, T + 2};
            SDL_RenderDrawRect(r_, &sel);
        }
        if (!viewer_.drawTile(slots_[i], x, y)) {
            SDL_SetRenderDrawColor(r_, 80, 80, 80, 255);
            SDL_Rect box{x, y, T, T};
            SDL_RenderDrawRect(r_, &box);
        }
    }
    skin_.text(r_, "P play  T tiles", W - 4, H - kToolbarH + 7, UiColor::Text, BitmapFont::Align::Right);
}

void Editor::drawPicker() {
    drawWindow(r_, skin_, kPicker, "Tiles");
    const int count = viewer_.tileSheetCount();
    for (int row = 0; row < kPickerRows; ++row)
        for (int col = 0; col < kPickerCols; ++col) {
            const int id = (row + pickerScroll_) * kPickerCols + col;
            if (id >= count) break;
            viewer_.drawTile(static_cast<uint16_t>(id), kPickerX + col * kCell, kPickerY + row * kCell);
        }
    const int rows = (count + kPickerCols - 1) / kPickerCols;
    if (rows > kPickerRows)
        skin_.scrollbar(r_, {kPicker.x + kPicker.w - 12, kPickerY, 10, kPickerRows * kCell}, pickerScroll_, kPickerRows, rows);
    if (int id = pickerHit(mouseX_, mouseY_); id >= 0) {
        const int col = id % kPickerCols, row = id / kPickerCols - pickerScroll_;
        SDL_SetRenderDrawColor(r_, 0xFF, 0xD8, 0x00, 255);
        SDL_Rect sel{kPickerX + col * kCell - 1, kPickerY + row * kCell - 1, T + 2, T + 2};
        SDL_RenderDrawRect(r_, &sel);
        skin_.text(r_, "Tile " + std::to_string(id), kPicker.x + 8, kPicker.y + kPicker.h - 12);
    }
}

void Editor::render(double alpha) {
    viewer_.render(mode_ == Mode::Playtest ? alpha : 1.0);
    if (mode_ == Mode::Playtest) {
        skin_.text(r_, "P: back to editor", W - 4, H - 12, UiColor::Text, BitmapFont::Align::Right);
        return;
    }
    SDL_SetRenderDrawBlendMode(r_, SDL_BLENDMODE_BLEND);
    const int cx = static_cast<int>(camX_), cy = static_cast<int>(camY_);
    const Level& lv = viewer_.level();
    if (grid_) {
        SDL_SetRenderDrawColor(r_, 255, 255, 255, 40);
        for (int x = -(cx % T); x < W; x += T) SDL_RenderDrawLine(r_, x, 0, x, H);
        for (int y = -(cy % T); y < H; y += T) SDL_RenderDrawLine(r_, 0, y, W, y);
        // Page borders (16 tiles), like the original's page system.
        SDL_SetRenderDrawColor(r_, 255, 255, 255, 110);
        for (int x = -(cx % (T * Level::kPageTiles)); x < W; x += T * Level::kPageTiles) SDL_RenderDrawLine(r_, x, 0, x, H);
    }
    if (mode_ == Mode::Edit && mouseX_ >= 0 && !overToolbar(mouseY_)) {
        const int tx = (mouseX_ + cx) / T, ty = (mouseY_ + cy) / T;
        if (tx < lv.widthTiles && ty < lv.heightTiles) {
            const int x = tx * T - cx, y = ty * T - cy;
            viewer_.drawTile(currentTile(), x, y);
            SDL_SetRenderDrawColor(r_, 255, 255, 255, 200);
            SDL_Rect box{x, y, T, T};
            SDL_RenderDrawRect(r_, &box);
        }
    }
    drawToolbar();
    if (mode_ == Mode::Picker) drawPicker();
    if (mode_ == Mode::Menu) {
        skin_.dim(r_, W, H);
        const UiRect b = menu_.bounds();
        drawWindow(r_, skin_, {b.x - 16, b.y - 24, b.w + 32, b.h + 36}, "Editor");
        menu_.draw(r_, skin_);
    }
    if (toastTicks_ > 0) skin_.text(r_, toast_, W / 2, 4, UiColor::Text, BitmapFont::Align::Center);
}

}  // namespace mvr
