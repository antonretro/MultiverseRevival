#include "engine/ui/Loading.h"
#include <SDL.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <map>
#include <thread>
#include "engine/ui/Kit.h"

namespace mvr {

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

namespace loading { namespace { int g_cleanOpen = 0; } bool cleanBackdrop() { return g_cleanOpen > 0; } }

LoadingScope::LoadingScope(const std::string& label, bool blocking, bool cleanBackdrop)
    : label_(label), blocking_(blocking), clean_(blocking && cleanBackdrop) {
    if (clean_) ++loading::g_cleanOpen;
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

std::thread::id g_mainThread;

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
    if (!g_presenter || g_presenting || std::this_thread::get_id() != g_mainThread) return;
    g_presenting = true;
    g_presenter();
    g_lastPresent = LoadingIndicator::nowSec();
    g_presenting = false;
}

void pump() {
    if (!g_presenter || g_presenting || LoadingIndicator::get().active() == 0) return;
    if (LoadingIndicator::nowSec() - g_lastPresent < 0.06) return;
    presentBlocking();
}

}  // namespace loading
}  // namespace mvr
