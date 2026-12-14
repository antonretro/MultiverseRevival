// Stage Pack: the pack list (title > Stage Pack); a pack is played as a run.
// D1b: was the `StagePack` code of app/main.cpp (tick, frame, event loop).
// Beta 7 (Anthony, Dec 14): "Find a stage pack" lists the stage packs on the levels server; Install puts one in MyLevels,
// where it shows in this same list. A pack needing a style that is not installed says so after the install.
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"

#include <algorithm>
#include <thread>

#include "engine/assets/StyleCatalog.h"
#include "engine/platform/GamePad.h"

namespace mvr::screens {

bool StagePack::event(SDL_Event& e) {
    if (e.type == SDL_MOUSEWHEEL) {
        a.packScreen.wheel(e.wheel.y);
        return true;
    }
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN) {
        const MenuPointer p = menuPointer(e);
        a.packScreen.pointer(p.mx, p.my, p.click);
        return true;
    }
    if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_f && !e.key.repeat && !a.packScreen.online()) {
        a.packScreen.pressFind();  // the F key: the footer's "Find a stage pack" button (shown as its badge)
        return true;
    }
    return false;
}

bool StagePack::pad(const PadEvent& p) {
    if (!p.down || p.repeat || a.packScreen.online()) return false;
    if (p.button == PadButton::Y) {
        a.packScreen.pressFind();
        return true;
    }
    return false;
}

void StagePack::startList() {
    if (!a.onlineService) {
        a.packScreen.setOnline({}, "Online stage packs are not available in this build.");
        return;
    }
    auto st = online_;
    {
        std::lock_guard<std::mutex> lock(st->mu);
        st->listReady = false;
    }
    std::thread([st, svc = a.onlineService] {
        std::vector<OnlineStageService::OnlinePack> list;
        std::string err;
        if (!svc->fetchStagePacks(list, err) && err.empty()) err = "The level server did not answer.";
        std::lock_guard<std::mutex> lock(st->mu);
        st->list = std::move(list);
        st->error = err;
        st->listReady = true;
    }).detach();
}

void StagePack::startInstall(int id) {
    auto st = online_;
    {
        std::lock_guard<std::mutex> lock(st->mu);
        if (st->installing) return;
        st->installing = id;
        st->installDone = st->installOk = false;
        st->done = st->total = 0;
    }
    std::thread([st, id, svc = a.onlineService, dir = a.saveDir] {
        std::string outDir, err;
        const bool ok = svc && svc->installStagePack(id, dir, [&](int d, int t) {
            std::lock_guard<std::mutex> lock(st->mu);
            st->done = d;
            st->total = t;
        }, outDir, err);
        std::lock_guard<std::mutex> lock(st->mu);
        st->installOk = ok;
        st->installDir = outDir;
        st->error = ok ? std::string() : err;
        st->installDone = true;
    }).detach();
}

// The rows for the screen: which packs are installed here (their pack file's ServerPackId) and which styles are missing.
void StagePack::showList() {
    a.packsScanned = false;  // a pack installed a moment ago is in MyLevels now
    a.ensurePacks();
    std::vector<OnlinePackRow> rows;
    std::lock_guard<std::mutex> lock(online_->mu);
    for (const OnlineStageService::OnlinePack& p : online_->list) {
        OnlinePackRow r;
        r.id = p.id;
        r.name = p.name;
        r.creator = p.creator;
        r.levels = p.levels;
        r.downloads = p.downloads;
        r.styles = p.styles;
        r.official = p.official;
        for (const StagePackInfo& lp : a.packs)
            if (lp.serverId == p.id) r.installed = true;
        for (const std::string& s : p.styles)
            if (StyleCatalog::styleFolders(a.args.dataDirs, s).empty()) r.missingStyles.push_back(s);
        rows.push_back(std::move(r));
    }
    a.packScreen.setOnline(rows, online_->error);
}

void StagePack::update(const UiInput& in) {
    // A worker's answer (the list, install progress, the install's end).
    bool listReady = false, installDone = false, installOk = false;
    std::string err;
    int done = 0, total = 0, installing = 0;
    {
        std::lock_guard<std::mutex> lock(online_->mu);
        listReady = online_->listReady;
        online_->listReady = false;
        installDone = online_->installDone;
        online_->installDone = false;
        installOk = online_->installOk;
        err = online_->error;
        done = online_->done;
        total = online_->total;
        installing = online_->installing;
        if (installDone) online_->installing = 0;
    }
    if (listReady && a.packScreen.online()) showList();
    if (installing && !installDone)
        a.packScreen.setBusy(total > 0 ? "Installing... " + std::to_string(done) + " / " + std::to_string(total) + " stages" : "Installing...");
    if (installDone) {
        a.packScreen.setBusy("");
        if (a.packScreen.online()) showList();
        if (!installOk) {
            a.gameToasts.push("Stage pack not installed: " + err, true);
        } else {
            std::vector<std::string> missing;
            if (const OnlinePackRow* r = a.packScreen.selectedOnline(); r && r->id == installing) missing = r->missingStyles;
            if (missing.empty()) {
                a.gameToasts.push("Installed! It is in your stage pack list now.", false);
            } else {
                // The missing-pack prompt (Beta 7): the styles this pack needs, from the Theme Packs screen.
                std::string names;
                for (const std::string& s : missing) names += (names.empty() ? "" : ", ") + StyleCatalog::displayName(s);
                a.gameToasts.push("Installed. It also needs the " + names + (missing.size() == 1 ? " style pack." : " style packs."), false);
            }
        }
    }

    switch (a.packScreen.update(in)) {
        case mvr::StagePackScreen::Action::Back: a.title->showMenu(); a.screen = ScreenId::Title; break;
        case mvr::StagePackScreen::Action::Play: a.startPack(static_cast<size_t>(a.packScreen.selected())); break;
        case mvr::StagePackScreen::Action::Find:
            a.packScreen.openOnline();
            startList();
            break;
        case mvr::StagePackScreen::Action::Install:
            if (const OnlinePackRow* r = a.packScreen.selectedOnline()) {
                a.packScreen.setBusy("Installing...");
                startInstall(r->id);
            }
            break;
        case mvr::StagePackScreen::Action::Reload: {  // Back from the online list: the local list, with any new pack in it
            const int focus = a.packScreen.localFocus();
            a.packsScanned = false;
            a.ensurePacks();
            a.packScreen.open(a.packs, focus);
            break;
        }
        default: break;
    }
}

void StagePack::music() {
    a.audio.playBGM(mvr::LevelsHub::kBgm);
}

const MenuScreenBase* StagePack::menu() {
    return &a.packScreen;
}

void StagePack::drawUi(SDL_Renderer* r, [[maybe_unused]] int uw, [[maybe_unused]] int uh) {
    mvr::kit::setStyle(a.viewer.styleName(), 0, a.config.uiAccent); a.packScreen.draw(r, a.skin);
}

}  // namespace mvr::screens
