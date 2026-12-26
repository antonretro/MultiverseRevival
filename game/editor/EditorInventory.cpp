// The editor's inventory (1.0 list D7b, ours): a Minecraft-style window of every object, docs/ui_design_system.md
// section 14.3c and site/mockups/editor.html?inv=goom. E (or Y on a pad, or the hotbar's Inventory button) opens it
// over the canvas; categories down the left, a big icon grid with group headers, search as you type across every
// category, favourites (star / middle-click / F), and the hotbar mirrored along the bottom to drag onto.
// Objects the open style has no art for are hidden (Mario Maker rule) and counted in a dim line.
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include "engine/audio/Audio.h"
#include "engine/platform/GamePad.h"
#include "engine/platform/Screen.h"
#include "game/editor/Editor.h"

namespace mvr {

namespace {
constexpr int kTitleH = 20;
constexpr int kCell = 32;   // 64 px cells
constexpr int kGap = 3;
constexpr int kCatW = 92;
constexpr int kCatRow = 14;
constexpr int kHead = 24;   // window header (title + search)
constexpr int kBar = 40;    // the mirrored hotbar strip
constexpr int kMini = 24;   // its slots
constexpr float kTxt = 6.0f, kSmall = 5.0f, kTiny = 4.5f;
int uiW() { return screenLayout().uiW; }
int uiH() { return screenLayout().uiH; }
kit::FRect F(UiRect r) { return {static_cast<float>(r.x), static_cast<float>(r.y), static_cast<float>(r.w), static_cast<float>(r.h)}; }
const kit::Look& K() { return kit::look(); }
std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
void sfx(UiSfx s) {
    if (const char* n = kit::soundName(s); n && *n) playSE(n);
}
const uint32_t kInvAnim = 0x1A2B3C4D;
}  // namespace

UiRect Editor::invRect() const {
    const int w = std::min(480, uiW() - 16), h = std::min(280, uiH() - kTitleH - 12);
    return {(uiW() - w) / 2, kTitleH + std::max(4, (uiH() - kTitleH - h) / 2), w, h};
}

std::vector<Editor::InvCat> Editor::invCategories() const {
    std::vector<InvCat> out;
    auto listOf = [&](const std::vector<int>& types, const char* group) {
        std::vector<InvItem> v;
        for (int t : types)
            if (t && editorEntry(t)) v.push_back({t, group});
        return v;
    };
    out.push_back({"Favourites", favs_.empty() ? 0 : favs_.front(), listOf(favs_, "")});
    std::vector<int> rec = recent_;
    std::reverse(rec.begin(), rec.end());
    out.push_back({"Recent", rec.empty() ? 0 : rec.front(), listOf(rec, "")});
    const StyleRules& rules = viewer_.styleRules();
    for (const PaletteTab& tab : paletteTabs()) {
        InvCat c;
        c.name = tabLabel(tab.name);
        for (const PalettePanel& p : tab.panels)
            for (const PaletteButton& b : p.buttons)
                for (const PaletteEntry& v : b.variants) {
                    if (v.type >= 60000) continue;
                    const bool dup = std::any_of(c.items.begin(), c.items.end(), [&](const InvItem& i) { return i.type == v.type; });
                    if (dup) continue;
                    c.items.push_back({v.type, rules.allows(v.type) ? p.name : std::string()});  // group "" = hidden here
                }
        c.icon = 0;
        for (const InvItem& i : c.items)
            if (!i.group.empty()) { c.icon = i.type; break; }
        out.push_back(std::move(c));
    }
    return out;
}

std::vector<Editor::InvItem> Editor::invShown(int& hidden) const {
    hidden = 0;
    const auto cats = invCategories();
    std::vector<InvItem> out;
    if (!invQuery_.empty()) {  // every category (palette tabs only: Favourites / Recent are copies)
        const std::string q = lower(invQuery_);
        for (size_t c = 2; c < cats.size(); ++c)
            for (const InvItem& i : cats[c].items) {
                const PaletteEntry* e = editorEntry(i.type);
                if (!e || lower(e->name).find(q) == std::string::npos) continue;
                if (i.group.empty()) { ++hidden; continue; }
                if (std::none_of(out.begin(), out.end(), [&](const InvItem& o) { return o.type == i.type; }))
                    out.push_back({i.type, cats[c].name});
            }
        return out;
    }
    const size_t c = static_cast<size_t>(std::clamp(invCat_, 0, static_cast<int>(cats.size()) - 1));
    for (const InvItem& i : cats[c].items) {
        if (c >= 2 && i.group.empty()) { ++hidden; continue; }
        out.push_back(i);
    }
    return out;
}

std::vector<Editor::DockHit> Editor::invHits() const {
    std::vector<DockHit> out;
    auto add = [&](UiRect rc, std::string cmd, int type = 0) {
        DockHit h;
        h.rc = rc;
        h.cmd = std::move(cmd);
        if (type)
            if (const PaletteEntry* e = editorEntry(type)) h.entry = *e;
        out.push_back(h);
    };
    const UiRect w = invRect();
    add({w.x + 64, w.y + 5, std::max(40, w.w - 64 - 8), 14}, "invsearch");
    const auto cats = invCategories();
    for (size_t i = 0; i < cats.size(); ++i) {
        const int y = w.y + kHead + 4 + static_cast<int>(i) * kCatRow;
        if (y + kCatRow > w.y + w.h - kBar) break;
        add({w.x + 4, y, kCatW - 6, kCatRow - 1}, "invcat:" + std::to_string(i));
    }
    // grid
    const UiRect g{w.x + kCatW + 4, w.y + kHead + 4, w.w - kCatW - 10, w.h - kHead - kBar - 8};
    const int cols = std::max(1, (g.w + kGap) / (kCell + kGap));
    int hidden = 0;
    const auto items = invShown(hidden);
    int y = g.y + 11 - invScroll_, col = 0;
    std::string group = "\x01";
    for (const InvItem& it : items) {
        if (it.group != group && !it.group.empty()) {  // a group header starts a new row
            if (col) { y += kCell + kGap; col = 0; }
            group = it.group;
            if (y >= g.y && y + 9 <= g.y + g.h) add({g.x, y, g.w, 9}, "invhead:" + group);
            y += 11;
        }
        const UiRect rc{g.x + col * (kCell + kGap), y, kCell, kCell};
        if (rc.y >= g.y && rc.y + rc.h <= g.y + g.h) add(rc, "inv", it.type);
        if (++col >= cols) { col = 0; y += kCell + kGap; }
    }
    // mirrored hotbar
    const int n = hotbar_.shown();
    const int bw = n * (kMini + 3);
    const int bx = w.x + std::max(60, (w.w - bw) / 2);
    for (int i = 0; i < n; ++i) add({bx + i * (kMini + 3), w.y + w.h - kBar + 6, kMini, kMini}, "invslot:" + std::to_string(i));
    return out;
}

void Editor::drawInventory() {
    const float open = std::clamp(anim::ease(kInvAnim, 1, anim::kGentle), 0.0f, 1.0f);
    kit::scrim(r_, 0.45f * open);
    UiRect w = invRect();
    const float rise = (1 - open) * 12;
    w.y += static_cast<int>(rise);
    kit::Opacity op(open);
    kit::window(r_, F(w), 1);
    // header: chest + title, search
    {
        const float cx = w.x + 10.0f, cy = w.y + 12.0f;
        kit::roundFill(r_, {cx - 6, cy - 6, 12, 12}, 2, K().accent);
        kit::roundFrame(r_, {cx - 4, cy - 3.5f, 8, 3}, 0.5f, 0.6f, K().accentText);
        kit::roundFrame(r_, {cx - 4, cy - 0.5f, 8, 4}, 0.5f, 0.6f, K().accentText);
        kit::textMid(r_, "Inventory", w.x + 19.0f, w.y + 5.0f, 14, kTxt + 0.5f, K().text, kit::Align::Left, kit::Weight::Heavy);
    }
    const auto hits = invHits();
    const auto cats = invCategories();
    int hidden = 0;
    const auto shown = invShown(hidden);
    int cell = 0;
    for (const DockHit& h : hits) {
        const bool hover = h.rc.contains(mouseX_, mouseY_);
        const std::string& c = h.cmd;
        if (c == "invsearch") {
            kit::roundFill(r_, F(h.rc), h.rc.h / 2.0f, K().bg);
            kit::roundFrame(r_, F(h.rc), h.rc.h / 2.0f, 1, K().accent);
            kit::icon(r_, kit::Icon::Search, h.rc.x + 8.0f, h.rc.y + h.rc.h / 2.0f, 6, K().textDim);
            const std::string q = invQuery_.empty() ? std::string("Type to search every object") : invQuery_;
            kit::textMid(r_, q + ((ticks_ / 30) % 2 ? "|" : " "), h.rc.x + 15.0f, h.rc.y, h.rc.h, kTxt, invQuery_.empty() ? K().textDim : K().text);
            if (h.rc.w > 200) kit::textMid(r_, "E / Y close  -  drag onto the hotbar", h.rc.x + h.rc.w - 6.0f, h.rc.y, h.rc.h, kTiny, K().textDim, kit::Align::Right);
        } else if (c.rfind("invcat:", 0) == 0) {
            const size_t i = std::stoul(c.substr(7));
            const bool on = invQuery_.empty() && static_cast<int>(i) == invCat_;
            if (on) kit::roundFill(r_, F(h.rc), kit::rSmall, kit::mix(K().bg, K().accent, 0.18f));
            else if (hover) kit::roundFill(r_, F(h.rc), kit::rSmall, K().hover);
            if (on) kit::fill(r_, {static_cast<float>(h.rc.x), h.rc.y + 2.0f, 1.5f, h.rc.h - 4.0f}, K().accent);
            if (cats[i].icon)
                if (const PaletteEntry* e = editorEntry(cats[i].icon)) drawEntryIconAt(*e, h.rc.x + 3.0f, h.rc.y + 1.5f, 10);
            if (i == 0) kit::icon(r_, kit::Icon::Star, h.rc.x + 8.0f, h.rc.y + h.rc.h / 2.0f, 7, K().warn);
            kit::textMid(r_, cats[i].name, h.rc.x + 16.0f, h.rc.y, h.rc.h, kSmall, on ? K().text : K().textDim, kit::Align::Left, on ? kit::Weight::Bold : kit::Weight::Regular);
            int count = 0;
            for (const InvItem& it : cats[i].items) count += i < 2 || !it.group.empty();
            kit::textMid(r_, std::to_string(count), h.rc.x + h.rc.w - 3.0f, h.rc.y, h.rc.h, kTiny, K().textDim, kit::Align::Right);
            if (i >= 2 && std::any_of(cats[i].items.begin(), cats[i].items.end(), [&](const InvItem& it) { return !it.group.empty() && news_.isNew(NewThings::object(it.type)); }))
                kit::dot(r_, h.rc.x + 13.0f, h.rc.y + 3.0f, 1.5f);  // something new in here
        } else if (c.rfind("invhead:", 0) == 0) {
            std::string t = c.substr(8);
            for (char& ch : t) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
            kit::textSpaced(r_, t, static_cast<float>(h.rc.x), static_cast<float>(h.rc.y), kTiny, K().textDim, 0.1f);
        } else if (c == "inv") {
            const int type = h.entry.type;
            const bool focus = cell == invFocus_ && PadPrompts::active;
            const float pop = anim::ease(anim::id("invcell", static_cast<uint32_t>(type)), hover || focus ? 1.06f : 1.0f, anim::kSnappy);
            const kit::FRect r = F(h.rc).scaled(pop);
            const bool cur = type == current_.type;
            kit::roundFill(r_, r, kit::rCard, cur ? kit::mix(K().bg, K().accent, 0.15f) : hover ? K().hover : K().bg);
            kit::roundFrame(r_, r, kit::rCard, cur || focus ? 1.0f : 0.5f, cur || focus ? K().accent : K().border);
            drawEntryIconAt(h.entry, r.x + 6, r.y + 3, 20);
            // name under the icon, the matching letters of a search bold
            const std::string name = kit::fit(h.entry.name, kTiny, r.w - 2);
            kit::text(r_, name, r.x + r.w / 2, r.y + r.h - 7, kTiny, K().text, kit::Align::Center, invQuery_.empty() ? kit::Weight::Regular : kit::Weight::Bold);
            const bool fav = std::find(favs_.begin(), favs_.end(), type) != favs_.end();
            if (fav || hover) kit::icon(r_, kit::Icon::Star, r.x + r.w - 4, r.y + 4, 5, fav ? K().warn : K().iconOff);
            newTag(NewThings::object(type), r, hover || focus);
            if (hover) hoverName_ = std::string(h.entry.name) + statusNote(type) + "  -  click: brush, drag: hotbar, F / middle: favourite";
            if (hover && customBlockEmpty(type)) hoverName_ = "Empty: click to make a custom block";  // row 153
            ++cell;
        } else if (c.rfind("invslot:", 0) == 0) {
            const int i = std::stoi(c.substr(8));
            const Hotbar::Slot& s = hotbar_.slot(i);
            const bool on = i == hotbar_.current();
            const bool target = dragType_ && hover;
            kit::roundFill(r_, F(h.rc), kit::rCard, target ? kit::mix(K().bg, K().accent, 0.35f) : K().bg);
            kit::roundFrame(r_, F(h.rc), kit::rCard, on || target ? 1.0f : 0.5f, on || target ? K().accent : K().border);
            if (s.type)
                if (const PaletteEntry* e = editorEntry(s.type)) drawEntryIconAt(*e, h.rc.x + 4.0f, h.rc.y + 4.0f, 16);
            kit::text(r_, std::to_string((i + 1) % 10), h.rc.x + 1.5f, h.rc.y + 0.5f, kTiny - 0.5f, K().textDim);
        }
    }
    // the hotbar strip label, empty / hidden lines
    kit::fill(r_, {w.x + 1.0f, static_cast<float>(w.y + w.h - kBar), w.w - 2.0f, 0.5f}, K().border);
    kit::text(r_, "HOTBAR " + std::to_string(hotbar_.bar() + 1), w.x + 8.0f, w.y + w.h - kBar + 10.0f, kTiny, K().textDim, kit::Align::Left, kit::Weight::Bold);
    kit::text(r_, "drop here", w.x + 8.0f, w.y + w.h - kBar + 17.0f, kTiny, K().textDim);
    const UiRect g{w.x + kCatW + 4, w.y + kHead + 4, w.w - kCatW - 10, w.h - kHead - kBar - 8};
    std::string head = invQuery_.empty() ? cats[static_cast<size_t>(std::clamp(invCat_, 0, static_cast<int>(cats.size()) - 1))].name
                                         : std::to_string(shown.size()) + " results for \"" + invQuery_ + "\" - every category";
    for (char& ch : head) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    kit::textSpaced(r_, head, static_cast<float>(g.x), static_cast<float>(g.y), kTiny, K().textDim, 0.1f);
    if (shown.empty())
        kit::textMid(r_, invQuery_.empty() ? (invCat_ == 0 ? "No favourites yet: F or middle-click an object to star it" : "Nothing here yet")
                                           : "Nothing called \"" + invQuery_ + "\" in this style",
                     g.x + g.w / 2.0f, g.y + 30.0f, 14, kSmall, K().textDim, kit::Align::Center);
    if (hidden > 0)
        kit::text(r_, "+" + std::to_string(hidden) + " hidden in this style", static_cast<float>(g.x + g.w), static_cast<float>(g.y), kTiny, K().textDim, kit::Align::Right);
}

bool Editor::handleInventoryEvent(const SDL_Event& e) {
    const auto close = [&] { if (invOpen_) toggleInventory(); };
    int hidden = 0;
    if (e.type == SDL_TEXTINPUT) {
        if (skipSlash_) { skipSlash_ = false; return true; }  // the E / Ctrl+K that opened it
        if (invQuery_.size() < 30) invQuery_ += e.text.text;
        invScroll_ = invFocus_ = 0;
        return true;
    }
    if (e.type == SDL_KEYDOWN) {
        const SDL_Keycode k = e.key.keysym.sym;
        const auto items = invShown(hidden);
        const UiRect w = invRect();
        const int cols = std::max(1, (w.w - kCatW - 10 + kGap) / (kCell + kGap));
        const int ncat = static_cast<int>(invCategories().size());
        switch (k) {
            case SDLK_ESCAPE: if (!invQuery_.empty()) invQuery_.clear(); else close(); return true;
            case SDLK_e: if (invQuery_.empty()) { skipSlash_ = false; close(); } return true;  // else its text types
            case SDLK_BACKSPACE:
                if (!invQuery_.empty()) {
                    while (!invQuery_.empty() && (static_cast<unsigned char>(invQuery_.back()) & 0xC0) == 0x80) invQuery_.pop_back();
                    if (!invQuery_.empty()) invQuery_.pop_back();  // a whole UTF-8 character: continuation bytes, then the lead
                }
                return true;
            case SDLK_LEFT: invFocus_ = std::max(0, invFocus_ - 1); sfx(UiSfx::Move); return true;
            case SDLK_RIGHT: invFocus_ = std::min(static_cast<int>(items.size()) - 1, invFocus_ + 1); sfx(UiSfx::Move); return true;
            case SDLK_UP: invFocus_ = std::max(0, invFocus_ - cols); sfx(UiSfx::Move); return true;
            case SDLK_DOWN: invFocus_ = std::min(static_cast<int>(items.size()) - 1, invFocus_ + cols); sfx(UiSfx::Move); return true;
            case SDLK_PAGEUP: case SDLK_PAGEDOWN: case SDLK_TAB: {
                const int dir = k == SDLK_PAGEUP || (k == SDLK_TAB && (SDL_GetModState() & KMOD_SHIFT)) ? -1 : 1;
                invQuery_.clear();
                invCat_ = (invCat_ + dir + ncat) % ncat;
                invScroll_ = invFocus_ = 0;
                sfx(UiSfx::Tab);
                return true;
            }
            case SDLK_RETURN: case SDLK_KP_ENTER:  // pad A: into the current hotbar slot, and arm it
                if (invFocus_ >= 0 && invFocus_ < static_cast<int>(items.size())) {
                    hotbar_.put(hotbar_.current(), items[static_cast<size_t>(invFocus_)].type);
                    armType(items[static_cast<size_t>(invFocus_)].type);
                    sfx(UiSfx::Pop);
                    saveUiPrefs();
                }
                return true;
            case SDLK_f:
                if (invQuery_.empty() && invFocus_ >= 0 && invFocus_ < static_cast<int>(items.size())) {
                    toggleFavourite(items[static_cast<size_t>(invFocus_)].type);
                    skipSlash_ = true;
                }
                return true;
            default: return true;  // letters type (SDL_TEXTINPUT); nothing reaches the canvas
        }
    }
    if (e.type == SDL_KEYUP) return true;
    if (e.type == SDL_MOUSEWHEEL) {
        invScroll_ = std::max(0, invScroll_ - e.wheel.y * (kCell + kGap));
        return true;
    }
    if (e.type == SDL_MOUSEMOTION) {
        mouseX_ = e.motion.x;
        mouseY_ = e.motion.y;
        return true;
    }
    if (e.type == SDL_MOUSEBUTTONUP) {
        if (e.button.button != SDL_BUTTON_LEFT || !dragType_) return true;
        const int type = dragType_;
        dragType_ = 0;
        const bool moved = std::abs(e.button.x - dragX0_) > 3 || std::abs(e.button.y - dragY0_) > 3;
        for (const DockHit& h : invHits())
            if (h.cmd.rfind("invslot:", 0) == 0 && h.rc.contains(e.button.x, e.button.y)) {
                hotbar_.put(std::stoi(h.cmd.substr(8)), type);  // it slots in with a pop
                sfx(UiSfx::Pop);
                saveUiPrefs();
                return true;
            }
        if (!moved) {  // a click: the brush; the inventory closes unless Shift is held
            armType(type);
            hotbar_.use(type);
            sfx(UiSfx::Ok);
            saveUiPrefs();
            if (!(SDL_GetModState() & KMOD_SHIFT)) close();
        }
        return true;
    }
    if (e.type != SDL_MOUSEBUTTONDOWN) return true;
    const int x = e.button.x, y = e.button.y;
    if (!invRect().contains(x, y)) { close(); return true; }  // a click outside closes it
    int cell = 0;
    for (const DockHit& h : invHits()) {
        if (!h.rc.contains(x, y)) {
            cell += h.cmd == "inv";
            continue;
        }
        if (h.cmd.rfind("invcat:", 0) == 0) {
            invCat_ = std::stoi(h.cmd.substr(7));
            invQuery_.clear();
            invScroll_ = invFocus_ = 0;
            sfx(UiSfx::Tab);
        } else if (h.cmd == "inv") {
            invFocus_ = cell;
            const bool starHit = x >= h.rc.x + h.rc.w - 8 && y < h.rc.y + 8;
            if (e.button.button == SDL_BUTTON_MIDDLE || starHit) toggleFavourite(h.entry.type);
            else if (e.button.button == SDL_BUTTON_LEFT && customBlockEmpty(h.entry.type)) {
                invOpen_ = false;
                openCustomBlocks(h.entry.type - CustomBlocks::kFirst);  // row 153: an empty slot opens Custom blocks on it
            } else if (e.button.button == SDL_BUTTON_LEFT) { dragType_ = h.entry.type; dragX0_ = x; dragY0_ = y; }
        } else if (h.cmd.rfind("invslot:", 0) == 0) {
            const int i = std::stoi(h.cmd.substr(8));
            if (e.button.button == SDL_BUTTON_RIGHT) hotbar_.clear(i);
            else { hotbar_.select(i); armType(hotbar_.currentType()); }
            saveUiPrefs();
        }
        return true;
    }
    return true;
}

}  // namespace mvr
