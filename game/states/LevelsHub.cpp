#include <thread>
#include "game/states/LevelsHub.h"
#include "game/profile/Stats.h"
#include "engine/platform/Vfs.h"
#include <SDL.h>
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include "engine/platform/FileDialog.h"
#include "engine/platform/GamePad.h"
#include "engine/platform/Screen.h"
#include "engine/render/TextureCache.h"
#include "game/levels/LevelThumbnails.h"

namespace mvr {

namespace fs = std::filesystem;

namespace {

constexpr unsigned kGrey = 0xFF808080;    // 2019 row grey (confirmed)
constexpr int kThumbBoxW = 104, kThumbBoxH = 60;  // the online detail's picture box, in menu units (the picture is bigger)
constexpr unsigned kYellow = 0xFFFFFF00;  // 2019 row yellow (confirmed)
constexpr unsigned kRed = 0xFFFF0000;     // 2019 row red (confirmed)
constexpr unsigned kGreen = 0xFF60E060;   // ours: "Downloaded"
constexpr int kToastFrames = 180;

// The on-screen keyboard: 3 rows of 13 characters, then Space / Del / a-A / Next / OK / Cancel.
constexpr const char* kKeyChars = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_.";
constexpr int kKeyCols = 13, kCharKeys = 39;
enum SpecialKey { kKeySpace = kCharKeys, kKeyDel, kKeyCase, kKeyNext, kKeyOk, kKeyCancel, kKeyTotal };
constexpr int kSpecialCount = kKeyTotal - kCharKeys;

// Cuts `s` to fit `maxW` pixels, ending in "..".
std::string fit(const BitmapFont& font, std::string s, int maxW) {
    if (font.textWidth(s) <= maxW) return s;
    while (!s.empty() && font.textWidth(s + "..") > maxW) {
        while (!s.empty() && (static_cast<unsigned char>(s.back()) & 0xC0) == 0x80) s.pop_back();  // whole UTF-8 chars
        if (!s.empty()) s.pop_back();
    }
    return s + "..";
}

void popUtf8(std::string& s) {
    while (!s.empty() && (static_cast<unsigned char>(s.back()) & 0xC0) == 0x80) s.pop_back();
    if (!s.empty()) s.pop_back();
}

std::string metaLine(const LevelInfo& lv) {
    if (!lv.metaLoaded) return "...";
    std::string s = lv.style.empty() ? "?" : lv.style;
    if (!lv.theme.empty()) s += " / " + lv.theme;
    s += "  " + std::to_string(lv.pagesW) + "x" + std::to_string(lv.pagesH) + " pages";
    s += "  " + formatDate(lv.mtime) + "  " + formatBytes(lv.bytes);
    return s;
}

std::string ratingText(double r) {
    char buf[16];
    SDL_snprintf(buf, sizeof buf, "%.1f", r);
    return buf;
}

}  // namespace

namespace {
// The uploader's icon (16x16 RGBA) on its background colour, 1:1 at (x, y) (a 1 px dark frame around it).
void drawCreatorIcon(SDL_Renderer* r, const pixelart::Bitmap& b, uint32_t bg, int x, int y, int scale) {
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 0xFF);
    SDL_Rect frame{x - 1, y - 1, b.w * scale + 2, b.h * scale + 2};
    SDL_RenderFillRect(r, &frame);
    if (((bg >> 24) & 0xFF) != 0) {
        SDL_SetRenderDrawColor(r, static_cast<Uint8>((bg >> 16) & 0xFF), static_cast<Uint8>((bg >> 8) & 0xFF), static_cast<Uint8>(bg & 0xFF), 0xFF);
        SDL_Rect fill{x, y, b.w * scale, b.h * scale};
        SDL_RenderFillRect(r, &fill);
    } else {
        SDL_SetRenderDrawColor(r, 0x10, 0x18, 0x24, 0xFF);
        SDL_Rect fill{x, y, b.w * scale, b.h * scale};
        SDL_RenderFillRect(r, &fill);
    }
    for (int py = 0; py < b.h; ++py)
        for (int px = 0; px < b.w; ++px) {
            const pixelart::Colour c = b.get(px, py);
            if (pixelart::channel(c, 3) == 0) continue;
            SDL_SetRenderDrawColor(r, static_cast<Uint8>(pixelart::channel(c, 0)), static_cast<Uint8>(pixelart::channel(c, 1)),
                                   static_cast<Uint8>(pixelart::channel(c, 2)), 0xFF);
            SDL_Rect cell{x + px * scale, y + py * scale, scale, scale};
            SDL_RenderFillRect(r, &cell);
        }
}
}  // namespace

LevelsHub::LevelsHub(std::string myDir, std::vector<std::string> dataDirs, std::shared_ptr<IStageService> service)
    : myDir_(std::move(myDir)), dataDirs_(std::move(dataDirs)), service_(std::move(service)) {
    meta_.load((fs::path(myDir_) / ".thumbs" / "meta.json").string());
}

LevelsHub::~LevelsHub() { meta_.save(); }

void LevelsHub::loadArt(SDL_Renderer* r, const std::vector<std::string>& spriteDirs) {
    for (const std::string& dir : spriteDirs) {
        if (!vfs::exists(fs::path(dir) / "StageWorld.sprite")) continue;
        try {
            stageWorld_ = loadSprite(dir, "StageWorld");
            art_ = std::make_unique<TextureCache>(r);
            art_->setSearchPaths({dir});
            return;
        } catch (const std::exception&) {
            stageWorld_ = {};
        }
    }
}

// --- lists ---

std::vector<LevelInfo>& LevelsHub::list() { return tab_ == Tab::Game ? game_ : mine_; }
const std::vector<LevelInfo>& LevelsHub::list() const { return tab_ == Tab::Game ? game_ : mine_; }

void LevelsHub::rescanMine() {
    mine_ = scanMyLevels(myDir_);
    for (LevelInfo& lv : mine_) meta_.fill(lv);
}

void LevelsHub::ensureGame() {
    if (gameScanned_) return;
    gameScanned_ = true;
    game_ = scanGameLevels(dataDirs_);
    for (LevelInfo& lv : game_) meta_.fill(lv);
}

void LevelsHub::ensureOnline(bool force) {
    if (onlineFetched_ && !force) return;
    onlineFetched_ = true;
    online_.clear();
    onlinePreview_.clear();
    onlineError_.clear();
    if (!service_) { onlineError_ = "No online service"; return; }
    if (remote()) {  // network: fetch on a worker thread, update() delivers the list
        onlineFetched_ = false;
        if (!job_) startJob(JobKind::List, [](Job& j, IStageService& svc) { j.ok = svc.fetchList(j.list, j.error); });
        return;
    }
    if (!service_->fetchList(online_, onlineError_)) return;
    for (const StageMeta& s : online_)
        onlinePreview_.push_back(s.previewFile.empty() ? LevelInfo{} : levelInfoFor(s.previewFile, LevelSource::Game, ""));
}

void LevelsHub::onlineServerChanged() {
    online_.clear();
    onlinePreview_.clear();
    iconCache_.clear();
    onlineError_.clear();
    onlineFetched_ = false;
    shown_.clear();
    if (tab_ == Tab::Online) onlineWait_ = 2;
}

bool LevelsHub::remote() const { return service_ && service_->isRemote(); }

// ONLINE tab showing "can't connect": confirm asks the server again (on the worker thread, like the first try).
bool LevelsHub::retryOnline() {
    if (tab_ != Tab::Online || onlineError_.empty() || job_) return false;
    onlineError_.clear();
    onlineFetched_ = false;
    onlineWait_ = 2;
    sound_ = MenuSound::Confirm;
    return true;
}

void LevelsHub::startJob(JobKind kind, std::function<void(Job&, IStageService&)> work) {
    auto job = std::make_shared<Job>();
    job_ = job;
    jobKind_ = kind;
    std::shared_ptr<IStageService> svc = service_;
    std::thread([job, svc, work = std::move(work)] {
        try {
            work(*job, *svc);
        } catch (...) {
            job->ok = false;
            job->error = "Something went wrong talking to the server.";
        }
        job->done = true;
    }).detach();
}

LevelsHub::Action LevelsHub::finishJob() {
    const std::shared_ptr<Job> job = std::move(job_);
    const JobKind kind = jobKind_;
    job_.reset();
    jobKind_ = JobKind::None;
    switch (kind) {
        case JobKind::List:
            onlineFetched_ = true;
            online_.clear();
            onlinePreview_.clear();
            onlineError_.clear();
            if (job->ok) {
                online_ = std::move(job->list);
                onlinePreview_.assign(online_.size(), LevelInfo{});
            } else {
                onlineError_ = job->error.empty() ? "Could not load the stage list" : job->error;
            }
            applyFilter();
            return Action::None;
        case JobKind::Download:
            if (!job->ok) { showToast(job->error.empty() ? "Download failed" : job->error); return Action::None; }
            rescanMine();
            closePopup();
            chosen_ = job->playPath;
            return Action::Play;
        case JobKind::Like:
            if (!job->ok) { showToast(job->error.empty() ? "Like failed" : job->error); return Action::None; }
            for (StageMeta& s : online_)
                if (s.id == job->stageId) {
                    if (job->likes > s.likes) stats::bump(stats::StagesLiked);  // a repeat like does not count (the server keeps one per player)
                    s.likes = job->likes;
                }
            showToast("Liked! (" + std::to_string(job->likes) + ")");
            return Action::None;
        case JobKind::Report:
            showToast(job->ok ? "Reported. Thank you, a moderator will look at it." : (job->error.empty() ? "Report failed" : job->error));
            return Action::None;
        case JobKind::Upload:
            if (job->ok && !job->shareCode.empty()) {
                SDL_SetClipboardText(job->shareCode.c_str());
                showToast(job->message + " (code copied)");
            } else {
                showToast(job->message);
            }
            return Action::None;
        case JobKind::Lookup: {
            if (!job->ok) { showToast(job->error.empty() ? "Level not available." : job->error); return Action::None; }
            size_t at = online_.size();
            for (size_t i = 0; i < online_.size(); ++i)
                if (online_[i].id == job->found.id) at = i;
            if (at == online_.size()) {
                online_.insert(online_.begin(), job->found);
                onlinePreview_.insert(onlinePreview_.begin(), LevelInfo{});
            } else {
                online_[at] = job->found;
            }
            onlineFetched_ = true;
            onlineError_.clear();
            filter_[static_cast<int>(Tab::Online)] = {};
            focus_ = 0;
            first_ = 0;
            applyFilter();
            for (size_t i = 0; i < shown_.size(); ++i)
                if (online_[shown_[i]].id == job->found.id) focus_ = static_cast<int>(i);
            clampView();
            openDetail();
            return Action::None;
        }
        default:
            return Action::None;
    }
}

