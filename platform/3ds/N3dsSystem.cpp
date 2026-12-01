// 3DS start-up (ours): memory split and the SD folders. SDL's own 3DS main (SDL_n3ds_main.c) turns on the New 3DS
// 804 MHz clock + L2 cache (osSetSpeedupEnable) and mounts romfs before our main runs.
#ifdef __3DS__
#include "engine/core/Prof.h"
#include <3ds.h>
#include <SDL.h>
#include <malloc.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <string>
#include "platform/3ds/N3dsRender.h"
#include "platform/3ds/N3dsSystem.h"
#include "engine/core/GameLoop.h"
#include <sys/stat.h>

extern "C" {
extern char* fake_heap_start;
extern char* fake_heap_end;
extern u32 __ctru_heap, __ctru_heap_size, __ctru_linear_heap, __ctru_linear_heap_size;

// libctru gives at most 32 MB to linear memory (what the GPU reads). Textures live there, so take about 45% of what
// the app may use: New 3DS (124 MB mode) ~55 MB linear + ~68 MB heap; an old 3DS (64 MB mode) still gets a working
// split instead of a crash. Same steps as libctru's own __system_allocateHeaps.
void __system_allocateHeaps(void) {
    u32 tmp = 0;
    s64 limit = 0, used = 0;
    Handle res = 0;
    u32 remaining;
    if (R_SUCCEEDED(svcGetResourceLimit(&res, CUR_PROCESS_HANDLE))) {
        ResourceLimitType t = RESLIMIT_COMMIT;
        svcGetResourceLimitLimitValues(&limit, res, &t, 1);
        svcGetResourceLimitCurrentValues(&used, res, &t, 1);
        svcCloseHandle(res);
    }
    remaining = static_cast<u32>(limit - used) & ~0xFFFu;
    __ctru_linear_heap_size = (remaining / 100 * 45) & ~0xFFFu;
    if (__ctru_linear_heap_size < (16u << 20)) __ctru_linear_heap_size = remaining / 2 & ~0xFFFu;
    __ctru_heap_size = remaining - __ctru_linear_heap_size;

    __ctru_heap = OS_HEAP_AREA_BEGIN;
    if (R_FAILED(svcControlMemory(&tmp, __ctru_heap, 0, __ctru_heap_size, MEMOP_ALLOC, static_cast<MemPerm>(MEMPERM_READ | MEMPERM_WRITE))))
        svcBreak(USERBREAK_PANIC);
    if (R_FAILED(svcControlMemory(&__ctru_linear_heap, 0, 0, __ctru_linear_heap_size, MEMOP_ALLOC_LINEAR,
                                  static_cast<MemPerm>(MEMPERM_READ | MEMPERM_WRITE))))
        svcBreak(USERBREAK_PANIC);
    mappableInit(OS_MAP_AREA_BEGIN, OS_MAP_AREA_END);
    fake_heap_start = reinterpret_cast<char*>(__ctru_heap);
    fake_heap_end = fake_heap_start + __ctru_heap_size;
}
}

namespace {
FILE* gLog = nullptr;  // sdmc:/3ds/MultiverseRevival/log.txt: SDL_Log lines and the reason for a crash, for testers

void logLine(const char* text) {
    if (!gLog) return;
    std::fputs(text, gLog);
    std::fputc('\n', gLog);
    std::fflush(gLog);
}

void sdlLog(void*, int, SDL_LogPriority, const char* message) { logLine(message); }

[[noreturn]] void onTerminate() {
    std::string why = "terminate: ";
    if (std::exception_ptr e = std::current_exception()) {
        try { std::rethrow_exception(e); }
        catch (const std::exception& ex) { why += ex.what(); }
        catch (...) { why += "unknown exception"; }
    } else {
        why += "no exception";
    }
    logLine(why.c_str());
    std::abort();
}

struct N3dsStart {
    N3dsStart() {
        mkdir("sdmc:/3ds", 0777);
        mkdir("sdmc:/3ds/MultiverseRevival", 0777);
        gLog = std::fopen("sdmc:/3ds/MultiverseRevival/log.txt", "w");
        SDL_LogSetOutputFunction(&sdlLog, nullptr);
        std::set_terminate(&onTerminate);
        logLine(mvr::n3ds::isNew3ds() ? "Multiverse Revival 3DS start (New 3DS)" : "Multiverse Revival 3DS start (old 3DS)");
    }
} gStart;
}  // namespace

