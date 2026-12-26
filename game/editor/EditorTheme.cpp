// Editor Theme menu (Ctrl+T, Home > Theme) and the style-switch sweep. Both are ours: the original MapEditor changes
// style and theme in its property grid (docs/editor.md) and no style-change effect is known (MarioMapEditor.exe is not
// decompiled; the Demo's EffectSceneCircle / EffectSceneFade are scene transitions).
//
// Menu: styles on the left (each with its first theme's picture), the style's themes on the right as cards with a
// picture of a small sample stage drawn in that theme (LevelViewer::renderPreview). Pictures are made lazily, one per
// frame, and kept as PNG in ThemePreviews/<Style>/<Theme>.png next to the exe (renders of original art: never in git);
// ThemePreviews/<Style>/hash.txt holds the sizes and dates of the style's files, and a mismatch makes them again.
// Keys: arrows / Tab move between the lists, Enter (pad A) uses the theme, Esc (pad B) cancels; mouse: click.
// Modern layout (D7 C4b): the same picker drawn with the kit (rounded cards, Current badge, focus ring), a search field
// (Ctrl+F) that filters the cards, a Grid / List switch (kept in editor_ui.json), and saved pictures decoded on worker
// threads (only the texture upload stays on the UI thread).
#include <cstdarg>
#include <cstdio>
#include <SDL.h>
#include "engine/platform/Vfs.h"
#include "engine/platform/GamePad.h"
#include <SDL_image.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <cctype>
#include "engine/audio/Audio.h"
#include "engine/ui/Anim.h"
#include "engine/ui/Loading.h"
#include "engine/platform/Screen.h"
#include "engine/assets/Codec.h"
#include "engine/render/RenderTarget.h"
#include "engine/render/TexturePrefetch.h"
#include "game/editor/PreviewReadback.h"
#include "game/editor/PreviewWorker.h"
#include <memory>
#include <chrono>
#include <future>
#include <optional>
#include <thread>
#include "game/editor/Editor.h"
#include "game/editor/EditorLook.h"
#include "engine/assets/StyleCatalog.h"
#include "engine/assets/Theme.h"
#include "engine/ui/Lang.h"
#include <map>

namespace mvr {

namespace fs = std::filesystem;
using nlohmann::json;

const char* editorCommandLabel(const std::string& id);  // Editor.cpp

namespace {
int uiW() { return screenLayout().uiW; }
int uiH() { return screenLayout().uiH; }
void fillRect(SDL_Renderer* r, SDL_Rect rc, uint8_t cr, uint8_t cg, uint8_t cb, uint8_t a) {
    SDL_SetRenderDrawColor(r, cr, cg, cb, a);
    SDL_RenderFillRect(r, &rc);
}
void outline(SDL_Renderer* r, SDL_Rect rc, uint8_t cr, uint8_t cg, uint8_t cb, uint8_t a = 255) {
    SDL_SetRenderDrawColor(r, cr, cg, cb, a);
    SDL_RenderDrawRect(r, &rc);
}
constexpr int kPrevW = 208, kPrevH = 120;  // stored picture: the 416x240 sample at half size
constexpr int kCardGap = 6, kStyleRow = 24, kStyleW = 150, kPaneW = 168, kMinCardW = 84;
constexpr int kFxTicks = 30;  // the sweep: 0.5 s at 60 Hz (ours, under the 0.6 s limit)

// The picker (Beta 5 polish, anton-ui look): style list on the left, the style's themes as a grid of cards centred in
// the middle with even gutters, and a large preview of the focused theme on the right.
struct ThemeLayout {
    UiRect win, styles, grid, pane;
    UiRect more;  // "Get more styles..." under the style list (kit look, when the editor has a Theme Packs hook)
    // The Download button of a focused "Not installed" row: in the middle of the card area (draw and clicks share it).
    UiRect getButton() const { return {grid.x + grid.w / 2 - 70, grid.y + grid.h / 2 + 8, 140, 20}; }
    UiRect applyButton() const { return {pane.x + 5, pane.y + static_cast<int>(std::ceil(paneH)) + 39, pane.w - 10, 19}; }
    UiRect stepButton(bool next) const { return {pane.x + (next ? pane.w - 16 : 0), pane.y - 16, 16, 14}; }
    int cols = 1, rows = 1;
    int cardW = kMinCardW, cardH = 60, gridX = 0;  // grid x after centring
    float picW = 0, picH = 0;                       // UI units of a whole-pixel picture
    float paneW = 0, paneH = 0;
    UiRect card(int c, int r) const { return {gridX + c * (cardW + kCardGap), grid.y + r * (cardH + kCardGap), cardW, cardH}; }
    // Card under (x, y): its index on the visible page (row * cols + col), or -1.
    int hit(int x, int y) const {
        if (!grid.contains(x, y) || x < gridX) return -1;
        const int c = (x - gridX) / (cardW + kCardGap), r = (y - grid.y) / (cardH + kCardGap);
        if (c >= cols || r >= rows || !card(c, r).contains(x, y)) return -1;
        return r * cols + c;
    }
};
// Largest picture of `scale`-multiples of the stored preview (kPrevW x kPrevH real pixels, halves allowed) that fits
// `maxUnits` UI units wide: returned in UI units.
float wholePixelWidth(int maxUnits, float uiScale) {
    const int maxPx = static_cast<int>(maxUnits * uiScale);
    int px = kPrevW / 2;  // half size is the smallest
    for (int m = 2; kPrevW * m / 2 <= maxPx; ++m)
        if (m % 2 == 0 || m == 1) px = kPrevW * m / 2;  // whole multiples of the preview
    return static_cast<float>(px) / uiScale;
}
ThemeLayout themeLayout(bool modern = false, bool list = false, bool more = false) {
    ThemeLayout l;
    const float sc = std::max(1.0f, screenLayout().uiScale);
    l.win = modern ? UiRect{8, 8, uiW() - 16, uiH() - 16} : UiRect{6, 10, uiW() - 12, uiH() - 16};
    const int head = modern ? 42 : 14;  // modern header and the column labels below it
    const int top = l.win.y + head, h = l.win.h - head - (modern ? 22 : 26);  // under the title, above the key chips
    const int styleW = modern ? std::clamp(l.win.w / 4 + 14, 104, kStyleW) : kStyleW;
    l.styles = {l.win.x + 8, top, styleW, h};
    if (modern && more) {  // Beta 7 plan section 6: the style picker reaches the Theme Packs screen (the styles not installed)
        l.styles.h -= 18;
        l.more = {l.styles.x, l.styles.y + l.styles.h + 3, styleW - 8, 14};
    }
    const bool pane = (!modern || h >= 126) && l.win.w >= kStyleW + kPaneW + 2 * kMinCardW + 60;
    const int paneW = !pane ? 0 : modern ? std::clamp(l.win.w / 4, kPaneW, 240) : kPaneW;
    l.grid = {l.styles.x + styleW + 12, top, l.win.w - styleW - paneW - 28 - (pane ? 12 : 0), h};
    l.pane = {l.grid.x + l.grid.w + 12, top, paneW, h};
    const int minCard = modern && l.win.w >= 540 ? 100 : modern ? 78 : kMinCardW;
    l.cols = std::max(1, (l.grid.w - 8 + kCardGap) / (minCard + kCardGap));  // 8: room for the scrollbar
    l.cardW = (l.grid.w - 8 - (l.cols - 1) * kCardGap) / l.cols;
    l.picW = modern ? static_cast<float>(l.cardW - 6) : wholePixelWidth(l.cardW - 6, sc);
    l.picH = l.picW * kPrevH / kPrevW;
    l.cardH = static_cast<int>(l.picH) + (modern ? 22 : 28);
    if (list) {  // one row per theme: a small picture, the name
        l.cols = 1;
        l.cardW = l.grid.w - 8;
        l.picW = std::min(40.0f, wholePixelWidth(40, sc));
        l.picH = l.picW * kPrevH / kPrevW;
        l.cardH = std::max(20, static_cast<int>(l.picH) + 4);
    }
    l.rows = std::max(1, (l.grid.h + kCardGap) / (l.cardH + kCardGap));
    if (modern && !list) {
        // On handhelds trim a few pixels of image padding before losing an entire row.
        if (l.rows == 1 && l.grid.h >= 142 && l.cardH <= l.grid.h * 0.6f) l.rows = 2;
        l.cardH = std::min(l.cardH + 5, (l.grid.h - (l.rows - 1) * kCardGap) / l.rows);
        l.picH = std::min(l.picH, static_cast<float>(l.cardH - 21));
        l.picW = l.picH * kPrevW / kPrevH;
    }
    const int used = l.cols * l.cardW + (l.cols - 1) * kCardGap;
    l.gridX = l.grid.x + (l.grid.w - 8 - used) / 2;
    if (pane) {
        l.paneW = modern ? std::min(l.pane.w - 10.0f, (l.pane.h - 62.0f) * kPrevW / kPrevH) : wholePixelWidth(l.pane.w - 8, sc);
        l.paneH = l.paneW * kPrevH / kPrevW;
    }
    return l;
}
// Theme names as people say them: "OutSideGhostHouse" -> "Outside Ghost House", "UndergroundDark" -> "Underground
// Dark", "AirShipNight" -> "Airship Night" (ours; the folder names stay as they are).
std::string friendlyTheme(const std::string& id) {
    std::string out;
    for (size_t i = 0; i < id.size(); ++i) {
        const char c = id[i];
        const bool upper = c >= 'A' && c <= 'Z', digit = c >= '0' && c <= '9';
        const char prev = i ? id[i - 1] : ' ';
        const bool prevLower = prev >= 'a' && prev <= 'z', prevDigit = prev >= '0' && prev <= '9';
        const bool nextLower = i + 1 < id.size() && id[i + 1] >= 'a' && id[i + 1] <= 'z';
        const bool prevUpper = prev >= 'A' && prev <= 'Z';
        if (i && ((upper && (prevLower || prevDigit || (prevUpper && nextLower))) || (digit && !prevDigit)) && out.back() != ' ')
            out += ' ';
        out += c == '_' ? ' ' : c;
    }
    static const std::pair<const char*, const char*> kFix[] = {{"Out Side", "Outside"}, {"In Side", "Inside"},
                                                               {"Air Ship", "Airship"}, {"Under Water", "Underwater"}};
    for (const auto& [a, b] : kFix)
        for (size_t at; (at = out.find(a)) != std::string::npos;) out.replace(at, std::string(a).size(), b);
    if (out.size() > 7 && out.compare(out.size() - 6, 6, " Ghost") == 0) out += " House";  // "Outside Ghost" (a house)
    return out;
}
// A picker row's second line (row 109): a fan pack says so (and who made it); an official style shows its other name (the
// short code under a full name, or the full name under a code when Options > Short style names is on).
std::string styleSubLine(const std::string& id) {
    if (id == "SML2Color") return "Legacy color version";
    if (id == "SML2DX") {
        const auto* p = StyleCatalog::packFor(id);
        if (p && p->author.rfind("not stated in the pack", 0) == 0) return "Community pack";
    }
    if (const StyleCatalog::PackInfo* p = StyleCatalog::packFor(id))
        return p->author.empty() ? std::string("Fan made") : "Fan made - " + p->author;
    return StyleCatalog::secondaryName(id);
}

// Where to break a name over two lines: the last space whose first part still fits, else the first space; npos = no space.
template <typename Fits>
size_t wrapAt(const std::string& s, Fits fits) {
    size_t best = std::string::npos;
    for (size_t sp = s.find(' '); sp != std::string::npos; sp = s.find(' ', sp + 1)) {
        if (best != std::string::npos && !fits(s.substr(0, sp))) break;
        best = sp;
    }
    return best;
}
// A style marked experimental (ThemeSettings "MvrExperimental": true, ours): the picker lists it in its own Experimental tab,
// never the main list. SM64 counts even where its data has no key yet (older play copies). Wonder no longer does (Anthony
// 2026-12-23: "wonder is now no longer experimental"), also where an installed pack still has the key. Read once per style.
// b6-pickerperf: the first picker open parsed every style's ThemeSettings in every data folder here (25-50 ms a file, the
// 0.8-2 s "open call" of the installed Beta 6). The file's bytes are searched for the key first (the same first file
// ThemeSettings::load reads; bJson keeps key names as plain bytes, the encrypted kind is a cheap XOR); only a file that
// mentions it is parsed.
int settingsMention(const fs::path& dir, const char* name) {  // -1 no ThemeSettings, 0 it never mentions `name`, 1 it does
    for (const char* file : {"ThemeSettings.sfmb_theme", "ThemeSettings.json"}) {
        const fs::path p = dir / file;
        if (!vfs::exists(p)) continue;
        try {
            const std::vector<uint8_t> bytes = codec::readFile(p.string());
            const std::string text = codec::isNeoarcEncrypted(bytes) && !codec::isNeoarcBJson(bytes)
                                         ? codec::decryptNeoarcJson(bytes) : std::string(bytes.begin(), bytes.end());
            return text.find(name) != std::string::npos ? 1 : 0;
        } catch (const std::exception&) {
            return 1;  // let the real load decide (as before)
        }
    }
    return -1;
}
bool styleExperimental(const StyleCatalog& catalog, const std::string& style) {
    static std::map<std::string, bool> cache;
    if (auto it = cache.find(style); it != cache.end()) return it->second;
    if (style == "Wonder") return cache[style] = false;
    bool on = style == "SM64";
    for (const std::filesystem::path& dir : StyleCatalog::styleFolders(catalog.dataDirs(), style)) {
        if (settingsMention(dir, "MvrExperimental") != 1) continue;  // no file, or no such key: nothing to parse
        ThemeSettings settings;
        settings.load(dir.string());
        const nlohmann::json& j = settings.raw();
        if (auto it = j.is_object() ? j.find("MvrExperimental") : j.end(); j.is_object() && it != j.end()) {
            on = on || (it->is_boolean() && it->get<bool>());
            break;
        }
    }
    return cache[style] = on;
}
std::string key(const std::string& style, const std::string& theme) { return style + "|" + theme; }
// The kit header (modern): search field, Grid / List switch, close.
struct ThemeHeader {
    UiRect search, grid, list, close;
};
const std::vector<std::string> viewOptions{"Grid", "List"};
ThemeHeader themeHeader(const ThemeLayout& l) {
    ThemeHeader h;
    h.close = {l.win.x + l.win.w - 17, l.win.y + 5, 12, 12};
    const int switchW = static_cast<int>(std::ceil(kit::segmentedWidth(viewOptions, 5)));
    const int gridW = static_cast<int>(std::round(kit::segmentedWidth({"Grid"}, 5) - 1));
    h.grid = {h.close.x - 8 - switchW, l.win.y + 4, gridW, 14};
    h.list = {h.grid.x + gridW, h.grid.y, switchW - gridW, 14};
    const int sw = std::clamp(l.win.w / 4, 80, 140);
    h.search = {h.grid.x - 8 - sw, l.win.y + 4, sw, 14};
    return h;
}
std::string lowerTheme(std::string s) {
    for (char& ch : s) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return s;
}
kit::FRect FR(UiRect r) { return {static_cast<float>(r.x), static_cast<float>(r.y), static_cast<float>(r.w), static_cast<float>(r.h)}; }
}  // namespace

std::vector<std::string> Editor::themeCards() const {
    if (themeStyles_.empty()) return {};
    const auto f = styleThemes_.find(themeStyles_[static_cast<size_t>(std::clamp(themeStyle_, 0, static_cast<int>(themeStyles_.size()) - 1))]);
    if (f == styleThemes_.end()) return {};
    if (themeQuery_.empty()) return f->second;
    const std::string q = lowerTheme(themeQuery_);
    std::vector<std::string> out;
    for (const std::string& th : f->second)
        if (lowerTheme(friendlyTheme(th)).find(q) != std::string::npos || lowerTheme(th).find(q) != std::string::npos) out.push_back(th);
    return out;
}

void Editor::setThemeSearch(bool on) {
    if (on == themeSearch_) return;
    themeSearch_ = on;
    if (on) SDL_StartTextInput();
    else SDL_StopTextInput();
}

// Waits for the pictures still being decoded and drops them (the menu closed).
void Editor::drainPreviewLoads() {
    for (auto& [k, f] : previewLoads_)
        if (SDL_Surface* sfc = preview::finish(f)) SDL_FreeSurface(sfc);
    previewLoads_.clear();
}

std::string Editor::commandText(const std::string& id) const {
    if (id == "theme") {
        const std::string style = viewer_.styleName().empty() ? "SMB" : viewer_.styleName();
        std::string t = "Theme: " + style + " / " + viewer_.themeName();
        if (t.size() > 34) t = t.substr(0, 33) + "~";
        return t;
    }
    return lang::pixelSafe(editorCommandLabel(id));  // the fixed labels (Editor.cpp's tables), for the pixel font here
}

// ---------------------------------------------------------------- menu

// Simple timer log (b55): "theme menu: open call N ms", "first picture N ms after opening", "M pictures ready N ms after opening
// (closed)". Number of opens in this run tells first open (cold) from a reopen (warm).
namespace {
uint32_t gThemeOpenT0 = 0, gThemeOpens = 0;
bool gThemeFirstLogged = false;
void themeLog(const char* fmt, ...) {  // SDL_Log and theme_timing.log next to the exe (the user dir)
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    SDL_vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    SDL_Log("%s", buf);
    // The file only when asked for (MVR_THEME_TIMING=1), so players' folders don't collect an ever-growing log.
    static const bool toFile = SDL_getenv("MVR_THEME_TIMING") != nullptr;
    if (!toFile) return;
    if (std::FILE* f = std::fopen((vfs::userDir() + "theme_timing.log").c_str(), "a")) { std::fprintf(f, "%s\n", buf); std::fclose(f); }
}
// The finer lines (each picture, each slow frame; b6-pickerperf) only when timing is asked for (MVR_THEME_TIMING=1).
bool themeTiming() {
    static const bool on = SDL_getenv("MVR_THEME_TIMING") != nullptr;
    return on;
}
}  // namespace

std::pair<std::string, std::string> Editor::pickerPair(const std::string& style, const std::string& theme) const {
    const StyleCatalog& cat = viewer_.catalog();
    const std::string base = cat.twinOf(style);
    if (base.empty()) return {style, theme};
    auto lowered = [](std::string s) { for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); return s; };
    if (lowered(style) == "sml1gb") {
        const StyleCatalog::Pair p = cat.canonical(style, theme);
        return {p.style.empty() ? base : p.style, p.theme};
    }
    const std::vector<std::string> th = cat.themes(base);  // a DEMO2 pack's theme: the same name, or its renamed one, in the base
    for (const std::string& t : {theme, StyleCatalog::rename(base, theme)})
        for (const std::string& x : th)
            if (!t.empty() && lowered(x) == lowered(t)) return {base, x};
    return {base, theme};
}

