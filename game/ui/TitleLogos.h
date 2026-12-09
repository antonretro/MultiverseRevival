#pragma once
// Options > Video > Logo (ours, Anthony 2026-12-08): which title logo the title screen, the boot screen and the credits show.
// Saved in config.json as "Logo" with the choice's own name ("Auto", "Revival", "Classic", "Christmas", "Halloween",
// "New Year", "Easter"). Auto (the default) follows the calendar (local date):
//   Halloween  Oct 1 - Nov 1
//   Christmas  Dec 1 - Dec 30 and Jan 3 - Jan 6
//   New Year   Dec 31 - Jan 2
//   Easter     Palm Sunday (Easter - 7) - Easter Monday (Easter + 1), Western Easter (anonymous Gregorian algorithm)
//   Revival    the rest of the year
// The pictures are our own pixel art (tools/clean_logo.py) in data/ours: TitleLogoRevival.png, TitleLogoClassic.png
// (the old "Super Fanmade Mario Bros." logo), TitleLogoChristmas.png, TitleLogoHalloween.png, TitleLogoNewYear.png,
// TitleLogoEaster.png; stored at 4x (nearest), drawn at 1/4 (see pictureScale). TitleLogo.png is
// the Revival logo too (older builds and the build tools read that name) and the fallback when a file is missing.
#include <filesystem>
#include <string>
#include <vector>

namespace mvr::titlelogo {

// Choice names in Options order; index 0 is the default.
const std::vector<std::string>& choices();
// The saved value, cleaned up: an unknown / empty value reads as "Auto".
std::string normalise(const std::string& saved);

struct Date {
    int year = 2026, month = 1, day = 1;  // month 1..12
};
Date today();                    // local date
Date easterSunday(int year);     // Western (Gregorian) Easter Sunday
// The logo Auto picks on a date: "Revival", "Christmas", "Halloween", "New Year" or "Easter".
std::string seasonal(const Date& d);
// The logo a setting shows on a date (Auto -> seasonal(d)); never "Auto".
std::string resolve(const std::string& setting, const Date& d);
// The picture's file name for a resolved logo ("TitleLogoRevival.png", "TitleLogoNewYear.png" ...).
std::string fileName(const std::string& logo);

// Where our own pictures are looked for, first found wins: next to the exe (an override), Ours next to the exe (packed
// releases), ../data/ours (build\), data/ours, then any data folder named "ours" (test folders that list it).
std::vector<std::filesystem::path> pictureDirs(const std::vector<std::string>& dataDirs);
// The picture for a setting today: the chosen logo's file in the first dir that has it, else TitleLogo.png, else "".
std::string findPicture(const std::vector<std::filesystem::path>& dirs, const std::string& setting, const Date& d);

// How many picture pixels make one design unit for a whole-picture logo. Our logos carry a PNG text chunk
// "MVRLogoScale" (tools/clean_logo.py): "4" on PC (sharp under the linear filter at every UI scale), "1" in the 3DS / Wii
// data (tools/make_3ds_data.py ships those at 1x). A picture without it, e.g. a player's own TitleLogo.png, is 1:1.
int pictureScale(const std::string& pngPath);
int pngLogoScale(const std::vector<unsigned char>& png);  // the same from the file's bytes (1 when absent / invalid)

}  // namespace mvr::titlelogo
