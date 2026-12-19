// Theme Packs (Beta 7, Anthony Dec 14): every pack on themes.antonretro.com, one row each (the 164 costumes are 164
// packs, never bundled), with check marks, Select all, Install all and "12 / 168 installed". The list is fetched on a
// worker thread; installs go through the app's PackFetch (signed list, sha256, mounted as each arrives).
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"

#include <algorithm>
#include <filesystem>
#include <thread>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#endif

#include "engine/platform/GamePad.h"
#include "engine/platform/FileDialog.h"
#include "engine/platform/Relaunch.h"
#include "engine/platform/Vfs.h"
#include "engine/ui/Lang.h"
#include "game/packs/PackDownload.h"
#include "game/packs/PackMount.h"

namespace mvr::screens {

namespace fs = std::filesystem;

void ThemePacks::startList() {
    a.themePacksScreen.open();
    auto st = list_;
    {
        std::lock_guard<std::mutex> lock(st->mu);
        st->ready = false;
    }
    // Installed now: every pack the start-up scan found, plus what was downloaded since (on disk in a ThemePacks folder).
    // Beta 7 review: installed = in use AND current against the signed list (an older version shows "Update"); a file
    // merely on disk (broken, too new for this game) is not "installed".
    const packs::InstalledVersions installed = a.packFetch.installedVersions();
    const std::vector<fs::path> dirs = packs::themePacksDirs();
    std::vector<ThemePackRow> local;  // in use and installed from a .mvrpack file (main thread: lastMount is not shared)
    for (const packs::Installed& p : packs::lastMount().packs) {
        if (!p.usable() || !p.isPak) continue;
        const bool fromFile = packs::installedFromFile(p.path);
        if (!fromFile && p.manifest.kind != packs::Kind::Style) continue;
        ThemePackRow r;
        r.id = p.manifest.id;
        r.kind = packs::kindName(p.manifest.kind);
        r.name = p.manifest.name.empty() ? p.manifest.id : p.manifest.name;
        if (r.id == "SMWVanilla" && r.name == r.id) r.name = "SMW Vanilla (SMWFix)";
        r.description = p.manifest.description;
        r.size = static_cast<uint64_t>(p.bytes);
        r.installed = true;
        r.fromFile = fromFile;
        local.push_back(std::move(r));
    }
    // An installed pack's "notice" (Mario Core: the Nintendo trademark notice) ends its info text, in the UI language.
    std::vector<std::pair<std::string, std::string>> notices;
    for (const packs::Installed& p : packs::lastMount().packs)
        if (const std::string n = p.usable() ? packs::noticeFor(p.manifest, lang::current()) : std::string(); !n.empty())
            notices.emplace_back(p.manifest.id, n);
    for (ThemePackRow& r : local)
        for (const auto& [id, n] : notices)
            if (id == r.id) r.description += (r.description.empty() ? "" : " ") + n;
    std::thread([st, installed, dirs, local, notices] {
        packs::PackList list;
        std::string error;
        const fs::path cache = (dirs.empty() ? fs::path(vfs::userDir()) / "ThemePacks" : dirs.front()) / ".list";
        bool ok = false;
        try {  // never let an exception out of a detached thread (Beta 7 review)
            ok = packs::fetchPackList(packs::defaultListUrl(), cache, list, error);
        } catch (const std::exception& e) {
            error = std::string("The pack list could not be read (") + e.what() + ").";
        }
        std::vector<ThemePackRow> rows;
        const std::vector<std::string> have = ok ? packs::upToDate(list, installed) : std::vector<std::string>{};
        if (ok)
            for (const packs::ListEntry& e : list.packs) {
                ThemePackRow r;
                r.id = e.id;
                r.kind = e.kind;
                r.name = e.name.empty() ? e.id : e.name;
                if (r.id == "SMWVanilla" && r.name == r.id) r.name = "SMW Vanilla (SMWFix)";
                r.description = e.description;
                for (const auto& [id, n] : notices)
                    if (id == e.id && r.description.find(n) == std::string::npos) r.description += (r.description.empty() ? "" : " ") + n;
                r.size = e.size;
                r.installed = std::find(have.begin(), have.end(), e.id) != have.end();
                r.outdated = packs::outdated(list, installed, e.id);
                for (const fs::path& d : dirs)  // an update already downloaded, used at the next start
                    if (std::error_code ec; fs::exists(d / (e.id + ".mvrpack.new"), ec)) { r.installed = true; r.outdated = false; }
                if (r.kind == "style" || r.kind == "core") {
                    const auto need = packs::downloadOrder(list, {r.id}, have);
                    const bool missing = std::any_of(need.begin(), need.end(), [&](const std::string& id) { return id != r.id; });
                    if (missing && r.installed) {
                        r.installed = false;
                        r.outdated = true;
                    }
                    const char* note = missing ? "Install to get required shared files and music. " :
                        r.installed ? "Style music included. " : "Required music installs with this style. ";
                    r.description = std::string(note) + r.description;
                } else if (e.id == "Music") {
                    r.description = "Optional songs for the music picker. Standard style music works without this library.";
                }
                rows.push_back(std::move(r));
            }
        // Packs installed from a file: a listed row gets the mark; one the signed list does not have gets its own row.
        for (const ThemePackRow& lr : local) {
            auto it = std::find_if(rows.begin(), rows.end(), [&](const ThemePackRow& x) { return x.id == lr.id; });
            if (it == rows.end()) rows.push_back(lr);
            else if (it->installed || it->outdated) it->fromFile = lr.fromFile;
        }
        {
            std::lock_guard<std::mutex> lock(st->mu);
            st->rows = std::move(rows);
            st->error = ok ? std::string() : (error.empty() ? std::string("No connection to themes.antonretro.com.") : error);
            st->ready = true;
        }
        // Then each pack's picture (Anthony: the rows must not look empty), kept in .list/icons so the next visit and
        // offline show them at once. Named by version: a new pack version brings its new picture.
        for (const packs::ListEntry& e : list.packs) {
            const fs::path file = cache / "icons" / (e.id + "-" + e.version + ".png");
            bool got = false;
            try {
                got = packs::downloadIcon(e, packs::defaultListUrl(), file);
            } catch (const std::exception&) {}
            if (!got) continue;
            std::lock_guard<std::mutex> lock(st->mu);
            st->icons.emplace_back(e.id, file.string());
        }
    }).detach();
}

bool ThemePacks::event(SDL_Event& e) {
#if defined(_WIN32) || defined(__ANDROID__)
    if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_o && !e.key.repeat) {
        a.themePacksScreen.pressImport();
        return true;
    }
#endif
    if (e.type == SDL_MOUSEWHEEL) {
        a.themePacksScreen.wheel(e.wheel.y);
        return true;
    }
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN) {
        const MenuPointer p = menuPointer(e);
        a.themePacksScreen.pointer(p.mx, p.my, p.click);
        return true;
    }
    if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_i && !e.key.repeat) {
        a.themePacksScreen.pressInstall();  // the I key: the Install button (shown as its badge)
        return true;
    }
    return false;
}