std::string Editor::pickerThemeSelected() const {
    if (mode_ != Mode::Theme || themeStyle_ < 0 || themeStyle_ >= static_cast<int>(themeStyles_.size())) return {};
    auto it = styleThemes_.find(themeStyles_[static_cast<size_t>(themeStyle_)]);
    if (it == styleThemes_.end() || themeCard_ < 0 || themeCard_ >= static_cast<int>(it->second.size())) return {};
    return it->second[static_cast<size_t>(themeCard_)];
}

void Editor::openThemeMenu() {
    if (mode_ == Mode::Playtest) return;
    gThemeOpenT0 = SDL_GetTicks();
    gThemeFirstLogged = false;
    ++gThemeOpens;
    struct OpenLog {
        ~OpenLog() { themeLog("theme menu: open #%u call took %u ms", gThemeOpens, SDL_GetTicks() - gThemeOpenT0); }
    } openLog;
    // Group the existing IDs. An experimental fan pack appears only under Experimental.
    for (auto& group : themeGroups_) group.clear();
    for (auto& hit : themeTabHits_) hit = {};
    const auto styles = viewer_.styleNames();
    const bool hasDX = std::any_of(styles.begin(), styles.end(), [](const auto& id) { return lowerTheme(id) == "sml2dx"; });
    for (const auto& st : styles) {
        // Prefer installed DX in the main list. Keep pack provenance, level IDs and
        // downloads independent of the picker tab. Color alone stays where it was.
        const auto id = lowerTheme(st);
        const bool community = (id != "sml2dx" && StyleCatalog::fanMade(st)) ||
                               id == "gameboy sml" || (hasDX && id == "sml2color");
        const int group = styleExperimental(viewer_.catalog(), st) ? ExperimentalStyles
                        : community ? FanStyles : BuiltInStyles;
        themeGroups_[group].push_back(st);
    }
    std::vector<std::string> all;
    for (const auto& g : themeGroups_) all.insert(all.end(), g.begin(), g.end());
    news_.meet("s", all);
    // Beta 7 (review item a): what the server offers and this copy lacks, under the installed styles (kit look only).
    themeMissing_ = modern() && missingList_ ? missingList_() : std::vector<MissingStyle>{};
    missingSel_ = -1;
    const uint32_t tLists = SDL_GetTicks() - gThemeOpenT0;  // (b6-pickerperf: the open call's steps in theme_timing.log)
    const std::string levelStyle = viewer_.styleName().empty() ? "SMB" : viewer_.styleName();
    const auto shown = pickerPair(levelStyle, viewer_.themeName());  // the entry the picker lists (the file keeps its own name)
    const std::string cur = shown.first;
    themeGroup_ = BuiltInStyles;
    for (int i = 0; i < ThemeGroupCount; ++i) {
        const auto& group = themeGroups_[i];
        if (std::find(group.begin(), group.end(), cur) != group.end()) { themeGroup_ = i; break; }
        if (!hasThemeGroup(themeGroup_) && hasThemeGroup(i)) themeGroup_ = i;
    }
    themeStyles_ = themeGroups_[themeGroup_];
    if (themeStyles_.empty() && missingRows() == 0) { toast("No game styles found"); return; }
    if (themeStyles_.empty()) missingSel_ = 0;  // nothing installed on this tab: the first offered style has the focus
    auto it = std::find(themeStyles_.begin(), themeStyles_.end(), cur);
    themeStyle_ = it == themeStyles_.end() ? 0 : static_cast<int>(it - themeStyles_.begin());
    themeCard_ = themeScroll_ = 0;
    styleScroll_ = std::max(0, themeStyle_ - 3);
    themeGrid_ = !themeStyles_.empty();  // nothing installed: the list (the offered styles) has the focus
    // cacheValid_, styleHashes_ and the made pictures live for the whole run (the data does not change while playing):
    // a second open is instant.
    previewQueue_.clear();
    previewQueued_.clear();
    previewFailed_.clear();  // retry transient failures once on reopening, never every tick
    previewSeen_.clear();  // (the classic Themes strip fills it too)
    themeIdle_ = 0;
    prefetchHold_ = 0;
    // The open stage's own style: its themes are known without a preview stage.
    styleThemes_[cur] = cur == levelStyle ? viewer_.themeNames() : viewer_.previewThemes(cur);  // a twin: the official entry's list
    const auto& themes = styleThemes_[cur];
    auto t = std::find(themes.begin(), themes.end(), shown.second);
    themeCard_ = t == themes.end() ? 0 : static_cast<int>(t - themes.begin());
    const auto layout = themeLayout(modern(), modern() && themeList_, static_cast<bool>(morePacks_));
    const int lastPage = std::max(0, (static_cast<int>(themes.size()) + layout.cols - 1) / layout.cols - layout.rows);
    themeScroll_ = std::clamp(themeCard_ / layout.cols - layout.rows / 2, 0, lastPage);
    themeLog("theme menu: open #%u steps: style lists %u ms, focused style's themes %u ms", gThemeOpens, tLists,
             SDL_GetTicks() - gThemeOpenT0 - tLists);
    previewFrame_ = {};
    mode_ = Mode::Theme;
    playSE(MenuSound::Confirm);
}

void Editor::packDownloadsDone() {
    missingAsked_.clear();  // ok or failed: nothing says "Downloading..." any more (a failure has its own toast)
    if (mode_ != Mode::Theme || !missingList_ || !modern()) return;
    // The group is a snapshot from the open: read it again, the focus kept on the same style where it is still listed
    // (an installed pack now says "Installed - restart to use"; one that could be used at once is gone from the group).
    const std::string was = missingSel_ >= 0 && missingSel_ < static_cast<int>(themeMissing_.size())
                                ? themeMissing_[static_cast<size_t>(missingSel_)].style : std::string();
    themeMissing_ = missingList_();
    if (missingSel_ < 0) return;
    auto it = std::find_if(themeMissing_.begin(), themeMissing_.end(), [&](const MissingStyle& m) { return m.style == was; });
    if (it != themeMissing_.end()) missingSel_ = static_cast<int>(it - themeMissing_.begin());
    else if (!themeMissing_.empty()) missingSel_ = std::min(missingSel_, static_cast<int>(themeMissing_.size()) - 1);
    else if (!themeStyles_.empty()) { missingSel_ = -1; themeGrid_ = false; }
    else closeThemeMenu();  // nothing left to show
}

bool Editor::hasThemeGroup(int group) const {
    return !themeGroups_[group].empty() || (group == BuiltInStyles && !themeMissing_.empty());
}

void Editor::stepThemeTab(int direction) {
    for (int n = 1; n < ThemeGroupCount; ++n) {
        const int next = (themeGroup_ + n * direction + ThemeGroupCount) % ThemeGroupCount;
        if (hasThemeGroup(next)) { setThemeTab(next); return; }
    }
}

void Editor::setThemeTab(int group) {
    if (group == themeGroup_ || !hasThemeGroup(group)) return;
    themeGroup_ = group;
    themeStyles_ = themeGroups_[group];
    missingSel_ = themeStyles_.empty() ? 0 : -1;
    const std::string cur = pickerPair(viewer_.styleName().empty() ? "SMB" : viewer_.styleName(), viewer_.themeName()).first;
    auto it = std::find(themeStyles_.begin(), themeStyles_.end(), cur);
    themeStyle_ = it == themeStyles_.end() ? 0 : static_cast<int>(it - themeStyles_.begin());
    themeCard_ = themeScroll_ = 0;
    styleScroll_ = std::max(0, themeStyle_ - 3);
    themeGrid_ = false;  // the style list of the new tab takes the focus
    playSE(MenuSound::Move);
}

void Editor::closeThemeMenu() {
    themeLog("theme menu: open #%u closed after %u ms, %zu pictures held", gThemeOpens, SDL_GetTicks() - gThemeOpenT0, previews_.size());
    setThemeSearch(false);
    themeQuery_.clear();
    drainPreviewLoads();
    endWarmUp();
    if (viewer_.previewing()) viewer_.endPreview();  // (3DS: previewViewer() is the stage's viewer; elsewhere normally never)
#ifdef __3DS__
    previewHeldStyle_.clear();
#endif
    previewQueue_.clear();
    previewQueued_.clear();
    syncPreviewWait(false);
    if (!bgPreviews_) releasePreviewViewer();  // small memory: the sample stage's style sheets go with the picker
    mode_ = Mode::Edit;
    viewer_.setCamera(camX_, camY_);
}

void Editor::applyTheme(const std::string& style, const std::string& theme) {
    closeThemeMenu();
    json& raw = viewer_.levelData();
    const std::string curStyle = raw.value("GameTheme", std::string("SMB"));
    if (curStyle == style && viewer_.themeName() == theme) { toast("Theme: " + style + " / " + theme); return; }
    pushUndo();
    raw["GameTheme"] = style;
    raw["Theme"] = theme;
    startSwitchFx();
    settingsChanged("GameTheme");  // applySettings: style, theme, sprites (and the palette icons, paletteSheet); shows "Loading theme"
    // The style's own warning ("WarningForPlayer"): shown where 2.1 names it, in the editor.
    const int warning = viewer_.styleWarning();
    toast(warning == 1   ? "Theme: " + style + " / " + theme + ". Not finished: some hitboxes or art may be off"
          : warning == 2 ? "Theme: " + style + " / " + theme + ". Its bright colours can hurt your eyes"
                         : "Theme: " + style + " / " + theme);
}

// A cheap fingerprint of a style's files: names, sizes and dates of its ThemeSettings and Sprite folder, per data folder.
// (PreviewHashes::compute. The picker gets it from the worker thread, hashKnown; this walks here only as a fallback.)
std::string Editor::styleHash(const std::string& style) const {
    if (auto it = styleHashes_.find(style); it != styleHashes_.end()) return it->second;  // the folder walk is slow
    std::string h;
    if (previewHashes_.ready(style, h)) return styleHashes_[style] = h;
    return styleHashes_[style] = PreviewHashes::compute(viewer_.dataDirs(), style);
}

