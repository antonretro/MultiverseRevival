// Stage Pack: the pack list (title > Stage Pack); a pack is played as a run.
// D1b: was the `StagePack` code of app/main.cpp (tick, frame, event loop).
// Beta 7 (Anthony, Dec 14): "Find a stage pack" lists the stage packs on the levels server; Install puts one in MyLevels,
// where it shows in this same list. A pack needing a style that is not installed says so after the install.
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"

#include <algorithm>
#include <filesystem>
#include <thread>

#include "engine/assets/StyleCatalog.h"
#include "engine/platform/GamePad.h"
#include "game/levels/OnlineLevelStore.h"
#include "game/levels/PackMaker.h"

namespace mvr::screens {

namespace fs = std::filesystem;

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
        try {  // an exception in a detached thread is std::terminate: never let one out (Beta 7 review)
            if (!svc->fetchStagePacks(list, err) && err.empty()) err = "The level server did not answer.";
        } catch (const std::exception& e) {
            list.clear();
            err = std::string("The level server sent something unexpected (") + e.what() + ").";
        }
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
        bool ok = false;
        try {  // never let an exception out of a detached thread (Beta 7 review)
            ok = svc && svc->installStagePack(id, dir, [&](int d, int t) {
                std::lock_guard<std::mutex> lock(st->mu);
                st->done = d;
                st->total = t;
            }, outDir, err);
        } catch (const std::exception& e) {
            ok = false;
            err = std::string("The install failed (") + e.what() + ").";
        }
        std::lock_guard<std::mutex> lock(st->mu);
        st->installOk = ok;
        st->installDir = outDir;
        st->error = ok ? std::string() : err;
        st->installDone = true;
    }).detach();
}

// ---- Edit pack: your own stage pack's order, Remove, Upload (Beta 7)
void StagePack::openEdit(const std::string& dir, int focus) {
    editDir_ = dir;
    const packmaker::MyPack p = packmaker::load(dir);
    std::vector<std::string> names;
    for (const std::string& s : p.stages) names.push_back(fs::path(s).stem().string());
    if (a.packScreen.maker()) a.packScreen.setMaker(names, focus);
    else a.packScreen.openMaker(p.name, names, focus);
}

void StagePack::makerCommand() {
    const int i = a.packScreen.selected();
    std::string err;
    bool ok = true;
    int focus = i;
    switch (a.packScreen.makerCmd()) {
        case mvr::StagePackScreen::MakerCmd::Up: ok = packmaker::move(editDir_, i, -1, err); focus = std::max(0, i - 1); break;
        case mvr::StagePackScreen::MakerCmd::Down: ok = packmaker::move(editDir_, i, 1, err); focus = i + 1; break;
        case mvr::StagePackScreen::MakerCmd::Remove:
            // Asks first: the pack's copy is deleted (the level in My levels stays).
            a.askYesNo("Take this stage out of the pack? Your level in My levels stays.", "Keep", "Remove",
                       [this, i](bool yes) {
                           a.screen = ScreenId::StagePack;
                           if (!yes) return;
                           std::string e;
                           if (!packmaker::remove(editDir_, i, e)) a.gameToasts.push(e, true);
                           openEdit(editDir_, std::max(0, i - 1));
                       },
                       mvr::kit::Icon::Trash);
            return;
        case mvr::StagePackScreen::MakerCmd::Upload: startUpload(); return;
    }
    if (!ok) a.gameToasts.push(err, true);
    openEdit(editDir_, focus);
}

// Upload: every stage must already be one of your online levels (File > Upload level online, which needs the clear
// check); the server checks each level's edit key. The pack copies' levels are found by the file they were copied from.
void StagePack::startUpload() {
    const packmaker::MyPack p = packmaker::load(editDir_);
    if (p.stages.empty()) {
        a.gameToasts.push("Add stages first: in the editor, File > Save to stage pack...", true);
        return;
    }
    if (!a.onlineService || !a.onlineStore) {
        a.gameToasts.push("Online is not available in this build.", true);
        return;
    }
    if (p.uploadedId > 0) {
        a.gameToasts.push("This stage pack is already uploaded.", false);
        return;
    }
    std::vector<OnlineStageService::PackLevelKey> keys;
    for (size_t i = 0; i < p.stages.size(); ++i) {
        const std::string stage = fs::path(p.stages[i]).stem().string();
        const auto rec = p.sources[i].empty() ? std::nullopt : a.onlineStore->upload(p.sources[i]);
        if (!rec) {
            a.gameToasts.push("Upload \"" + stage + "\" as a level first (editor: File > Upload level online).", true);
            return;
        }
        for (const auto& k : keys)
            if (k.code == rec->shareCode) {
                a.gameToasts.push("\"" + stage + "\" is in the pack twice: remove one copy first.", true);
                return;
            }
        keys.push_back({rec->shareCode, rec->editKey});
    }
    auto st = online_;
    {
        std::lock_guard<std::mutex> lock(st->mu);
        if (st->uploading) return;
        st->uploading = true;
        st->uploadDone = false;
    }
    a.packScreen.setBusy("Uploading the stage pack...");
    std::thread([st, svc = a.onlineService, name = p.name, keys] {
        int id = 0;
        std::string msg;
        bool ok = false;
        try {  // never let an exception out of a detached thread (Beta 7 review)
            ok = svc->uploadStagePack(name, keys, id, msg);
        } catch (const std::exception& e) {
            msg = std::string("The upload failed (") + e.what() + ").";
        }
        std::lock_guard<std::mutex> lock(st->mu);
        st->uploadOk = ok;
        st->uploadMsg = msg;
        st->uploadId = id;
        st->uploadDone = true;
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
    {  // Edit pack > Upload finished
        bool upDone = false, upOk = false;
        std::string msg;
        int id = 0;
        {
            std::lock_guard<std::mutex> lock(online_->mu);
            std::swap(upDone, online_->uploadDone);
            upOk = online_->uploadOk;
            msg = online_->uploadMsg;
            id = online_->uploadId;
            if (upDone) online_->uploading = false;
        }
        if (upDone) {
            a.packScreen.setBusy("");
            std::string e;
            if (upOk && id > 0 && !editDir_.empty()) packmaker::setUploadedId(editDir_, id, e);
            a.gameToasts.push(upOk ? msg : "Stage pack not uploaded: " + msg, !upOk);
        }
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
        case mvr::StagePackScreen::Action::Play: {
            const auto index = static_cast<size_t>(a.packScreen.selected());
            if (index == a.packs.size() && TitleScreen::adventureAvailable()) {
                a.endRun();
                a.fromHub = false;
                a.irisThrough([this] { a.offerTutorial([this] { a.openSlots(); }); });
            } else if (index < a.packs.size()) a.startPack(index);
            break;
        }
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
        case mvr::StagePackScreen::Action::Edit: openEdit(a.packScreen.editDir(), 0); break;
        case mvr::StagePackScreen::Action::MakerCmd: makerCommand(); break;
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