void LevelsHub::open() {
    rescanMine();
    if (tab_ == Tab::Game) ensureGame();
    if (tab_ == Tab::Online && !onlineFetched_) onlineWait_ = 2;
    popup_ = Popup::None;
    zone_ = Zone::List;
    pending_ = Action::None;
    chosen_.clear();
    applyFilter();
    sound_.clear();
}

void LevelsHub::resume() {
    const LevelInfo* f = focusedLevel();
    const std::string keep = f ? f->path : chosen_;
    rescanMine();
    popup_ = Popup::None;
    pending_ = Action::None;
    applyFilter();
    if (!keep.empty()) reselect(keep);
    sound_.clear();
}

void LevelsHub::setTab(Tab t) {
    const int old = static_cast<int>(tab_);
    focusOf_[old] = focus_;
    firstOf_[old] = first_;
    tab_ = t;
    if (t == Tab::Game) ensureGame();
    // The list is fetched after one frame showing "Loading stage list, Please wait." (2019 string, confirmed; the
    // original shows it while the server answers).
    if (t == Tab::Online && !onlineFetched_) onlineWait_ = 2;
    focus_ = focusOf_[static_cast<int>(t)];
    first_ = firstOf_[static_cast<int>(t)];
    zone_ = Zone::List;
    // shown_ still holds the old tab's rows: applyFilter() must not look them up in the new tab's list (GAME -> ONLINE
    // read past the end of an empty online_ and crashed).
    shown_.clear();
    applyFilter();
}

void LevelsHub::applyFilter() {
    // Keep the focused entry focused when it is still shown.
    std::string keepPath, keepId;
    if (const LevelInfo* lv = focusedLevel()) keepPath = lv->path;
    if (const StageMeta* s = focusedStage()) keepId = s->id;
    const LevelFilter& f = filter_[static_cast<int>(tab_)];
    if (tab_ == Tab::Online) {
        shown_ = queryStages(online_, f.title, f.creator, f.style, onlineSort_);
    } else {
        shown_ = filterLevels(list(), f);
        sortLevels(list(), shown_, localSort_[tab_ == Tab::Game ? 1 : 0]);
    }
    const int extra = tab_ == Tab::Mine ? 1 : 0;
    for (size_t i = 0; i < shown_.size(); ++i) {
        const bool hit = tab_ == Tab::Online ? (!keepId.empty() && online_[shown_[i]].id == keepId)
                                             : (!keepPath.empty() && list()[shown_[i]].path == keepPath);
        if (hit) { focus_ = static_cast<int>(i) + extra; break; }
    }
    clampView();
}

void LevelsHub::reselect(const std::string& path) {
    for (size_t i = 0; i < shown_.size(); ++i)
        if (tab_ != Tab::Online && list()[shown_[i]].path == path) {
            focus_ = static_cast<int>(i) + (tab_ == Tab::Mine ? 1 : 0);
            break;
        }
    clampView();
}

size_t LevelsHub::shownCount() const { return shown_.size(); }

size_t LevelsHub::totalCount() const { return tab_ == Tab::Online ? online_.size() : list().size(); }

int LevelsHub::rowCount() const { return static_cast<int>(shown_.size()) + (tab_ == Tab::Mine ? 1 : 0); }

int LevelsHub::indexOfRow(int row) const {
    const int i = row - (tab_ == Tab::Mine ? 1 : 0);
    return i >= 0 && i < static_cast<int>(shown_.size()) ? i : -1;
}

const LevelInfo* LevelsHub::focusedLevel() const {
    if (tab_ == Tab::Online) return nullptr;
    const int i = indexOfRow(focus_);
    return i < 0 ? nullptr : &list()[shown_[i]];
}

const StageMeta* LevelsHub::focusedStage() const {
    if (tab_ != Tab::Online) return nullptr;
    const int i = indexOfRow(focus_);
    return i < 0 ? nullptr : &online_[shown_[i]];
}

void LevelsHub::setFocusRow(int row) {
    focus_ = row;
    clampView();
}

void LevelsHub::clampView() {
    const int n = rowCount();
    focus_ = std::clamp(focus_, 0, std::max(0, n - 1));
    if (focus_ < first_) first_ = focus_;
    if (focus_ >= first_ + kRows) first_ = focus_ - kRows + 1;
    first_ = std::clamp(first_, 0, std::max(0, n - kRows));
}

void LevelsHub::moveFocus(int delta) {
    const int before = focus_;
    focus_ = std::clamp(focus_ + delta, 0, std::max(0, rowCount() - 1));
    clampView();
    if (focus_ != before) sound_ = MenuSound::Move;
}

std::string LevelsHub::newLevelName() const {
    int n = 1;
    while (fs::exists(fs::path(myDir_) / ("New level " + std::to_string(n) + ".sfmb_map"))) ++n;
    return "New level " + std::to_string(n);
}

// Metadata (style, creator, size) is read a little each frame: the rows on screen first, then the rest, so search and
// the style filter work on all 600+ levels without a pause. Results go to the cache file.
void LevelsHub::tickMeta() {
    if (tab_ == Tab::Online) return;
    std::vector<LevelInfo>& l = list();
    auto loadOne = [&](LevelInfo& lv) {
        if (lv.metaLoaded) return false;
        if (!meta_.fill(lv)) {
            loadMeta(lv);
            meta_.store(lv);
        }
        metaDirty_ = true;
        return true;
    };
    for (int v = 0; v < kRows; ++v)
        if (const int i = indexOfRow(first_ + v); i >= 0) loadOne(l[shown_[i]]);
    const auto start = std::chrono::steady_clock::now();
    for (LevelInfo& lv : l) {
        if (std::chrono::steady_clock::now() - start > std::chrono::milliseconds(3)) break;
        loadOne(lv);
    }
    // Filters that read metadata are re-run now and then while it comes in.
    const LevelFilter& f = filter_[static_cast<int>(tab_)];
    if (metaDirty_ && (++metaFrames_ % 20 == 0 || std::all_of(l.begin(), l.end(), [](const LevelInfo& x) { return x.metaLoaded; }))) {
        metaDirty_ = false;
        if (!f.style.empty() || !f.creator.empty() || !f.title.empty()) applyFilter();
        meta_.save();
    }
}

void LevelsHub::loadMetaNow(size_t maxCount) {
    if (tab_ == Tab::Online) return;
    for (LevelInfo& lv : list()) {
        if (maxCount == 0) break;
        if (lv.metaLoaded) continue;
        if (!meta_.fill(lv)) {
            loadMeta(lv);
            meta_.store(lv);
        }
        --maxCount;
    }
    applyFilter();
}

void LevelsHub::showToast(std::string t) {
    toast_ = std::move(t);
    toastFrames_ = kToastFrames;
}

// --- update ---

LevelsHub::Action LevelsHub::update(const UiInput& in) {
    sound_.clear();
    ++frame_;
    if (toastFrames_ > 0 && --toastFrames_ == 0) toast_.clear();
    tickMeta();
    if (job_ && job_->done) {
        const Action a = finishJob();
        if (a != Action::None) return a;
    }
    if (onlineWait_ > 0 && --onlineWait_ == 0 && tab_ == Tab::Online) {
        ensureOnline();
        applyFilter();
    }
    if (pending_ != Action::None) {
        const Action a = pending_;
        pending_ = Action::None;
        return a;
    }
    if (popup_ != Popup::None) return updatePopup(in);
    if (zone_ == Zone::Bar) {
        if (in.left) { barFocus_ = (barFocus_ + kBarCount - 1) % kBarCount; sound_ = MenuSound::Move; }
        if (in.right) { barFocus_ = (barFocus_ + 1) % kBarCount; sound_ = MenuSound::Move; }
        if (in.up) { zone_ = Zone::List; sound_ = MenuSound::Move; }
        if (in.confirm) { sound_ = MenuSound::Confirm; return activateBar(barFocus_); }
        if (in.cancel) return Action::Back;
        return Action::None;
    }
    if (in.up) moveFocus(-1);
    if (in.down) {
        if (focus_ >= rowCount() - 1) { zone_ = Zone::Bar; sound_ = MenuSound::Move; }
        else moveFocus(1);
    }
    if (in.left) moveFocus(-kRows);
    if (in.right) moveFocus(kRows);
    if (in.confirm && retryOnline()) return Action::None;
    if (in.confirm) return openRow(focus_);
    if (in.cancel) return Action::Back;
    return Action::None;
}

