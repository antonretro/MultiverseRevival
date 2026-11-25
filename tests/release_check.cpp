// Release check: loads EVERY level of the given data folders and plays each one headless (a timed autoplay), looking for
// crashes, hangs, load errors, log errors, unknown / unbuilt objects, missing sprites / sheets / music, NaN positions and
// the camera leaving the level.
//   build/mvr_release_check <out dir> <data folder>...        (all folders together, like the game's data_folders.txt)
//   options (before the out dir): --ticks N (run-right pass, default 3600 = 60 s), --still N (standing pass, default 600),
//                                 --first I --count N (only levels I .. I+N-1)
// Each level runs in a child process (this exe with --child) so a crash or hang only costs that level: the parent notes it,
// then restarts the child at the next level. Writes <out>/report.md, <out>/report.csv and <out>/raw.tsv.
// The report has no pictures; build/ is git-ignored.
#include <SDL.h>
#include <SDL_image.h>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#endif
#include <algorithm>
#include "engine/assets/Level.h"
#include "engine/audio/Audio.h"
#include "game/editor/Palette.h"
#include "game/states/LevelViewer.h"

namespace fs = std::filesystem;
using namespace mvr;
using Clock = std::chrono::steady_clock;

namespace {

// ---------------- child side ----------------
FILE* gRaw = nullptr;
std::mutex gMutex;
std::atomic<long long> gBeat{0};
std::atomic<long long> gIdx{-1};
std::atomic<int> gTick{0};
std::vector<std::string> gLogs;

long long nowMs() { return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count(); }

std::string clean(std::string s) {
    for (char& c : s)
        if (c == '\t' || c == '\n' || c == '\r') c = ' ';
    if (s.size() > 300) s.resize(300);
    return s;
}

void emit(const char* cat, long long idx, int tick, const std::string& msg) {
    std::lock_guard<std::mutex> lock(gMutex);
    std::fprintf(gRaw, "P\t%lld\t%s\t%d\t%s\n", idx, cat, tick, clean(msg).c_str());
    std::fflush(gRaw);
}

void sdlLog(void*, int, SDL_LogPriority, const char* message) {
    std::lock_guard<std::mutex> lock(gMutex);
    gLogs.emplace_back(message ? message : "");
}

#ifdef _WIN32
LONG WINAPI crashFilter(EXCEPTION_POINTERS* e) {
    char buf[200];
    std::snprintf(buf, sizeof buf, "exception 0x%08lX at %p", e->ExceptionRecord->ExceptionCode, e->ExceptionRecord->ExceptionAddress);
    std::fprintf(gRaw, "P\t%lld\tCRASH\t%d\t%s\n", gIdx.load(), gTick.load(), buf);
    std::fprintf(gRaw, "E\t%lld\n", gIdx.load());
    std::fflush(gRaw);
    return EXCEPTION_EXECUTE_HANDLER;
}
#endif

void watchdog(long long limitMs) {
    for (;;) {
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
        const long long idx = gIdx.load();
        if (idx >= 0 && nowMs() - gBeat.load() > limitMs) {
            {
                std::lock_guard<std::mutex> lock(gMutex);
                std::fprintf(gRaw, "P\t%lld\tHANG\t%d\tno progress for %lld s (infinite loop?)\nE\t%lld\n", idx, gTick.load(), limitMs / 1000, idx);
                std::fflush(gRaw);
            }
            std::_Exit(3);
        }
    }
}


// Integer literals that appear in game/ and engine/ sources (run from the project root): an object type whose number appears
// nowhere in the code is certainly not handled. Same idea as site/tools/gen_objects.py. Empty when the folders are not there.
const std::set<int>& codeNumbers() {
    static std::set<int> nums;
    static bool loaded = false;
    if (loaded) return nums;
    loaded = true;
    for (const char* dir : {"game", "engine"}) {
        std::error_code ec;
        if (!fs::is_directory(dir, ec)) continue;
        for (const auto& e : fs::recursive_directory_iterator(dir, ec)) {
            const std::string ext = e.path().extension().string();
            if (ext != ".cpp" && ext != ".h") continue;
            std::ifstream in(e.path(), std::ios::binary);
            std::stringstream ss;
            ss << in.rdbuf();
            const std::string t = ss.str();
            for (size_t i = 0; i < t.size();) {
                if (std::isdigit(static_cast<unsigned char>(t[i])) && (i == 0 || !std::isalnum(static_cast<unsigned char>(t[i - 1])))) {
                    size_t j = i;
                    int v = 0;
                    while (j < t.size() && std::isdigit(static_cast<unsigned char>(t[j])) && j - i < 6) v = v * 10 + (t[j++] - '0');
                    nums.insert(v);
                    i = j;
                } else ++i;
            }
        }
    }
    return nums;
}

struct Opts {
    int runTicks = 3600, stillTicks = 600;
    long long first = 0, count = -1;
};

int childMain(const std::string& rawPath, const Opts& o, const std::vector<std::string>& dirs) {
    gRaw = std::fopen(rawPath.c_str(), "ab");
    if (!gRaw) return 4;
#ifdef _WIN32
    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS);
    SetUnhandledExceptionFilter(crashFilter);
#endif
    SDL_LogSetOutputFunction(sdlLog, nullptr);
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("release check", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 416, 240);
    LevelViewer v(r, dirs);
    gBeat = nowMs();
    std::thread(watchdog, 40000).detach();

