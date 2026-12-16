#include "game/packs/PackHandoff.h"

#include <algorithm>
#include <chrono>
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

fs::path handoffDir() {
    wchar_t buf[MAX_PATH + 1];
    const DWORD n = GetTempPathW(MAX_PATH + 1, buf);
    if (n == 0 || n > MAX_PATH) return {};
    return fs::path(std::wstring(buf, n)) / L"MultiverseRevival-open";
}

}  // namespace

bool anotherGameRunning() {
    static int state = -1;  // -1 not asked yet, 0 we hold it, 1 another game holds it
    if (state < 0) {
        HANDLE h = CreateMutexW(nullptr, FALSE, L"Local\\MultiverseRevival.Game");  // kept open for the whole run
        state = (h && GetLastError() == ERROR_ALREADY_EXISTS) ? 1 : 0;
    }
    return state == 1;
}

bool handOffFiles(const std::vector<fs::path>& files) {
    const fs::path dir = handoffDir();
    if (dir.empty()) return false;
    std::error_code ec;
    fs::create_directories(dir, ec);
    const auto now = static_cast<unsigned long long>(std::chrono::system_clock::now().time_since_epoch().count());
    int n = 0;
    for (const fs::path& f : files) {
        const std::string stem = std::to_string(now) + "-" + std::to_string(GetCurrentProcessId()) + "-" + std::to_string(n++);
        const fs::path tmp = dir / (stem + ".tmp"), txt = dir / (stem + ".txt");
        {
            std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
            const std::u8string u = fs::absolute(f, ec).u8string();
            out.write(reinterpret_cast<const char*>(u.data()), static_cast<std::streamsize>(u.size()));
            if (!out) return false;
        }
        fs::rename(tmp, txt, ec);
        if (ec) return false;
    }
    return true;
}

std::vector<fs::path> takeHandedOffFiles() {
    std::vector<fs::path> out;
    const fs::path dir = handoffDir();
    std::error_code ec;
    if (dir.empty() || !fs::is_directory(dir, ec)) return out;
    std::vector<fs::path> drops;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
        if (it->path().extension() == ".txt") drops.push_back(it->path());
    std::sort(drops.begin(), drops.end());  // names start with the time: oldest first
    for (const fs::path& d : drops) {
        std::ifstream in(d, std::ios::binary);
        std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        in.close();
        fs::remove(d, ec);  // our own drop file
        while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) text.pop_back();
        if (!text.empty() && text.size() < 4096)
            out.push_back(fs::path(std::u8string(reinterpret_cast<const char8_t*>(text.data()), text.size())));
    }
    return out;
}
#else
bool anotherGameRunning() { return false; }
bool handOffFiles(const std::vector<fs::path>&) { return false; }
std::vector<fs::path> takeHandedOffFiles() { return {}; }
#endif

}  // namespace mvr::packs
