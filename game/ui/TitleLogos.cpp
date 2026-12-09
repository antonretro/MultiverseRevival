#include "game/ui/TitleLogos.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <ctime>

#include "engine/platform/Vfs.h"

namespace fs = std::filesystem;

namespace mvr::titlelogo {

const std::vector<std::string>& choices() {
    static const std::vector<std::string> v = {"Auto", "Revival", "Classic", "Christmas", "Halloween", "New Year", "Easter"};
    return v;
}

std::string normalise(const std::string& saved) {
    for (const std::string& c : choices())
        if (c == saved) return c;
    return choices().front();
}

Date today() {
    const std::time_t t = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    return {tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday};
}

// Anonymous Gregorian algorithm (Meeus / Jones / Butcher).
Date easterSunday(int y) {
    const int a = y % 19, b = y / 100, c = y % 100, d = b / 4, e = b % 4;
    const int f = (b + 8) / 25, g = (b - f + 1) / 3, h = (19 * a + b - d - g + 15) % 30;
    const int i = c / 4, k = c % 4, l = (32 + 2 * e + 2 * i - h - k) % 7;
    const int m = (a + 11 * h + 22 * l) / 451;
    const int month = (h + l - 7 * m + 114) / 31, day = (h + l - 7 * m + 114) % 31 + 1;
    return {y, month, day};
}

namespace {
// Days since 1970-01-01 (proleptic Gregorian), for date arithmetic.
long daysFromCivil(int y, int m, int d) {
    y -= m <= 2;
    const long era = (y >= 0 ? y : y - 399) / 400;
    const long yoe = y - era * 400;
    const long doy = (153L * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}
}  // namespace

std::string seasonal(const Date& d) {
    const int md = d.month * 100 + d.day;
    if (md == 1020) return "New Year";  // project birthday
    if (md >= 1001 && md <= 1101) return "Halloween";
    if ((md >= 1201 && md <= 1230) || (md >= 103 && md <= 106)) return "Christmas";
    if (md == 1231 || md <= 102) return "New Year";
    const Date e = easterSunday(d.year);
    const long day = daysFromCivil(d.year, d.month, d.day), easter = daysFromCivil(e.year, e.month, e.day);
    if (day >= easter - 7 && day <= easter + 1) return "Easter";
    return "Revival";
}

std::string resolve(const std::string& setting, const Date& d) {
    const std::string s = normalise(setting);
    return s == "Auto" ? seasonal(d) : s;
}

std::string fileName(const std::string& logo) {
    // Revival has its own name too: an old play folder's TitleLogo.png next to the exe (the classic logo) must not hide it.
    if (logo == "Auto" || logo.empty()) return "TitleLogoRevival.png";
    std::string n;
    for (char c : logo)
        if (!std::isspace(static_cast<unsigned char>(c))) n += c;  // "New Year" -> TitleLogoNewYear.png
    return "TitleLogo" + n + ".png";
}

std::vector<fs::path> pictureDirs(const std::vector<std::string>& dataDirs) {
    std::vector<fs::path> dirs;
    if (const std::string base = vfs::baseDir(); !base.empty()) {
        dirs.push_back(fs::path(base));
        dirs.push_back(fs::path(base) / "Ours");
        dirs.push_back(fs::path(base) / ".." / "data" / "ours");
    }
    dirs.push_back(fs::path("data") / "ours");
    for (const std::string& d : dataDirs) {
        std::string leaf = fs::path(d).filename().string();
        for (char& c : leaf) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (leaf == "ours") dirs.push_back(fs::path(d));
    }
    return dirs;
}

std::string findPicture(const std::vector<fs::path>& dirs, const std::string& setting, const Date& d) {
    for (const std::string& name : {fileName(resolve(setting, d)), std::string("TitleLogo.png")})
        for (const fs::path& dir : dirs)
            if (vfs::exists(dir / name)) return (dir / name).string();
    return {};
}

int pngLogoScale(const std::vector<unsigned char>& b) {
    static constexpr char kKey[] = "MVRLogoScale";  // tEXt: key, NUL, value
    constexpr size_t kKeyLen = sizeof(kKey);  // with the NUL
    size_t at = 8;  // after the PNG signature
    while (at + 12 <= b.size()) {
        const size_t len = (size_t(b[at]) << 24) | (size_t(b[at + 1]) << 16) | (size_t(b[at + 2]) << 8) | b[at + 3];
        const char* type = reinterpret_cast<const char*>(&b[at + 4]);
        if (std::memcmp(type, "IDAT", 4) == 0 || at + 12 + len > b.size()) break;
        if (std::memcmp(type, "tEXt", 4) == 0 && len > kKeyLen && std::memcmp(&b[at + 8], kKey, kKeyLen) == 0) {
            const std::string v(reinterpret_cast<const char*>(&b[at + 8 + kKeyLen]), len - kKeyLen);
            const int k = std::atoi(v.c_str());
            return k >= 1 && k <= 16 ? k : 1;
        }
        at += 12 + len;
    }
    return 1;
}

int pictureScale(const std::string& pngPath) {
    std::vector<uint8_t> b;
    if (pngPath.empty() || !vfs::read(pngPath, b)) return 1;
    return pngLogoScale(b);
}

}  // namespace mvr::titlelogo