LevelsHub::Action LevelsHub::openRow(int row) {
    if (row < 0 || row >= rowCount()) return Action::None;
    focus_ = row;
    clampView();
    sound_ = MenuSound::Confirm;
    if (newRow(row)) return Action::NewLevel;
    if (tab_ == Tab::Online) openDetail();
    else openActions();
    return Action::None;
}

LevelsHub::Action LevelsHub::activateBar(int item) {
    switch (item) {
        case kBarBack: return Action::Back;
        case kBarRandom: return pickRandom();
        case kBarReset:
            filter_[static_cast<int>(tab_)] = {};
            if (tab_ == Tab::Online) onlineSort_ = {};
            else localSort_[tab_ == Tab::Game ? 1 : 0] = tab_ == Tab::Game ? LevelSort{false, false} : LevelSort{true, true};
            applyFilter();
            showToast("Search options reset");
            return Action::None;
        case kBarFilter: openFilter(); return Action::None;
        case kBarSearch: openSearch(); return Action::None;
        case kBarShare: openShare(); return Action::None;
        default: return Action::None;
    }
}

LevelsHub::Action LevelsHub::pickRandom() {
    if (shown_.empty()) { showToast("No results"); return Action::None; }
    const int i = std::rand() % static_cast<int>(shown_.size());
    focus_ = i + (tab_ == Tab::Mine ? 1 : 0);
    clampView();
    if (tab_ == Tab::Online) return playStage(online_[shown_[i]]);
    chosen_ = list()[shown_[i]].path;
    return Action::Play;
}

LevelsHub::Action LevelsHub::playStage(const StageMeta& s) {
    const std::string dlDir = (fs::path(myDir_) / "Downloaded").string();
    const std::string path = downloadedPath(dlDir, s);
    if (!fs::exists(path) && remote()) {
        if (job_) { showToast("Please wait, still working..."); return Action::None; }
        showToast("Downloading...");
        const StageMeta stage = s;
        startJob(JobKind::Download, [stage, dlDir](Job& j, IStageService& svc) { j.ok = svc.download(stage, dlDir, j.playPath, j.error); });
        return Action::None;
    }
    if (!fs::exists(path)) {  // download once, play forever
        std::string out, error;
        if (!service_ || !service_->download(s, dlDir, out, error)) {
            showToast(error.empty() ? "Download failed" : error);
            return Action::None;
        }
        rescanMine();
    }
    closePopup();
    chosen_ = path;
    return Action::Play;
}

// --- pop-ups ---

void LevelsHub::closePopup() {
    if (popup_ == Popup::Text) SDL_StopTextInput();
    popup_ = Popup::None;
}

void LevelsHub::openActions() {
    const LevelInfo* lv = focusedLevel();
    if (!lv) return;
    actionPath_ = lv->path;
    popTitle_ = lv->name;
    popMenu_ = UiMenu{};
    popMenu_.add("Play");
    if (lv->source == LevelSource::Mine) {
        popMenu_.add("Edit");
        popMenu_.add("Rename");
        popMenu_.add("Duplicate");
        popMenu_.add("Delete");
    } else {
        popMenu_.add("Edit a copy");
        // Downloaded files keep their "<Title> [<ID>]" name: that is how ONLINE knows it has them.
        if (lv->source == LevelSource::Downloaded) popMenu_.add("Delete");
    }
    popMenu_.add("Copy level code");
    if (remote() && lv->source == LevelSource::Mine) {
        std::string code, err;
        const bool cleared = store_ && levelFileToCode(lv->path, code, err) && store_->proof(levelCodeCrc(code)).has_value();
        const auto rec = store_ ? store_->upload(fs::path(lv->path).filename().string()) : std::nullopt;
        popMenu_.add(cleared ? "Clear check (done, play again)" : "Clear check (unlocks upload)");
        popMenu_.add(!cleared ? "Upload online (clear it first)" : rec ? "Update online" : "Upload online");
        if (rec && !rec->shareCode.empty()) popMenu_.add("Copy online code");
    }
    popMenu_.add("Export level file");
    popMenu_.add("Back");
    popMenu_.layout(kW / 2 - 50, 0, 100, 12, 3);
    const UiRect b = popMenu_.bounds();
    const int top = kH / 2 - b.h / 2 + 6;
    popMenu_.layout(kW / 2 - 50, top, 100, 12, 3);
    popup_ = Popup::Actions;
}

void LevelsHub::openReport() {
    popTitle_ = "Report this stage";
    popMenu_ = UiMenu{};
    popMenu_.add("Report: it cannot be beaten");
    popMenu_.add("Report: not appropriate");
    popMenu_.add("Report: something else");
    popMenu_.add("Back to stage list");
    popMenu_.layout(kW / 2 - 90, 0, 180, 12, 3);
    const UiRect b = popMenu_.bounds();
    popMenu_.layout(kW / 2 - 90, kH / 2 - b.h / 2 + 6, 180, 12, 3);
    popup_ = Popup::Actions;
    sound_ = MenuSound::Confirm;
}

void LevelsHub::openOnlineCode() {
    fields_ = {{"Level code: ", ""}};
    textPurpose_ = TextPurpose::OnlineCode;
    popTitle_ = "Enter online level code";
    field_ = 0;
    key_ = kKeyOk;
    popup_ = Popup::Text;
    SDL_StartTextInput();
}

void LevelsHub::openDetail() {
    const StageMeta* s = focusedStage();
    if (!s) return;
    actionPath_ = s->id;
    popTitle_ = s->title;
    const bool have = fs::exists(downloadedPath((fs::path(myDir_) / "Downloaded").string(), *s));
    popMenu_ = UiMenu{};
    popMenu_.add(have ? "Play stage" : "Download & Play stage");
    popMenu_.add("Like this stage");
    if (!remote()) popMenu_.add("Rate this stage");  // the online server has likes, not ratings
    if (remote() && !s->shareCode.empty()) popMenu_.add("Copy level code");
    popMenu_.add("Search stages made by '" + s->creator + "'");
    if (remote()) popMenu_.add("Report this stage...");
    popMenu_.add("Back to stage list");
    popMenu_.layout(kW / 2 - 90, remote() ? 140 : 150, 180, 12, 3);
    popup_ = Popup::Detail;
}

void LevelsHub::openSearch() {
    const LevelFilter& f = filter_[static_cast<int>(tab_)];
    fields_ = {{"Stage Title: ", f.title}, {"Stage Creator: ", f.creator}};
    textPurpose_ = TextPurpose::Search;
    popTitle_ = "Search stage";
    field_ = 0;
    key_ = kKeyOk;
    popup_ = Popup::Text;
    SDL_StartTextInput();
}

void LevelsHub::openRename() {
    const fs::path p(actionPath_);
    fields_ = {{"Name: ", p.stem().string()}};
    textPurpose_ = TextPurpose::Rename;
    popTitle_ = "Rename";
    field_ = 0;
    key_ = kKeyOk;
    popup_ = Popup::Text;
    SDL_StartTextInput();
}

std::vector<std::string> LevelsHub::filterRows() const {
    const LevelFilter& f = filter_[static_cast<int>(tab_)];
    std::vector<std::string> rows;
    if (tab_ != Tab::Online) rows.push_back("Pack: " + (f.group.empty() ? std::string("All") : f.group));
    rows.push_back("Theme: " + (f.style.empty() ? std::string("All") : f.style));
    rows.push_back("Sort by " + (tab_ == Tab::Online ? stageSortLabel(onlineSort_)
                                                     : levelSortLabel(localSort_[tab_ == Tab::Game ? 1 : 0])));
    rows.push_back("Reset search options");
    rows.push_back("Back");
    return rows;
}

void LevelsHub::openFilter() {
    popTitle_ = "Configure stage filters";
    popMenu_ = UiMenu{};
    for (std::string& row : filterRows()) popMenu_.add(std::move(row));
    popMenu_.layout(kW / 2 - 110, 82, 220, 12, 3);
    popup_ = Popup::Filter;
}

// Left / right (or confirm = right) on a filter row. Returns None; Back / Reset close or reset.
LevelsHub::Action LevelsHub::filterChange(int row, int dir) {
    LevelFilter& f = filter_[static_cast<int>(tab_)];
    const int first = tab_ != Tab::Online ? 0 : 1;  // row index of "Pack" (absent online)
    const int r = row + first;
    auto cycle = [&](std::string& value, const std::vector<std::string>& options) {
        // "" (All) then each option.
        int i = 0;
        for (size_t k = 0; k < options.size(); ++k)
            if (options[k] == value) i = static_cast<int>(k) + 1;
        const int n = static_cast<int>(options.size()) + 1;
        i = ((i + dir) % n + n) % n;
        value = i == 0 ? std::string() : options[i - 1];
    };
    switch (r) {
        case 0: cycle(f.group, distinctGroups(list())); break;
        case 1: {
            std::vector<std::string> styles;
            if (tab_ == Tab::Online) {
                for (const StageMeta& s : online_)
                    if (!s.style.empty() && std::find(styles.begin(), styles.end(), s.style) == styles.end()) styles.push_back(s.style);
                std::sort(styles.begin(), styles.end());
            } else {
                styles = distinctStyles(list());
            }
            cycle(f.style, styles);
            break;
        }
        case 2:
            if (tab_ == Tab::Online) onlineSort_ = stepStageSort(onlineSort_, dir);
            else { LevelSort& s = localSort_[tab_ == Tab::Game ? 1 : 0]; s = stepLevelSort(s, dir); }
            break;
        case 3: return activateBar(kBarReset);
        default: closePopup(); return Action::None;
    }
    applyFilter();
    return Action::None;
}