bool Editor::hashKnown(const std::string& style) {
    if (styleHashes_.count(style)) return true;
    std::string h;
    if (previewHashes_.ready(style, h)) {
        styleHashes_[style] = std::move(h);
        return true;
    }
    if (!previewHashes_.started()) previewHashes_.start(viewer_.dataDirs(), viewer_.styleNames());
    previewHashes_.want(style);
    return false;
}

// Is there a PNG for this theme at all (checked against the style's files or not)? One directory listing per style.
bool Editor::pngExists(const std::string& style, const std::string& theme) {
    auto it = pngNames_.find(style);
    if (it == pngNames_.end()) {
        std::set<std::string>& names = pngNames_[style];
        std::error_code ec;
        const fs::path dir = fs::path(saveDir_).parent_path() / "ThemePreviews" / style;
        for (fs::directory_iterator d(dir, ec), end; !ec && d != end; d.increment(ec))
            if (d->path().extension() == ".png") names.insert(d->path().stem().string());
        it = pngNames_.find(style);
    }
    return it->second.count(theme) > 0;
}

// Pictures shown before their style's fingerprint was ready: once it is, a stale one is drawn again (it stays on screen until
// the new one replaces it), a current one is simply kept.
void Editor::checkPreviews() {
    for (auto it = previewUnchecked_.begin(); it != previewUnchecked_.end();) {
        const size_t bar = it->find('|');
        const std::string style = it->substr(0, bar), theme = it->substr(bar + 1);
        if (previewLoads_.count(*it) || !hashKnown(style)) { ++it; continue; }  // (its decode lands first)
        if (!previewOnDisk(style, theme) && !previewRedraw_.count(*it)) {
            previewRedraw_.insert(*it);
            previewQueued_.insert(*it);
            previewQueue_.push_back({style, theme});
        }
        it = previewUnchecked_.erase(it);
    }
}

// Only the validated disk index can stand in for a theme list, never the
// unchecked directory listing. The focused style still resolves its full list.
const std::string* Editor::cachedIconTheme(const std::string& style) const {
    const auto it = previewOnDisk_.find(style);
    if (it == previewOnDisk_.end()) return nullptr;
    for (const auto& theme : it->second) {
        if (theme.empty() || theme.find_first_of("|/\\:") != std::string::npos) continue;
        const auto k = key(style, theme);
        if (!previewRedraw_.count(k) && !previewFailed_.count(k)) return &theme;
    }
    return nullptr;
}

SDL_Texture* Editor::styleIcon(const std::string& style) {
    if (const auto* theme = cachedIconTheme(style)) return previewFor(style, *theme);
    const auto it = styleThemes_.find(style);
    if (it == styleThemes_.end()) return nullptr;
    // One pending picture per style. A failed first theme falls through on the next frame.
    for (const auto& theme : it->second)
        if (!previewFailed_.count(key(style, theme))) return previewFor(style, theme);
    return nullptr;
}

SDL_Texture* Editor::previewFor(const std::string& style, const std::string& theme) {
    const std::string k = key(style, theme);
    previewSeen_.insert(k);
    if (auto it = previews_.find(k); it != previews_.end()) {
        previewUsed_[k] = ticks_;
        if (previewRedraw_.count(k) && !previewQueued_.count(k)) {  // a stale picture whose redraw was dropped when the menu closed
            previewQueued_.insert(k);
            previewQueue_.push_back({style, theme});
        }
        if (!gThemeFirstLogged && it->second) {
            gThemeFirstLogged = true;
            themeLog("theme menu: open #%u first picture drawn %u ms after opening", gThemeOpens, SDL_GetTicks() - gThemeOpenT0);
        }
        return it->second;
    }
    if (previewFailed_.count(k)) return nullptr;
    if (!previewQueued_.count(k)) {
        previewQueued_.insert(k);
        previewQueue_.push_back({style, theme});
    }
    return nullptr;
}

