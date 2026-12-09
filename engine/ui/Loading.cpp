#include "engine/ui/Loading.h"
#include <SDL.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <map>
#include <thread>
#include "engine/ui/Kit.h"
#if defined(_WIN32) && !defined(__3DS__)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#endif

namespace mvr {

namespace {
// b6-loadfix: the game's private memory in MB (the log line after a slow load: a leak across levels shows as a climb); -1 elsewhere.
long privateMb() {
#if defined(_WIN32) && !defined(__3DS__)
    PROCESS_MEMORY_COUNTERS_EX pmc{};
    // (kernel32's K32 entry: no psapi library to link)
    if (K32GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc), sizeof pmc))
        return static_cast<long>(pmc.PrivateUsage / (1024 * 1024));
#endif
    return -1;
}
}  // namespace

LoadingIndicator& LoadingIndicator::get() {
    static LoadingIndicator inst;
    return inst;
}

double LoadingIndicator::nowSec() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

int LoadingIndicator::begin(const std::string& label, bool immediate, double now) {
    std::lock_guard<std::mutex> lk(m_);
    if (waits_.empty()) {
        firstStart_ = now;
        immediate_ = false;
    }
    if (immediate) immediate_ = true;
    const int id = nextId_++;
    waits_.push_back({id, label});
    lastLabel_ = label;
    return id;
}

void LoadingIndicator::end(int id, double now) {
    std::lock_guard<std::mutex> lk(m_);
    waits_.erase(std::remove_if(waits_.begin(), waits_.end(), [id](const Wait& w) { return w.id == id; }), waits_.end());
    if (!waits_.empty()) lastLabel_ = waits_.back().label;
    (void)now;
}

bool LoadingIndicator::visible(double now) {
    std::lock_guard<std::mutex> lk(m_);
    if (!shown_) {
        if (!waits_.empty() && (immediate_ || now - firstStart_ >= kDelaySec - 1e-6)) {  // (1e-6: the clock is a double)
            shown_ = true;
            shownAt_ = now;
        }
    } else if (waits_.empty() && now - shownAt_ >= kMinShowSec - 1e-6) {
        shown_ = false;
    }
    return shown_;
}

std::string LoadingIndicator::label() {
    std::lock_guard<std::mutex> lk(m_);
    return waits_.empty() ? lastLabel_ : waits_.back().label;
}

int LoadingIndicator::active() {
    std::lock_guard<std::mutex> lk(m_);
    return static_cast<int>(waits_.size());
}

void LoadingIndicator::reset() {
    std::lock_guard<std::mutex> lk(m_);
    waits_.clear();
    shown_ = false;
    immediate_ = false;
    lastLabel_.clear();
}

namespace {
// How long each blocking kind took last time: a kind that was fast (< 100 ms) does not paint a frame first, so a quick load never
// flashes the spinner (the 150 ms rule). The first time a kind is seen it is assumed slow.
std::mutex g_histM;
std::map<std::string, double> g_lastSec;
}  // namespace

namespace loading {
namespace {
int g_cleanOpen = 0;
int g_blockingOpen = 0;  // b6-loadfix: open blocking scopes (main-thread work); only while one is open may pump() present
// b6-loadfix: frames painted during the outermost blocking scope and the longest time the screen stood still (the log line
// at its end: proof the card kept moving, and a slow step to find when it did not).
int g_frames = 0;
double g_lastFrame = 0, g_maxStill = 0;
}  // namespace
static void noteFrame(double now) {
    if (g_blockingOpen <= 0) return;
    if (g_lastFrame > 0) g_maxStill = std::max(g_maxStill, now - g_lastFrame);
    g_lastFrame = now;
    ++g_frames;
}
bool cleanBackdrop() { return g_cleanOpen > 0; }
}  // namespace loading

LoadingScope::LoadingScope(const std::string& label, bool blocking, bool cleanBackdrop)
    : label_(label), blocking_(blocking), clean_(blocking && cleanBackdrop) {
    if (clean_) ++loading::g_cleanOpen;
    if (blocking_ && loading::g_blockingOpen++ == 0) {
        loading::g_frames = 0;
        loading::g_lastFrame = LoadingIndicator::nowSec();
        loading::g_maxStill = 0;
    }
    bool show = blocking;
    if (blocking) {
        std::lock_guard<std::mutex> lk(g_histM);
        const auto it = g_lastSec.find(label);
        show = it == g_lastSec.end() || it->second >= 0.10;
    }
    t0_ = LoadingIndicator::nowSec();
    id_ = LoadingIndicator::get().begin(label, show);
    if (show) loading::presentBlocking();
}

LoadingScope::~LoadingScope() { end(); }

