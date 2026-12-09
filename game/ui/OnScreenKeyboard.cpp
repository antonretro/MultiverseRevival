#include "game/ui/OnScreenKeyboard.h"
#include <SDL.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include "engine/platform/GamePad.h"
#include "engine/ui/Anim.h"

namespace mvr {

namespace {
using Cell = OnScreenKeyboard::Cell;
using K = OnScreenKeyboard::Key;

std::vector<Cell> chars(const char* s) {
    std::vector<Cell> row;
    for (const char* p = s; *p; ++p) row.push_back({K::Char, std::string(1, *p), 1});
    return row;
}
}  // namespace

void OnScreenKeyboard::open(std::string title, std::string text, size_t maxLen, Kind kind,
                            std::function<void(const std::string&)> done, std::function<void()> cancel) {
    active_ = true;
    title_ = std::move(title);
    // The text it opens with is never cut or filtered away (accents, (c), long values): OK must give back what was there.
    maxLen_ = std::max<size_t>({1, maxLen, text.size()});
    kind_ = kind;
    text_ = std::move(text);
    done_ = std::move(done);
    cancel_ = std::move(cancel);
    shift_ = false;
    symbols_ = false;
    row_ = 1;  // the first letter row
    col_ = 0;
    keyRects_.clear();
    frame_ = 0;
}

bool OnScreenKeyboard::allowed(unsigned char c) const {
    switch (kind_) {
        case Kind::Code: return std::isalnum(c) || c == '-' || c == '_';  // level codes: MVR2- + base64url
        case Kind::Name: return c >= 0x80 || std::isalnum(c) || c == ' ' || c == '-' || c == '.' || c == '!';  // UTF-8 kept
        case Kind::Url: return c > 32 && c < 127;
        default: return c >= 32 && c != 127;  // Text: any printable, UTF-8 bytes included
    }
}

std::vector<std::vector<Cell>> OnScreenKeyboard::rows() const {
    std::vector<std::vector<Cell>> out;
    out.push_back(chars("1234567890"));
    if (symbols_) {
        out.push_back(chars("!@#$%&*()/"));
        out.push_back(chars(":;'\"?=+_,~"));
        std::vector<Cell> r3{{K::Shift, "Shift", 1.5f}};  // (Shift only matters back on the letters)
        for (Cell& c : chars("<>[]{}|")) r3.push_back(c);
        r3.push_back({K::Del, "Del", 1.5f});  // 1.5 + 7 + 1.5 = 10
        out.push_back(r3);
    } else {
        std::vector<Cell> r1 = chars("qwertyuiop"), r2 = chars("asdfghjkl-");
        std::vector<Cell> r3{{K::Shift, "Shift", 1}};
        for (Cell& c : chars(kind_ == Kind::Url ? "zxcvbn/:" : "zxcvbnm.")) r3.push_back(c);
        r3.push_back({K::Del, "Del", 1});
        for (auto* row : {&r1, &r2, &r3})
            for (Cell& c : *row)
                if (c.key == K::Char && shift_) c.text = std::string(1, static_cast<char>(std::toupper(static_cast<unsigned char>(c.text[0]))));
        out.push_back(r1);
        out.push_back(r2);
        out.push_back(r3);
    }
    out.push_back({{K::Symbols, symbols_ ? "ABC" : "#+=", 1.5f},
                   {K::Space, "Space", 4},
                   {K::Paste, "Paste", 1.5f},
                   {K::Cancel, "Back", 1.5f},  // #104: Back and Go are the same size
                   {K::Ok, "Go", 1.5f}});      // Go submits (Enter on a keyboard, Start on a pad)
    // Drop the characters this kind can't type (Code: no symbols page letters stay; a dropped key leaves a gap).
    for (auto& row : out)
        for (Cell& c : row)
            if (c.key == K::Char && !allowed(static_cast<unsigned char>(c.text[0]))) c.text.clear();
    return out;
}

void OnScreenKeyboard::clampFocus() {
    const auto rs = rows();
    row_ = std::clamp(row_, 0, static_cast<int>(rs.size()) - 1);
    col_ = std::clamp(col_, 0, static_cast<int>(rs[static_cast<size_t>(row_)].size()) - 1);
}

OnScreenKeyboard::Result OnScreenKeyboard::finish(bool ok) {
    active_ = false;
    anim::cue(ok ? UiSfx::Ok : UiSfx::Back);
    if (ok) {
        if (auto f = done_) f(text_);
    } else if (auto f = cancel_) {
        f();
    }
    return ok ? Result::Done : Result::Cancel;
}

void OnScreenKeyboard::insert(const std::string& s) {
    for (size_t i = 0; i < s.size();) {  // whole UTF-8 sequences only: a character never goes in half
        const unsigned char c = static_cast<unsigned char>(s[i]);
        const size_t n = c < 0x80 ? 1 : (c >> 5) == 0x6 ? 2 : (c >> 4) == 0xE ? 3 : (c >> 3) == 0x1E ? 4 : 1;
        if (c == '\n' || c == '\r' || c == '\t' || !allowed(c) || i + n > s.size()) { i += n; continue; }
        if (text_.size() + n > maxLen_) break;
        text_.append(s, i, n);
        i += n;
    }
}

void OnScreenKeyboard::backspace() {
    // A whole UTF-8 character: its continuation bytes (10xxxxxx), then its lead byte.
    while (!text_.empty() && (static_cast<unsigned char>(text_.back()) & 0xC0) == 0x80) text_.pop_back();
    if (!text_.empty()) text_.pop_back();
}

OnScreenKeyboard::Result OnScreenKeyboard::nav(bool up, bool down, bool left, bool right) {
    if (!active_) return Result::None;
    const auto rs = rows();
    const int nRows = static_cast<int>(rs.size());
    clampFocus();
    if (left || right) {
        const int n = static_cast<int>(rs[static_cast<size_t>(row_)].size());
        col_ = (col_ + (right ? 1 : n - 1)) % n;
    }
    if (up || down) {
        // The key in the next row whose centre is nearest to this key's centre (rows have different widths).
        auto centre = [&](int r, int c) {
            float x = 0;
            for (int i = 0; i < c; ++i) x += rs[static_cast<size_t>(r)][static_cast<size_t>(i)].w;
            return x + rs[static_cast<size_t>(r)][static_cast<size_t>(c)].w / 2;
        };
        const float cx = centre(row_, col_);
        row_ = (row_ + (down ? 1 : nRows - 1)) % nRows;
        int best = 0;
        float bestD = 1e9f;
        for (int c = 0; c < static_cast<int>(rs[static_cast<size_t>(row_)].size()); ++c)
            if (const float d = std::fabs(centre(row_, c) - cx); d < bestD) { bestD = d; best = c; }
        col_ = best;
    }
    if (up || down || left || right) anim::cue(UiSfx::Move);
    return Result::None;
}

OnScreenKeyboard::Result OnScreenKeyboard::press(int row, int col) {
    if (!active_) return Result::None;
    const auto rs = rows();
    if (row < 0 || row >= static_cast<int>(rs.size()) || col < 0 || col >= static_cast<int>(rs[static_cast<size_t>(row)].size()))
        return Result::None;
    row_ = row;
    col_ = col;
    const Cell& c = rs[static_cast<size_t>(row)][static_cast<size_t>(col)];
    switch (c.key) {
        case K::Char:
            if (c.text.empty()) return Result::None;
            insert(c.text);
            break;
        case K::Shift: shift_ = !shift_; break;
        case K::Symbols: symbols_ = !symbols_; clampFocus(); break;
        case K::Space: insert(" "); break;
        case K::Del: backspace(); break;
        case K::Paste:
            if (char* clip = SDL_GetClipboardText()) { insert(clip); SDL_free(clip); }
            break;
        case K::Cancel: return finish(false);
        case K::Ok: return finish(true);
    }
    anim::cue(UiSfx::Tick);
    return Result::None;
}

OnScreenKeyboard::Result OnScreenKeyboard::pad(int b) {
    if (!active_) return Result::None;
    using namespace PadButton;
    switch (b) {
        case DpadUp: return nav(true, false, false, false);
        case DpadDown: return nav(false, true, false, false);
        case DpadLeft: return nav(false, false, true, false);
        case DpadRight: return nav(false, false, false, true);
        case A: clampFocus(); return press(row_, col_);
        case B:
            if (text_.empty()) return finish(false);
            backspace();
            anim::cue(UiSfx::Back);
            return Result::None;
        case X: backspace(); anim::cue(UiSfx::Back); return Result::None;
        case Y: insert(" "); anim::cue(UiSfx::Tick); return Result::None;
        case LeftShoulder: shift_ = !shift_; anim::cue(UiSfx::Tab); return Result::None;
        case RightShoulder: symbols_ = !symbols_; clampFocus(); anim::cue(UiSfx::Tab); return Result::None;
        case Start: return finish(true);
        case Back: return finish(false);
        default: return Result::None;
    }
}

OnScreenKeyboard::Result OnScreenKeyboard::typeText(const char* utf8) {
    if (!active_ || !utf8) return Result::None;
    insert(utf8);
    return Result::None;
}

OnScreenKeyboard::Result OnScreenKeyboard::key(int k, bool ctrl) {
    if (!active_) return Result::None;
    switch (k) {
        case SDLK_BACKSPACE: backspace(); return Result::None;
        case SDLK_RETURN: case SDLK_KP_ENTER: return finish(true);
        case SDLK_ESCAPE: return finish(false);
        case SDLK_UP: return nav(true, false, false, false);
        case SDLK_DOWN: return nav(false, true, false, false);
        case SDLK_LEFT: return nav(false, false, true, false);
        case SDLK_RIGHT: return nav(false, false, false, true);
        case SDLK_v:
            if (ctrl)
                if (char* clip = SDL_GetClipboardText()) { insert(clip); SDL_free(clip); }
            return Result::None;
        default: return Result::None;
    }
}

OnScreenKeyboard::Result OnScreenKeyboard::pointer(float x, float y, bool click) {
    if (!active_) return Result::None;
    for (size_t r = 0; r < keyRects_.size(); ++r)
        for (size_t c = 0; c < keyRects_[r].size(); ++c)
            if (keyRects_[r][c].contains(x, y)) {
                row_ = static_cast<int>(r);
                col_ = static_cast<int>(c);
                return click ? press(row_, col_) : Result::None;
            }
    return Result::None;
}

void OnScreenKeyboard::draw(SDL_Renderer* r, const UiSkin& skin, bool bottomScreen) {
    if (!active_) return;
    ++frame_;
    kit::loadFonts(r);
    kit::setPixelFont(&skin);
    const kit::Canvas cv = bottomScreen ? kit::begin(r, 320, 240) : kit::begin(r);
    scale_ = cv.scale;
    const kit::Look& L = kit::look();
    const bool pix = cv.pixel;
    if (!bottomScreen) kit::fill(r, {0, 0, cv.w, cv.h}, kit::argb(0x000000, 0x90));
    const float pw = std::min(cv.w - (bottomScreen ? 4.0f : 16.0f), 360.0f);
    const float keyH = std::clamp((cv.h - 70) / 5.0f, 14.0f, 22.0f);
    const float ph = 28 + 16 + 5 * (keyH + 2) + 14;
    const kit::FRect panel{(cv.w - pw) / 2, bottomScreen ? (cv.h - ph) / 2 : cv.h - ph - 6, pw, ph};
    kit::shadow(r, panel, kit::windowR(), 3);
    kit::roundFill(r, panel, kit::windowR(), L.window);
    kit::roundFrame(r, panel, kit::windowR(), 0.6f, L.border);
    const float m = 6;
    const float small = pix ? 7.0f : 11.0f / 3, body = pix ? 8.0f : 14.0f / 3;
    kit::textMid(r, kit::fit(title_, body, pw - 2 * m, kit::Weight::Bold), panel.x + m, panel.y + 2, 12, body, L.text, kit::Align::Left,
                 kit::Weight::Bold);
    // the text field
    const kit::FRect field{panel.x + m, panel.y + 15, pw - 2 * m, 14};
    kit::roundFill(r, field, kit::rSmall, L.panelAlt);
    kit::roundFrame(r, field, kit::rSmall, 0.5f, L.accent);
    const std::string shown = text_ + ((frame_ / 20) % 2 == 0 && text_.size() < maxLen_ ? "|" : " ");
    std::string fitted = shown;
    while (fitted.size() > 1 && kit::textW(fitted, body) > field.w - 6) fitted.erase(0, 1);  // keep the end in view
    kit::textMid(r, fitted, field.x + 3, field.y, field.h, body, L.textBright);
    kit::textMid(r, std::to_string(text_.size()) + "/" + std::to_string(maxLen_), field.r() - 3, field.y, field.h, small, L.textDim,
                 kit::Align::Right);
    // keys
    const auto rs = rows();
    clampFocus();
    keyRects_.assign(rs.size(), {});
    const float unit = (pw - 2 * m) / 10.0f, gap = 1.5f;
    float y = field.b() + 4;
    for (size_t ri = 0; ri < rs.size(); ++ri) {
        float x = panel.x + m;
        for (size_t ci = 0; ci < rs[ri].size(); ++ci) {
            const Cell& c = rs[ri][ci];
            const kit::FRect k{x + gap / 2, y, c.w * unit - gap, keyH};
            keyRects_[ri].push_back(k);
            x += c.w * unit;
            const bool on = static_cast<int>(ri) == row_ && static_cast<int>(ci) == col_;
            const bool special = c.key != K::Char;
            const bool lit = (c.key == K::Shift && shift_) || (c.key == K::Symbols && symbols_) || c.key == K::Ok;
            kit::Argb fillC = on ? L.accent : lit ? kit::mix(L.button, L.accent, 0.45f) : special ? L.panel : L.button;
            if (c.key == K::Char && c.text.empty()) fillC = kit::mix(L.panel, L.window, 0.5f);
            kit::roundFill(r, k, kit::rSmall, fillC);
            if (on) kit::roundFrame(r, k, kit::rSmall, 0.6f, L.focus);
            if (c.key == K::Ok || c.key == K::Cancel) {  // #104: a label and its key badge (Enter / Start on Go, Esc / Back on Back)
                const std::string bd = c.key == K::Ok ? (PadPrompts::active ? Prompt::label(Prompt::Menu) : std::string("Enter"))
                                                      : (PadPrompts::active ? Prompt::label(Prompt::Back) : std::string("Esc"));
                const float bw = std::min(k.w * 0.5f, kit::textW(bd, small * 0.8f) + 5);
                kit::textMid(r, c.text, k.x + 3, k.y, k.h, small, on ? L.accentText : L.text, kit::Align::Left, kit::Weight::Bold);
                kit::badge(r, {k.r() - bw - 2, k.y + (k.h - 8) / 2, bw, 8}, bd, kit::argb(0x000000, 0x50), L.textBright);
            } else
            kit::textMid(r, kit::fit(c.text, special ? small : body, k.w - 2), k.cx(), k.y, k.h, special ? small : body,
                         on ? L.accentText : L.text, kit::Align::Center, special ? kit::Weight::Bold : kit::Weight::Regular);
        }
        y += keyH + 2;
    }
    // hint
    std::string hint;
    if (PadPrompts::active) {
        hint = Prompt::label(Prompt::Confirm) + " type   " + Prompt::label(Prompt::Back) + " delete   " + Prompt::label(Prompt::Alt2) +
               " space   " + Prompt::label(Prompt::PrevTab) + " shift   " + Prompt::label(Prompt::NextTab) + " symbols   " +
               Prompt::label(Prompt::Menu) + " Go";
    } else {
        hint = "Type or tap the keys   Enter Go   Esc back   Ctrl+V paste";
    }
    kit::textMid(r, kit::fit(hint, small, pw - 2 * m, kit::Weight::Bold), panel.cx(), y, 12, small, L.textDim, kit::Align::Center,
                 kit::Weight::Bold);
    kit::end(r);
}

}  // namespace mvr