// Is there a valid picture file for this theme? One directory listing per style (and one hash check), not a stat per card.
bool Editor::previewOnDisk(const std::string& style, const std::string& theme) {
    auto it = previewOnDisk_.find(style);
    if (it == previewOnDisk_.end()) {
        std::set<std::string>& names = previewOnDisk_[style];
        const fs::path dir = fs::path(saveDir_).parent_path() / "ThemePreviews" / style;
        if (!cacheValid_.count(style)) {
            std::ifstream f(dir / "hash.txt", std::ios::binary);
            std::string stored((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
            cacheValid_[style] = !stored.empty() && stored == styleHash(style);
        }
        pngExists(style, theme);  // the listing
        if (cacheValid_[style]) names = pngNames_[style];
        else stalePngs_[style] = pngNames_[style];  // made before the style's files changed: drawn again, never loaded
        it = previewOnDisk_.find(style);
    }
    return it->second.count(theme) > 0;
}

// Keeps the picture textures bounded (208x120x4 = 100 KB each): the least recently drawn go first, never one drawn in the
// current view. Evicted cards must be eligible to queue again when scrolled back into view.
void Editor::trimPreviews() {
#ifdef __ANDROID__
    constexpr size_t kMaxTextures = 48;  // ~4.6 MiB of RGBA cards before driver overhead
#else
    constexpr size_t kMaxTextures = 120;
#endif
    if (previews_.size() <= kMaxTextures) return;
    std::vector<std::pair<uint64_t, std::string>> order;
    for (const auto& [k, t] : previews_) {
        const auto u = previewUsed_.find(k);
        const uint64_t used = u == previewUsed_.end() ? 0 : u->second;
        if (used != ticks_ && !previewSeen_.count(k)) order.push_back({used, k});
    }
    std::sort(order.begin(), order.end());
    for (size_t i = 0; i < order.size() && previews_.size() > kMaxTextures; ++i) {
        if (SDL_Texture* t = previews_[order[i].second]) SDL_DestroyTexture(t);
        previews_.erase(order[i].second);
        previewQueued_.erase(order[i].second);
        previewUsed_.erase(order[i].second);
    }
}

// SDL_RENDER_DEVICE_RESET: every texture made before it is dead. Each is freed and made again when next drawn (card
// pictures from their PNGs, the palette sheet from its folder). The viewer does its own (LevelViewer::render).
void Editor::dropTexturesAfterReset() {
    renderResets_ = LevelViewer::renderResets();
    for (auto& [k, t] : previews_) if (t) SDL_DestroyTexture(t);
    previews_.clear();
    previewUsed_.clear();
    previewQueue_.clear();
    previewQueued_.clear();
    previewFailed_.clear();
    paletteTex_.reset();
    paletteKey_.clear();
    paletteCleanKey_.clear();
    if (paletteClean_) SDL_DestroyTexture(paletteClean_);
    paletteClean_ = nullptr;
    for (auto& [n, t] : charHeads_) if (t) SDL_DestroyTexture(t);
    charHeads_.clear();
    freeCostumeThumbs();
    for (SDL_Texture*& icon : toolIcons_) {
        if (icon) SDL_DestroyTexture(icon);
        icon = nullptr;
    }
    for (SDL_Texture** t : {&previewTarget_, &lastFrame_, &fxFrame_}) {  // render targets (made again when needed)
        if (*t) SDL_DestroyTexture(*t);
        *t = nullptr;
    }
    tplEd_.forgetTextures();  // the enemy template editor's pictures, if it is open
}

// Makes one picture: from its PNG when the cache is valid, else by drawing the sample stage (and saving the PNG).
// keep = false (background fill): no texture is kept. Returns true when it drew the sample stage.
bool Editor::makePreview(const std::string& style, const std::string& theme, bool keep, LevelViewer* via) {
    const std::string k = key(style, theme);
    const bool redraw = previewRedraw_.erase(k) > 0;  // a stale picture on screen: drawn again, replaced below
    if (previews_.count(k) && !redraw) return false;
    bool drew = false;
    const fs::path dir = fs::path(saveDir_).parent_path() / "ThemePreviews" / style;
    const fs::path png = dir / (theme + ".png");
    std::error_code ec;
    previewOnDisk(style, theme);  // the hash check (cacheValid_) and the listing, before a new hash.txt can be written below
    SDL_Surface* small = nullptr;
    if (!redraw && cacheValid_[style] && !stalePngs_[style].count(theme) && vfs::exists(png)) small = vfs::loadSurface(png);
    if (!small) {
        const Uint64 t0 = SDL_GetPerformanceCounter();
        auto msSince = [](Uint64 t) { return (SDL_GetPerformanceCounter() - t) * 1000.0 / static_cast<double>(SDL_GetPerformanceFrequency()); };
        if (!previewTarget_) previewTarget_ = SDL_CreateTexture(r_, kRenderTargetFormat, SDL_TEXTUREACCESS_TARGET,
                                                                ScreenLayout::kWorldW, ScreenLayout::kWorldH);
        if (!previewTarget_) { previewFailed_.insert(k); return false; }
        bool rendered = false;
        try {
            LevelViewer& pv = via ? *via : previewViewer();
            std::optional<prefetch::ShareScope> share;  // the focused card's Apply prefetch is copied, never used up
            if (&pv != &viewer_) share.emplace();
            syncPreviewViewer(pv);  // (inside the scope: setCharacter loads MarioSmall / MarioBig, which Apply may have asked for)
            rendered = pv.renderPreview(style, theme, previewTarget_);
        } catch (const std::exception& ex) {
            SDL_Log("theme picture %s / %s failed: %s", style.c_str(), theme.c_str(), ex.what());
        } catch (...) {
            SDL_Log("theme picture %s / %s failed", style.c_str(), theme.c_str());
        }
        if (!rendered) { previewFailed_.insert(k); return false; }
        drew = true;
        const double drawMs = msSince(t0);
        const Uint64 t1 = SDL_GetPerformanceCounter();
        SDL_Surface* full = SDL_CreateRGBSurfaceWithFormat(0, ScreenLayout::kWorldW, ScreenLayout::kWorldH, 32, SDL_PIXELFORMAT_ARGB8888);
        if (!preview::readPixels(r_, previewTarget_, full)) {
            SDL_FreeSurface(full);
            previewFailed_.insert(k);
            return false;
        }
        const double readMs = msSince(t1);
        small = SDL_CreateRGBSurfaceWithFormat(0, kPrevW, kPrevH, 32, SDL_PIXELFORMAT_ARGB8888);
        if (!small || SDL_BlitScaled(full, nullptr, small, nullptr) != 0) {
            SDL_FreeSurface(full);
            SDL_FreeSurface(small);
            previewFailed_.insert(k);
            return false;
        }
        SDL_FreeSurface(full);
        fs::create_directories(dir, ec);
        if (!cacheValid_[style]) {  // first picture of this style since the data changed: write the new fingerprint
            std::ofstream(dir / "hash.txt", std::ios::binary) << styleHash(style);
            cacheValid_[style] = true;
        }
        // The PNG is encoded and written on a worker thread (b6-pickerperf), into <theme>.png.tmp and then renamed, so a
        // decode never reads half a file. pollPreviewSaves counts it as on disk when it is done.
        const std::string pngName = png.string();
#ifdef __3DS__
        const bool saved = IMG_SavePNG(small, pngName.c_str()) == 0;  // (no worker threads for this on the 3DS)
        std::promise<int> p;
        p.set_value(saved ? 1 : 0);
        previewSaves_.push_back({style, theme, pngName, p.get_future()});
#else
        auto copy = std::unique_ptr<SDL_Surface, decltype(&SDL_FreeSurface)>(SDL_DuplicateSurface(small), SDL_FreeSurface);
        if (copy) {
            auto save = preview::start([copy = std::move(copy), pngName] {
                const std::string tmp = pngName + ".tmp";
                const bool ok = IMG_SavePNG(copy.get(), tmp.c_str()) == 0;
                std::error_code e;
                if (!ok) { fs::remove(tmp, e); return 0; }
                fs::remove(pngName, e);  // (MinGW's rename does not replace an existing file)
                e.clear();
                fs::rename(tmp, pngName, e);
                return e ? 2 : 1;  // 2: the old file is held open (a decode); pollPreviewSaves renames it later
            });
            if (save.valid()) previewSaves_.push_back({style, theme, pngName, std::move(save)});
            else if (!keep) previewFailed_.insert(k);
        } else if (!keep) {
            previewFailed_.insert(k);  // out of memory: the background pass does not try it again every frame
        }
#endif
        if (themeTiming()) themeLog("theme picture %s / %s: drawn %.1f ms, read back %.1f ms, total %.1f ms (PNG saved on a worker)", style.c_str(),
                 theme.c_str(), drawMs, readMs, msSince(t0));
    }
    if (keep || previews_.count(k)) {  // (a redraw replaces the stale texture even from the background pass)
        if (auto* texture = SDL_CreateTextureFromSurface(r_, small)) {
            if (auto old = previews_.find(k); old != previews_.end() && old->second) SDL_DestroyTexture(old->second);
            previews_[k] = texture;
            previewUsed_[k] = ticks_;
        } else previewFailed_.insert(k);
    }
    SDL_FreeSurface(small);
    return drew;
}

// One step of work per frame while the menu is open: the focused style's theme list, then missing pictures (cards
// first, then the style icons), then other styles' theme lists.
void Editor::tickThemeMenu() {
    if (themeStyles_.empty()) return;
    ++themeIdle_;
    // A negative hold counts down only after moving between styles. Parsing
    // an uncached list or starting a preview can otherwise block key repeats.
    // Entering the cards bypasses the delay, even on the very next tick.
    if (prefetchHold_ < 0) {
        if (!themeGrid_ && ++prefetchHold_ < 0) return;
        prefetchHold_ = 0;
    }
    if (!warm_.key.empty()) ++warm_.ticks;
    if (!previewFrame_.available(previewBudget_)) return;
    struct Timer {
        previewsched::FrameWork& frame;
        Uint64 start = SDL_GetPerformanceCounter();
        double toMs = 1000.0 / SDL_GetPerformanceFrequency();
        double elapsed() const { return (SDL_GetPerformanceCounter() - start) * toMs; }
        ~Timer() { frame.spentMs += elapsed(); }
    } timer{previewFrame_};
    auto spentMs = [&] { return previewFrame_.spentMs + timer.elapsed(); };
    const std::string& cur = themeStyles_[static_cast<size_t>(themeStyle_)];
    if (!styleThemes_.count(cur)) {
        styleThemes_[cur] = viewer_.previewThemes(cur);
        return;
    }
    // A card (or style) that keeps the focus for ~150 ms is probably about to be applied: its big pictures start decoding on
    // worker threads now (LevelViewer::prefetchStyle), so Apply only uploads them. Moving on replaces the request.
    std::string selectedKey;
    {
        const std::vector<std::string> shown = themeCards();
        std::string th;
        if (!shown.empty()) th = themeGrid_ ? shown[static_cast<size_t>(std::clamp(themeCard_, 0, static_cast<int>(shown.size()) - 1))] : shown.front();
        const std::string k = th.empty() ? std::string() : key(cur, th);
        selectedKey = k;
        if (k != prefetchFocus_) {
            prefetchFocus_ = k;
            prefetchHold_ = 0;
            prefetched_ = false;
        } else if (!k.empty() && !prefetched_ && ++prefetchHold_ >= 9) {
            prefetched_ = true;
            const std::string curStyle = viewer_.styleName().empty() ? "SMB" : viewer_.styleName();
            if (!(cur == curStyle && th == viewer_.themeName())) viewer_.prefetchStyle(cur, th);
        }
    }
    // Pictures: cards on screen (the focused style's) first, then other seen ones (style icons). A picture from its PNG
    // takes well under a millisecond, so those go on a 3 ms budget. A fresh drawing (sample stage + readback) is tens of
    // milliseconds, so it only starts while the player is not scrolling or typing (the shimmer keeps animating), and
    // never more than one per frame.
    trimPreviews();
    {  // b55: the spinner while theme pictures are made (b6-pickerperf: only ones on screen; not the idle fill's off-screen ones)
        bool waiting = !previewLoads_.empty();
        for (size_t i = 0; i < previewQueue_.size() && !waiting; ++i)
            waiting = previewSeen_.count(key(previewQueue_[i].first, previewQueue_[i].second)) > 0;
        syncPreviewWait(waiting);
    }
    for (auto it = previewLoads_.begin(); it != previewLoads_.end();) {  // decoded pictures: only the upload is here
        if (!previewFrame_.available(previewBudget_, timer.elapsed())) return;
        if (it->second.wait_for(std::chrono::seconds(0)) != std::future_status::ready) { ++it; continue; }
        const std::string k = it->first;
        SDL_Surface* sfc = preview::finish(it->second);
        it = previewLoads_.erase(it);
        if (!previewSeen_.count(k)) {
            // Scrolled out while decoding. Do not allocate a GPU texture just to evict it.
            if (sfc) SDL_FreeSurface(sfc);
            previewUnchecked_.erase(k);
            previewQueued_.erase(k);  // eligible for a fresh request when it scrolls back
            continue;
        }
        if (sfc) {
            if (auto* texture = SDL_CreateTextureFromSurface(r_, sfc)) {
                previews_[k] = texture;
                previewUsed_[k] = ticks_;
            } else previewFailed_.insert(k);
            SDL_FreeSurface(sfc);
        } else {  // the file went bad: make it again (on the main thread, like any new picture)
            previewRedraw_.insert(k);  // bypass the cached path even while the style hash is pending
            const size_t bar = k.find('|');
            previewQueue_.push_back({k.substr(0, bar), k.substr(bar + 1)});
            if (const auto st = k.substr(0, bar); previewOnDisk_.count(st)) previewOnDisk_[st].erase(k.substr(bar + 1));
        }
    }
    if (!previewFrame_.available(previewBudget_, timer.elapsed())) return;
    checkPreviews();
    // b6-pickerperf (previewsched, game/editor/PreviewSchedule.h): saved pictures decode on worker threads and never wait
    // behind one that must be drawn; a drawing first has its style's sheets decoded on the prefetch workers ("warm-up"),
    // then draws when they are ready, at most one per few frames and only with budget left in this frame.
    bool made = false;
    const char* did = "";
    bool drawCandidate = false;  // only the first picture to draw in the order is warmed / drawn
    std::vector<size_t> doneIdx;
    auto jobs = previewsched::order(previewQueue_, previewSeen_, cur, previewHeldStyle_, warm_.key);
    // Give the selected visible card the first slot without restarting a warm-up in progress.
    if (warm_.key.empty() && previewSeen_.count(selectedKey)) {
        const auto selected = std::find_if(jobs.begin(), jobs.end(), [&](size_t i) {
            return key(previewQueue_[i].first, previewQueue_[i].second) == selectedKey;
        });
        if (selected != jobs.end()) std::rotate(jobs.begin(), selected, selected + 1);
    }
    for (const size_t i : jobs) {
        const auto [style, theme] = previewQueue_[i];
        // b6-themespeed: a saved picture shows at once, even while its style's fingerprint is still being made on the worker
        // thread (checkPreviews draws it again if it turns out stale). Drawings wait for the fingerprint (never a walk here).
        const std::string k = key(style, theme);
        if (!previewSeen_.count(k)) {
            if (warm_.key == k) endWarmUp();
            previewQueued_.erase(k);
            doneIdx.push_back(i);
            continue;
        }
        if (!previewFrame_.available(previewBudget_, timer.elapsed())) break;
        const bool known = hashKnown(style), redraw = previewRedraw_.count(k) > 0;
        const bool cached = !redraw && (known ? previewOnDisk(style, theme) : pngExists(style, theme));
        if (!cached && drawCandidate) continue;
        previewsched::State st;
        st.idleTicks = previewFrame_.scrolling() ? 0 : themeIdle_;
        st.ticksSinceDraw = previewFrame_.framesSinceDraw;
        st.spentMs = spentMs();
        st.loadsInFlight = static_cast<int>(previewLoads_.size());
        st.savesInFlight = static_cast<int>(previewSaves_.size());
        st.warming = !cached && warm_.key == k;
        st.warmTicks = warm_.ticks;
        st.warmPending = st.warming ? prefetch::pending(warm_.files) : 0;
        st.drawnSinceRender = previewFrame_.drew;
        const previewsched::Step step = previewsched::decide(previewBudget_, st, {cached, known});
        if (!cached && known) drawCandidate = true;
        if (step == previewsched::Step::Stop) break;
        if (step == previewsched::Step::Skip) continue;
        if (step == previewsched::Step::Load) {  // a saved picture: decoded on a worker thread (vfs is thread-safe), uploaded in a later tick
            if (!known) previewUnchecked_.insert(k);
            const fs::path png = fs::path(saveDir_).parent_path() / "ThemePreviews" / style / (theme + ".png");
            auto load = preview::start([png] { return vfs::loadSurface(png); });
            if (!load.valid()) {
                // Keep this entry queued for the normal, budgeted drawing path.
                previewRedraw_.insert(k);
                continue;
            }
            previewLoads_[k] = std::move(load);
            doneIdx.push_back(i);
            made = true;
            did = "load";
            continue;
        }
        if (step == previewsched::Step::Warm) {  // its sheets decode on the prefetch workers; drawn in a later tick
            endWarmUp();
            warm_.key = k;
            warm_.files = previewViewer().previewSpriteFiles(style, theme);
            warm_.ticks = 0;
            prefetch::add(warm_.files);
            made = true;
            did = "warm";
            continue;
        }
        // Draw: the sheets are decoded (or the wait timed out); the UI thread sets the sample stage up and uploads them.
        if (themeTiming()) themeLog("theme picture %s / %s: %zu sheets warmed in %d ticks (%d still decoding)", style.c_str(), theme.c_str(),
                 warm_.files.size(), warm_.ticks, st.warmPending);
        doneIdx.push_back(i);
        makePreview(style, theme, true);
        previewHeldStyle_ = style;
        previewFrame_.drew = true;
        endWarmUp();
        made = true;
        did = "draw";
        break;  // (a drawing is the frame's one big piece of work)
    }
    std::sort(doneIdx.rbegin(), doneIdx.rend());
    for (const size_t i : doneIdx) previewQueue_.erase(previewQueue_.begin() + static_cast<std::ptrdiff_t>(i));
    // (previewSeen_ is cleared when the picker renders, Editor::renderUi, not here: with several ticks per frame the order
    // would flip between ticks)
    if (const double ms = spentMs(); ms >= 8.0 && themeTiming()) themeLog("theme menu: picture work took %.1f ms in one frame (%s)", ms, did);
    if (made || previewFrame_.scrolling() || spentMs() >= 2.0) return;
    {  // other styles' theme lists (their icons need the first theme): as many as fit in ~2 ms, not one per frame (b6-themespeed)
        // b6-pickerperf: only the styles the list shows (a list can cost a ThemeSettings parse, 25-50 ms; all 36 of them
        // were the stutter of the first second after opening). Scrolling the list brings the next ones.
        bool listed = false;
        const ThemeLayout tl = themeLayout(modern(), modern() && themeList_, static_cast<bool>(morePacks_));
        const size_t first = static_cast<size_t>(std::max(0, styleScroll_));
        const size_t last = std::min(themeStyles_.size(), first + static_cast<size_t>(std::max(1, tl.styles.h / kStyleRow)) + 1);
        for (size_t si = first; si < last; ++si)
            if (const std::string& s = themeStyles_[si]; !styleThemes_.count(s)) {
                const double before = spentMs();
                // Most sidebar entries only need a saved thumbnail. Keep the directory
                // scan and hash check in the frame budget, outside the render loop.
                if (!previewOnDisk_.count(s)) {
                    if (!hashKnown(s)) {
                        // A 3DS or a failed worker computes the hash synchronously.
                        if (spentMs() >= 2.0) return;
                        continue;
                    }
                    previewOnDisk(s, "");
                    if (themeTiming() && cachedIconTheme(s)) themeLog("theme menu: cached icon for %s", s.c_str());
                    if (spentMs() >= 2.0) return;
                }
                if (cachedIconTheme(s)) continue;
                // The viewer that will warm and draw this card can reuse the parsed settings.
                styleThemes_[s] = previewViewer().previewThemes(s);
                listed = true;
                if (const double ms = spentMs() - before; ms >= 8.0 && themeTiming())
                    themeLog("theme menu: %s's theme list took %.1f ms", s.c_str(), ms);
                if (spentMs() >= 2.0) return;
            }
        if (listed) return;
    }
}

LevelViewer& Editor::previewViewer() {
#ifdef __3DS__
    return viewer_;  // one sheet set in memory: the stage's viewer draws the sample stage (closeThemeMenu / the strip end it)
#else
    return ownPreviewViewer();
#endif
}

LevelViewer& Editor::ownPreviewViewer() {
    if (!previewViewer_) previewViewer_ = std::make_unique<LevelViewer>(r_, viewer_.dataDirs(), true);
    return *previewViewer_;
}

void Editor::releasePreviewViewer() {
#if defined(__3DS__) || defined(__WII__) || defined(__WIIU__) || defined(__ANDROID__)
    if (previewViewer_) {  // small memory: the sample stage's style sheets go when nothing draws pictures
        previewViewer_.reset();
        previewHeldStyle_.clear();
    }
#endif
}

void Editor::syncPreviewViewer(LevelViewer& pv) {
    if (&pv == &viewer_) return;
    pv.setHdTextures(viewer_.hdTextures());  // (takes effect at the sample stage's set-up)
    const std::string who = viewer_.chosenCharacter();
    if (pv.chosenCharacter() != who) pv.setCharacter(who);
}

void Editor::endWarmUp() {
    if (!warm_.files.empty()) prefetch::forget(warm_.files);  // sheets the drawing did not take (a guess that missed)
    warm_ = WarmUp{};
}

void Editor::pollPreviewSaves(bool wait) {
    for (auto it = previewSaves_.begin(); it != previewSaves_.end();) {
        bool ok = false;
        if (!it->renameLeft) {
            if (!wait && it->done.wait_for(std::chrono::seconds(0)) != std::future_status::ready) { ++it; continue; }
            const int r = preview::finish(it->done);
            ok = r == 1;
            it->renameLeft = r == 2;
        }
        if (it->renameLeft) {  // Windows: a reader (a decode of the old picture) had the file open; try again (5 s at most)
            std::error_code e;
            fs::remove(it->png, e);
            fs::rename(it->png + ".tmp", it->png, e);
            if (e && ++it->tries < 300 && !wait) { ++it; continue; }
            if (e && wait)
                for (int n = 0; n < 50 && e; ++n) {  // (exit / tests: a few short tries)
                    std::this_thread::sleep_for(std::chrono::milliseconds(10));
                    e.clear();
                    fs::remove(it->png, e);
                    fs::rename(it->png + ".tmp", it->png, e);
                }
            ok = !e;
            if (!ok) fs::remove(it->png + ".tmp", e);
        }
        const std::string k = key(it->style, it->theme);
        if (ok) {
            previewOnDisk_[it->style].insert(it->theme);
            pngNames_[it->style].insert(it->theme);
            stalePngs_[it->style].erase(it->theme);
        } else if (!previews_.count(k)) {
            previewFailed_.insert(k);  // could not write it: the background pass does not try it again every frame
        }
        it = previewSaves_.erase(it);
    }
}

void Editor::syncPreviewWait(bool open) {
    if (open && !previewWaitId_) previewWaitId_ = LoadingIndicator::get().begin("Loading previews");
    else if (!open && previewWaitId_) { LoadingIndicator::get().end(previewWaitId_); previewWaitId_ = 0; }
}

void Editor::tickBackgroundPreviews() {
    bgStep_ = "";
    if (bgDone_ || ++bgIdle_ < 90) return;  // 1.5 s without input
    if (bgStyles_.empty()) {
        bgStyles_ = viewer_.styleNames();
        const std::string cur = viewer_.styleName().empty() ? "SMB" : viewer_.styleName();
        if (auto it = std::find(bgStyles_.begin(), bgStyles_.end(), cur); it != bgStyles_.end()) std::rotate(bgStyles_.begin(), it, it + 1);  // the open style first
        if (bgStyles_.empty()) bgDone_ = true;
        return;
    }
    // One step per frame: a style's theme list, its hash check, making the hidden viewer, or one picture.
    while (bgNext_ < bgStyles_.size()) {
        const std::string& st = bgStyles_[bgNext_];
        if (!styleThemes_.count(st)) { bgStep_ = "themes"; styleThemes_[st] = viewer_.previewThemes(st); return; }
        if (!previewOnDisk_.count(st)) {  // hash (a folder walk, on the worker thread) + directory listing
            bgStep_ = "hash";
            if (hashKnown(st)) previewOnDisk(st, "");
            return;
        }
        auto saving = [&](const std::string& th) {  // its PNG is being written on a worker thread (pollPreviewSaves)
            for (const PendingSave& s : previewSaves_) if (s.style == st && s.theme == th) return true;
            return false;
        };
        for (const std::string& th : styleThemes_[st]) {
            // done already: failed, saved (or being saved), or made by the picker this run (makePreview returns at once for
            // those, so they must not be picked again every frame)
            if (previewFailed_.count(key(st, th)) || previews_.count(key(st, th)) || previewOnDisk(st, th) || saving(th)) continue;
            if (!previewViewer_) { bgStep_ = "viewer"; ownPreviewViewer(); return; }
            bgStep_ = "picture";
            makePreview(st, th, false, &ownPreviewViewer());  // saved as PNG, no texture kept (never the stage's viewer)
#ifndef __3DS__
            previewHeldStyle_ = st;
#endif
            return;
        }
        if (mode_ == Mode::Edit) releasePreviewViewer();  // small memory: the style is done, its sheets go
        ++bgNext_;
    }
    bgDone_ = true;
}

void Editor::handleThemeEvent(const SDL_Event& e) {
    if (e.type != SDL_MOUSEMOTION || e.motion.xrel || e.motion.yrel) {
        themeIdle_ = 0;
        previewFrame_.input();
    }
    const bool kitLook = modern();
    const ThemeLayout l = themeLayout(kitLook, kitLook && themeList_, static_cast<bool>(morePacks_));
    const int nStyles = static_cast<int>(themeStyles_.size());
    const std::string style = nStyles ? themeStyles_[static_cast<size_t>(themeStyle_)] : std::string();
    const std::vector<std::string> themes = themeCards();
    const int nThemes = static_cast<int>(themes.size());
    if (kitLook) {  // the header and the search field
        auto refilter = [&] { themeCard_ = themeScroll_ = 0; themeGrid_ = true; };
        if (e.type == SDL_TEXTINPUT && themeSearch_) {
            if (themeQuery_.size() < 40) themeQuery_ += e.text.text;
            refilter();
            return;
        }
        if (e.type == SDL_KEYDOWN) {
            const SDL_Keycode k = e.key.keysym.sym;
            if (k == SDLK_f && (SDL_GetModState() & KMOD_CTRL)) { setThemeSearch(true); return; }
            if (themeSearch_) {
                if (k == SDLK_BACKSPACE) {
                    if (!themeQuery_.empty()) {
                        while (!themeQuery_.empty() && (static_cast<unsigned char>(themeQuery_.back()) & 0xC0) == 0x80) themeQuery_.pop_back();
                        if (!themeQuery_.empty()) themeQuery_.pop_back();  // a whole UTF-8 character: continuation bytes, then the lead
                        refilter();
                    }
                    return;
                }
                if (k == SDLK_ESCAPE) {  // first Esc clears the search, the next stops typing
                    if (!themeQuery_.empty()) { themeQuery_.clear(); refilter(); }
                    else setThemeSearch(false);
                    return;
                }
                if (k == SDLK_RETURN || k == SDLK_KP_ENTER) {
                    setThemeSearch(false);
                    // Preserve theme filtering. An exact style search can also jump to another tab or a download.
                    if (!themeQuery_.empty() && !nThemes) {
                        const std::string query = lowerTheme(themeQuery_);
                        auto matches = [&](const std::string& id) {
                            return lowerTheme(id) == query || lowerTheme(StyleCatalog::fullName(id)) == query ||
                                   (id == "SMWVanilla" && (query == "smwfix" || query == "smw vanilla"));
                        };
                        auto jump = [&](int group, int installed, int missing) {
                            setThemeTab(group);
                            themeQuery_.clear();
                            themeCard_ = themeScroll_ = 0;
                            themeStyle_ = installed;
                            missingSel_ = missing;
                            themeGrid_ = missing < 0;
                            const int row = missing < 0 ? installed : static_cast<int>(themeStyles_.size()) + 1 + missing;
                            styleScroll_ = std::max(0, row - std::max(1, l.styles.h / kStyleRow) / 2);
                        };
                        for (int group = 0; group < ThemeGroupCount; ++group)
                            for (size_t i = 0; i < themeGroups_[group].size(); ++i)
                                if (matches(themeGroups_[group][i])) { jump(group, static_cast<int>(i), -1); return; }
                        for (size_t i = 0; i < themeMissing_.size(); ++i)
                            if (matches(themeMissing_[i].style) || lowerTheme(themeMissing_[i].title) == query) {
                                jump(BuiltInStyles, 0, static_cast<int>(i));
                                return;
                            }
                    }
                    themeGrid_ = missingSel_ < 0;
                    return;
                }
                if (k >= 32 && k < 127) return;  // letters arrive as text (z / x / space are not use / cancel here)
            }
        }
        if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
            const ThemeHeader h = themeHeader(l);
            const int x = e.button.x, y = e.button.y;
            if (h.search.contains(x, y)) { setThemeSearch(true); return; }
            if (h.grid.contains(x, y) || h.list.contains(x, y)) {
                const bool list = h.list.contains(x, y);
                if (list != themeList_) {
                    themeList_ = list;
                    const auto changed = themeLayout(true, themeList_, static_cast<bool>(morePacks_));
                    themeScroll_ = std::clamp(themeCard_ / changed.cols - changed.rows / 2, 0,
                                              std::max(0, (nThemes + changed.cols - 1) / changed.cols - changed.rows));
                    saveUiPrefs();
                    playSE(MenuSound::Move);
                }
                return;
            }
            if (h.close.contains(x, y)) { closeThemeMenu(); return; }
            if (l.more.w > 0 && l.more.contains(x, y) && morePacks_) {  // "Get more styles...": the Theme Packs screen
                closeThemeMenu();
                morePacks_();
                return;
            }

            setThemeSearch(false);  // a click anywhere else stops typing (the filter stays)
        }
    }
    auto pickStyle = [&](int i) {
        if (nStyles == 0) return;
        const bool fromMissing = missingSel_ >= 0;  // back from the "Not installed" group to an installed style
        missingSel_ = -1;
        if (i == themeStyle_ && !fromMissing) return;
        themeStyle_ = std::clamp(i, 0, nStyles - 1);
        prefetchHold_ = -14;  // just under a quarter second at 60 Hz
        themeCard_ = themeScroll_ = 0;
        if (themeStyle_ < styleScroll_) styleScroll_ = themeStyle_;
        const int visible = l.styles.h / kStyleRow;
        if (themeStyle_ >= styleScroll_ + visible) styleScroll_ = themeStyle_ - visible + 1;
        playSE(MenuSound::Move);
    };
    auto keepCardVisible = [&] {
        const int row = themeCard_ / l.cols;
        if (row < themeScroll_) themeScroll_ = row;
        if (row >= themeScroll_ + l.rows) themeScroll_ = row - l.rows + 1;
    };
    const int maxTheme = std::max(0, (nThemes + l.cols - 1) / l.cols - l.rows);
    // The list's rows: the installed styles, then (Styles tab) a "Not installed" header and the server's missing styles.
    const int nMissing = missingRows() ? static_cast<int>(themeMissing_.size()) : 0;
    const int maxStyle = std::max(0, nStyles + missingRows() - l.styles.h / kStyleRow);
    auto selectMissing = [&](int k) {
        if (nMissing == 0) return;
        missingSel_ = std::clamp(k, 0, nMissing - 1);
        themeGrid_ = false;
        const int row = nStyles + 1 + missingSel_, visible = l.styles.h / kStyleRow;
        if (row < styleScroll_) styleScroll_ = row;
        if (row >= styleScroll_ + visible) styleScroll_ = row - visible + 1;
        playSE(MenuSound::Move);
    };
    auto getMissing = [&] {  // the Download button / A on a not-installed row: the pack (and what it requires) downloads
        if (missingSel_ < 0 || missingSel_ >= nMissing) return;
        const MissingStyle& m = themeMissing_[static_cast<size_t>(missingSel_)];
        if (!getPack_ || m.restart || missingAsked_.count(m.packId)) return;
        // Marked only once it really started (review): with another download running the row stays offered, to retry.
        if (!getPack_(m.packId)) return;
        missingAsked_.insert(m.packId);
        playSE(MenuSound::Confirm);
    };
    if (e.type == SDL_MOUSEWHEEL) {  // the list under the mouse scrolls (else the one with the focus)
        const bool overStyles = l.styles.contains(mouseX_, mouseY_), overGrid = l.grid.contains(mouseX_, mouseY_);
        if (overGrid || (!overStyles && themeGrid_)) themeScroll_ = std::clamp(themeScroll_ - e.wheel.y, 0, maxTheme);
        else styleScroll_ = std::clamp(styleScroll_ - e.wheel.y * 2, 0, maxStyle);
        return;
    }
    // Scrollbars: press on the slim bar at a list's right edge and drag.
    auto barScroll = [&](int bar, int y) {
        const UiRect track = bar == 1 ? UiRect{0, l.styles.y, 0, (l.styles.h / kStyleRow) * kStyleRow} : UiRect{0, l.grid.y, 0, l.rows * (l.cardH + kCardGap)};
        const int maxv = bar == 1 ? maxStyle : maxTheme;
        const int v = track.h > 0 ? std::clamp((y - track.y) * (maxv + 1) / track.h, 0, maxv) : 0;
        if (bar == 1) styleScroll_ = v; else themeScroll_ = v;
    };
    if (e.type == SDL_MOUSEBUTTONUP) { themeBarDrag_ = 0; return; }
    if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
        const int x = e.button.x, y = e.button.y;
        for (int k = 0; k < ThemeGroupCount; ++k)
            if (themeTabHits_[k].w > 0 && themeTabHits_[k].contains(x, y)) { setThemeTab(k); return; }
        if (maxStyle > 0 && x >= l.styles.x + l.styles.w - 8 && x < l.styles.x + l.styles.w && l.styles.contains(x, y)) {
            themeBarDrag_ = 1; barScroll(1, y); return;
        }
        if (maxTheme > 0 && x >= l.grid.x + l.grid.w - 8 && x < l.grid.x + l.grid.w && l.grid.contains(x, y)) {
            themeBarDrag_ = 2; barScroll(2, y); return;
        }
    }
    if (e.type == SDL_MOUSEBUTTONDOWN) {
        const int x = e.button.x, y = e.button.y;
        if (!l.win.contains(x, y)) { closeThemeMenu(); return; }
        if (l.styles.contains(x, y)) {
            const int row = styleScroll_ + (y - l.styles.y) / kStyleRow;
            if (row > nStyles && row - nStyles - 1 < nMissing) { selectMissing(row - nStyles - 1); return; }
            if (row >= nStyles) return;  // the "Not installed" header, or below the list
            themeGrid_ = false;
            pickStyle(row);
            return;
        }
        if (missingSel_ >= 0) {  // a not-installed style: the card area is its Download panel
            if (l.getButton().contains(x, y)) getMissing();
            return;
        }
        if (kitLook && l.pane.w && nThemes && e.button.button == SDL_BUTTON_LEFT) {
            if (l.applyButton().contains(x, y)) {
                applyTheme(style, themes[static_cast<size_t>(std::clamp(themeCard_, 0, nThemes - 1))]);
                return;
            }
            for (const bool next : {false, true}) {
                if (!l.stepButton(next).contains(x, y)) continue;
                themeGrid_ = true;
                themeCard_ = (themeCard_ + (next ? 1 : nThemes - 1)) % nThemes;
                keepCardVisible();
                playSE(MenuSound::Move);
                return;
            }
        }
        if (const int k = l.hit(x, y); k >= 0) {
            const int i = themeScroll_ * l.cols + k;
            if (i < nThemes) {
                themeGrid_ = true;
                themeCard_ = i;
                applyTheme(style, themes[static_cast<size_t>(i)]);
            }
        }
        return;
    }
    if (e.type == SDL_MOUSEMOTION) {
        const int x = e.motion.x, y = e.motion.y;
        mouseX_ = x;
        mouseY_ = y;
        if (themeBarDrag_) { barScroll(themeBarDrag_, y); return; }
        if (missingSel_ >= 0) return;  // no cards shown (the Download panel)
        if (const int k = l.hit(x, y); k >= 0) {
            const int i = themeScroll_ * l.cols + k;
            if (i < nThemes) { themeGrid_ = true; themeCard_ = i; }
        }
        return;
    }
    if (e.type != SDL_KEYDOWN) return;
    if (missingSel_ >= 0) {  // a not-installed row has the focus: up / down walk the group, A downloads
        switch (e.key.keysym.sym) {
            case SDLK_UP:
                if (missingSel_ > 0) selectMissing(missingSel_ - 1);
                else if (nStyles > 0) pickStyle(nStyles - 1);  // no installed style above: the cursor stays on the first row
                return;
            case SDLK_DOWN: selectMissing(missingSel_ + 1); return;
            case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_z: case SDLK_SPACE: getMissing(); return;
            case SDLK_ESCAPE: case SDLK_x: case SDLK_PAGEUP: case SDLK_q: case SDLK_PAGEDOWN: case SDLK_e: break;  // as always
            default: return;
        }
    }
    if (e.key.keysym.sym == SDLK_DOWN && !themeGrid_ && themeStyle_ == nStyles - 1 && nMissing > 0) { selectMissing(0); return; }
    switch (e.key.keysym.sym) {
        case SDLK_ESCAPE: case SDLK_x: closeThemeMenu(); return;
        case SDLK_TAB: themeGrid_ = !themeGrid_; return;
        case SDLK_PAGEUP: case SDLK_q: stepThemeTab(-1); return;    // the tabs: pad LB / RB, Q / E
        case SDLK_PAGEDOWN: case SDLK_e: stepThemeTab(1); return;
        case SDLK_UP:
            if (!themeGrid_) pickStyle(themeStyle_ - 1);
            else if (themeCard_ >= l.cols) themeCard_ -= l.cols;
            break;
        case SDLK_DOWN:
            if (!themeGrid_) pickStyle(themeStyle_ + 1);
            else if (themeCard_ + l.cols < nThemes) themeCard_ += l.cols;
            break;
        case SDLK_LEFT:
            if (themeGrid_ && themeCard_ % l.cols == 0) themeGrid_ = false;
            else if (themeGrid_) --themeCard_;
            break;
        case SDLK_RIGHT:
            if (!themeGrid_) themeGrid_ = true;
            else if (themeCard_ + 1 < nThemes) ++themeCard_;
            break;
        case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_z: case SDLK_SPACE:
            if (!themeGrid_) { themeGrid_ = true; return; }
            // A fast Right, Enter can arrive during the style-scroll delay, before tickThemeMenu.
            // Resolve only the confirmed style, keeping scrolling and preview generation deferred.
            if (!style.empty() && !styleThemes_.count(style)) {
                styleThemes_[style] = viewer_.previewThemes(style);
                const auto ready = themeCards();
                if (themeCard_ >= 0 && themeCard_ < static_cast<int>(ready.size()))
                    applyTheme(style, ready[static_cast<size_t>(themeCard_)]);
            } else if (themeCard_ >= 0 && themeCard_ < nThemes) {
                applyTheme(style, themes[static_cast<size_t>(themeCard_)]);
            }
            return;
        default: return;
    }
    themeCard_ = std::clamp(themeCard_, 0, std::max(0, nThemes - 1));
    keepCardVisible();
    playSE(MenuSound::Move);
}