LevelsHub::Action LevelsHub::runAction(const std::string& label) {
    sound_ = MenuSound::Confirm;
    const std::string name = fs::path(actionPath_).stem().string();
    Action shareResult = Action::None;
    if (runShareAction(label, shareResult)) return shareResult;
    if (label == "Back" || label == "Back to stage list" || label == "No, keep it") { closePopup(); return Action::None; }
    if (label == "Play" || label == "Edit") {
        closePopup();
        chosen_ = actionPath_;
        return label == "Play" ? Action::Play : Action::Edit;
    }
    if (label == "Edit a copy") {  // the caller (AppContext::openInEditor) writes the marked "<name> (copy)" into MyLevels
        closePopup();
        chosen_ = actionPath_;
        return Action::Edit;
    }
    if (label == "Rename") { openRename(); return Action::None; }
    if (label == "Duplicate") {
        const FileResult r = duplicateLevel(actionPath_);
        closePopup();
        if (!r.ok) { showToast(r.error); return Action::None; }
        rescanMine();
        applyFilter();
        reselect(r.path);
        showToast("Made " + fs::path(r.path).stem().string());
        return Action::None;
    }
    if (label == "Delete") {
        popTitle_ = "Delete " + name + "?";
        popMenu_ = UiMenu{};
        popMenu_.columns = 2;
        popMenu_.add("No, keep it");
        popMenu_.add("Yes, delete it");
        popMenu_.layout(kW / 2 - 104, 124, 100, 12, 8);
        popMenu_.setFocus(0);  // the safe answer
        popup_ = Popup::Confirm;
        return Action::None;
    }
    if (label == "Yes, delete it") {
        const FileResult r = deleteLevel(actionPath_, (fs::path(myDir_) / ".trash").string());
        closePopup();
        if (!r.ok) { showToast(r.error); return Action::None; }
        rescanMine();
        applyFilter();
        showToast("Deleted " + name + " (kept in MyLevels/.trash)");
        return Action::None;
    }
    // Online detail
    const StageMeta* s = focusedStage();
    if (!s) { closePopup(); return Action::None; }
    if (label == "Play stage" || label == "Download & Play stage") return playStage(*s);
    if (label == "Report this stage...") { openReport(); return Action::None; }
    if (label == "Copy level code") {
        SDL_SetClipboardText(s->shareCode.c_str());
        showToast("Level code " + s->shareCode + " copied");
        return Action::None;
    }
    if (label == "Report: it cannot be beaten" || label == "Report: not appropriate" || label == "Report: something else") {
        if (job_) { showToast("Please wait, still working..."); return Action::None; }
        closePopup();
        showToast("Sending report...");
        const StageMeta stage = *s;
        const std::string kind = label == "Report: it cannot be beaten" ? "impossible" : label == "Report: not appropriate" ? "inappropriate" : "other";
        startJob(JobKind::Report, [stage, kind](Job& j, IStageService& svc) { j.ok = svc.report(stage, kind, "Reported from the game", j.error); });
        return Action::None;
    }
    if (label == "Like this stage" && remote()) {
        if (job_) { showToast("Please wait, still working..."); return Action::None; }
        const StageMeta stage = *s;
        startJob(JobKind::Like, [stage](Job& j, IStageService& svc) {
            j.stageId = stage.id;
            j.ok = svc.like(stage, j.likes, j.error);
        });
        return Action::None;
    }
    if (label == "Like this stage") {
        int count = 0;
        std::string error;
        if (service_ && service_->like(*s, count, error)) {
            if (count > online_[shown_[indexOfRow(focus_)]].likes) stats::bump(stats::StagesLiked);
            online_[shown_[indexOfRow(focus_)]].likes = count;
            showToast("Liked! (" + std::to_string(count) + ")");
        } else {
            showToast(error.empty() ? "Like failed" : error);
        }
        return Action::None;
    }
    if (label == "Rate this stage") { rateStars_ = 3; popup_ = Popup::Rate; return Action::None; }
    if (label.rfind("Search stages made by", 0) == 0) {
        LevelFilter& f = filter_[static_cast<int>(tab_)];
        f = {};
        f.creator = s->creator;
        closePopup();
        focus_ = 0;
        applyFilter();
        return Action::None;
    }
    return Action::None;
}

// --- level codes and files ---

void LevelsHub::openShare() {
    popTitle_ = "Level codes and files";
    popMenu_ = UiMenu{};
    if (remote() && tab_ == Tab::Online) popMenu_.add("Enter online level code");
    popMenu_.add("Enter level code");
    popMenu_.add("Import level file");
    popMenu_.add("Back");
    popMenu_.layout(kW / 2 - 70, 0, 140, 12, 3);
    const UiRect b = popMenu_.bounds();
    popMenu_.layout(kW / 2 - 70, kH / 2 - b.h / 2 + 6, 140, 12, 3);
    popup_ = Popup::Actions;
    sound_ = MenuSound::Confirm;
}

void LevelsHub::openCodeEntry() {
    shared_ = DecodedLevelCode{};
    popTitle_ = "Enter level code";
    popup_ = Popup::Code;
    popMenu_ = UiMenu{};
    popMenu_.add("Type code");
    popMenu_.add("Paste code");
    popMenu_.add("Back");
    popMenu_.layout(kW / 2 - 70, 114, 140, 12, 3);
    char* clip = SDL_GetClipboardText();  // a code already on the clipboard is read right away
    const bool has = clip && std::string(clip).find("MVR") != std::string::npos;
    if (clip) SDL_free(clip);
    if (has) pasteCode();
}

void LevelsHub::pasteCode() {
    char* clip = SDL_GetClipboardText();
    const std::string text = clip ? clip : "";
    if (clip) SDL_free(clip);
    useCode(text);
}

void LevelsHub::useCode(const std::string& text) {
    shared_ = decodeLevelCode(text);
    popMenu_ = UiMenu{};
    if (shared_.ok) {
        popMenu_.add("Save & Play");
        popMenu_.add("Save & Edit");
        popMenu_.add("Save to My Levels");
    }
    popMenu_.add("Type code");
    popMenu_.add("Paste code");
    popMenu_.add("Back");
    popMenu_.layout(kW / 2 - 70, 114, 140, 12, 3);
    sound_ = shared_.ok ? MenuSound::Confirm : MenuSound::Move;
}

// Share pop-up and Code window buttons, plus the row actions for codes / files. True when `label` was one of them.
bool LevelsHub::runShareAction(const std::string& label, Action& result) {
    result = Action::None;
    if (label == "Enter level code") { openCodeEntry(); return true; }
    if (label == "Paste code") { pasteCode(); return true; }
    if (label == "Type code") { typeCodeRequested_ = true; return true; }
    if (label == "Import level file") {
        closePopup();
        const std::string src = openFileDialog("Import a Multiverse level",
                                               "Multiverse levels (*.map;*.sfmb_map)\0*.map;*.sfmb_map\0All files (*.*)\0*.*\0", myDir_);
        if (src.empty()) return true;
        const FileResult r = importLevelFile(src, myDir_);
        if (!r.ok) { showToast(r.error); return true; }
        setTab(Tab::Mine);
        rescanMine();
        applyFilter();
        reselect(r.path);
        showToast("Imported " + fs::path(r.path).stem().string());
        return true;
    }
    if (label == "Save & Play" || label == "Save & Edit" || label == "Save to My Levels") {
        const FileResult r = saveDecodedLevel(shared_, myDir_);
        closePopup();
        if (!r.ok) { showToast(r.error); return true; }
        setTab(Tab::Mine);
        rescanMine();
        applyFilter();
        reselect(r.path);
        showToast("Saved " + fs::path(r.path).stem().string() + " to My Levels");
        chosen_ = r.path;
        if (label == "Save & Play") result = Action::Play;
        else if (label == "Save & Edit") result = Action::Edit;
        return true;
    }
    if (label == "Copy level code") {
        std::string code, error;
        closePopup();
        if (!levelFileToCode(actionPath_, code, error)) { showToast(error); return true; }
        SDL_SetClipboardText(code.c_str());
        showToast("Level code copied (" + std::to_string(code.size()) + " characters)");
        return true;
    }
    if (label == "Clear check (unlocks upload)" || label == "Clear check (done, play again)") {
        closePopup();
        chosen_ = actionPath_;
        result = Action::ClearCheck;
        return true;
    }
    if (label == "Upload online (clear it first)") {
        closePopup();
        showToast("Beat your level first: choose Clear check. Any edit locks this again.");
        return true;
    }
    if (label == "Copy online code") {
        closePopup();
        const auto rec = store_ ? store_->upload(fs::path(actionPath_).filename().string()) : std::nullopt;
        if (rec && !rec->shareCode.empty()) {
            SDL_SetClipboardText(rec->shareCode.c_str());
            showToast("Online code " + rec->shareCode + " copied");
        }
        return true;
    }
    if (label == "Upload online" || label == "Update online") {
        closePopup();
        if (job_) { showToast("Please wait, still working..."); return true; }
        std::string code, error;
        if (!store_ || !levelFileToCode(actionPath_, code, error)) { showToast(store_ ? error : "Online upload is not available here"); return true; }
        showToast(label == "Update online" ? "Updating..." : "Uploading...");
        const std::shared_ptr<OnlineLevelStore> store = store_;
        const std::string key = fs::path(actionPath_).filename().string();
        std::string thumbFile;
        if (thumbs_)
            for (const LevelInfo& m : mine_)
                if (m.path == actionPath_) thumbFile = thumbs_->cachePath(m);
        startJob(JobKind::Upload, [store, key, code, thumbFile](Job& j, IStageService& svc) {
            UploadResult r;
            j.ok = runUpload(svc, *store, key, code, r, thumbFile);
            j.message = r.message;
            j.shareCode = r.shareCode;
            if (j.shareCode.empty() && j.ok)
                if (const auto rec = store->upload(key)) j.shareCode = rec->shareCode;
        });
        return true;
    }
    if (label == "Enter online level code") { openOnlineCode(); return true; }
    if (label == "Export level file") {
        closePopup();
        const std::string dst = saveFileDialog("Export level", "Binary level (*.sfmb_map)\0*.sfmb_map\0",
                                               fs::path(actionPath_).stem().string() + ".sfmb_map", myDir_);
        if (dst.empty()) return true;
        std::string error;
        if (!exportLevelFile(actionPath_, dst, error)) showToast("Export failed: " + error);
        else showToast("Exported " + fs::path(dst).filename().string());
        return true;
    }
    return false;
}