    const long long n = static_cast<long long>(v.levelCount());
    const long long end = o.count < 0 ? n : std::min(n, o.first + o.count);
    for (long long i = o.first; i < end; ++i) {
        const size_t idx = static_cast<size_t>(i);
        {
            std::lock_guard<std::mutex> lock(gMutex);
            gLogs.clear();
            std::fprintf(gRaw, "B\t%lld\t%s\t%zu\n", i, clean(v.levelPath(idx)).c_str(), v.levelRoot(idx));
            std::fflush(gRaw);
        }
        gIdx = i;
        gTick = 0;
        gBeat = nowMs();
        std::set<std::string> seen;
        auto note = [&](const char* cat, int tick, const std::string& msg) {
            if (seen.insert(std::string(cat) + msg).second) emit(cat, i, tick, msg);
        };
        try {
            v.openLevel(idx);
            const std::string st = v.status();
            if (const size_t p = st.find("ERROR: "); p != std::string::npos) {
                emit("LOAD", i, 0, st.substr(p + 7));
            } else {
                const Level& lv = v.level();
                // Objects: every record with a Type, in every list.
                std::map<int, int> types;
                for (const auto& [key, val] : lv.raw.items()) {
                    if (!val.is_array()) continue;
                    for (const auto& ob : val)
                        if (ob.is_object() && ob.contains("Type") && ob["Type"].is_number_integer()) ++types[ob["Type"].get<int>()];
                }
                for (const auto& [t, c] : types) {
                    if (!paletteEntry(t)) { if (codeNumbers().empty() || !codeNumbers().count(t)) note("UNKNOWN_OBJECT", 0, "type " + std::to_string(t) + " (x" + std::to_string(c) + ") is not in the palette and nothing in the code mentions it"); }
                    else if (objectStatus(t) == ObjectStatus::Todo) note("UNBUILT_OBJECT", 0, "type " + std::to_string(t) + " " + paletteEntry(t)->name + " (x" + std::to_string(c) + ")");
                }
                // Art and music the stage needs.
                const LevelViewer::ThemeReport tr = v.themeReport();
                if (tr.tile.image.empty()) note("MISSING_SPRITE", 0, "tile image of " + tr.style + "/" + tr.theme);
                for (const auto& l : tr.layersMissing)
                    // A picture the style's own folders don't have at all: the original draws only the theme colour
                    // there too (e.g. SMB Castle / Underground / Underwater), not a missing sprite of ours.
                    if (v.catalog().hasPicture(tr.style, l)) note("MISSING_SPRITE", 0, "backdrop layer " + l + " (" + tr.style + "/" + tr.theme + ")");
                for (const auto& s : tr.sheets)
                    if (!s.sheetLoaded) note("MISSING_SPRITE", 0, "sheet " + s.prefix + " (" + tr.style + "/" + tr.theme + ")");
                if (const auto inv = v.invisibleOneWayCells(); !inv.empty())  // you could stand on them but nothing is drawn
                    note("MISSING_ART", 0, std::to_string(inv.size()) + " one-way cell(s) with no picture, first tile " +
                         std::to_string(inv.front()[2]) + " (" + tr.style + "/" + tr.theme + ")");
                if (v.themeBgm().empty()) note("MISSING_BGM", 0, "no BGM name for " + tr.style + "/" + tr.theme);
                else if (Audio::get().bgmPath(v.themeBgm()).empty()) note("MISSING_BGM", 0, "\"" + v.themeBgm() + "\" (" + tr.style + "/" + tr.theme + ")");

                                auto key = [&](SDL_Keycode k, bool down) {
                    SDL_Event e{};
                    e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
                    e.key.keysym.sym = k;
                    e.key.keysym.scancode = SDL_GetScancodeFromKey(k);
                    v.handleEvent(e);
                };
                double maxTickMs = 0;
                int maxTickAt = 0, deaths = 0;
                auto pass = [&](const char* name, int ticks, bool run) {
                    v.startPlaytest();
                    if (run) { key(SDLK_RIGHT, true); key(SDLK_x, true); }
                    for (int t = 0; t < ticks; ++t) {
                        gTick = t;
                        gBeat = nowMs();
                        if (run) {
                            if (t % 50 == 0) key(SDLK_z, true);
                            if (t % 50 == 25) key(SDLK_z, false);
                            if (t % 600 == 599) { key(SDLK_RIGHT, false); }   // stop now and then (doors, pipes, waiting)
                            if (t % 600 == 0) key(SDLK_RIGHT, true);
                        }
                        const auto t0 = Clock::now();
                        v.tick();
                        const double ms = std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
                        if (ms > maxTickMs) { maxTickMs = ms; maxTickAt = t; }
                        const LevelViewer::Event ev = v.takeEvent();
                        if (ev != LevelViewer::Event::None) {
                            ++deaths;
                            v.continueAfterDeath();
                            if (run) { key(SDLK_RIGHT, true); key(SDLK_x, true); }
                        }
                        const double worldW = v.level().widthTiles * Level::kTileSize, worldH = v.level().heightTiles * Level::kTileSize;  // a sub-stage can differ in size
                        const double px = v.playerX(), py = v.playerY(), cx = v.cameraX(), cy = v.cameraY();
                        if (!std::isfinite(px) || !std::isfinite(py)) note("NAN", t, std::string(name) + ": player position " + std::to_string(px) + "," + std::to_string(py));
                        else if (px < -2048 || px > worldW + 2048 || py < -4096 || py > worldH + 4096)
                            note("PLAYER_OUT_OF_WORLD", t, std::string(name) + ": player at " + std::to_string(static_cast<int>(px)) + "," + std::to_string(static_cast<int>(py)) + " (level " + std::to_string(static_cast<int>(worldW)) + "x" + std::to_string(static_cast<int>(worldH)) + ")");
                        if (!std::isfinite(cx) || !std::isfinite(cy)) note("NAN", t, std::string(name) + ": camera " + std::to_string(cx) + "," + std::to_string(cy));
                        else if (cx < -1 || cx > std::max(0.0, worldW - 416) + 1 || cy < -worldH || cy > 2 * worldH)
                            note("CAMERA_OUT_OF_BOUNDS", t, std::string(name) + ": camera " + std::to_string(static_cast<int>(cx)) + "," + std::to_string(static_cast<int>(cy)) + " (level " + std::to_string(static_cast<int>(worldW)) + "x" + std::to_string(static_cast<int>(worldH)) + ")");
                        if (t % 20 == 0) {  // draw too: render crashes / missing textures
                            SDL_SetRenderTarget(r, target);
                            v.render(0.5);
                            v.renderHud();
                            SDL_SetRenderTarget(r, nullptr);
                        }
                    }
                    if (run) { key(SDLK_RIGHT, false); key(SDLK_x, false); key(SDLK_z, false); }
                    v.stopPlaytest();
                };
                pass("run", o.runTicks, true);
                pass("still", o.stillTicks, false);
                if (maxTickMs > 60) note("SLOW_TICK", maxTickAt, "slowest tick " + std::to_string(static_cast<int>(maxTickMs)) + " ms (budget 60)");
                const std::string st2 = v.status();
                if (const size_t p = st2.find("ERROR: "); p != std::string::npos) note("ERROR_TEXT", 0, st2.substr(p + 7));
                (void)deaths;
            }
            std::vector<std::string> logs;
            {
                std::lock_guard<std::mutex> lock(gMutex);
                logs.swap(gLogs);
            }
            for (const auto& m : logs) {
                // Release gate: fallbacks the viewer drew in play (LevelViewer::noteFallback).
                if (m.rfind("PLACEHOLDER: ", 0) == 0) { note("PLACEHOLDER", 0, m.substr(13)); continue; }
                if (m.rfind("MISSING_ART: ", 0) == 0) { note("MISSING_ART", 0, m.substr(13)); continue; }
                if (m.rfind("STANDIN: ", 0) == 0) { note("STANDIN", 0, m.substr(9)); continue; }
                if ((m.rfind("Audio:", 0) == 0 && m.find("no BGM") == std::string::npos)) continue;
                if (m.find("no BGM") != std::string::npos) note("MISSING_BGM", 0, m);
                else if (m.rfind("Stage '", 0) == 0) note("MISSING_SUBSTAGE", 0, m);
                else if (m.rfind("Texture not found: ", 0) == 0 && std::any_of(seen.begin(), seen.end(), [&](const std::string& e) { return e.rfind("MISSING_SPRITE", 0) == 0 && e.find(m.substr(19)) != std::string::npos; })) continue;
                else if (m.find(".sprite") != std::string::npos || m.find("not loaded") != std::string::npos || m.rfind("Texture not found", 0) == 0) note("MISSING_SPRITE", 0, m);
                else note("LOG", 0, m);
            }
        } catch (const std::exception& ex) {
            emit("EXCEPTION", i, gTick.load(), ex.what());
        } catch (...) {
            emit("EXCEPTION", i, gTick.load(), "unknown exception");
        }
        {
            std::lock_guard<std::mutex> lock(gMutex);
            std::fprintf(gRaw, "E\t%lld\n", i);
            std::fflush(gRaw);
        }
        gIdx = -1;
    }
    std::fprintf(gRaw, "DONE\n");
    std::fclose(gRaw);
    std::_Exit(0);  // no teardown: the check is over
}

