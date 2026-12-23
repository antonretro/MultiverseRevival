#include "game/levels/PackImport.h"

#include <algorithm>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <map>
#include <system_error>

#include <miniz.h>

#include "engine/assets/Codec.h"
#include "engine/assets/Level.h"
#include "engine/assets/LevelFormat.h"
#include "game/levels/LevelCode.h"
#include "game/levels/LevelLibrary.h"
#include "game/levels/PlayModes.h"

namespace mvr::packimport {

namespace fs = std::filesystem;

namespace {

// A zip comes from anyone: limits far above any real pack (the biggest known one has 120 levels), so a broken or hostile
// file cannot fill the device.
constexpr std::uintmax_t kMaxZip = 128u * 1024 * 1024;
constexpr mz_uint64 kMaxFile = 16u * 1024 * 1024, kMaxTotal = 256u * 1024 * 1024;
constexpr size_t kMaxLevels = 1000;
constexpr const char* kTempDir = ".pack_import";  // hidden: no list shows it

struct Folder {
    std::vector<std::pair<mz_uint, std::string>> levels;  // zip index, file name
    std::vector<std::pair<mz_uint, std::string>> packFiles;
};

struct Zip {
    mz_zip_archive z{};
    bool open = false;
    ~Zip() { if (open) mz_zip_reader_end(&z); }
};

struct TempDir {
    fs::path path;
    explicit TempDir(fs::path p) : path(std::move(p)) {
        std::error_code ec;
        fs::remove_all(path, ec);  // left over from an import that was cut off
        fs::create_directories(path, ec);
    }
    ~TempDir() { std::error_code ec; fs::remove_all(path, ec); }
};

std::string cleanFileName(const std::string& name) {
    const fs::path p(name);
    const std::string stem = sanitizeLevelName(p.stem().string());
    return stem.empty() ? std::string() : stem + p.extension().string();
}

bool extract(mz_zip_archive& z, mz_uint index, const fs::path& to) {
    size_t size = 0;
    void* data = mz_zip_reader_extract_to_heap(&z, index, &size, 0);
    if (!data) return false;
    std::ofstream f(to, std::ios::binary | std::ios::trunc);
    f.write(static_cast<const char*>(data), static_cast<std::streamsize>(size));
    mz_free(data);
    f.close();
    return !f.fail();
}

bool opens(const fs::path& p) {
    try { (void)loadLevel(p.string()); return true; }
    catch (const std::exception&) { return false; }
}

std::string lower(std::string s) {
    for (char& c : s) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return s;
}

}  // namespace

bool isZipPath(const std::string& path) { return lower(fs::path(path).extension().string()) == ".zip"; }

Result importZip(const std::string& zipPath, const std::string& myDir) {
    Result r;
    std::error_code ec;
    const std::uintmax_t bytes = fs::file_size(zipPath, ec);
    if (ec) { r.error = "Could not open that zip file."; return r; }
    if (bytes > kMaxZip) { r.error = "That zip is too big for a stage pack."; return r; }
    try {
        const std::vector<std::uint8_t> data = codec::readFile(zipPath);
        Zip zip;
        zip.open = mz_zip_reader_init_mem(&zip.z, data.data(), data.size(), 0) != MZ_FALSE;
        if (!zip.open) { r.error = "Could not open that zip file."; return r; }

        std::map<std::string, Folder> folders;  // by the folder's path in the zip
        size_t count = 0;
        mz_uint64 total = 0;
        for (mz_uint i = 0; i < mz_zip_reader_get_num_files(&zip.z); ++i) {
            mz_zip_archive_file_stat st;
            if (!mz_zip_reader_file_stat(&zip.z, i, &st) || st.m_is_directory) continue;
            std::string name = validUtf8(st.m_filename);  // fs::path throws on other bytes on Windows
            std::replace(name.begin(), name.end(), '\\', '/');
            const size_t slash = name.rfind('/');
            const std::string dir = slash == std::string::npos ? std::string() : name.substr(0, slash);
            const std::string base = name.substr(slash == std::string::npos ? 0 : slash + 1);
            if (base.empty() || base[0] == '.' || name.rfind("__MACOSX/", 0) == 0) continue;
            const std::string low = lower(base);
            const bool packFile = low == "stagepack.json" || low == "stagepack.sfmb_stagepack";
            const bool level = levelfile::isLevelPath(fs::path(base));
            if (!packFile && !level) continue;
            total += st.m_uncomp_size;
            if (st.m_uncomp_size > kMaxFile || total > kMaxTotal || (level && ++count > kMaxLevels)) {
                r.error = "That zip is too big for a stage pack.";
                return r;
            }
            if (packFile) folders[dir].packFiles.emplace_back(i, low == "stagepack.json" ? "StagePack.json" : "StagePack.sfmb_stagepack");
            else folders[dir].levels.emplace_back(i, base);
        }

        fs::create_directories(myDir);
        for (const auto& [dir, folder] : folders) {
            if (folder.levels.empty()) continue;
            std::string fallback = sanitizeLevelName(dir.substr(dir.rfind('/') == std::string::npos ? 0 : dir.rfind('/') + 1));
            if (fallback.empty()) fallback = sanitizeLevelName(fs::path(zipPath).stem().string());
            if (fallback.empty()) fallback = "Stage pack";

            const TempDir tmp(fs::path(myDir) / kTempDir);
            // The temp folder has the fallback name, so a pack without a (readable) StagePack file is called that.
            const fs::path work = tmp.path / fallback;
            fs::create_directories(work);
            std::vector<fs::path> good;
            for (const auto& [index, file] : folder.levels) {
                const std::string clean = cleanFileName(file);
                const fs::path to = work / clean;
                // Already there: the first one stays. On Windows and Android "cave.map" is also "Cave.map".
                if (clean.empty() || fs::exists(to)) {
                    ++r.skipped;
                    continue;
                }
                if (!extract(zip.z, index, to) || !opens(to)) {
                    ++r.skipped;
                    fs::remove(to, ec);
                    continue;
                }
                good.push_back(to);
            }
            if (good.empty()) continue;
            if (folder.levels.size() == 1 && folder.packFiles.empty()) {  // just a zipped level
                const FileResult one = importLevelFile(good.front().string(), myDir);
                if (one.ok) r.levels.push_back(one.path);
                else ++r.skipped;
                continue;
            }
            for (const auto& [index, file] : folder.packFiles) extract(zip.z, index, work / file);
            std::string name = fallback;
            try { name = loadStagePack(work.string(), "", LevelSource::Mine).name; }
            catch (const std::exception&) {  // a pack file with the wrong kinds of values: the levels still make a pack
                fs::remove(work / "StagePack.json", ec);
                fs::remove(work / "StagePack.sfmb_stagepack", ec);
            }
            std::string folderName = sanitizeLevelName(name);
            if (folderName.empty() || folderName == "Downloaded") folderName = fallback == "Downloaded" ? "Stage pack" : fallback;
            fs::path dest = fs::path(myDir) / folderName;
            for (int n = 2; fs::exists(dest); ++n) dest = fs::path(myDir) / (folderName + " (" + std::to_string(n) + ")");
            fs::rename(work, dest);
            r.packs.push_back(name.empty() ? folderName : name);
            r.packLevels += static_cast<int>(good.size());
        }
        if (!r.ok()) r.error = r.skipped ? "The levels in that zip could not be read." : "There are no levels in that zip.";
    } catch (const std::exception& ex) {
        if (!r.ok()) r.error = std::string("Could not import that zip: ") + ex.what();
    }
    return r;
}

}  // namespace mvr::packimport