void LoadingScope::end() {
    if (!id_) return;
    LoadingIndicator::get().end(id_);
    id_ = 0;
    if (clean_) { --loading::g_cleanOpen; clean_ = false; }
    if (blocking_ && --loading::g_blockingOpen == 0) {
        const double now = LoadingIndicator::nowSec(), took = now - t0_;
        loading::g_maxStill = std::max(loading::g_maxStill, now - loading::g_lastFrame);
        if (took >= 0.5 || std::getenv("MVR_TIMING"))
            SDL_Log("%s: %.0f ms, %d loading frames, screen still at most %.0f ms, memory %ld MB", label_.c_str(), took * 1000.0,
                    loading::g_frames, loading::g_maxStill * 1000.0, privateMb());
#if !defined(__3DS__) && !defined(__WII__) && !defined(__WIIU__)
        // b6-loadfix review: presses made while a long load kept the card moving (pump() reads the window's messages) must not
        // fire on the new screen afterwards. Only the "down" events go: releases stay, so nothing is left held; SDL_QUIT stays.
        if (loading::g_frames > 1) {
            for (Uint32 t : {static_cast<Uint32>(SDL_KEYDOWN), static_cast<Uint32>(SDL_TEXTINPUT), static_cast<Uint32>(SDL_MOUSEBUTTONDOWN),
                             static_cast<Uint32>(SDL_MOUSEWHEEL), static_cast<Uint32>(SDL_JOYBUTTONDOWN),
                             static_cast<Uint32>(SDL_CONTROLLERBUTTONDOWN), static_cast<Uint32>(SDL_FINGERDOWN)})
                SDL_FlushEvent(t);
        }
#endif
    }
    if (blocking_ && loading::hasPresenter()) {  // loads before the first frame (boot, the attract level) do not count
        std::lock_guard<std::mutex> lk(g_histM);
        double& h = g_lastSec[label_];
        h = std::max(LoadingIndicator::nowSec() - t0_, h * 0.5);  // one slow load keeps the next few announced too
    }
}

namespace loading {

namespace {
std::function<void()> g_presenter;
bool g_presenting = false;
double g_lastPresent = -1;
}  // namespace

std::atomic<std::thread::id> g_mainThread{};  // b6-loadfix: atomic, worker threads read it (pump from vfs::read)

bool hasPresenter() { return static_cast<bool>(g_presenter); }

void setPresenter(std::function<void()> present) {
    g_presenter = std::move(present);
    g_mainThread = std::this_thread::get_id();  // only this thread may present
}

void drawOverlay(SDL_Renderer* r) {
    LoadingIndicator& li = LoadingIndicator::get();
    if (g_presenting || !li.visible()) return;
    const std::string label = li.label();
    mvr::kit::loadFonts(r);
    const mvr::kit::Canvas cv = mvr::kit::begin(r);
    const float size = 14.0f;
    const float labelW = label.empty() ? 0.0f : mvr::kit::textW(label, 8.0f, mvr::kit::Weight::Bold) + 8.0f;
    const float w = size + 12.0f + labelW, h = size + 8.0f;
    const float x = cv.w - 6.0f - w, y = 6.0f;
    // The theme's panel and ink (light mode: a light chip with dark ink; it was a black chip with white ink in every theme).
    const mvr::kit::Look& L = mvr::kit::look();
    mvr::kit::fill(r, {x, y, w, h}, mvr::kit::withAlpha(L.panel, 0.92f));
    mvr::kit::roundFrame(r, {x, y, w, h}, 0, 1.0f / cv.scale, L.border);
    mvr::kit::spinner(r, x + 6.0f + size * 0.5f, y + h * 0.5f, size, L.text, label);
    mvr::kit::end(r);
}

void drawBlocking(SDL_Renderer* r) {
    LoadingIndicator& li = LoadingIndicator::get();
    const std::string label = li.label();
    mvr::kit::loadFonts(r);
    const mvr::kit::Canvas cv = mvr::kit::begin(r);
    if (!cleanBackdrop()) mvr::kit::scrim(r, 0.5f);  // over the last world picture (Window::repeatWorld); a clean one is black already
    const float size = 28.0f;
    const float ts = std::clamp(size * 0.55f, 7.0f, 14.0f);  // the size kit::spinner draws its label at
    const float tw = label.empty() ? 0.0f : mvr::kit::textW(label, ts, mvr::kit::Weight::Bold);
    const float w = std::max(110.0f, 14.0f + size + std::max(3.0f, size * 0.3f) + tw + 16.0f), h = 48.0f;
    const float x = (cv.w - w) * 0.5f, y = (cv.h - h) * 0.5f;
    mvr::kit::panel(r, {x, y, w, h});
    mvr::kit::spinner(r, x + 14.0f + size * 0.5f, y + h * 0.5f, size, mvr::kit::look().text, label);  // theme ink on the theme panel
    mvr::kit::end(r);
}

void presentBlocking() {
    if (std::this_thread::get_id() != g_mainThread.load() || !g_presenter || g_presenting) return;
    g_presenting = true;
    g_presenter();  // (AppContext's presenter puts the renderer's target / scale / viewport back: pump() runs mid-load)
    g_lastPresent = LoadingIndicator::nowSec();
    noteFrame(g_lastPresent);
    g_presenting = false;
}

void pump() {
    // b6-loadfix (Anthony: "the loading level screen always is frozen"): nothing called this, so a level load painted its card
    // once and then the window neither drew nor read its messages until the load ended (a still card; Windows' "not
    // responding" on a slow PC). Loaders call it between their steps: on the main thread, while a BLOCKING scope is open (a
    // background wait - music, a download - must never present in the middle of a normal frame), at most every ~50 ms.
#if defined(__3DS__) || defined(__WII__) || defined(__WIIU__)
    return;  // consoles keep the old one-frame card: a present every 50 ms slows their loads (b6-loadfix review)
#endif
    // (The thread test first: file reads on worker threads call this too, and must not touch the main thread's state.)
    if (std::this_thread::get_id() != g_mainThread.load() || g_blockingOpen <= 0 || g_presenting || !g_presenter) return;
    const double now = LoadingIndicator::nowSec();
    if (now - g_lastPresent < 0.05) return;
    SDL_PumpEvents();  // the window keeps answering Windows (moving, focus) while the load runs; the events wait in SDL's queue
    if (!LoadingIndicator::get().visible(now)) return;  // a load announced as fast: the card only once it has lasted 0.15 s
    presentBlocking();
}

}  // namespace loading
}  // namespace mvr