void Editor::drawThemeMenu() {
    const ThemeLayout l = themeLayout();
    const EditorLook& L = edlook::cur();
    const float sc = std::max(1.0f, screenLayout().uiScale);
    edlook::window(r_, skin_, l.win, "Style and theme");
    kit::beginScaled(r_, static_cast<float>(screenLayout().uiScale));
    drawThemeTabs(l.win.x + 82, l.win.x + l.win.w - 6, l.win.y + 2, true);
    kit::end(r_);
    const int shimmer = static_cast<int>(ticks_ % 40);
    auto loading = [&](SDL_FRect rc) {  // a soft light band moving across a picture that is not made yet
        edlook::fill(r_, {static_cast<int>(rc.x), static_cast<int>(rc.y), static_cast<int>(rc.w), static_cast<int>(rc.h)}, L.bg);
        const float bx = rc.x - rc.w / 3 + (rc.w + rc.w / 3) * shimmer / 40.0f;
        const float x0 = std::max(rc.x, bx), x1 = std::min(rc.x + rc.w, bx + rc.w / 3);
        if (x1 > x0) edlook::fill(r_, {static_cast<int>(x0), static_cast<int>(rc.y), static_cast<int>(x1 - x0), static_cast<int>(rc.h)}, L.hover);
    };
    // Snap to whole real pixels so nearest-neighbour pictures stay sharp.
    auto snap = [&](float v) { return std::floor(v * sc + 0.5f) / sc; };
    auto picture = [&](SDL_Texture* tex, SDL_FRect rc, const std::string& pictureStyle) {
        rc = {snap(rc.x), snap(rc.y), rc.w, rc.h};
        if (!tex) { loading(rc); return; }
        SDL_SetTextureScaleMode(tex, StyleCatalog::isHdStyle(viewer_.dataDirs(), pictureStyle) ? SDL_ScaleModeLinear : SDL_ScaleModeNearest);  // an HD style's preview is smooth (hd-ui-art)
        SDL_RenderCopyF(r_, tex, nullptr, &rc);
    };
    auto slimBar = [&](UiRect track, int first, int visible, int total) {  // a 3-unit rounded track and thumb
        if (total <= visible || total <= 0) return;
        edlook::fill(r_, {track.x + 1, track.y, 2, track.h}, L.border);
        const int th = std::max(10, track.h * visible / total), ty = track.y + (track.h - th) * first / std::max(1, total - visible);
        edlook::fill(r_, {track.x, ty, 4, th}, L.scrollbar);
    };

    // --- styles: icon, short code, full name ---
    const int visible = l.styles.h / kStyleRow;
    for (int i = 0; i < visible && styleScroll_ + i < static_cast<int>(themeStyles_.size()); ++i) {
        const int si = styleScroll_ + i;
        const std::string& st = themeStyles_[static_cast<size_t>(si)];
        const int y = l.styles.y + i * kStyleRow;
        const bool f = si == themeStyle_;
        const UiRect row{l.styles.x, y, l.styles.w - 8, kStyleRow - 2};
        if (f) edlook::fill(r_, row, themeGrid_ ? L.hover : L.accent);
        else if (row.contains(mouseX_, mouseY_)) edlook::fill(r_, row, L.hover);
        const float iw = static_cast<float>(kPrevW / 2) / sc, ih = static_cast<float>(kPrevH / 2) / sc;  // half-size picture
        const float iconW = std::min(iw, 34.0f), iconH = iconW * kPrevH / kPrevW;
        (void)ih;
        picture(styleIcon(st), {static_cast<float>(row.x + 3), y + (kStyleRow - 2 - iconH) / 2, iconW, iconH}, st);
        const unsigned on = f && !themeGrid_ ? edlook::accentText() : f ? edlook::focus() : edlook::text();
        const unsigned dim = f && !themeGrid_ ? edlook::accentText() : edlook::textDim();
        const int tx = row.x + 3 + static_cast<int>(iconW) + 6;
        std::string full = styleSubLine(st);
        std::string shown = StyleCatalog::displayName(st);
        const int textW = row.x + row.w - tx - 2;
        if (uiTextW(shown, 9) > textW && (st == "SML2DX" || st == "Gameboy sml"))
            shown = st == "SML2DX" ? "SML2 DX" : "SML v1.2";
        // A full name too long for the row (most "Super Mario ..." names) wraps onto the second line instead of being cut to
        // "Super Mario..." on every row (row 109); an official style's code line gives way to it.
        std::string second;
        if (uiTextW(shown, 9) > textW && !StyleCatalog::fanMade(st))
            if (const size_t sp = wrapAt(shown, [&](const std::string& s) { return uiTextW(s, 8) <= textW; }); sp != std::string::npos) {
                second = shown.substr(sp + 1);
                shown.resize(sp);
                full.clear();
            }
        if (!second.empty()) {
            while (second.size() > 3 && uiTextW(second, 8) > textW) second.pop_back();
            uiText(shown, tx, y + 2, on, BitmapFont::Align::Left, false, 8);
            uiText(second, tx, y + 12, on, BitmapFont::Align::Left, false, 8);
            continue;
        }
        while (shown.size() > 3 && uiTextW(shown, 9) > textW) shown.pop_back();
        uiText(shown, tx, y + (!full.empty() ? 2 : 7), on, BitmapFont::Align::Left, false, 9);
        if (!full.empty()) {
            std::string fn = full;
            while (fn.size() > 3 && uiTextW(fn, 7) > row.x + row.w - tx - 2) fn.pop_back();
            uiText(fn, tx, y + 12, dim, BitmapFont::Align::Left, false, 7);
        }
    }
    slimBar({l.styles.x + l.styles.w - 5, l.styles.y, 4, visible * kStyleRow}, styleScroll_, visible,
            static_cast<int>(themeStyles_.size()));
    edlook::fill(r_, {l.grid.x - 7, l.grid.y, 1, l.grid.h}, L.border);  // divider

    if (themeStyles_.empty()) return;
    const std::string& style = themeStyles_[static_cast<size_t>(themeStyle_)];
    const std::string curStyle = viewer_.styleName().empty() ? "SMB" : viewer_.styleName();
    auto found = styleThemes_.find(style);
    if (found == styleThemes_.end()) {
        uiText("Loading " + style + "...", l.grid.x + 4, l.grid.y + 4, edlook::textDim(), BitmapFont::Align::Left, false);
    } else {
        // --- theme cards: whole-pixel picture, Current badge, name in one or two lines (never cut) ---
        const auto& themes = found->second;
        for (int r = 0; r < l.rows; ++r)
            for (int c = 0; c < l.cols; ++c) {
                const int i = (themeScroll_ + r) * l.cols + c;
                if (i >= static_cast<int>(themes.size())) break;
                const UiRect card = l.card(c, r);
                const bool f = themeGrid_ && i == themeCard_;
                const bool hover = card.contains(mouseX_, mouseY_);
                const bool current = style == curStyle && themes[static_cast<size_t>(i)] == viewer_.themeName();
                if (f) edlook::fill(r_, {card.x - 2, card.y - 2, card.w + 4, card.h + 4}, L.accent, 0x50);  // glow
                edlook::fill(r_, card, f || hover ? L.hover : L.panelAlt);
                const float px = card.x + (card.w - l.picW) / 2.0f;
                picture(previewFor(style, themes[static_cast<size_t>(i)]), {px, card.y + 3.0f, l.picW, l.picH}, style);
                if (current) {
                    edlook::frame(r_, {static_cast<int>(px) - 1, card.y + 2, static_cast<int>(l.picW) + 2, static_cast<int>(l.picH) + 2}, L.selection);
                    const int bw = uiTextW("Current", 7) + 8;
                    edlook::fill(r_, {static_cast<int>(px) + 2, card.y + 5, bw, 10}, L.accent);
                    uiText("Current", static_cast<int>(px) + 6, card.y + 6, edlook::accentText(), BitmapFont::Align::Left, false, 7);
                }
                if (f) edlook::frame(r_, card, L.focus);
                // Name: friendly, centred, wrapped onto a second line at a space when it is too wide.
                const std::string name = friendlyTheme(themes[static_cast<size_t>(i)]);
                const int ny = card.y + 3 + static_cast<int>(l.picH) + 3, room = card.w - 6;
                const unsigned col = f ? edlook::focus() : edlook::text();
                int size = 9;
                if (uiTextW(name, size) > room) size = 8;
                if (uiTextW(name, size) <= room) {
                    uiText(name, card.x + card.w / 2, ny + 4, col, BitmapFont::Align::Center, false, size);
                } else {
                    size_t cut = name.size() / 2, best = std::string::npos;
                    for (size_t k = 0; k < name.size(); ++k)
                        if (name[k] == ' ' && (best == std::string::npos || (k > cut ? k - cut : cut - k) < (best > cut ? best - cut : cut - best))) best = k;
                    const std::string a = best == std::string::npos ? name : name.substr(0, best);
                    const std::string b = best == std::string::npos ? std::string() : name.substr(best + 1);
                    uiText(a, card.x + card.w / 2, ny, col, BitmapFont::Align::Center, false, 8);
                    uiText(b, card.x + card.w / 2, ny + 9, col, BitmapFont::Align::Center, false, 8);
                }
            }
        const int rows = (static_cast<int>(themes.size()) + l.cols - 1) / l.cols;
        slimBar({l.grid.x + l.grid.w - 5, l.grid.y, 4, l.rows * (l.cardH + kCardGap) - kCardGap}, themeScroll_, l.rows, rows);

        // --- preview pane: the focused theme, large ---
        if (l.pane.w > 0 && !themes.empty()) {
            const int fi = std::clamp(themeCard_, 0, static_cast<int>(themes.size()) - 1);
            const std::string& th = themes[static_cast<size_t>(fi)];
            edlook::fill(r_, {l.pane.x - 7, l.pane.y, 1, l.pane.h}, L.border);
            const float px = l.pane.x + (l.pane.w - l.paneW) / 2.0f;
            picture(previewFor(style, th), {px, static_cast<float>(l.pane.y + 2), l.paneW, l.paneH}, style);
            int y = l.pane.y + 2 + static_cast<int>(l.paneH) + 8;
            uiText(friendlyTheme(th), l.pane.x + 4, y, edlook::text(), BitmapFont::Align::Left, false, 10);
            y += 14;
            uiText(StyleCatalog::displayName(style), l.pane.x + 4, y, edlook::textDim(), BitmapFont::Align::Left, false, 8);
            y += 12;
            if (style == curStyle && th == viewer_.themeName()) {
                const int bw = uiTextW("Current theme", 8) + 10;
                edlook::fill(r_, {l.pane.x + 4, y, bw, 12}, L.accent);
                uiText("Current theme", l.pane.x + 9, y + 2, edlook::accentText(), BitmapFont::Align::Left, false, 8);
            } else {
                uiText(Prompt::pick("Enter or click: use it", "{OK}: use it"), l.pane.x + 4, y + 2, edlook::textDim(), BitmapFont::Align::Left, false, 8);
            }
        }
    }

    // --- key chips ---
    const std::pair<std::string, const char*> kChips[] = {
        {Prompt::move(), "pick"}, {Prompt::pick("Tab", "Left / Right"), "styles / themes"}, {Prompt::label(Prompt::Confirm), "use it"}, {Prompt::label(Prompt::Back), "cancel"}};
    int total = 0;
    for (const auto& [k, what] : kChips) total += uiTextW(k, 8) + 10 + 4 + uiTextW(what, 8) + 14;
    int x = l.win.x + (l.win.w - total) / 2;
    const int y = l.win.y + l.win.h - 18;
    for (const auto& [k, what] : kChips) {
        const int kw = uiTextW(k, 8) + 10;
        edlook::fill(r_, {x, y, kw, 12}, L.panelAlt);
        edlook::frame(r_, {x, y, kw, 12}, L.border);
        uiText(k, x + kw / 2, y + 2, edlook::text(), BitmapFont::Align::Center, false, 8);
        x += kw + 4;
        uiText(what, x, y + 2, edlook::textDim(), BitmapFont::Align::Left, false, 8);
        x += uiTextW(what, 8) + 14;
    }
}

