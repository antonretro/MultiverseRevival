#pragma once
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace mvr {

// BGM loop points from a <name>.bgm file next to the music: { "LoopBegin": 2402, "LoopEnd": 88818 }.
// Units: milliseconds. Confirmed: v7.8 FUN_00540950 passes both to FMOD::Sound::setLoopPoints with
// FMOD_TIMEUNIT_MS (1) for start and end, and skips the call when LoopEnd is 0 (then the whole file loops).
struct LoopPoints {
    int beginMs = 0;
    int endMs = 0;
    bool valid() const { return endMs > beginMs && beginMs >= 0; }
};
// nullopt when the text is not JSON or has no usable LoopEnd.
std::optional<LoopPoints> parseLoopPoints(const std::string& text);
std::optional<LoopPoints> loadLoopPoints(const std::string& path);

// Finds sound files by name across a list of folders, first folder wins. Names match without case
// ("UnderWater" finds Underwater.ogg: the styles spell them both ways). Extensions are tried in order.
class SoundLibrary {
public:
    // Folder lists for one stage, in lookup order: for every data folder (the level's own first), the style's
    // GameThemes/<Style>/<sub>, its BaseTheme's, SMB's; then every data folder's shared Resources/<sub>.
    // Status: inferred — the same order the sprites use (LevelViewer::setupLevel). Missing folders are dropped.
    static std::vector<std::string> styleDirs(const std::vector<std::string>& roots, const std::string& style,
                                              const std::string& baseStyle, const std::string& sub);

    // Full path of <name>.<ext> in the first folder that has it, or "" when none does.
    std::string find(const std::string& name, const std::vector<std::string>& dirs,
                     const std::vector<std::string>& exts);
    std::string findSound(const std::string& name, const std::vector<std::string>& dirs) {
        return find(name, dirs, {".wav", ".ogg", ".mp3"});
    }
    std::string findMusic(const std::string& name, const std::vector<std::string>& dirs) {
        return find(name, dirs, {".ogg", ".mp3", ".wav"});
    }
    // The .bgm beside a music file (same folder, same name, any case), or "".
    std::string loopFileFor(const std::string& musicPath);

    // BGM fallback (ours, 1.0 Beta 4): a theme with no track of its own in any data folder (SMB/ClassicSnow,
    // SMA4/IceLand, SMEW/Sky, ...) would play silence. Candidates in order: close names (no "Classic", no trailing
    // digits, no "Night": IceLand2 -> IceLand), then the theme's family (snow/ice -> Snow, sky -> Sky / SkyLand,
    // gray / mushroom / 3D World -> Athletic, water -> Underwater, ...), then Overworld. Status: ours.
    static std::vector<std::string> bgmFallbacks(const std::string& theme);
    // The BGM name to play for `name`: itself when a folder has it, else the first fallback found in the style's own
    // folders (paths with GameThemes in them), then in every folder, else any non-jingle track. "" = no music at all.
    std::string resolveBgm(const std::string& name, const std::vector<std::string>& dirs);

private:
    // lower-case file name -> real file name, one listing per folder
    const std::unordered_map<std::string, std::string>& listing(const std::string& dir);
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>> listings_;
};

}  // namespace mvr
