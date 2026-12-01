#include "game/states/GalleryData.h"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include "engine/platform/Vfs.h"

namespace mvr::gallery {

namespace fs = std::filesystem;

std::vector<ShotEntry> scanShots(const std::string& dir) {
    std::vector<ShotEntry> out;
    for (const vfs::Entry& e : vfs::list(dir)) {
        if (e.is_directory()) continue;
        std::string ext = e.path().extension().string();
        for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (ext == ".png") out.push_back({e.path().generic_string(), e.path().filename().string(), static_cast<int64_t>(e.file_size())});
    }
    std::sort(out.begin(), out.end(), [](const ShotEntry& a, const ShotEntry& b) { return a.file > b.file; });
    return out;
}

std::string shotsDir() { return (fs::path(vfs::userDir()) / "Screenshots").generic_string(); }

}  // namespace mvr::gallery