// ---------------------------------------------------------------- the picker in the kit look (modern layout)

// Both picker skins use the same groups and hit targets. On small screens
// the tab strip takes the title's space, leaving search and Grid/List intact.
// Return true when the regular title must be hidden.
UiRect Editor::themePreviewControlForTests(int direction) const {
    const auto l = themeLayout(true, themeList_, static_cast<bool>(morePacks_));
    if (!l.pane.w) return {};
    return direction ? l.stepButton(direction > 0) : l.applyButton();
}

bool Editor::drawThemeTabs(int left, int right, int top, bool classic) {
    constexpr const char* names[] = {"Built-in", "Fan-made", "Experimental"};
    constexpr const char* compact[] = {"Built-in", "Fans", "Lab"};
    int ids[ThemeGroupCount], selected = 0, hover = -1;
    std::vector<kit::TabItem> items;
    for (int i = 0; i < ThemeGroupCount; ++i) {
        if (hasThemeGroup(i)) {
            const int slot = static_cast<int>(items.size());
            ids[slot] = i;
            if (themeGroup_ == i) selected = slot;
            if (themeTabHits_[i].contains(mouseX_, mouseY_)) hover = slot;
            items.push_back({names[i], kit::Icon::None});
        }
        themeTabHits_[i] = {};
    }
    if (items.size() < 2) return false;
    float width = kit::tabsWidth(items, 5.0f, false);
    if (width > right - left) {
        for (size_t i = 0; i < items.size(); ++i) items[i].label = compact[ids[i]];
        width = kit::tabsWidth(items, 5.0f, false);
    }
    const int titleW = 26 + static_cast<int>(std::ceil(kit::textW("Style and theme", 7, kit::Weight::Bold)));
    const bool hideTitle = !classic && width + titleW > right - left;
    const float x = classic ? right - width : static_cast<float>(left + (hideTitle ? 0 : titleW));
    const kit::FRect track{x, static_cast<float>(top), width, classic ? 12.0f : 14.0f};
    std::vector<kit::FRect> out;
    const auto tabId = anim::id(classic ? 0x7E5E0003u : 0x7E5E0002u, static_cast<uint32_t>(x));
    kit::tabs(r_, tabId, track, items, selected, hover, &out, 5.0f);
    for (size_t i = 0; i < out.size() && i < items.size(); ++i)
        themeTabHits_[ids[i]] = {static_cast<int>(out[i].x), static_cast<int>(out[i].y),
                                 static_cast<int>(std::ceil(out[i].w)), static_cast<int>(std::ceil(out[i].h))};
    return hideTitle;
}