void LevelsHub::typeText(const std::string& text) {
    if (popup_ != Popup::Text || fields_.empty()) return;
    std::string& v = fields_[field_].second;
    for (char c : text)
        if (static_cast<unsigned char>(c) >= 32 && v.size() < 64) v += c;
}

std::string LevelsHub::textFieldLabel(int i) const {
    if (i < 0 || i >= textFieldCount()) return popTitle_;
    std::string l = fields_[static_cast<size_t>(i)].first;  // "Stage Title: " -> "Stage Title"
    while (!l.empty() && (l.back() == ' ' || l.back() == ':')) l.pop_back();
    return textFieldCount() > 1 ? popTitle_ + ": " + l : l;
}

void LevelsHub::cancelText() {
    if (popup_ == Popup::Text) closePopup();
}

LevelsHub::Action LevelsHub::submitText() {
    if (popup_ != Popup::Text) return Action::None;
    sound_ = MenuSound::Confirm;
    if (textPurpose_ == TextPurpose::Search) {
        LevelFilter& f = filter_[static_cast<int>(tab_)];
        f.title = fields_.size() > 0 ? fields_[0].second : "";
        f.creator = fields_.size() > 1 ? fields_[1].second : "";
        closePopup();
        focus_ = 0;
        first_ = 0;
        applyFilter();
        return Action::None;
    }
    if (textPurpose_ == TextPurpose::OnlineCode) {
        const std::string code = fields_.empty() ? "" : fields_[0].second;
        if (job_) { showToast("Please wait, still working..."); return Action::None; }
        closePopup();
        showToast("Looking for the level...");
        startJob(JobKind::Lookup, [code](Job& j, IStageService& svc) { j.ok = svc.findByCode(code, j.found, j.error); });
        return Action::None;
    }
    const std::string oldFile = fs::path(actionPath_).filename().string();
    const FileResult r = renameLevel(actionPath_, fields_.empty() ? "" : fields_[0].second);
    if (!r.ok) { showToast(r.error); return Action::None; }  // stays open to fix the name
    if (store_) store_->renameLevel(oldFile, fs::path(r.path).filename().string());  // the edit key follows the level
    closePopup();
    rescanMine();
    applyFilter();
    reselect(r.path);
    showToast("Renamed to " + fs::path(r.path).stem().string());
    return Action::None;
}

int LevelsHub::keyCount() const { return kKeyTotal; }