bool ThemePacks::pad(const PadEvent& p) {
#if defined(_WIN32) || defined(__ANDROID__)
    if (p.down && !p.repeat && p.button == PadButton::X) { a.themePacksScreen.pressImport(); return true; }
#endif
    if (!p.down || p.repeat || p.button != PadButton::Y) return false;
    a.themePacksScreen.pressInstall();
    return true;
}

void ThemePacks::update(const UiInput& in) {
    std::string created;
    {
        std::lock_guard<std::mutex> lock(list_->mu);
        if (list_->copying) {
            a.themePacksScreen.setBusy("Creating editable theme...");
            return;
        }
        if (!list_->copied.empty()) {
            a.packsNeedRestart = true;
            created.swap(list_->copied);
        }
        if (!list_->copyError.empty()) {
            a.gameToasts.push(list_->copyError, false);
            list_->copyError.clear();
        }
        if (list_->ready) {
            list_->ready = false;
            a.themePacksScreen.setList(list_->rows, list_->tabs, list_->error);
        }
        for (const auto& [id, file] : list_->icons) a.themePacksScreen.setIcon(id, file);
        list_->icons.clear();
    }
    if (!created.empty()) {
        const fs::path folder(std::u8string(reinterpret_cast<const char8_t*>(created.data()), created.size()));
        const auto label = packs::pathText(folder.filename());
#ifdef _WIN32
        a.askYesNo("Created " + label + ". Restart to use it in Revival. Open the folder in File Explorer?",
                   "Done", "Open folder", [this, folder](bool yes) {
                       a.screen = ScreenId::ThemePacks;
                       if (!yes) return;
                       std::error_code ec;
                       const auto path = fs::absolute(folder, ec);
                       if (!ec && fs::is_directory(path, ec) &&
                           reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) > 32)
                           return;
                       a.gameToasts.push("Could not open the folder. Look in ThemePacks.", false);
                   }, mvr::kit::Icon::Folder);
        return;
#else
        a.gameToasts.push("Created ThemePacks/" + label + ". Restart to use it.", true);
#endif
    }
    a.themePacksScreen.markInstalled(a.packFetch.mountedIds());
    a.themePacksScreen.setBusy(a.packFetch.progressText());
    switch (a.themePacksScreen.update(in)) {
        case ThemePacksScreen::Action::Back:
            // N-14 (TV box test): a pack that brought a data folder missing at start is read only from the next start, so
            // leaving Theme Packs offers "Restart now" (once a run) where the game can restart itself (desktop; Android
            // 7-9, engine/platform/Relaunch.h). Later = as before (the toast / the editor's message says it).
            // Review (beb6b703): never from the editor (a restart there would drop unsaved work; the editor keeps its
            // "Restart the game to use..." message) and never while another pack is still downloading. Later says it again.
            if (mvr::relaunch::offerRestart(a.packsNeedRestart, a.packsRestartAsked, mvr::relaunch::supported(),
                                            a.packsReturn == ScreenId::Editor && a.editor, !a.packFetch.progressText().empty())) {
                a.packsRestartAsked = true;
                a.packsReturn = ScreenId::Title;
                a.askYesNo("The packs you installed are ready after a restart. Restart the game now?", "Later", "Restart now",
                           [this](bool yes) {
                               if (yes && a.restartGame()) return;  // saves, starts the new copy, quits
                               a.gameToasts.push("Restart the game to use the packs you installed.", false);
                               a.title->showMenu();
                               a.screen = ScreenId::Title;
                           }, mvr::kit::Icon::Reset, true);
                break;
            }
            if (a.packsReturn == ScreenId::Editor && a.editor) {  // opened from the editor's style picker: back into the editor
                a.packsReturn = ScreenId::Title;
                a.screen = ScreenId::Editor;
                // A pack that brought a data folder is read only from the next start: say so where the player picks styles.
                // Only an install of this visit (review): not a restart an earlier visit already said.
                if (a.packsNeedRestart && !a.packsRestartAtOpen) a.editor->showMessage("Restart the game to use the styles you installed");
                break;
            }
            a.title->showMenu();
            a.screen = ScreenId::Title;
            break;
        case ThemePacksScreen::Action::Retry: startList(); break;
        case ThemePacksScreen::Action::ImportStyle: {
#ifdef __ANDROID__
            const char* external = SDL_AndroidGetExternalStoragePath();
            if (!external) {
                a.gameToasts.push("Device storage is unavailable.", false);
                break;
            }
            const auto dest = fs::path(external) / "ThemePacks";
            a.askYesNo("Copy the whole style folder or .mvrpack to Android/data/com.antonretro.multiverse/files/ThemePacks "
                       "over USB, then restart the game. Create the folder now?", "Back", "Create folder",
                       [this, dest](bool yes) {
                           a.screen = ScreenId::ThemePacks;
                           if (!yes) return;
                           std::error_code ec;
                           fs::create_directories(dest, ec);
                           a.gameToasts.push(ec ? "Could not create the folder." : "ThemePacks is ready for USB transfer.", !ec);
                       }, mvr::kit::Icon::Folder, true);
#elif defined(_WIN32)
            static constexpr char filter[] = "Style settings (ThemeSettings)\0ThemeSettings.sfmb_theme;ThemeSettings.json\0";
            const auto picked = openFileDialog("Choose ThemeSettings inside your unzipped style folder", std::string(filter, sizeof filter));
            if (picked.empty()) break;
            const fs::path settings(std::u8string(reinterpret_cast<const char8_t*>(picked.data()), picked.size()));
            const auto dest = fs::path(vfs::userDir()) / "ThemePacks";
            a.askYesNo("Import the style and its artwork from " + packs::pathText(settings.parent_path().filename()) +
                       "? The original folder stays unchanged.", "Cancel", "Import", [this, st = list_, settings, dest](bool yes) {
                a.screen = ScreenId::ThemePacks;
                if (!yes) return;
                std::lock_guard<std::mutex> lock(st->mu);
                st->copying = true;
                std::thread([st, settings, dest] {
                    std::string error, name;
                    try { name = packs::importStyle(settings, dest, error); }
                    catch (const std::exception&) { error = "Could not import this style folder."; }
                    std::lock_guard<std::mutex> done(st->mu);
                    st->copied = name.empty() ? std::string{} : packs::pathText(dest / name);
                    st->copyError = error;
                    st->copying = false;
                }).detach();
            }, mvr::kit::Icon::Folder, true);
#endif
            break;
        }
        case ThemePacksScreen::Action::CopyStyle: {
            const auto id = a.themePacksScreen.copyId();
            packs::Installed source, core;
            for (const auto& pack : packs::lastMount().packs) {
                if (!pack.usable() || !pack.isPak) continue;
                if (pack.manifest.id == id) source = pack;
                if (pack.manifest.id == "MarioCore") core = pack;
            }
            if (source.path.empty()) {
                a.gameToasts.push("Restart to load the style pack before copying it.", false);
                break;
            }
            auto dest = source.path.parent_path();
#ifdef __ANDROID__
            if (const char* ext = SDL_AndroidGetExternalStoragePath()) dest = fs::path(ext) / "ThemePacks";
#endif
            a.askYesNo("Copy " + id + " to a new folder in ThemePacks? Restart to use it in Revival. "
                       "Older editors may not support every asset.",
                       "Cancel", "Make copy", [this, st = list_, source, core, dest](bool yes) {
                a.screen = ScreenId::ThemePacks;
                if (!yes) return;
                std::lock_guard<std::mutex> lock(st->mu);
                st->copying = true;
                std::thread([st, source, core, dest] {
                    std::string error, name;
                    try {
                        name = packs::copyStyle(source, &core, dest, error);
                    } catch (const std::exception&) {
                        error = "Could not create the theme folder.";
                    }
                    std::lock_guard<std::mutex> done(st->mu);
                    st->copied = name.empty() ? std::string{} : packs::pathText(dest / name);
                    st->copyError = error;
                    st->copying = false;
                }).detach();
            }, mvr::kit::Icon::Folder, true);
            break;
        }
        case ThemePacksScreen::Action::Install:
            if (!a.packFetch.start(a.themePacksScreen.toInstall())) a.gameToasts.push("A download is already running.", false);
            break;
        default: break;
    }
}

void ThemePacks::music() { a.audio.playBGM(mvr::TitleScreen::kBgm); }

const MenuScreenBase* ThemePacks::menu() { return &a.themePacksScreen; }

void ThemePacks::drawUi(SDL_Renderer* r, [[maybe_unused]] int uw, [[maybe_unused]] int uh) {
    mvr::kit::setStyle(a.viewer.styleName(), 0, a.config.uiAccent);
    a.themePacksScreen.draw(r, a.skin);
}

}  // namespace mvr::screens