void Editor::drawThemeKit() {
    kit::beginScaled(r_, static_cast<float>(screenLayout().uiScale));
    const ThemeLayout l = themeLayout(true, themeList_, static_cast<bool>(morePacks_));
    const ThemeHeader hd = themeHeader(l);
    const kit::Look& K = kit::look();
    const float sc = std::max(1.0f, screenLayout().uiScale);
    constexpr float kTxt = 6.0f, kSmall = 5.5f, kTiny = 5.0f;
    const float mx = static_cast<float>(mouseX_), my = static_cast<float>(mouseY_);
    kit::fill(r_, {0, 0, static_cast<float>(uiW()), static_cast<float>(uiH())}, K.bg);
    kit::window(r_, FR(l.win));

    // --- header: title, search, Grid / List, close ---
    if (!drawThemeTabs(l.win.x + 4, hd.search.x - 4, l.win.y + 4, false)) {
        kit::icon(r_, kit::Icon::Gallery, l.win.x + 11.0f, l.win.y + 11.0f, 8, K.accent, true);
        kit::textMid(r_, "Style and theme", l.win.x + 19.0f, l.win.y + 4.0f, 14, 7, K.text, kit::Align::Left, kit::Weight::Bold);
    }
    kit::searchField(r_, 0x7E5E0001u, FR(hd.search), themeQuery_, hd.search.w < 100 ? "Search" : "Styles or themes", themeSearch_,
                     hd.search.contains(mouseX_, mouseY_));
    auto viewSwitch = FR(hd.grid);
    viewSwitch.w += hd.list.w;
    kit::segmented(r_, anim::id(0x7E5E0010u, hd.grid.x), viewSwitch, viewOptions, themeList_ ? 1 : 0, nullptr, kTiny);
    kit::Interact closeState;
    closeState.hover = hd.close.contains(mouseX_, mouseY_);
    kit::iconButton(r_, 0x7E5E0011u, FR(hd.close), kit::Icon::Close, closeState);
    kit::divider(r_, l.win.x + 1.0f, l.win.y + 21.0f, l.win.w - 2.0f);

    const int shimmer = static_cast<int>(ticks_ % 40);
    auto snap = [&](float v) { return std::floor(v * sc + 0.5f) / sc; };
    auto picture = [&](SDL_Texture* tex, kit::FRect rc, const std::string& pictureStyle) {
        rc = {snap(rc.x), snap(rc.y), rc.w, rc.h};
        if (!tex) {  // not made yet: a soft light band sweeps across
            kit::fill(r_, rc, K.panelAlt);
            const float bx = rc.x - rc.w / 3 + (rc.w + rc.w / 3) * shimmer / 40.0f;
            const float x0 = std::max(rc.x, bx), x1 = std::min(rc.x + rc.w, bx + rc.w / 3);
            if (x1 > x0) kit::fill(r_, {x0, rc.y, x1 - x0, rc.h}, K.hover);
            return;
        }
        SDL_SetTextureScaleMode(tex, StyleCatalog::isHdStyle(viewer_.dataDirs(), pictureStyle) ? SDL_ScaleModeLinear : SDL_ScaleModeNearest);
        const SDL_FRect d{rc.x, rc.y, rc.w, rc.h};
        SDL_RenderCopyF(r_, tex, nullptr, &d);
    };
    auto slimBar = [&](float x, float y, float h, int first, int visible, int total) {
        if (total <= visible || total <= 0) return;
        kit::roundFill(r_, {x + 1, y, 2, h}, 1, K.border);
        const float th = std::max(10.0f, h * visible / total), ty = y + (h - th) * first / std::max(1, total - visible);
        kit::roundFill(r_, {x, ty, 4, th}, 2, K.textDim);
    };

    // --- styles: picture, short code, full name ---
    const int visible = l.styles.h / kStyleRow;
    const int nInstalled = static_cast<int>(themeStyles_.size()), nRows = nInstalled + missingRows();
    styleScroll_ = std::clamp(styleScroll_, 0, std::max(0, nRows - visible));
    const float sectionY = l.styles.y - 17.0f;
    auto section = [&](const UiRect& area, const std::string& title, const std::string& count) {
        const float room = area.w - kit::textW(count, kTiny, kit::Weight::Bold) - 14;
        kit::textMid(r_, kit::fit(title, kTxt, room, kit::Weight::Bold), area.x + 2.0f, sectionY, 15, kTxt,
                     K.textBright, kit::Align::Left, kit::Weight::Bold);
        kit::textMid(r_, count, area.x + area.w - 8.0f, sectionY, 15, kTiny, K.textDim, kit::Align::Right, kit::Weight::Bold);
    };
    section(l.styles, "Game styles", std::to_string(nInstalled));
    // Not-installed rows: the pack's own title and its server picture (Theme Packs' cache), else the style name / a cloud.
    auto missingName = [](const MissingStyle& m) { return m.title.empty() ? StyleCatalog::displayName(m.style) : m.title; };
    auto missingIcon = [&](const MissingStyle& m) -> SDL_Texture* {
        if (m.iconPath.empty()) return nullptr;
        auto it = missingIcons_.find(m.iconPath);
        if (it == missingIcons_.end()) it = missingIcons_.emplace(m.iconPath, IMG_LoadTexture(r_, m.iconPath.c_str())).first;
        return it->second;
    };
    auto drawMissingIcon = [&](const MissingStyle& m, kit::FRect box, kit::Argb cloud, float cloudSize) {
        if (SDL_Texture* tex = missingIcon(m)) {
            int tw = 0, th = 0;
            SDL_QueryTexture(tex, nullptr, nullptr, &tw, &th);
            const float s = std::min(box.w / std::max(1, tw), box.h / std::max(1, th));
            const SDL_FRect d{box.x + (box.w - tw * s) / 2, box.y + (box.h - th * s) / 2, tw * s, th * s};
            SDL_SetTextureScaleMode(tex, SDL_ScaleModeNearest);  // server icons are pixel art
            SDL_RenderCopyF(r_, tex, nullptr, &d);
        } else {
            kit::icon(r_, kit::Icon::Cloud, box.x + box.w / 2, box.y + box.h / 2, cloudSize, cloud, true);
        }
    };
    for (int i = 0; i < visible && styleScroll_ + i < nRows; ++i) {
        const int si = styleScroll_ + i;
        const float y = static_cast<float>(l.styles.y + i * kStyleRow);
        if (si == nInstalled) {  // Beta 7: the "Not installed" header (the server's styles this copy lacks follow)
            kit::divider(r_, static_cast<float>(l.styles.x), y + 6.0f, l.styles.w - 8.0f, false);
            kit::text(r_, "Not installed", l.styles.x + 4.0f, y + 10.0f, kTiny, K.textDim, kit::Align::Left, kit::Weight::Bold);
            continue;
        }
        if (si > nInstalled) {  // a not-installed style: cloud, its name, "Theme Pack - 90.4 MB"
            const int k = si - nInstalled - 1;
            const MissingStyle& m = themeMissing_[static_cast<size_t>(k)];
            const kit::FRect row{static_cast<float>(l.styles.x), y, l.styles.w - 8.0f, kStyleRow - 2.0f};
            const bool f = k == missingSel_, hot = row.contains(mx, my);
            if (f) kit::roundFill(r_, row, kit::rCard, K.accent);
            else if (hot) kit::roundFill(r_, row, kit::rCard, kit::withAlpha(K.hover, 0.6f));
            const kit::Argb on = f ? K.accentText : K.textDim, dim = f ? kit::withAlpha(K.accentText, 0.8f) : K.textDim;
            drawMissingIcon(m, {row.x + 4, y + 2, 34.0f, row.h - 4}, f ? K.accentText : K.textDim, 8);
            const float tx = row.x + 43.0f, textW = row.x + row.w - tx - 3;
            kit::text(r_, kit::fit(missingName(m), kTxt, textW, kit::Weight::Bold), tx, y + 2.5f, kTxt, on, kit::Align::Left, kit::Weight::Bold);
            const std::string sub = m.restart                       ? std::string("Installed - restart to use")
                                    : missingAsked_.count(m.packId) ? std::string("Downloading...")
                                    : !m.size.empty()               ? "Theme Pack - " + m.size
                                                                    : std::string("Theme Pack");
            kit::text(r_, kit::fit(sub, kTiny, textW), tx, y + 11.5f, kTiny, dim);
            continue;
        }
        const std::string& st = themeStyles_[static_cast<size_t>(si)];
        const bool f = si == themeStyle_ && missingSel_ < 0;
        const kit::FRect row{static_cast<float>(l.styles.x), y, l.styles.w - 8.0f, kStyleRow - 2.0f};
        const bool hot = row.contains(mx, my);
        if (f && !themeGrid_) kit::roundFill(r_, row, kit::rCard, K.accent);
        else if (f) {
            kit::roundFill(r_, row, kit::rCard, kit::mix(K.panel, K.accent, 0.24f));
            kit::roundFrame(r_, row, kit::rCard, 0.75f, K.accent);
            kit::roundFill(r_, {row.x, row.y + 3, 2, row.h - 6}, 1, K.accent);
        } else if (hot) kit::roundFill(r_, row, kit::rCard, kit::withAlpha(K.hover, 0.6f));
        const float iconW = l.styles.w < 120 ? 25.0f : 34.0f, iconH = iconW * kPrevH / kPrevW;
        const kit::FRect pic{row.x + 4, y + (row.h - iconH) / 2, iconW, iconH};
        picture(styleIcon(st), pic, st);
        kit::roundFrame(r_, pic, 1, 0.5f, kit::withAlpha(K.border, 0.8f));
        if (const auto known = styleThemes_.find(st); known != styleThemes_.end()) news_.meet("a:" + st, known->second);
        if (news_.isNew("s:" + st)) newTag("s:" + st, pic, hot || f);
        else if (news_.anyNew("a:" + st + "/")) kit::dot(r_, pic.x + pic.w - 1, pic.y + 1, 1.8f);  // a new area in this style
        const kit::Argb on = f && !themeGrid_ ? K.accentText : K.text;
        const kit::Argb dim = f && !themeGrid_ ? kit::withAlpha(K.accentText, 0.8f) : K.textDim;
        const float tx = pic.x + iconW + 5;
        const float textW = row.x + row.w - tx - 3;
        std::string name = StyleCatalog::displayName(st);
        if ((st == "SML2DX" || st == "Gameboy sml") && kit::textW(name, kTxt, kit::Weight::Bold) > textW)
            name = st == "SML2DX" ? "SML2 DX" : "SML v1.2";
        if (l.styles.w < 120 && !StyleCatalog::fanMade(st) && st != name) {
            kit::textMid(r_, kit::fit(st, kTxt, textW, kit::Weight::Bold), tx, y, row.h, kTxt, on, kit::Align::Left, kit::Weight::Bold);
            continue;
        }
        // Too long for one line (row 109): the full name wraps over both lines (bold, then regular) instead of "Super Mario...".
        if (kit::textW(name, kTxt, kit::Weight::Bold) > textW && !StyleCatalog::fanMade(st))
            if (const size_t sp = wrapAt(name, [&](const std::string& s) { return kit::textW(s, kTxt, kit::Weight::Bold) <= textW; });
                sp != std::string::npos) {
                kit::text(r_, kit::fit(name.substr(0, sp), kTxt, textW, kit::Weight::Bold), tx, y + 2.5f, kTxt, on, kit::Align::Left, kit::Weight::Bold);
                kit::text(r_, kit::fit(name.substr(sp + 1), kTxt, textW), tx, y + 11.5f, kTxt, on, kit::Align::Left);
                continue;
            }
        const std::string shown = kit::fit(name, kTxt, textW, kit::Weight::Bold);
        const std::string sub = styleSubLine(st);
        if (!sub.empty()) {
            kit::text(r_, shown, tx, y + 2.5f, kTxt, on, kit::Align::Left, kit::Weight::Bold);
            kit::text(r_, kit::fit(sub, kTiny, row.x + row.w - tx - 3), tx, y + 11.5f, kTiny, dim);
        } else {
            kit::textMid(r_, shown, tx, y, row.h, kTxt, on, kit::Align::Left, kit::Weight::Bold);
        }
    }
    slimBar(l.styles.x + l.styles.w - 5.0f, static_cast<float>(l.styles.y), static_cast<float>(visible * kStyleRow), styleScroll_, visible,
            nRows);
    if (l.more.w > 0) {  // Beta 7: styles are Theme Packs; this opens that screen (plan section 6, "Get more styles...")
        const kit::FRect b = FR(l.more);
        const bool hot = b.contains(mx, my);
        kit::roundFill(r_, b, kit::rSmall, hot ? K.hover : K.button);
        kit::icon(r_, kit::Icon::Cloud, b.x + 8.0f, b.y + b.h / 2.0f, 6, K.accent, true);
        kit::textMid(r_, kit::fit("Get more styles...", kTiny, b.w - 18), b.x + 15.0f, b.y, b.h, kTiny, K.text, kit::Align::Left,
                     kit::Weight::Bold);
    }
    kit::divider(r_, l.grid.x - 7.0f, static_cast<float>(l.grid.y), 0, true, static_cast<float>(l.grid.h));

    if (missingSel_ >= 0 && missingSel_ < static_cast<int>(themeMissing_.size())) {
        // A not-installed style: what it is and one Download button (the pack and what it requires; a message says when
        // it is ready, and a new style needs a restart like any installed pack).
        const MissingStyle& m = themeMissing_[static_cast<size_t>(missingSel_)];
        const float cx = l.grid.x + l.grid.w / 2.0f, cy = l.grid.y + l.grid.h / 2.0f;
        const bool asked = missingAsked_.count(m.packId) > 0;
        const float iconH = std::clamp(l.grid.h / 2.0f - 32, 0.0f, 48.0f);
        if (iconH >= 12) drawMissingIcon(m, {cx - iconH * 2 / 3, cy - 30 - iconH, iconH * 4 / 3, iconH}, K.accent, 14);
        kit::textMid(r_, kit::fit(missingName(m), kTxt, l.grid.w - 4.0f, kit::Weight::Bold), cx, cy - 24.0f, 14, kTxt, K.text, kit::Align::Center, kit::Weight::Bold);
        const char* line = m.restart ? "Installed. Restart the game to use it."
                           : asked   ? "Downloading... a message says when it is ready."
                                     : "Not installed. It is a free Theme Pack.";
        kit::textMid(r_, line, cx, cy - 10.0f, 12, kTiny, K.textDim, kit::Align::Center);
        if (!asked && !m.restart) {
            const kit::FRect b = FR(l.getButton());
            kit::Interact st;
            st.hover = b.contains(mx, my);
            st.focused = true;
            kit::button(r_, 0x7E5E00A0u, b, m.size.empty() ? std::string("Download") : "Download (" + m.size + ")", true, st, kit::Icon::Cloud,
                        kTiny);
        }
    } else if (!themeStyles_.empty()) {
        const std::string& style = themeStyles_[static_cast<size_t>(themeStyle_)];
        const std::string curStyle = viewer_.styleName().empty() ? "SMB" : viewer_.styleName();
        const std::vector<std::string> themes = themeCards();
        const int focusedIndex = themes.empty() ? -1 : std::clamp(themeCard_, 0, static_cast<int>(themes.size()) - 1);
        section(l.grid, StyleCatalog::displayName(style), styleThemes_.count(style)
                    ? std::to_string(themes.size()) + (themes.size() == 1 ? " theme" : " themes") : "");
        if (!styleThemes_.count(style)) {
            kit::text(r_, "Loading " + style + "...", l.grid.x + 4.0f, l.grid.y + 4.0f, kTxt, K.textDim);
        } else if (themes.empty()) {
            kit::textMid(r_, kit::fit("No themes match \"" + themeQuery_ + "\"", kTxt, l.grid.w - 4.0f), l.grid.x + l.grid.w / 2.0f, static_cast<float>(l.grid.y), 40, kTxt,
                         K.textDim, kit::Align::Center);
            kit::textMid(r_, themeSearch_ ? "Enter to find a style by name" : "Clear search to see all themes", l.grid.x + l.grid.w / 2.0f, l.grid.y + 14.0f, 40, kTiny, K.textDim, kit::Align::Center);
        } else {
            for (int r = 0; r < l.rows; ++r)
                for (int col = 0; col < l.cols; ++col) {
                    const int i = (themeScroll_ + r) * l.cols + col;
                    if (i >= static_cast<int>(themes.size())) break;
                    const std::string& th = themes[static_cast<size_t>(i)];
                    const kit::FRect card = FR(l.card(col, r));
                    const bool f = themeGrid_ && i == focusedIndex;
                    const bool hot = card.contains(mx, my);
                    const bool current = style == curStyle && th == viewer_.themeName();
                    const std::string name = friendlyTheme(th);
                    if (!themeList_) kit::shadow(r_, card, kit::rCard, f || hot ? 2 : 1);
                    kit::roundFill(r_, card, kit::rCard, f || hot ? K.hover : themeList_ ? K.panel : K.panelAlt);
                    if (themeList_) {  // row: picture, name, style, Current
                        const kit::FRect pic{card.x + 3, card.y + (card.h - l.picH) / 2, l.picW, l.picH};
                        picture(previewFor(style, th), pic, style);
                        newTag("a:" + style + "/" + th, pic, hot || f);
                        const float tx = pic.x + pic.w + 6;
                        const float textRoom = card.x + card.w - tx - (current ? kit::textW("Current", kTiny, kit::Weight::Bold) + 16 : 4);
                        const std::string title = kit::fit(name, kTxt, textRoom, kit::Weight::Bold);
                        std::string bare = lowerTheme(name);  // the folder name only when it says something the name does not
                        bare.erase(std::remove(bare.begin(), bare.end(), ' '), bare.end());
                        if (bare == lowerTheme(th)) {
                            kit::textMid(r_, title, tx, card.y, card.h, kTxt, f ? K.textBright : K.text, kit::Align::Left, kit::Weight::Bold);
                        } else {
                            kit::text(r_, title, tx, card.y + 2.5f, kTxt, f ? K.textBright : K.text, kit::Align::Left, kit::Weight::Bold);
                            kit::text(r_, kit::fit(th, kTiny, textRoom), tx, card.y + 10.5f, kTiny, K.textDim);
                        }
                        if (current) {
                            const float bw = kit::textW("Current", kTiny, kit::Weight::Bold) + 6;
                            kit::badge(r_, {card.x + card.w - bw - 4, card.y + (card.h - 9) / 2, bw, 9}, "Current", K.accent, K.accentText);
                        }
                    } else {  // card: scene, status, then one or two lines of text
                        const float px = card.x + (card.w - l.picW) / 2.0f;
                        const kit::FRect pic{px, card.y + 3.0f, l.picW, l.picH};
                        picture(previewFor(style, th), pic, style);
                        if (!current) newTag("a:" + style + "/" + th, pic, hot || f);
                        else news_.seen("a:" + style + "/" + th);
                        if (current) {
                            kit::roundFrame(r_, pic, 1, 1, K.accent, 0.5f);
                            const float bw = kit::textW("Current", kTiny, kit::Weight::Bold) + 6;
                            kit::badge(r_, {pic.x + 2, pic.y + 2, bw, 9}, "Current", K.accent, K.accentText);
                        }
                        const float below = card.y + card.h - (pic.y + pic.h), room = card.w - 6;
                        const float ny = pic.y + pic.h + std::max(2.0f, (below - 16) / 2);  // the name centred under the picture
                        const kit::Argb ink = f ? K.textBright : K.text;
                        if (kit::textW(name, kSmall, kit::Weight::Bold) <= room) {
                            kit::text(r_, name, card.x + card.w / 2, pic.y + pic.h + std::max(2.0f, (below - 8) / 2), kSmall, ink,
                                      kit::Align::Center, kit::Weight::Bold);
                        } else {  // wrap at the space nearest the middle (never cut)
                            size_t cut = name.size() / 2, best = std::string::npos;
                            for (size_t k = 0; k < name.size(); ++k)
                                if (name[k] == ' ' && (best == std::string::npos || (k > cut ? k - cut : cut - k) < (best > cut ? best - cut : cut - best))) best = k;
                            const std::string a = best == std::string::npos ? name : name.substr(0, best);
                            const std::string b = best == std::string::npos ? std::string() : name.substr(best + 1);
                            kit::text(r_, kit::fit(a, kTiny, room, kit::Weight::Bold), card.x + card.w / 2, ny, kTiny, ink, kit::Align::Center, kit::Weight::Bold);
                            kit::text(r_, kit::fit(b, kTiny, room, kit::Weight::Bold), card.x + card.w / 2, ny + 8, kTiny, ink, kit::Align::Center, kit::Weight::Bold);
                        }
                    }
                    if (f) kit::focusRing(r_, card, kit::rCard);
                }
            const int rows = (static_cast<int>(themes.size()) + l.cols - 1) / l.cols;
            slimBar(l.grid.x + l.grid.w - 5.0f, static_cast<float>(l.grid.y), static_cast<float>(l.rows * (l.cardH + kCardGap) - kCardGap),
                    themeScroll_, l.rows, rows);

            // --- preview pane: the focused theme, large ---
            if (l.pane.w > 0) {
                const int fi = focusedIndex;
                const std::string& th = themes[static_cast<size_t>(fi)];
                const bool current = style == curStyle && th == viewer_.themeName();
                kit::textMid(r_, "Preview   " + std::to_string(fi + 1) + " / " + std::to_string(themes.size()),
                             l.pane.x + l.pane.w / 2.0f, sectionY, 15, kTxt, K.textBright, kit::Align::Center, kit::Weight::Bold);
                for (const bool next : {false, true}) {
                    const auto step = FR(l.stepButton(next));
                    kit::Interact st;
                    st.hover = step.contains(mx, my);
                    kit::iconButton(r_, next ? 0x7E5E0013u : 0x7E5E0012u, step.inset(1, 0),
                                    next ? kit::Icon::Right : kit::Icon::Left, st);
                }
                const auto apply = FR(l.applyButton());
                const kit::FRect details{static_cast<float>(l.pane.x), static_cast<float>(l.pane.y),
                                         static_cast<float>(l.pane.w), apply.b() + 5 - l.pane.y};
                kit::roundFill(r_, details, kit::rCard, K.panelAlt);
                kit::roundFrame(r_, details, kit::rCard, 0.5f, K.border);
                const float px = l.pane.x + (l.pane.w - l.paneW) / 2.0f;
                const kit::FRect big{px, l.pane.y + 5.0f, l.paneW, l.paneH};
                picture(previewFor(style, th), big, style);
                float y = big.y + big.h + 7;
                kit::text(r_, kit::fit(friendlyTheme(th), 8, l.pane.w - 12.0f, kit::Weight::Bold), l.pane.x + 6.0f, y, 8, K.textBright, kit::Align::Left,
                          kit::Weight::Bold);
                y += 12;
                kit::text(r_, kit::fit(StyleCatalog::displayName(style), kSmall, l.pane.w - 12.0f), l.pane.x + 6.0f, y, kSmall, K.textDim);
                kit::Interact state;
                state.hover = apply.contains(mx, my);
                kit::button(r_, 0x7E5E00A1u, apply, current ? "Keep current theme" : "Apply theme", true, state, kit::Icon::Check, kTxt);
            }
        }
    }

    // --- key chips ---
    std::vector<std::string> kChips = {Prompt::fmt("{MOVE}  pick"), Prompt::pick("Tab  styles / themes", "Left / Right  styles / themes"),
                                       Prompt::fmt("{OK}  use it"), Prompt::fmt("{BACK}  close")};
    int groups = 0;
    for (int i = 0; i < ThemeGroupCount; ++i) groups += hasThemeGroup(i);
    if (groups > 1) kChips.insert(kChips.begin() + 2, Prompt::pick("Q / E  tabs", "LB / RB  tabs"));
    auto chipsWidth = [&] {
        float total = -4;
        for (const auto& ch : kChips) total += kit::textW(ch, 13.0f / 3, kit::Weight::Bold) + 12;
        return total;
    };
    if (!PadPrompts::active && chipsWidth() + 60 < l.win.w) kChips.insert(kChips.begin() + 2, "Ctrl+F  search");
    if (chipsWidth() > l.win.w - 8) kChips[1] = Prompt::pick("Tab  switch", "L / R  switch");
    if (chipsWidth() > l.win.w - 8) kChips.erase(kChips.begin());
    float x = l.win.x + (l.win.w - chipsWidth()) / 2;
    for (const std::string& ch : kChips) x += kit::chip(r_, x, l.win.y + l.win.h - 16.0f, ch) + 4;

    // Background editor notices expire behind this modal without covering the picker controls.
    if (toasts_.size()) toasts_.update(anim::lastDt());
    kit::end(r_);
}