std::string LevelsHub::keyLabel(int key) const {
    if (key < kCharKeys) {
        char c = kKeyChars[key];
        if (!upper_ && c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        return std::string(1, c);
    }
    switch (key) {
        case kKeySpace: return "Space";
        case kKeyDel: return "Del";
        case kKeyCase: return upper_ ? "abc" : "ABC";
        case kKeyNext: return "Next";
        case kKeyOk: return "OK";
        default: return "Back";
    }
}

void LevelsHub::keyPressed(int key) {
    if (fields_.empty()) return;
    std::string& v = fields_[field_].second;
    sound_ = MenuSound::Confirm;
    if (key < kCharKeys) typeText(keyLabel(key));
    else if (key == kKeySpace) typeText(" ");
    else if (key == kKeyDel) popUtf8(v);
    else if (key == kKeyCase) upper_ = !upper_;
    else if (key == kKeyNext) field_ = (field_ + 1) % static_cast<int>(fields_.size());
    else if (key == kKeyOk) pending_ = submitText();
    else closePopup();
}

UiRect LevelsHub::keyRect(int key, UiRect area) const {
    constexpr int kw = 16, kh = 12, gap = 2;
    if (key < kCharKeys)
        return {area.x + (key % kKeyCols) * (kw + gap), area.y + (key / kKeyCols) * (kh + gap), kw, kh};
    const int rowW = kKeyCols * (kw + gap) - gap;
    const int w = (rowW - (kSpecialCount - 1) * gap) / kSpecialCount;
    return {area.x + (key - kCharKeys) * (w + gap), area.y + 3 * (kh + gap), w, kh};
}

LevelsHub::Action LevelsHub::updatePopup(const UiInput& in) {
    switch (popup_) {
        case Popup::Text: {
            // Pad: move on the on-screen keyboard. Rows: 0..2 characters, 3 special keys.
            const UiRect area{0, 0, 0, 0};
            const UiRect cur = keyRect(key_, area);
            auto nearestInRow = [&](int row) {
                int best = 0, bestD = 1 << 30;
                const int lo = row < 3 ? row * kKeyCols : kCharKeys, hi = row < 3 ? lo + kKeyCols : kKeyTotal;
                for (int k = lo; k < hi; ++k) {
                    const UiRect rc = keyRect(k, area);
                    const int d = std::abs((rc.x + rc.w / 2) - (cur.x + cur.w / 2));
                    if (d < bestD) { bestD = d; best = k; }
                }
                return best;
            };
            const int row = key_ < kCharKeys ? key_ / kKeyCols : 3;
            if (in.up) { key_ = nearestInRow((row + 3) % 4); sound_ = MenuSound::Move; }
            if (in.down) { key_ = nearestInRow((row + 1) % 4); sound_ = MenuSound::Move; }
            if (in.left || in.right) {
                const int lo = row < 3 ? row * kKeyCols : kCharKeys, n = row < 3 ? kKeyCols : kSpecialCount;
                key_ = lo + ((key_ - lo + (in.right ? 1 : n - 1)) % n);
                sound_ = MenuSound::Move;
            }
            if (in.confirm) keyPressed(key_);
            if (in.cancel) closePopup();
            break;
        }
        case Popup::Rate:
            if (in.left && rateStars_ > 1) { --rateStars_; sound_ = MenuSound::Move; }
            if (in.right && rateStars_ < 5) { ++rateStars_; sound_ = MenuSound::Move; }
            if (in.cancel) popup_ = Popup::Detail;
            if (in.confirm) {
                sound_ = MenuSound::Confirm;
                double rating = 0;
                std::string error;
                const StageMeta* s = focusedStage();
                if (s && service_ && service_->rate(*s, rateStars_, rating, error)) {
                    online_[shown_[indexOfRow(focus_)]].rating = rating;
                    showToast("Rated " + std::to_string(rateStars_) + " (now " + ratingText(rating) + ")");
                } else {
                    showToast(error.empty() ? "Rating failed" : error);
                }
                popup_ = Popup::Detail;
            }
            break;
        case Popup::Filter: {
            if ((in.left || in.right) && popMenu_.focus() < static_cast<int>(popMenu_.items.size()) - 2) {
                filterChange(popMenu_.focus(), in.right ? 1 : -1);
                sound_ = MenuSound::Move;
                break;
            }
            const UiMenu::Event e = popMenu_.update(in);
            cue(e);
            if (e == UiMenu::Event::Cancelled) closePopup();
            else if (e == UiMenu::Event::Activated) filterChange(popMenu_.focus(), 1);
            break;
        }
        default: {
            const UiMenu::Event e = popMenu_.update(in);
            cue(e);
            if (e == UiMenu::Event::Cancelled) {
                closePopup();
            } else if (e == UiMenu::Event::Activated) {
                return runAction(popMenu_.items[popMenu_.focus()].label);
            }
            break;
        }
    }
    if (popup_ == Popup::Filter) {  // labels follow the values
        const std::vector<std::string> rows = filterRows();
        for (size_t i = 0; i < rows.size() && i < popMenu_.items.size(); ++i) popMenu_.items[i].label = rows[i];
    }
    if (pending_ != Action::None) {
        const Action a = pending_;
        pending_ = Action::None;
        return a;
    }
    return Action::None;
}

bool LevelsHub::wantsText() const { return popup_ == Popup::Text; }

bool LevelsHub::padButton(int button) {
    if (popup_ == Popup::Text) {
        if (button == PadButton::Start) { pending_ = submitText(); return true; }
        if (button == PadButton::X) { keyPressed(kKeyDel); return true; }
        if (button == PadButton::Y) { keyPressed(kKeySpace); return true; }
        return false;
    }
    if (popup_ != Popup::None) return false;
    switch (button) {
        case PadButton::LeftShoulder: setTab(static_cast<Tab>((static_cast<int>(tab_) + kTabCount - 1) % kTabCount)); sound_ = MenuSound::Move; return true;
        case PadButton::RightShoulder: setTab(static_cast<Tab>((static_cast<int>(tab_) + 1) % kTabCount)); sound_ = MenuSound::Move; return true;
        case PadButton::X: openSearch(); return true;
        case PadButton::Y: openFilter(); return true;
        default: return false;
    }
}

bool LevelsHub::handleEvent(const SDL_Event& e) {
    const ScreenLayout& s = screenLayout();
    if (popup_ == Popup::Code && e.type == SDL_KEYDOWN && (e.key.keysym.mod & KMOD_CTRL) && e.key.keysym.sym == SDLK_v) {
        pasteCode();
        return true;
    }
    // Text pop-up: every key is ours.
    if (popup_ == Popup::Text) {
        if (e.type == SDL_TEXTINPUT) {
            if (!swallowText_) typeText(e.text.text);
            swallowText_ = false;
            return true;
        }
        if (e.type == SDL_KEYDOWN) {
            switch (e.key.keysym.sym) {
                case SDLK_BACKSPACE: popUtf8(fields_[field_].second); break;
                case SDLK_RETURN: case SDLK_KP_ENTER: pending_ = submitText(); break;
                case SDLK_ESCAPE: closePopup(); break;
                case SDLK_TAB: case SDLK_DOWN: case SDLK_UP:
                    field_ = (field_ + 1) % static_cast<int>(fields_.size());
                    break;
                default: break;
            }
            return true;
        }
        if (e.type == SDL_KEYUP) return true;
    }
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEWHEEL) {
        int mx = 0, my = 0;
        if (e.type == SDL_MOUSEMOTION) {
            mx = e.motion.x - s.menuX;
            my = e.motion.y - s.menuY;
            // A resting cursor (the window opening under it) must not steal focus from the keys / pad: hover only
            // counts once the mouse has really moved.
            const bool moved = lastMouseX_ != INT32_MIN && (mx != lastMouseX_ || my != lastMouseY_);
            lastMouseX_ = mx;
            lastMouseY_ = my;
            if (!moved) return true;
        }
        else if (e.type == SDL_MOUSEBUTTONDOWN) { mx = e.button.x - s.menuX; my = e.button.y - s.menuY; }
        if (e.type == SDL_MOUSEWHEEL) {
            if (popup_ != Popup::None) return true;
            first_ = std::clamp(first_ - e.wheel.y, 0, std::max(0, rowCount() - kRows));
            focus_ = std::clamp(focus_, first_, first_ + kRows - 1);
            focus_ = std::clamp(focus_, 0, std::max(0, rowCount() - 1));
            return true;
        }
        const bool click = e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT;
        if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_RIGHT) {
            if (popup_ == Popup::Rate) popup_ = Popup::Detail;
            else if (popup_ != Popup::None) closePopup();
            return true;
        }
        if (popup_ == Popup::Text) {
            const UiRect win{kW / 2 - 130, 52, 260, 136};
            const UiRect kb{win.x + 14, win.y + 18 + static_cast<int>(fields_.size()) * 14 + 4, 0, 0};
            for (int k = 0; k < kKeyTotal; ++k)
                if (keyRect(k, kb).contains(mx, my)) {
                    key_ = k;
                    if (click) keyPressed(k);
                    return true;
                }
            for (int i = 0; i < static_cast<int>(fields_.size()); ++i)
                if (UiRect{win.x + 8, win.y + 16 + i * 14, win.w - 16, 12}.contains(mx, my) && click) field_ = i;
            return true;
        }
        if (popup_ == Popup::Rate) {
            if (click) {
                const UiRect win{kW / 2 - 80, 92, 160, 56};
                for (int i = 0; i < 5; ++i)
                    if (UiRect{win.x + 30 + i * 20, win.y + 18, 20, 14}.contains(mx, my)) rateStars_ = i + 1;
            }
            return true;
        }
        if (popup_ != Popup::None) {
            const int hit = popMenu_.hit(mx, my);
            if (hit >= 0) {
                popMenu_.setFocus(hit);
                if (click) {
                    if (popup_ == Popup::Filter) filterChange(hit, 1);
                    else pending_ = runAction(popMenu_.items[hit].label);
                    if (popup_ == Popup::Filter) {
                        const std::vector<std::string> rows = filterRows();
                        for (size_t i = 0; i < rows.size() && i < popMenu_.items.size(); ++i) popMenu_.items[i].label = rows[i];
                    }
                }
            }
            return true;
        }
        for (int t = 0; t < kTabCount; ++t)
            if (click && tabRect(t).contains(mx, my)) {
                if (static_cast<int>(tab_) != t) { setTab(static_cast<Tab>(t)); sound_ = MenuSound::Move; }
                return true;
            }
        for (int b = 0; b < kBarCount; ++b)
            if (barRect(b).contains(mx, my)) {
                zone_ = Zone::Bar;
                barFocus_ = b;
                if (click) pending_ = activateBar(b);
                return true;
            }
        if (click && UiRect{kListX, kListY, kListW, kListH}.contains(mx, my) && retryOnline()) return true;
        for (int v = 0; v < kRows; ++v)
            if (rowRect(v).contains(mx, my) && first_ + v < rowCount()) {
                zone_ = Zone::List;
                focus_ = first_ + v;
                if (click) pending_ = openRow(focus_);
                return true;
            }
        return e.type == SDL_MOUSEMOTION;
    }
    if (e.type != SDL_KEYDOWN || popup_ != Popup::None) return false;
    const SDL_Keycode k = e.key.keysym.sym;
    const bool ctrl = (e.key.keysym.mod & KMOD_CTRL) != 0;
    const int t = static_cast<int>(tab_);
    if (k == SDLK_q || (k == SDLK_TAB && (e.key.keysym.mod & KMOD_SHIFT))) { setTab(static_cast<Tab>((t + kTabCount - 1) % kTabCount)); sound_ = MenuSound::Move; return true; }
    if (k == SDLK_e || k == SDLK_TAB) { setTab(static_cast<Tab>((t + 1) % kTabCount)); sound_ = MenuSound::Move; return true; }
    if (k == SDLK_SLASH || (ctrl && k == SDLK_f)) {
        openSearch();
        swallowText_ = k == SDLK_SLASH;  // the '/' also arrives as text: not part of the search
        return true;
    }
    if (k == SDLK_F3) { openFilter(); return true; }
    if (k == SDLK_PAGEUP) { moveFocus(-kRows); return true; }
    if (k == SDLK_PAGEDOWN) { moveFocus(kRows); return true; }
    if (k == SDLK_HOME) { moveFocus(-rowCount()); return true; }
    if (k == SDLK_END) { moveFocus(rowCount()); return true; }
    if (k == SDLK_F5 && tab_ == Tab::Online) { ensureOnline(true); applyFilter(); showToast(remote() ? "Reloading the online list..." : "Stage list reloaded"); return true; }
    const LevelInfo* lv = focusedLevel();
    if (lv && lv->source != LevelSource::Game && (k == SDLK_F2 || k == SDLK_DELETE)) {
        actionPath_ = lv->path;
        if (k == SDLK_F2 && lv->source == LevelSource::Mine) openRename();
        else if (k == SDLK_F2) return true;
        else pending_ = runAction("Delete");
        return true;
    }
    return false;
}

// --- drawing ---

UiRect LevelsHub::tabRect(int t) const { return {kListX + t * 134, 1, 132, 13}; }

UiRect LevelsHub::rowRect(int v) const {
    const int w = rowCount() > kRows ? kListW - 12 : kListW;  // room for the scrollbar
    return {kListX, kListY + v * kRowH, w, kRowH};
}

UiRect LevelsHub::barRect(int item) const {
    switch (item) {  // Demo 2.1 x positions (confirmed) except Filter (ours: 2019 / v7.8 have the filter button)
        case kBarBack: return {8, kBarY, 24, 24};
        case kBarRandom: return {36, kBarY, 24, 24};
        case kBarFilter: return {kW - 88, kBarY, 24, 24};
        case kBarReset: return {kW - 60, kBarY, 24, 24};
        case kBarShare: return {64, kBarY, 24, 24};
        default: return {kW - 32, kBarY, 24, 24};
    }
}

void LevelsHub::drawBackground(SDL_Renderer* r, const UiSkin& skin, int w, int h) const {
    SDL_Texture* t = art_ && !stageWorld_.frames.empty() ? art_->get(stageWorld_.image) : nullptr;
    if (!t) { skin.dim(r, w, h, 0xC0000000); return; }
    // StageWorld frame 0: a 4x128 navy-to-teal strip, stretched over the canvas (2019 GameStateWorldStage loads the
    // sheet, confirmed; how it is stretched is inferred).
    SDL_Rect area;
    SDL_RenderGetViewport(r, &area);
    SDL_RenderSetViewport(r, nullptr);
    const ScreenLayout& s = screenLayout();
    const SpriteFrame& f = stageWorld_.frames[0];
    SDL_Rect src{f.x, f.y, f.w, f.h}, dst{0, 0, std::max(w, s.uiW), std::max(h, s.uiH)};
    SDL_RenderCopy(r, t, &src, &dst);
    SDL_RenderSetViewport(r, &area);
}

void LevelsHub::drawThumb(SDL_Renderer* r, const UiSkin& skin, const LevelInfo* lv, UiRect rc) {
    skin.panel(r, rc, PanelStyle::Fill, 0xFF000000);
    if (!lv || lv->path.empty()) {
        skin.text(r, "-", rc.x + rc.w / 2, rc.y + rc.h / 2 - 4, kGrey, BitmapFont::Align::Center);
        return;
    }
    SDL_Texture* t = thumbs_ ? thumbs_->get(*lv) : nullptr;
    if (t) {
        SDL_Rect dst{rc.x, rc.y, rc.w, rc.h};
        SDL_RenderCopy(r, t, nullptr, &dst);
    } else {
        const bool bad = lv->broken || (thumbs_ && thumbs_->failed(*lv));
        skin.text(r, bad ? "?" : "...", rc.x + rc.w / 2, rc.y + rc.h / 2 - 4, kGrey, BitmapFont::Align::Center);
    }
}