namespace mvr::n3ds {
// Memory in use, for the RAM meter (SELECT on the bottom screen) and the peak-RAM log.
unsigned long heapUsed() { return static_cast<unsigned long>(mallinfo().uordblks); }
unsigned long linearUsed() { return static_cast<unsigned long>(__ctru_linear_heap_size - linearSpaceFree()); }
unsigned long linearTotal() { return __ctru_linear_heap_size; }
unsigned long heapTotal() { return __ctru_heap_size; }
bool isNew3ds() {
    bool n = false;
    APT_CheckNew3DS(&n);
    return n;
}

namespace {
std::vector<std::string>& testInput() {
    static std::vector<std::string> v;
    return v;
}
bool gShowStats = false;
}  // namespace

void logLine(const std::string& text) { ::logLine(text.c_str()); }
bool showStats() { return gShowStats; }

std::vector<std::string> sdArgs() {
    std::vector<std::string> out;
    if (FILE* f = std::fopen("sdmc:/3ds/MultiverseRevival/args.txt", "r")) {
        char word[512];
        while (std::fscanf(f, "%511s", word) == 1) {
            if (word[0] == '#') continue;
            // 3DS test switches, handled here: --right-eye (show the right eye's picture), --slider=<0..1> (3D slider).
            if (std::strcmp(word, "--right-eye") == 0) SDL_N3DS_ShowRightEye(1);
            else if (std::strcmp(word, "--stats") == 0) gShowStats = true;
            else if (std::strncmp(word, "--slider=", 9) == 0) SDL_N3DS_ForceSlider(static_cast<float>(std::atof(word + 9)));
            else if (std::strncmp(word, "--tap=", 6) == 0 || std::strncmp(word, "--key=", 6) == 0 ||
                     std::strncmp(word, "--shot@", 7) == 0)
                testInput().push_back(word + 2);
            else out.push_back(word);
        }
        std::fclose(f);
    }
    return out;
}

void pumpTestInput(unsigned frame) {
    for (const std::string& t : testInput()) {
        const size_t at = t.find('@');
        if (at == std::string::npos || static_cast<unsigned>(std::atoi(t.c_str() + at + 1)) != frame) continue;
        if (t.rfind("shot@", 0) == 0) {
            const std::string path = "sdmc:/3ds/MultiverseRevival/shot_" + t.substr(at + 1) + ".bmp";
            saveScreens(path);
            logLine("test: shot " + path);
            continue;
        }
        const std::string what = t.substr(4, at - 4);  // after "tap=" / "key="
        if (t.rfind("tap=", 0) == 0) {
            const int x = std::atoi(what.c_str()), y = std::atoi(what.c_str() + what.find(',') + 1);
            for (const Uint32 type : {static_cast<Uint32>(SDL_FINGERDOWN), static_cast<Uint32>(SDL_FINGERUP)}) {
                SDL_Event e{};
                e.type = type;
                e.tfinger.x = x / 320.0f;
                e.tfinger.y = y / 240.0f;
                SDL_PushEvent(&e);
            }
            logLine("test: tap " + what);
        } else {
            const SDL_Keycode k = SDL_GetKeyFromName(what.c_str());
            for (const Uint32 type : {static_cast<Uint32>(SDL_KEYDOWN), static_cast<Uint32>(SDL_KEYUP)}) {
                SDL_Event e{};
                e.type = type;
                e.key.keysym.sym = k;
                e.key.keysym.scancode = SDL_GetScancodeFromKey(k);
                e.key.state = type == SDL_KEYDOWN ? SDL_PRESSED : SDL_RELEASED;
                SDL_PushEvent(&e);
            }
            logLine("test: key " + what);
        }
    }
}

void saveScreens(const std::string& path) {
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, 400, 480, 24, SDL_PIXELFORMAT_RGB24);
    if (!s) return;
    SDL_FillRect(s, nullptr, 0);
    // The framebuffers are RGBA8 (gfxInit by SDL), stored rotated: column x of the screen is a run of 240 pixels from the
    // bottom row up. Bytes per pixel in memory: A, B, G, R.
    auto copy = [&](gfxScreen_t screen, int w, int top, int left) {
        u16 fw = 0, fh = 0;
        const u8* fb = gfxGetFramebuffer(screen, GFX_LEFT, &fw, &fh);
        if (!fb || fw != 240) return;
        for (int x = 0; x < w && x < fh; ++x)
            for (int y = 0; y < 240; ++y) {
                const u8* p = fb + (static_cast<size_t>(x) * 240 + (239 - y)) * 4;
                u8* d = static_cast<u8*>(s->pixels) + static_cast<size_t>(top + y) * s->pitch + static_cast<size_t>(left + x) * 3;
                d[0] = p[3];
                d[1] = p[2];
                d[2] = p[1];
            }
    };
    copy(GFX_TOP, 400, 0, 0);
    copy(GFX_BOTTOM, 320, 240, 40);
    SDL_SaveBMP(s, path.c_str());
    SDL_FreeSurface(s);
}

bool stylusToMouse(SDL_Event& e) {
    TouchMap m;
    m.scale = kMirrorScale;
    m.areaH = kMirrorH;  // below the mirror: nothing
    return touchToMouse(e, m);
}