// ---------------------------------------------------------------- style switch sweep (ours)

// Keeps a copy of the world as drawn, so a style change can wipe from the old look to the new one.
void Editor::captureFrame() {
    SDL_Texture* target = SDL_GetRenderTarget(r_);
    if (!target) return;  // no world target (tests): no effect
    int w = 0, h = 0, lw = 0, lh = 0;
    SDL_QueryTexture(target, nullptr, nullptr, &w, &h);
    if (lastFrame_) SDL_QueryTexture(lastFrame_, nullptr, nullptr, &lw, &lh);
    if (!lastFrame_ || lw != w || lh != h) {
        if (lastFrame_) SDL_DestroyTexture(lastFrame_);
        lastFrame_ = SDL_CreateTexture(r_, kRenderTargetFormat, SDL_TEXTUREACCESS_TARGET, w, h);
        if (!lastFrame_) return;
    }
    float sx = 1, sy = 1;
    SDL_RenderGetScale(r_, &sx, &sy);
    SDL_SetRenderTarget(r_, lastFrame_);
    SDL_RenderSetScale(r_, 1, 1);
    SDL_RenderCopy(r_, target, nullptr, nullptr);
    SDL_SetRenderTarget(r_, target);
    SDL_RenderSetScale(r_, sx, sy);
}

void Editor::startSwitchFx() {
    if (reduceMotion_ || !lastFrame_) return;
    std::swap(fxFrame_, lastFrame_);  // the old look; lastFrame_ is refilled after the sweep
    fxTicks_ = kFxTicks;
    playSE(MenuSound::Confirm);
}

// Left to right, the old picture gives way column by column (eased), with a bright line and a few sparkles on the
// wave front.
void Editor::drawSwitchFx() {
    if (!fxFrame_) return;
    const int ww = screenLayout().worldW, wh = screenLayout().worldH;
    const double t = 1.0 - static_cast<double>(fxTicks_) / kFxTicks;
    const double eased = t * t * (3 - 2 * t);
    const int front = static_cast<int>(eased * (ww + 8));
    int tw = 0, th = 0;
    SDL_QueryTexture(fxFrame_, nullptr, nullptr, &tw, &th);
    if (front < ww && tw > 0) {
        const double k = static_cast<double>(tw) / ww;
        SDL_Rect src{static_cast<int>(front * k), 0, tw - static_cast<int>(front * k), th};
        SDL_Rect dst{front, 0, ww - front, wh};
        SDL_RenderCopy(r_, fxFrame_, &src, &dst);
    }
    SDL_SetRenderDrawBlendMode(r_, SDL_BLENDMODE_BLEND);
    fillRect(r_, {front - 2, 0, 3, wh}, 0xFF, 0xFF, 0xFF, 0xC0);
    fillRect(r_, {front - 6, 0, 4, wh}, 0xFF, 0xF0, 0xA0, 0x50);
    for (int i = 0; i < 10; ++i) {  // sparkles: fixed rows, flickering with the frame
        const int y = (i * 53 + static_cast<int>(ticks_) * 7) % std::max(1, wh);
        if ((i + ticks_ / 2) % 3 == 0) continue;
        fillRect(r_, {front - 1 + (i % 3) - 1, y, 2, 2}, 0xFF, 0xFF, 0xFF, 0xFF);
    }
}

}  // namespace mvr