void LevelsHub::drawRow(SDL_Renderer* r, const UiSkin& skin, int row, UiRect rc, bool focused) {
    if (focused) skin.panel(r, rc, PanelStyle::Fill, kFocusColour);
    const BitmapFont& font = skin.font();
    const UiRect thumb{rc.x + 2, rc.y + 1, kThumbW, kThumbH};
    const int tx = rc.x + kThumbW + 8, right = rc.x + rc.w - 4;
    if (newRow(row)) {
        skin.panel(r, thumb, PanelStyle::Fill, 0xFF000000);
        skin.text(r, "+", thumb.x + thumb.w / 2, thumb.y + 11, kYellow, BitmapFont::Align::Center);
        skin.text(r, "New level", tx, rc.y + 4, kYellow);
        skin.text(r, "Start an empty level in the editor", tx, rc.y + 13, kGrey);
        return;
    }
    const int i = indexOfRow(row);
    if (i < 0) return;
    if (tab_ == Tab::Online) {
        const size_t si = shown_[i];
        const StageMeta& s = online_[si];
        drawThumb(r, skin, si < onlinePreview_.size() ? &onlinePreview_[si] : nullptr, thumb);
        const bool have = fs::exists(downloadedPath((fs::path(myDir_) / "Downloaded").string(), s));
        const std::string badge = s.style + (s.theme.empty() ? "" : " / " + s.theme);
        skin.text(r, badge, right, rc.y + 4, kGrey, BitmapFont::Align::Right);
        skin.text(r, fit(font, s.title, right - tx - font.textWidth(badge) - 8), tx, rc.y + 4);
        skin.text(r, "by " + s.creator, tx, rc.y + 13, kGrey);
        if (!s.creatorIcon.empty()) {  // the uploader's profile icon at the right edge of the row
            auto it = iconCache_.find(s.id);
            if (it == iconCache_.end()) {
                const auto bmp = pixelart::decode(16, 16, s.creatorIcon);
                it = iconCache_.emplace(s.id, bmp ? *bmp : pixelart::Bitmap{}).first;
            }
            if (it->second.w == 16) drawCreatorIcon(r, it->second, s.creatorBg, right - 18, rc.y + 12, 1);
        }
        const double cr = clearRate(s);
        std::string stats = "Likes " + std::to_string(s.likes) + "  Downloads " + std::to_string(s.downloads) + "  Rating " +
                            ratingText(s.rating) + "  Clear " + (cr < 0 ? std::string("-") : std::to_string(static_cast<int>(cr * 100 + 0.5)) + "%");
        skin.text(r, fit(font, stats, right - tx), tx, rc.y + 22, kGrey);
        if (have) skin.text(r, "Downloaded", right, rc.y + 13, kGreen, BitmapFont::Align::Right);
        return;
    }
    const LevelInfo& lv = list()[shown_[i]];
    drawThumb(r, skin, &lv, thumb);
    std::string tag;
    unsigned tagColour = kGrey;
    if (lv.source == LevelSource::Downloaded) { tag = "Downloaded"; tagColour = kGreen; }
    else if (tab_ == Tab::Game) tag = lv.group;
    tag = fit(font, tag, 120);
    skin.text(r, tag, right, rc.y + 4, tagColour, BitmapFont::Align::Right);
    skin.text(r, fit(font, displayName(lv), right - tx - font.textWidth(tag) - 8), tx, rc.y + 4);
    if (lv.broken) {
        skin.text(r, "Can't read this file", tx, rc.y + 13, kRed);
        return;
    }
    if (!lv.creator.empty()) skin.text(r, fit(font, "by " + lv.creator, right - tx), tx, rc.y + 13, kGrey);
    else if (displayName(lv) != lv.name) skin.text(r, fit(font, lv.name, right - tx), tx, rc.y + 13, kGrey);  // the file name, when the card shows the title
    skin.text(r, fit(font, metaLine(lv), right - tx), tx, rc.y + 22, kGrey);
}

std::string LevelsHub::summary() const {
    const LevelFilter& f = filter_[static_cast<int>(tab_)];
    std::string s = "Sort by " + (tab_ == Tab::Online ? stageSortLabel(onlineSort_)
                                                      : levelSortLabel(localSort_[tab_ == Tab::Game ? 1 : 0]));
    if (!f.title.empty()) s += "  Title '" + f.title + "'";
    if (!f.creator.empty()) s += "  By '" + f.creator + "'";
    if (!f.style.empty()) s += "  " + f.style;
    if (!f.group.empty()) s += "  " + f.group;
    return s;
}

void LevelsHub::draw(SDL_Renderer* r, const UiSkin& skin) {
    if (thumbs_) thumbs_->beginFrame();
    const BitmapFont& font = skin.font();
    // Tabs
    static const char* const kTabNames[kTabCount] = {"MY LEVELS", "GAME LEVELS", "ONLINE"};
    for (int t = 0; t < kTabCount; ++t) {
        const UiRect rc = tabRect(t);
        const bool on = static_cast<int>(tab_) == t;
        skin.panel(r, rc, on ? PanelStyle::Block : PanelStyle::Fill, on ? 0xFFFFFFFF : 0xC0000000);
        std::string label = kTabNames[t];
        const size_t n = t == 0 ? mine_.size() : t == 1 ? (gameScanned_ ? game_.size() : 0) : online_.size();
        if (n > 0) label += " (" + std::to_string(n) + ")";
        skin.text(r, label, rc.x + rc.w / 2, rc.y + 3, on ? UiColor::Text : kGrey, BitmapFont::Align::Center);
    }
    if (PadPrompts::active) {
        skin.text(r, Prompt::label(Prompt::PrevTab), tabRect(0).x + 3, tabRect(0).y + 3, kGrey);
        skin.text(r, Prompt::label(Prompt::NextTab), tabRect(kTabCount - 1).x + tabRect(kTabCount - 1).w - 3, tabRect(0).y + 3, kGrey,
                  BitmapFont::Align::Right);
    }
    // List
    skin.panel(r, {kListX, kListY, kListW, kListH}, PanelStyle::Fill, kListColour);
    const int n = rowCount();
    for (int v = 0; v < kRows && first_ + v < n; ++v)
        drawRow(r, skin, first_ + v, rowRect(v), popup_ == Popup::None && zone_ == Zone::List && first_ + v == focus_);
    if (n > kRows) skin.scrollbar(r, {kListX + kListW - 10, kListY, 10, kListH}, first_, kRows, n);
    if (tab_ == Tab::Online && !onlineFetched_) {
        skin.text(r, "Loading stage list, Please wait.", kW / 2, kListY + kListH / 2 - 4, UiColor::Text, BitmapFont::Align::Center);
    } else if (tab_ == Tab::Online && !onlineError_.empty()) {
        skin.text(r, fit(font, onlineError_, kListW - 16), kW / 2, kListY + kListH / 2 - 8, kRed, BitmapFont::Align::Center);
        skin.text(r, PadPrompts::active ? "Press A to try again" : "Press Enter (or click) to try again", kW / 2,
                  kListY + kListH / 2 + 4, kGrey, BitmapFont::Align::Center);
    } else if (shown_.empty() && tab_ != Tab::Mine) {
        skin.text(r, "No results", kW / 2, kListY + kListH / 2 - 8, UiColor::Text, BitmapFont::Align::Center);
        skin.text(r, "Sadly!", kW / 2, kListY + kListH / 2 + 2, kGrey, BitmapFont::Align::Center);
    }
    // Bottom bar
    static const int kIcons[kBarCount] = {UiIcon::Back, 90, 99, UiIcon::Filter, UiIcon::Search, UiIcon::Comment};
    static const char* const kBarNames[kBarCount] = {"Back to Title", "Pick random stage", "Reset search options",
                                                      "Configure stage filters", "Search stage", "Level codes and files"};
    for (int b = 0; b < kBarCount; ++b) {
        const UiRect rc = barRect(b);
        skin.icon(r, kIcons[b], rc.x, rc.y, popup_ == Popup::None && zone_ == Zone::Bar && barFocus_ == b);
    }
    const int mid = 92, midW = kW - 88 - 4 - mid;
    skin.text(r, fit(font, summary(), midW), mid, kBarY + 3, UiColor::Text);
    std::string line2;
    if (!toast_.empty()) line2 = toast_;
    else if (zone_ == Zone::Bar) line2 = kBarNames[barFocus_];
    else {
        const int shown = static_cast<int>(shown_.size());
        const int at = indexOfRow(focus_);
        // "12 / 384" only on a stage row (not on "New level" or an empty list), then the longest hint that fits: the
        // tab keys go first (a pad's LB / RB are drawn on the tab strip already).
        std::string pos;
        if (at >= 0 && shown > 0) {
            pos = std::to_string(at + 1) + " / " + std::to_string(shown);
            if (shown != static_cast<int>(totalCount())) pos += " of " + std::to_string(totalCount());
        }
        const std::string search = PadPrompts::active ? Prompt::label(Prompt::Alt) + " search" : std::string("/ search");
        const std::string filter = PadPrompts::active ? Prompt::label(Prompt::Alt2) + " filter" : std::string("F3 filter");
        const std::string tabs = Prompt::tabs() + " tab";
        const std::string sep = pos.empty() ? "" : "  ";
        for (const std::string& c : {pos + sep + search + "  " + filter + "  " + tabs, pos + sep + search + "  " + filter, pos + sep + search, pos}) {
            line2 = c;
            if (font.textWidth(c) <= midW) break;
        }
    }
    skin.text(r, fit(font, line2, midW), mid, kBarY + 13, toast_.empty() ? kGrey : kYellow);
    if (popup_ != Popup::None) drawPopup(r, skin);
}