// ---------------- parent side ----------------
struct Problem { long long idx; std::string path, cat, msg; int tick; size_t root; };

std::vector<std::string> splitTabs(const std::string& line) {
    std::vector<std::string> out;
    std::string cur;
    std::stringstream ss(line);
    while (std::getline(ss, cur, '\t')) out.push_back(cur);
    return out;
}

#ifdef _WIN32
unsigned long runChild(const std::string& cmd) {
    STARTUPINFOA si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    std::string c = cmd;
    if (!CreateProcessA(nullptr, c.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) return 0xFFFFFFFF;
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 0;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return code;
}
#else
unsigned long runChild(const std::string& cmd) { return static_cast<unsigned long>(std::system(cmd.c_str())); }
#endif

std::string q(const std::string& s) { return "\"" + s + "\""; }

std::string versionName(const std::string& dir) {
    std::string n = fs::path(dir).filename().string();
    if (n.empty()) n = fs::path(dir).parent_path().filename().string();
    return n;
}

}  // namespace

int main(int argc, char** argv) {
    Opts o;
    bool child = false;
    std::vector<std::string> pos;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--child") child = true;
        else if (a == "--ticks" && i + 1 < argc) o.runTicks = std::atoi(argv[++i]);
        else if (a == "--still" && i + 1 < argc) o.stillTicks = std::atoi(argv[++i]);
        else if (a == "--first" && i + 1 < argc) o.first = std::atoll(argv[++i]);
        else if (a == "--count" && i + 1 < argc) o.count = std::atoll(argv[++i]);
        else pos.push_back(a);
    }
    if (pos.size() < 2) { std::printf("usage: mvr_release_check [--ticks N] [--still N] [--first I] [--count N] <out dir> <data folder>...\n"); return 2; }
    const std::string outDir = pos[0];
    const std::vector<std::string> dirs(pos.begin() + 1, pos.end());
    fs::create_directories(outDir);
    const std::string rawPath = (fs::path(outDir) / "raw.tsv").string();
    if (child) return childMain(rawPath, o, dirs);

    // Parent: count the levels, then run children until every level has been through.
    SDL_Init(SDL_INIT_VIDEO);
    SDL_Window* win = SDL_CreateWindow("release check", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* rr = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    long long total = 0;
    {
        LevelViewer v(rr, dirs);
        total = static_cast<long long>(v.levelCount());
    }
    SDL_DestroyRenderer(rr);
    SDL_DestroyWindow(win);
    const long long end = o.count < 0 ? total : std::min(total, o.first + o.count);
    std::remove(rawPath.c_str());

    char exeBuf[1024] = {};
#ifdef _WIN32
    GetModuleFileNameA(nullptr, exeBuf, sizeof exeBuf);
#else
    std::snprintf(exeBuf, sizeof exeBuf, "%s", argv[0]);
#endif
    long long next = o.first;
    int restarts = 0;
    const auto started = Clock::now();
    while (next < end) {
        std::string cmd = q(exeBuf) + " --child --ticks " + std::to_string(o.runTicks) + " --still " + std::to_string(o.stillTicks) +
                          " --first " + std::to_string(next) + " --count " + std::to_string(end - next) + " " + q(outDir);
        for (const auto& d : dirs) cmd += " " + q(d);
        const unsigned long code = runChild(cmd);
        // Where did it stop? The last B without an E is the level that took it down.
        std::ifstream in(rawPath);
        std::string line;
        long long lastB = -1, lastE = -1;
        std::string lastPath;
        size_t lastRoot = 0;
        bool done = false;
        while (std::getline(in, line)) {
            const auto f = splitTabs(line);
            if (f.empty()) continue;
            if (f[0] == "B" && f.size() >= 3) { lastB = std::atoll(f[1].c_str()); lastPath = f[2]; if (f.size() > 3) lastRoot = std::strtoull(f[3].c_str(), nullptr, 10); }
            else if (f[0] == "E" && f.size() >= 2) lastE = std::atoll(f[1].c_str());
            else if (f[0] == "DONE") done = true;
        }
        in.close();
        if (done) break;
        if (lastB >= 0 && lastB != lastE) {
            std::ofstream out(rawPath, std::ios::app);
            char b[160];
            std::snprintf(b, sizeof b, "process died with exit code 0x%08lX", code);
            out << "P\t" << lastB << "\tCRASH\t0\t" << b << "\nE\t" << lastB << "\n";
            next = lastB + 1;
        } else {
            next = (lastE >= 0 ? lastE : next) + 1;  // the E line is there (hang / crash filter wrote it)
        }
        if (++restarts > 200) break;
        std::printf("... %lld / %lld levels (%d restarts)\n", std::min(next, end), end, restarts);
        std::fflush(stdout);
    }

    // Aggregate the raw log.
    std::map<long long, std::string> paths;
    std::map<long long, size_t> roots;
    std::vector<Problem> probs;
    {
        std::ifstream in(rawPath);
        std::string line;
        while (std::getline(in, line)) {
            const auto f = splitTabs(line);
            if (f.size() >= 3 && f[0] == "B") { paths[std::atoll(f[1].c_str())] = f[2]; roots[std::atoll(f[1].c_str())] = f.size() > 3 ? std::strtoull(f[3].c_str(), nullptr, 10) : 0; }
            else if (f.size() >= 5 && f[0] == "P") {
                const long long idx = std::atoll(f[1].c_str());
                probs.push_back({idx, "", f[2], f.size() > 4 ? f[4] : "", std::atoi(f[3].c_str()), 0});
            }
        }
    }
    for (auto& p : probs) { p.path = paths[p.idx]; p.root = roots[p.idx]; }
    const double secs = std::chrono::duration<double>(Clock::now() - started).count();

    auto shortPath = [&](const Problem& p) {
        std::string s = p.path;
        for (char& c : s) if (c == '\\') c = '/';
        const size_t k = s.find("/Resources/Map/");
        return k == std::string::npos ? s : s.substr(k + 15);
    };
    std::map<size_t, int> levelsPerRoot;
    for (const auto& [idx, rt] : roots) ++levelsPerRoot[rt];
    const std::vector<std::string> real = {"CRASH", "HANG", "EXCEPTION", "LOAD", "ERROR_TEXT", "NAN", "CAMERA_OUT_OF_BOUNDS", "PLAYER_OUT_OF_WORLD",
                                           "SLOW_TICK", "UNKNOWN_OBJECT", "MISSING_SUBSTAGE", "MISSING_SPRITE", "MISSING_BGM", "LOG"};
    std::vector<std::string> cats = real;
    cats.push_back("UNBUILT_OBJECT");

    std::ofstream csv((fs::path(outDir) / "report.csv").string());
    csv << "version,level,tick,category,message\n";
    for (const auto& p : probs) {
        std::string m = p.msg;
        for (char& c : m) if (c == '"') c = '\'';
        csv << versionName(dirs[std::min(p.root, dirs.size() - 1)]) << "," << shortPath(p) << "," << p.tick << "," << p.cat << ",\"" << m << "\"\n";
    }

    std::ofstream md((fs::path(outDir) / "report.md").string());
    md << "# Release check\n\n";
    md << "Every level of every data folder, loaded and auto-played headless: a run-right pass with periodic jumps (" << o.runTicks << " ticks at 60 Hz = "
       << o.runTicks / 60 << " s) and a standing-still pass (" << o.stillTicks << " ticks). Each level runs in a guarded child process "
       << "(crash filter + 40 s no-progress watchdog), the frame is drawn every 20 ticks. Tool: `tests/release_check.cpp`, run `build\\mvr_release_check.exe <out> <data folders>` "
       << "or `tools\\ship.ps1 -ReleaseCheck`. Full list: `report.csv`. Run time " << static_cast<int>(secs) << " s.\n\n";
    md << "## Totals per version\n\n| Version (data folder) | Levels run | Levels with a problem |";
    for (const auto& c : cats) md << " " << c << " |";
    md << "\n|---|---|---|";
    for (size_t i = 0; i < cats.size(); ++i) md << "---|";
    md << "\n";
    for (size_t d = 0; d < dirs.size(); ++d) {
        std::set<long long> bad;
        std::map<std::string, int> cnt;
        for (const auto& p : probs)
            if (p.root == d) {
                ++cnt[p.cat];
                if (p.cat != "UNBUILT_OBJECT") bad.insert(p.idx);
            }
        md << "| " << versionName(dirs[d]) << " | " << levelsPerRoot[d] << " | " << bad.size() << " |";
        for (const auto& c : cats) md << " " << cnt[c] << " |";
        md << "\n";
    }
    md << "\nLevels run: " << roots.size() << " of " << total << ".\n";

    // Group by cause: category, then message (levels counted).
    for (const auto& c : cats) {
        if (c == "UNBUILT_OBJECT") continue;
        std::vector<const Problem*> list;
        for (const auto& p : probs) if (p.cat == c) list.push_back(&p);
        md << "\n## " << c << " (" << list.size() << ")\n\n";
        if (list.empty()) { md << "none\n"; continue; }
        // collapse identical messages
        std::map<std::string, std::vector<const Problem*>> by;
        for (auto* p : list) {
            std::string key = p->msg;
            if (c == "CAMERA_OUT_OF_BOUNDS" || c == "PLAYER_OUT_OF_WORLD" || c == "SLOW_TICK") key = c;  // numbers differ per level
            by[key].push_back(p);
        }
        for (const auto& [msg, ps] : by) {
            if (ps.size() > 3 || c == "CAMERA_OUT_OF_BOUNDS") {
                md << "- " << (c == "CAMERA_OUT_OF_BOUNDS" || c == "PLAYER_OUT_OF_WORLD" || c == "SLOW_TICK" ? c : msg) << ": " << ps.size() << " levels. First: ";
                for (size_t k = 0; k < std::min<size_t>(3, ps.size()); ++k) md << (k ? "; " : "") << shortPath(*ps[k]) << " (tick " << ps[k]->tick << ": " << ps[k]->msg << ")";
                md << " ... full list in report.csv\n";
            } else {
                for (auto* p : ps) md << "- `" << shortPath(*p) << "` tick " << p->tick << ": " << p->msg << "\n";
            }
        }
    }
    md << "\n## UNBUILT_OBJECT (objects placed in real levels whose behaviour is not built yet)\n\n| Object | Levels using it |\n|---|---|\n";
    {
        std::map<std::string, std::set<long long>> by;
        for (const auto& p : probs)
            if (p.cat == "UNBUILT_OBJECT") by[p.msg.substr(0, p.msg.rfind(" (x"))].insert(p.idx);
        std::vector<std::pair<int, std::string>> order;
        for (const auto& [k, s] : by) order.push_back({-static_cast<int>(s.size()), k});
        std::sort(order.begin(), order.end());
        for (const auto& [n, k] : order) md << "| " << k << " | " << -n << " |\n";
    }
    md.close();

    // Release rule: no crash / hang / exception, and no level plays silence (MISSING_BGM must be 0: every theme has a
    // track or a fallback, SoundLibrary::resolveBgm).
    int hard = 0, silent = 0;
    for (const auto& p : probs) {
        if (p.cat == "CRASH" || p.cat == "HANG" || p.cat == "EXCEPTION") ++hard;
        if (p.cat == "MISSING_BGM") ++silent;
    }
    std::printf("%zu levels run of %lld, %zu findings, %d crashes/hangs/exceptions, %d MISSING_BGM; report: %s\n", roots.size(), total,
                probs.size(), hard, silent, (fs::path(outDir) / "report.md").string().c_str());
    return hard || silent ? 1 : 0;
}