bool touchToMouse(SDL_Event& e, const TouchMap& map) {
    if (e.type != SDL_FINGERDOWN && e.type != SDL_FINGERUP && e.type != SDL_FINGERMOTION) return false;
    static bool down = false;
    const float bx = e.tfinger.x * 320.0f, by = e.tfinger.y * 240.0f;
    const Sint32 x = static_cast<Sint32>((bx - map.ox) / map.scale + map.addX);
    const Sint32 y = static_cast<Sint32>((by - map.oy) / map.scale + map.addY);
    const Uint32 type = e.type;
    if (type == SDL_FINGERDOWN &&
        (bx < map.areaX || by < map.areaY || bx >= map.areaX + map.areaW || by >= map.areaY + map.areaH)) {
        e.type = SDL_FIRSTEVENT;  // outside the touchable area: nothing
        return true;
    }
    if (type == SDL_FINGERUP && !down) {
        e.type = SDL_FIRSTEVENT;
        return true;
    }
    SDL_Event m{};
    if (type == SDL_FINGERMOTION) {
        m.type = SDL_MOUSEMOTION;
        m.motion.x = x;
        m.motion.y = y;
        m.motion.state = down ? SDL_BUTTON_LMASK : 0;
    } else {
        down = type == SDL_FINGERDOWN;
        m.type = down ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
        m.button.button = SDL_BUTTON_LEFT;
        m.button.state = down ? SDL_PRESSED : SDL_RELEASED;
        m.button.clicks = 1;
        m.button.x = x;
        m.button.y = y;
    }
    e = m;
    return true;
}

namespace {
Uint32 gLastTicks = 0;
float gFrameMs = 16.7f;
unsigned long gPeak = 0, gPeakTex = 0;
std::string gLevel;

void writePeak() {
    if (gLevel.empty() || gPeak == 0) return;
    if (FILE* f = std::fopen("sdmc:/3ds/MultiverseRevival/perf.txt", "a")) {
        std::fprintf(f, "%s\tpeak %.1f MB (textures %.1f MB)\n", gLevel.c_str(), gPeak / 1048576.0, gPeakTex / 1048576.0);
        std::fclose(f);
    }
}
}  // namespace

void frameTick(const std::string& level) {
    const Uint32 now = SDL_GetTicks();
    if (gLastTicks) gFrameMs = gFrameMs * 0.9f + static_cast<float>(now - gLastTicks) * 0.1f;
    gLastTicks = now;
    static Uint32 lastLog = 0;  // the stats line in log.txt every 10 s (emulator runs without a window, hardware reports)
    if (now - lastLog >= 10000) {
        lastLog = now;
        logLine("stats " + statsLine());
    }
    if (level != gLevel) {
        writePeak();
        gLevel = level;
        gPeak = gPeakTex = 0;
    }
    if (!gLevel.empty()) {
        size_t tex = 0;
        SDL_N3DS_GetRenderStats(&tex, nullptr, nullptr, nullptr);
        const unsigned long used = heapUsed() + linearUsed();
        if (used > gPeak) gPeak = used;
        if (tex > gPeakTex) gPeakTex = static_cast<unsigned long>(tex);
    }
}

namespace {
Uint64 gMarkStart = 0;
double gMarks[4] = {};
}  // namespace

void mark(int stage) {
    const Uint64 now = SDL_GetPerformanceCounter();
    if (stage == 0) gMarkStart = now;
    else if (stage <= 3) gMarks[stage] = static_cast<double>(now - gMarkStart) * 1000.0 / SDL_GetPerformanceFrequency();
}

std::string statsLine() {
    Uint32 quads = 0;
    SDL_N3DS_GetRenderStats(nullptr, nullptr, &quads, nullptr);
    const GameLoop::Timing& t = GameLoop::lastTiming();
    char buf[160];
    std::snprintf(buf, sizeof buf, "%dFPS T%dx%.0f R%.0f W%.0f U%.0f B%.0f %lu/%luMB %luQ",  static_cast<int>(1000.0f / (gFrameMs > 1 ? gFrameMs : 1) + 0.5f),
                  t.steps, t.tickMs, t.renderMs, gMarks[1], gMarks[2] - gMarks[1], gMarks[3] - gMarks[2],
                  (heapUsed() + linearUsed()) >> 20, (heapTotal() + linearTotal()) >> 20, static_cast<unsigned long>(quads));
    const int st = SDL_N3DS_StereoState();
    std::string line = std::string(buf) + (st == 1 ? " 3D" : st == 2 ? " 3D-PAUSE" : "");
    // The two biggest section timers since the last line (engine/core/Prof.h), e.g. "ed:dock 180".
    static double prev[prof::kSlots] = {};
    int best[2] = {-1, -1};
    double d[prof::kSlots];
    for (int i = 0; i < prof::kSlots; ++i) {
        d[i] = prof::slots()[i].ms - prev[i];
        prev[i] = prof::slots()[i].ms;
        if (!prof::slots()[i].name) continue;
        if (best[0] < 0 || d[i] > d[best[0]]) { best[1] = best[0]; best[0] = i; }
        else if (best[1] < 0 || d[i] > d[best[1]]) best[1] = i;
    }
    std::string top;  // first, so a long line is cut at its less useful end
    for (int b : best)
        if (b >= 0 && d[b] >= 1.0) top += std::string(prof::slots()[b].name) + " " + std::to_string(static_cast<int>(d[b])) + " ";
    return top + line;
}
}  // namespace mvr::n3ds
#endif
