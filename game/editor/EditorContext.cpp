// Editor right-click menu: right-click (pad: B tap) on a placed object, block contents or tile shows its settings
// (the same rows as the property panel, Editor::objectFields) and actions: Delete, Copy, Select, Pick, Fill here,
// Costume / Clear contents for a block's item. Right-drag still erases, and so does the Eraser tool.
// Original: MapEditor opens a context menu on right-click; "Fill here with selected Tile" is one of its commands
// (docs/editor.md [C]). Everything else here (the rows, settings in the menu, the drag rule) is ours.
#include <SDL.h>
#include <algorithm>
#include "engine/platform/GamePad.h"
#include "engine/platform/Screen.h"
#include "game/editor/Editor.h"
#include "game/editor/EditorLook.h"
#include "game/player/Costume.h"
#include "engine/ui/Kit.h"

namespace mvr {

using nlohmann::json;

namespace {
constexpr int T = 16;
constexpr int kRow = 11;  // field / action rows (handlePanelEvent's row height)
constexpr int kW = 176, kHead = 16;
int uiW() { return screenLayout().uiW; }
int uiH() { return screenLayout().uiH; }
void fill(SDL_Renderer* r, UiRect rc, uint32_t rgb, uint8_t a = 0xFF) { edlook::fill(r, rc, rgb, a); }
void frame(SDL_Renderer* r, UiRect rc, uint32_t rgb) { edlook::frame(r, rc, rgb); }
const EditorLook& L() { return edlook::cur(); }
constexpr size_t kMaxFields = 14;
}  // namespace

bool Editor::openContext(int sx, int sy) {
    int wx, wy;
    if (!worldAt(sx, sy, wx, wy)) return false;
    Context c;
    c.tx = wx / T;
    c.ty = wy / T;
    c.wx = wx;
    c.wy = wy;
    if (ObjRef ref = objectAt(wx, wy); ref.valid()) { c.kind = 0; c.ref = ref; }
    else if (!hideItems_ && viewer_.itemAt(c.tx, c.ty)) c.kind = 1;
    else if (!hideTiles_ && viewer_.level().tileAt(c.tx, c.ty) != 0) c.kind = 2;
    else return false;
    c.open = true;
    c.x = sx + 2;
    c.y = sy + 2;
    ctx_ = c;
    const UiRect rc = contextRect();  // keep it on screen
    ctx_.x = std::clamp(rc.x, 0, std::max(0, uiW() - rc.w));
    ctx_.y = std::clamp(rc.y, 0, std::max(0, uiH() - rc.h));
    if (c.kind == 0) { selected_ = c.ref; extraSel_.clear(); region_ = {}; }  // shows which one
    return true;
}

std::vector<Editor::Field> Editor::contextFields() const {
    if (ctx_.kind != 0 || modern()) return {};  // the D7 layout: settings live in Properties (the menu's first row)
    const json* o = const_cast<Editor*>(this)->objectJson(ctx_.ref);
    if (!o) return {};
    auto f = objectFields(*o);
    if (f.size() > kMaxFields) f.resize(kMaxFields);  // the rest stay in Props
    return f;
}

std::vector<std::pair<std::string, std::string>> Editor::contextActions() const {
    std::vector<std::pair<std::string, std::string>> a;
    if (modern()) {  // the D7 menu (Anthony: right-click must reach an object's settings)
        if (ctx_.kind == 0) {
            if (const json* o = const_cast<Editor*>(this)->objectJson(ctx_.ref); o && o->value("Type", 0) == 3068)
                a.push_back({"edittpl", "Edit custom enemy"});
            a.push_back({"props", "Properties"});
            a.push_back({"delete", "Delete  [Del]"});
            a.push_back({"duplicate", "Duplicate  [Ctrl+D]"});
            a.push_back({"front", "Bring to front"});
            a.push_back({"back", "Send to back"});
            a.push_back({"copy", "Copy  [Ctrl+C]"});
            const json* o = const_cast<Editor*>(this)->objectJson(ctx_.ref);
            if (o && o->value("Type", 0) == 3068) a.push_back({"savetpl", "Save as template"}), a.push_back({"libsave", "Save to My library"});
            a.push_back({"pick", "Use this one (pick)"});
        } else if (ctx_.kind == 1) {
            if (costume::isCostumeItem(viewer_.itemAt(ctx_.tx, ctx_.ty))) a.push_back({"costume", "Costume...  [C]"});
            a.push_back({"props", "Properties"});
            a.push_back({"clear", "Clear contents"});
            a.push_back({"delete", viewer_.level().tileAt(ctx_.tx, ctx_.ty) ? "Delete block" : "Delete  [Del]"});
            a.push_back({"copy", "Copy  [Ctrl+C]"});
            a.push_back({"pick", "Use this one (pick)"});
        } else {
            a.push_back({"delete", "Delete  [Del]"});
            a.push_back({"copy", "Copy  [Ctrl+C]"});
            a.push_back({"pick", "Use this one (pick)"});
            a.push_back({"fill", "Fill here with selected tile"});
        }
        return a;
    }
    if (ctx_.kind == 1) {
        if (costume::isCostumeItem(viewer_.itemAt(ctx_.tx, ctx_.ty))) a.push_back({"costume", "Costume...  [C]"});
        a.push_back({"clear", "Clear contents"});
    }
    if (ctx_.kind == 0) {
        const json* o = const_cast<Editor*>(this)->objectJson(ctx_.ref);
        if (o && o->value("Type", 0) == 3068) a.push_back({"edittpl", "Edit custom enemy"});
    }
    a.push_back({"delete", ctx_.kind == 1 ? "Delete block" : "Delete  [Del]"});
    a.push_back({"copy", "Copy  [Ctrl+C]"});
    if (ctx_.kind == 0) a.push_back({"select", "Select (settings in Props)"});
    if (ctx_.kind == 0) {  // the original's "Save this CustomEnemy as template"
        const json* o = const_cast<Editor*>(this)->objectJson(ctx_.ref);
        if (o && o->value("Type", 0) == 3068) a.push_back({"savetpl", "Save as template"}), a.push_back({"libsave", "Save to My library"});
    }
    a.push_back({"pick", "Use this one (pick)"});
    if (ctx_.kind == 2) a.push_back({"fill", "Fill here with selected tile"});  // original command
    return a;
}

UiRect Editor::contextRect() const {
    const int rows = static_cast<int>(contextFields().size() + contextActions().size());
    return {ctx_.x, ctx_.y, modern() ? 108 : kW, kHead + rows * kRow + 6};  // the D7 menu: a normal menu width
}

void Editor::contextAction(const std::string& id) {
    const Context c = ctx_;
    ctx_.open = false;
    if (id == "delete") {
        pushUndo();
        if (c.kind == 0) {
            if (json* o = objectJson(c.ref); o) {
                viewer_.levelData()[c.ref.group].erase(static_cast<size_t>(c.ref.index));
                viewer_.objectsChanged();
            }
            clearSelection();
        } else {
            eraseCell(c.tx, c.ty, c.kind == 1, true);  // the item and its block / the tile, never a body around them
        }
        markDirty();
    } else if (id == "clear") {
        pushUndo();
        viewer_.setItemAt(c.tx, c.ty, 0);
        markDirty();
    } else if (id == "copy") {
        clearSelection();
        region_ = {};
        if (c.kind == 0) selected_ = c.ref;
        else region_ = {c.tx, c.ty, c.tx, c.ty};
        copySelection(false);
        toast(Prompt::pick("Copied (Ctrl+V pastes)", "Copied (Paste is in the menu)"));
    } else if (id == "select") {
        clearSelection();
        selected_ = c.ref;
        tool_ = Tool::Select;
        if (modern() && dock_->shown(dock::Panel::Properties)) { dock_->activate(dock::Panel::Properties); dockDirty_ = true; }
    } else if (id == "pick") {
        pick(c.wx, c.wy);
    } else if (id == "fill") {
        fillAt(c.tx, c.ty);
    } else if (id == "edittpl") {
        if (const json* o = objectJson(c.ref)) editPlacedEnemy(*o);
    } else if (id == "savetpl") {
        if (json* o = objectJson(c.ref)) {
            pushUndo();
            const int i = enemytpl::saveObjectAsTemplate(viewer_.levelData(), *o);
            viewer_.objectsChanged();
            markDirty();
            toast("Saved as template " + viewer_.levelData()["CustomEnemyTemplate"][static_cast<size_t>(i)].value("ID", std::string()));
        }
    } else if (id == "libsave") {
        if (json* o = objectJson(c.ref)) {
            std::string tpl = o->value("TemplateID", std::string());
            if (tpl.empty()) {  // one set up on the object itself: it becomes a template first
                pushUndo();
                const int i = enemytpl::saveObjectAsTemplate(viewer_.levelData(), *o);
                tpl = viewer_.levelData()["CustomEnemyTemplate"][static_cast<size_t>(i)].value("ID", std::string());
                viewer_.objectsChanged();
                markDirty();
            }
            toast(saveToLibrary(tpl) ? "Saved " + tpl + " to My library" : "Could not save to My library");
        }
    } else if (id == "props") {
        clearSelection();
        region_ = {};
        selItemCell_ = -1;
        if (c.kind == 0) selected_ = c.ref;
        else selItemCell_ = c.ty * std::max(1, viewer_.level().widthTiles) + c.tx;
        showProperties();
    } else if (id == "duplicate") {
        clearSelection();
        region_ = {};
        selected_ = c.ref;
        duplicateSelection();
    } else if (id == "front" || id == "back") {  // drawing / hit order: later in the list is on top
        json& list = viewer_.levelData()[c.ref.group];
        if (list.is_array() && c.ref.index >= 0 && c.ref.index < static_cast<int>(list.size())) {
            undoWhat_ = id == "front" ? "Bring to front" : "Send to back";
            pushUndo();
            json o = list[static_cast<size_t>(c.ref.index)];
            list.erase(static_cast<size_t>(c.ref.index));
            if (id == "front") list.push_back(o);
            else list.insert(list.begin(), o);
            viewer_.objectsChanged();
            markDirty();
            clearSelection();
            selected_ = {c.ref.group, id == "front" ? static_cast<int>(list.size()) - 1 : 0};
        }
    } else if (id == "costume") {
        openCostumePicker(c.ty * std::max(1, viewer_.level().widthTiles) + c.tx);
    }
}

bool Editor::handleContextEvent(const SDL_Event& e) {
    json* o = ctx_.kind == 0 ? objectJson(ctx_.ref) : nullptr;
    if (ctx_.kind == 0 && !o) { ctx_.open = false; return false; }  // gone (undo)
    const auto fields = contextFields();
    const auto actions = contextActions();
    const int nf = static_cast<int>(fields.size()), n = nf + static_cast<int>(actions.size());
    const UiRect rc = contextRect();
    const int top = rc.y + kHead;
    const UiRect panel{rc.x, top - 16, rc.w, 16 + nf * kRow};  // handlePanelEvent: rows start 16 below
    auto changed = [this](const std::string&) { viewer_.objectsChanged(); markDirty(); };
    auto rowAt = [&](int y) { return y < top ? -1 : (y - top - (nf > 0 && y - top >= nf * kRow ? 3 : 0)) / kRow; };
    switch (e.type) {
        case SDL_MOUSEMOTION:
            mouseX_ = e.motion.x;
            mouseY_ = e.motion.y;
            if (rc.contains(mouseX_, mouseY_)) {
                if (int row = rowAt(mouseY_); row >= 0 && row < n) ctx_.focus = row;
            }
            return true;
        case SDL_MOUSEBUTTONUP: return true;
        case SDL_MOUSEWHEEL: return rc.contains(mouseX_, mouseY_);
        case SDL_MOUSEBUTTONDOWN: {
            const int x = e.button.x, y = e.button.y;
            if (!rc.contains(x, y)) { ctx_.open = false; return true; }  // a click outside only closes it
            const int row = rowAt(y);
            if (row < 0 || row >= n) return true;
            ctx_.focus = row;
            if (row < nf) {
                int f = row;
                handlePanelEvent(e, fields, *o, f, panel, changed);
            } else if (e.button.button == SDL_BUTTON_LEFT) {
                contextAction(actions[static_cast<size_t>(row - nf)].first);
            }
            return true;
        }
        case SDL_KEYDOWN: {
            const SDL_Keycode k = e.key.keysym.sym;
            if (k == SDLK_ESCAPE) { ctx_.open = false; return true; }
            if (k == SDLK_UP || k == SDLK_DOWN) {
                ctx_.focus = n ? (ctx_.focus + (k == SDLK_UP ? n - 1 : 1)) % n : 0;
                return true;
            }
            const bool enter = k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_z || k == SDLK_SPACE;
            if (k == SDLK_LEFT || k == SDLK_RIGHT || enter) {
                if (ctx_.focus < nf) {
                    int f = ctx_.focus;
                    SDL_Event ev = e;
                    if (enter) ev.key.keysym.sym = SDLK_RETURN;
                    handlePanelEvent(ev, fields, *o, f, panel, changed);
                } else if (enter && ctx_.focus < n) {
                    contextAction(actions[static_cast<size_t>(ctx_.focus - nf)].first);
                }
                return true;
            }
            ctx_.open = false;  // any other key closes it and does its usual job
            return false;
        }
        default: return false;
    }
}

void Editor::drawContext() {
    const json* o = ctx_.kind == 0 ? objectJson(ctx_.ref) : nullptr;
    if (ctx_.kind == 0 && !o) { ctx_.open = false; return; }
    const auto fields = contextFields();
    const auto actions = contextActions();
    const UiRect rc = contextRect();
    fill(r_, {rc.x + 2, rc.y + 2, rc.w, rc.h}, edlook::kShadow, 0x50);  // shadow (black in every theme)
    fill(r_, rc, L().panel);
    frame(r_, rc, L().border);
    std::string title;
    if (ctx_.kind == 0) {
        const PaletteEntry* p = editorEntryOf(*o);
        title = p ? p->name : std::to_string(o->value("Type", 0));
    } else {
        const int type = ctx_.kind == 1 ? viewer_.itemAt(ctx_.tx, ctx_.ty) : viewer_.level().tileAt(ctx_.tx, ctx_.ty);
        const PaletteEntry* p = editorEntry(type);
        title = (ctx_.kind == 1 ? "Block: " : "Tile: ") + (p ? std::string(p->name) : std::to_string(type));
    }
    skin_.text(r_, title, rc.x + 5, rc.y + 4, edlook::focus(), BitmapFont::Align::Left, false);
    fill(r_, {rc.x + 1, rc.y + kHead - 2, rc.w - 2, 1}, L().border);
    const auto& f = skin_.font();
    int y = rc.y + kHead;
    for (size_t i = 0; i < fields.size(); ++i, y += kRow) {
        const UiRect row{rc.x + 2, y - 1, rc.w - 4, kRow};
        if (static_cast<int>(i) == ctx_.focus) fill(r_, row, L().hover);
        std::string v = fieldValue(fields[i], *o);
        const bool arrows = (fields[i].kind != Field::Text && fields[i].kind != Field::Music) || !fields[i].options.empty();
        const int room = rc.w - 16 - f.textWidth(fields[i].label) - (arrows ? f.textWidth("<>") : 0);
        if (f.textWidth(v) > room) {
            while (!v.empty() && f.textWidth(v + "~") > room) v.pop_back();
            v += "~";
        }
        if (arrows) v = "<" + v + ">";
        skin_.text(r_, fields[i].label, rc.x + 5, y, edlook::textDim(), BitmapFont::Align::Left, false);
        skin_.text(r_, v, rc.x + rc.w - 5, y, edlook::text(), BitmapFont::Align::Right, false);
    }
    if (!fields.empty()) { fill(r_, {rc.x + 1, y + 1, rc.w - 2, 1}, L().border); y += 3; }
    for (size_t i = 0; i < actions.size(); ++i, y += kRow) {
        const UiRect row{rc.x + 2, y - 1, rc.w - 4, kRow};
        if (static_cast<int>(fields.size() + i) == ctx_.focus) fill(r_, row, L().accent);
        const bool on = static_cast<int>(fields.size() + i) == ctx_.focus;
        skin_.text(r_, actions[i].second, rc.x + 5, y, on ? edlook::accentText() : edlook::text(), BitmapFont::Align::Left, false);
    }
}

// The D7 look: a kit menu with the same rows (and the same geometry: contextRect, findButton "ctx:<id>").
void Editor::drawContextKit() {
    const json* o = ctx_.kind == 0 ? objectJson(ctx_.ref) : nullptr;
    if (ctx_.kind == 0 && !o) { ctx_.open = false; return; }
    const auto actions = contextActions();
    const UiRect rc = contextRect();
    kit::beginScaled(r_, static_cast<float>(screenLayout().uiScale));
    const kit::Look& K = kit::look();
    const kit::FRect fr{static_cast<float>(rc.x), static_cast<float>(rc.y), static_cast<float>(rc.w), static_cast<float>(rc.h)};
    kit::shadow(r_, fr, kit::rCard, 3);
    kit::roundFill(r_, fr, kit::rCard, K.window);
    kit::roundFrame(r_, fr, kit::rCard, 0.5f, K.rim);
    std::string title;
    int icon = 0;
    if (ctx_.kind == 0) {
        icon = o->value("Type", 0);
        const PaletteEntry* p = editorEntry(icon);
        title = p ? p->name : std::to_string(icon);
    } else {
        icon = ctx_.kind == 1 ? viewer_.itemAt(ctx_.tx, ctx_.ty) : viewer_.level().tileAt(ctx_.tx, ctx_.ty);
        const PaletteEntry* p = editorEntry(icon);
        title = (ctx_.kind == 1 ? "Item: " : "Tile: ") + (p ? std::string(p->name) : std::to_string(icon));
    }
    if (const PaletteEntry* p = editorEntry(icon)) drawEntryIconAt(*p, rc.x + 4.0f, rc.y + 3.0f, 10);
    kit::textMid(r_, kit::fit(title, 5.5f, rc.w - 20.0f), rc.x + 17.0f, rc.y + 2.0f, 11, 5.5f, K.textBright, kit::Align::Left, kit::Weight::Bold);
    kit::fill(r_, {fr.x + 2, rc.y + kHead - 2.0f, fr.w - 4, 0.5f}, K.border);
    int y = rc.y + kHead;
    for (size_t i = 0; i < actions.size(); ++i, y += kRow) {
        const UiRect row{rc.x + 2, y - 1, rc.w - 4, kRow};
        const bool on = static_cast<int>(i) == ctx_.focus;
        const kit::FRect rr{static_cast<float>(row.x), static_cast<float>(row.y), static_cast<float>(row.w), static_cast<float>(row.h)};
        if (on) kit::roundFill(r_, rr, kit::rSmall, actions[i].first == "delete" ? kit::mix(K.window, K.danger, 0.5f) : K.hover);
        const std::string& id = actions[i].first;
        const kit::Icon ic = id == "props" ? kit::Icon::Gear : id == "delete" ? kit::Icon::Trash : id == "duplicate" ? kit::Icon::Plus
                           : id == "costume" ? kit::Icon::Char : id == "pick" ? kit::Icon::Pencil : kit::Icon::None;
        if (ic != kit::Icon::None) kit::icon(r_, ic, rr.x + 6, rr.y + rr.h / 2, 6.5f, id == "delete" ? K.danger : K.icon, on);
        std::string label = actions[i].second, key;
        if (const size_t k = label.find("  ["); k != std::string::npos) { key = label.substr(k + 3, label.size() - k - 4); label = label.substr(0, k); }
        kit::textMid(r_, label, rr.x + 13, rr.y, rr.h, 5.5f, K.text);
        if (!key.empty() && !PadPrompts::active) kit::textMid(r_, key, rr.r() - 4, rr.y, rr.h, 4.8f, K.textDim, kit::Align::Right);
    }
    kit::end(r_);
}

std::string Editor::hoverText() {
    std::vector<std::string> lines;
    int icon = 0;
    if (!hoverContent(lines, icon)) return "";
    std::string s;
    for (const auto& l : lines) s += (s.empty() ? std::string() : std::string(1, '\n')) + l;
    return s;
}

bool Editor::hoverContent(std::vector<std::string>& lines, int& iconType) {
    constexpr uint64_t kRest = 24;  // 0.4 s at 60 Hz (ours)
    if (ticks_ - hoverSince_ < kRest || leftDown_ || rightDown_ || menuOpen_ >= 0 || searching_ || ctx_.open) return false;
    int wx, wy;
    if (!worldAt(mouseX_, mouseY_, wx, wy)) return false;
    const int tx = wx / T, ty = wy / T;
    if (ObjRef ref = objectAt(wx, wy); ref.valid()) {
        const json* o = objectJson(ref);
        if (!o) return false;
        iconType = o->value("Type", 0);
        const PaletteEntry* p = editorEntry(iconType);
        lines.push_back(p ? p->name : std::to_string(iconType));
        int shown = 0;
        for (const Field& f : objectFields(*o)) {  // a few settings, the ones that differ from nothing / off
            if (shown == 3) break;
            const std::string v = fieldValue(f, *o);
            if (v.empty() || v == "Off" || v == "None" || v == "0") continue;
            lines.push_back(f.label + ": " + v);
            ++shown;
        }
    } else if (const int item = hideItems_ ? 0 : viewer_.itemAt(tx, ty)) {
        const PaletteEntry* blk = editorEntry(viewer_.level().tileAt(tx, ty));
        const PaletteEntry* p = editorEntry(item);
        iconType = item;
        lines.push_back(std::string("Block: ") + (blk ? blk->name : "?"));
        lines.push_back(std::string("Contains: ") + (p ? p->name : std::to_string(item)));
    } else {
        return false;  // plain tiles: no bubble (moving over ground would flash one everywhere)
    }
    lines.push_back(PadPrompts::active ? std::string(padButtonLabel(PadButton::B, PadPrompts::style)) + ": edit"
                                       : std::string("Right-click to edit"));
    return true;
}

void Editor::drawHoverBubble() {
    std::vector<std::string> lines;
    int iconType = 0;
    if (!hoverContent(lines, iconType)) return;
    const auto& f = skin_.font();
    int w = 0;
    for (const auto& l : lines) w = std::max(w, f.textWidth(l));
    const int iconW = 20;
    w += iconW + 8;
    const int h = std::max(20, static_cast<int>(lines.size()) * 10 + 6);
    int x = mouseX_ + 12, y = mouseY_ + 12;
    if (x + w > canvasRight()) x = mouseX_ - w - 6;
    if (y + h > canvasBottom()) y = mouseY_ - h - 6;
    x = std::max(canvasLeft(), x);
    y = std::max(canvasTop(), y);
    fill(r_, {x + 2, y + 2, w, h}, edlook::kShadow, 0x50);
    fill(r_, {x, y, w, h}, L().panel, 0xF0);
    frame(r_, {x, y, w, h}, L().border);
    if (const PaletteEntry* p = editorEntry(iconType)) drawEntryIcon(*p, x + 3, y + 3);
    for (size_t i = 0; i < lines.size(); ++i) {
        const bool last = i + 1 == lines.size();
        skin_.text(r_, lines[i], x + iconW + 4, y + 4 + static_cast<int>(i) * 10,
                   i == 0 ? edlook::focus() : last ? edlook::textDim() : edlook::text(), BitmapFont::Align::Left, false);
    }
}

}  // namespace mvr
