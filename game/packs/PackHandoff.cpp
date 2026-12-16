#include "game/packs/PackHandoff.h"

#include <SDL.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace fs = std::filesystem;

namespace mvr::packs {

#ifdef _WIN32
namespace {

enum class Role { Unknown, Skip, Owner, Other };
Role role = Role::Unknown;  // main thread only
HANDLE mutexHandle = nullptr;

constexpr uintmax_t kMaxDropBytes = 4096;
constexpr auto kMaxDropAge = std::chrono::seconds(60);

// Takes the mutex when nobody has it. A taken one: our handle is closed again at once (an open handle would keep the
// old owner's mutex alive after it quits, and this game could never take over).
void tryOwn() {
    HANDLE h = CreateMutexW(nullptr, FALSE, L"Local\\MultiverseRevival.Game");
    if (!h) { role = Role::Other; return; }
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(h);
        role = Role::Other;
        return;
    }
    mutexHandle = h;  // kept open for the whole run
    role = Role::Owner;
}

fs::path handoffDir() {
    wchar_t buf[MAX_PATH + 1];
    const DWORD n = GetTempPathW(MAX_PATH + 1, buf);
    if (n == 0 || n > MAX_PATH) return {};
    return fs::path(std::wstring(buf, n)) / L"MultiverseRevival-open";
}

bool olderThan(const fs::path& p, std::chrono::seconds age) {
    std::error_code ec;
    const auto t = fs::last_write_time(p, ec);
    return !ec && fs::file_time_type::clock::now() - t > age;
}

}  // namespace

void skipHandoff() {
    if (role == Role::Owner && mutexHandle) { CloseHandle(mutexHandle); mutexHandle = nullptr; }
    role = Role::Skip;
}

bool anotherGameRunning() {
    if (role == Role::Unknown) tryOwn();
    return role == Role::Other;
}

bool ownsHandoff() {
    if (role == Role::Unknown || role == Role::Other) tryOwn();
    return role == Role::Owner;
}

bool handOffFiles(const std::vector<fs::path>& files) {
    const fs::path dir = handoffDir();
    if (dir.empty() || files.empty()) return false;
    std::error_code ec;
    fs::create_directories(dir, ec);
    const auto now = static_cast<unsigned long long>(std::chrono::system_clock::now().time_since_epoch().count());
    std::vector<std::pair<fs::path, fs::path>> written;  // .tmp -> .txt
    auto undo = [&] {
        for (const auto& w : written) { std::error_code e; fs::remove(w.first, e); fs::remove(w.second, e); }
        return false;
    };
    int n = 0;
    for (const fs::path& f : files) {
        const fs::path abs = fs::absolute(f, ec);  // the receiver has another working folder
        if (ec) return undo();
        const std::u8string u = abs.u8string();
        if (u.size() >= kMaxDropBytes) return undo();
        char stem[96];
        std::snprintf(stem, sizeof stem, "%020llu-%lu-%03d", now, static_cast<unsigned long>(GetCurrentProcessId()), n++);
        const fs::path tmp = dir / (std::string(stem) + ".tmp"), txt = dir / (std::string(stem) + ".txt");
        written.emplace_back(tmp, txt);
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char*>(u.data()), static_cast<std::streamsize>(u.size()));
        out.close();
        if (!out) return undo();
    }
    for (const auto& w : written) {  // all written: now visible, together
        fs::rename(w.first, w.second, ec);
        if (ec) return undo();
    }
    return true;
}

std::vector<fs::path> takeHandedOffFiles() {
    std::vector<fs::path> out;
    if (!ownsHandoff()) return out;
    const fs::path dir = handoffDir();
    std::error_code ec;
    if (dir.empty() || !fs::is_directory(dir, ec)) return out;
    std::vector<fs::path> drops;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        const fs::path& p = it->path();
        if (p.extension() == ".txt") drops.push_back(p);
        else if (p.extension() == ".tmp" && olderThan(p, kMaxDropAge)) { std::error_code e; fs::remove(p, e); }  // a sender died
    }
    std::sort(drops.begin(), drops.end());  // names start with the time: oldest first
    for (const fs::path& d : drops) {
        std::error_code e;
        const uintmax_t size = fs::file_size(d, e);
        if (e || size == 0 || size >= kMaxDropBytes) {
            SDL_Log("packs: hand-off file %s ignored (size)", d.filename().string().c_str());
            fs::remove(d, e);
            continue;
        }
        if (olderThan(d, kMaxDropAge)) {  // left from a game that was not running then: never install it later
            SDL_Log("packs: stale hand-off file %s ignored", d.filename().string().c_str());
            fs::remove(d, e);
            continue;
        }
        std::ifstream in(d, std::ios::binary);
        std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        in.close();
        fs::remove(d, e);  // our own drop file
        const fs::path p(std::u8string(reinterpret_cast<const char8_t*>(text.data()), text.size()));
        if (!p.is_absolute()) {
            SDL_Log("packs: hand-off path is not absolute, ignored");
            continue;
        }
        out.push_back(p);
    }
    return out;
}
#else
void skipHandoff() {}
bool anotherGameRunning() { return false; }
bool ownsHandoff() { return false; }
bool handOffFiles(const std::vector<fs::path>&) { return false; }
std::vector<fs::path> takeHandedOffFiles() { return {}; }
#endif

}  // namespace mvr::packs