void LevelsHub::drawKeyboard(SDL_Renderer* r, const UiSkin& skin, UiRect area) const {
    for (int k = 0; k < kKeyTotal; ++k) {
        const UiRect rc = keyRect(k, area);
        const bool on = k == key_;
        skin.panel(r, rc, PanelStyle::Fill, on ? 0xC0FFD800 : 0xB0000000);
        skin.text(r, keyLabel(k), rc.x + rc.w / 2, rc.y + 2, on ? 0xFF000000 : UiColor::Text, BitmapFont::Align::Center, !on);
    }
}

void LevelsHub::drawPopup(SDL_Renderer* r, const UiSkin& skin) {
    const BitmapFont& font = skin.font();
    skin.dim(r, kW, kH);
    switch (popup_) {
        case Popup::Actions: case Popup::Confirm: case Popup::Filter: {
            const UiRect b = popMenu_.bounds();
            const int w = std::max(b.w + 32, std::min(300, font.textWidth(popTitle_) + 40));
            const UiRect win{kW / 2 - w / 2, b.y - 22, w, b.h + 34};
            if (popup_ == Popup::Confirm) {
                skin.panel(r, win, PanelStyle::Navy);
                skin.text(r, fit(font, popTitle_, w - 16), kW / 2, win.y + 8, UiColor::Text, BitmapFont::Align::Center);
            } else {
                drawWindow(r, skin, win, fit(font, popTitle_, 280));
            }
            if (popup_ == Popup::Filter) {  // value rows: "< value >" on the focused one
                UiMenu shown = popMenu_;
                const int values = static_cast<int>(shown.items.size()) - 2;
                for (int i = 0; i < values; ++i)
                    if (i == popMenu_.focus()) shown.items[i].label = "< " + shown.items[i].label + " >";
                shown.draw(r, skin);
            } else {
                popMenu_.draw(r, skin);
            }
            break;
        }
        case Popup::Text: {
            const UiRect win{kW / 2 - 130, 52, 260, 136};
            drawWindow(r, skin, win, popTitle_);
            for (int i = 0; i < static_cast<int>(fields_.size()); ++i) {
                const UiRect rc{win.x + 8, win.y + 16 + i * 14, win.w - 16, 12};
                skin.panel(r, rc, PanelStyle::Fill, i == field_ ? 0xB0303060 : 0xB0000000);
                const int lw = font.textWidth(fields_[i].first);
                skin.text(r, fields_[i].first, rc.x + 3, rc.y + 2, kGrey);
                std::string v = fields_[i].second;
                if (i == field_ && (frame_ / 20) % 2 == 0) v += "_";
                // Long text shows its end.
                while (!v.empty() && font.textWidth(v) > rc.w - lw - 8) v.erase(v.begin());
                skin.text(r, v, rc.x + 3 + lw, rc.y + 2, i == field_ ? UiColor::TextFocus : UiColor::Text);
            }
            drawKeyboard(r, skin, {win.x + 14, win.y + 18 + static_cast<int>(fields_.size()) * 14 + 4, 0, 0});
            skin.text(r, PadPrompts::active ? Prompt::label(Prompt::Confirm) + " key  " + Prompt::label(Prompt::Alt) + " del  " + Prompt::label(Prompt::Alt2) + " space  " +
                                                   Prompt::label(Prompt::Menu) + " done  " + Prompt::label(Prompt::Back) + " cancel"
                                                 : std::string("Type, Enter = done, Esc = cancel"),
                      kW / 2, win.y + win.h - 16, kGrey, BitmapFont::Align::Center);
            break;
        }
        case Popup::Code: {
            const UiRect win{kW / 2 - 150, 30, 300, 180};
            drawWindow(r, skin, win, popTitle_);
            const int tw = win.w - 20;
            int y = win.y + 16;
            auto wrap = [&](const std::string& text, unsigned colour) {  // word wrap into the window, up to 4 lines
                std::string line;
                int lines = 0;
                size_t i = 0;
                while (i < text.size() && lines < 4) {
                    size_t e = text.find(' ', i);
                    if (e == std::string::npos) e = text.size();
                    const std::string word = text.substr(i, e - i);
                    if (!line.empty() && font.textWidth(line + " " + word) > tw) {
                        skin.text(r, line, win.x + 10, y, colour);
                        y += 10;
                        ++lines;
                        line.clear();
                    }
                    line += (line.empty() ? "" : " ") + word;
                    i = e + 1;
                }
                if (!line.empty()) { skin.text(r, line, win.x + 10, y, colour); y += 10; }
            };
            if (shared_.ok) {
                const LevelCodeInfo& in = shared_.info;
                skin.text(r, fit(font, in.title.empty() ? "(no name)" : in.title, tw), win.x + 10, y, kYellow);
                y += 12;
                if (!in.creator.empty()) { skin.text(r, fit(font, "by " + in.creator, tw), win.x + 10, y, kGrey); y += 10; }
                skin.text(r, fit(font, in.style + (in.theme.empty() ? "" : " / " + in.theme), tw), win.x + 10, y, UiColor::Text);
                y += 10;
                skin.text(r, std::to_string(in.pagesW) + " x " + std::to_string(in.pagesH) + " pages" +
                                 (in.subStages > 0 ? ", " + std::to_string(in.subStages) + " sub-stage(s)" : std::string()),
                          win.x + 10, y, UiColor::Text);
            } else if (!shared_.error.empty()) {
                wrap(shared_.error, kRed);
                y += 4;
                wrap("Copy the code again, then choose Paste code.", kGrey);
            } else {
                wrap(PadPrompts::active ? "Choose Type code to enter a level code (MVR2-...), or Paste code." : "Copy a level code (MVR2-...) from a chat, then choose Paste code or press Ctrl+V.", UiColor::Text);
            }
            popMenu_.draw(r, skin);
            break;
        }
        case Popup::Detail: case Popup::Rate: {
            const StageMeta* s = focusedStage();
            const UiRect win{kW / 2 - 150, 24, 300, 208};
            drawWindow(r, skin, win, "Stage World");
            if (!s) break;
            const size_t si = shown_[indexOfRow(focus_)];
            drawThumb(r, skin, si < onlinePreview_.size() ? &onlinePreview_[si] : nullptr, {win.x + 10, win.y + 14, kThumbBoxW, kThumbBoxH});
            const int tx = win.x + 10 + kThumbBoxW + 8, tw = win.x + win.w - 10 - tx;
            skin.text(r, fit(font, s->title, tw), tx, win.y + 14);
            skin.text(r, fit(font, "by " + s->creator, tw), tx, win.y + 24, kGrey);
            if (!s->creatorIcon.empty()) {  // 2x, top right of the window
                auto it = iconCache_.find(s->id);
                if (it == iconCache_.end()) {
                    const auto bmp = pixelart::decode(16, 16, s->creatorIcon);
                    it = iconCache_.emplace(s->id, bmp ? *bmp : pixelart::Bitmap{}).first;
                }
                if (it->second.w == 16) drawCreatorIcon(r, it->second, s->creatorBg, win.x + win.w - 44, win.y + 12, 2);
            }
            skin.text(r, "Version " + std::to_string(s->revision), tx, win.y + 34, kGrey);
            skin.text(r, s->style + (s->theme.empty() ? "" : " / " + s->theme), tx, win.y + 44, kGrey);
            skin.text(r, "Uploaded " + formatDate(s->uploaded), tx, win.y + 54, kGrey);
            if (!s->shareCode.empty()) skin.text(r, "Code " + s->shareCode, tx, win.y + 64, kYellow);
            const double cr = clearRate(*s);
            const std::string clear = (cr < 0 ? std::string("-") : std::to_string(static_cast<int>(cr * 100 + 0.5)) + "%") +
                                      " (W" + std::to_string(s->cleared) + "/L" + std::to_string(s->failed) + ")";
            skin.text(r, "Clear rate " + clear, win.x + 10, win.y + 80);
            skin.text(r, "Likes " + std::to_string(s->likes) + "  Downloads " + std::to_string(s->downloads) + "  Rating " +
                             ratingText(s->rating) + " (" + std::to_string(s->ratingCount) + ")",
                      win.x + 10, win.y + 90);
            std::string tags;
            for (const std::string& t : s->tags) tags += (tags.empty() ? "" : ", ") + t;
            skin.text(r, fit(font, s->comment.empty() ? "<No comment>" : "\"" + s->comment + "\"", win.w - 20), win.x + 10, win.y + 100, kYellow);
            if (!tags.empty()) skin.text(r, fit(font, "Tags: " + tags, win.w - 20), win.x + 10, win.y + 110, kGrey);
            popMenu_.draw(r, skin);
            if (popup_ == Popup::Rate) {
                skin.dim(r, kW, kH);
                const UiRect rw{kW / 2 - 80, 92, 160, 56};
                drawWindow(r, skin, rw, "Rate this stage");
                for (int i = 0; i < 5; ++i)
                    skin.text(r, i < rateStars_ ? "*" : "-", rw.x + 40 + i * 20, rw.y + 20, i < rateStars_ ? kYellow : kGrey,
                              BitmapFont::Align::Center);
                skin.text(r, "< " + std::to_string(rateStars_) + " / 5 >", rw.x + rw.w / 2, rw.y + 36, UiColor::Text,
                          BitmapFont::Align::Center);
            }
            break;
        }
        default: break;
    }
}

}  // namespace mvr
