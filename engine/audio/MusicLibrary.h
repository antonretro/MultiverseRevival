#pragma once
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "engine/audio/SoundLibrary.h"

namespace mvr {

class SoundFont;

// The music library (ours, 1.0 Beta 4): songs beyond the styles' own BGM, picked in the editor for a stage (and its
// sub-areas) or a 6050 BGM Area.
//
// Folders: <exe dir>/Music (loose or packed into the one-file game) and <user dir>/Music when that is another folder
// (imports go to <user dir>/Music/Custom). One sub-folder per source game: Music/<Game>/<Song>.<ext>; files right in
// Music/ are listed under "Other". Formats: .ogg .mp3 .wav .aif/.aiff .mid/.midi.
// Song id: "<Game>/<file name without extension>" (when two files share a name, ogg > mp3 > mid > wav > aif).
//
// Per-song sidecar <Song>.bgm (JSON, the original's BGM loop file, extended):
//   LoopBegin / LoopEnd  milliseconds (the original's keys, confirmed units; LoopEnd 0 = whole file)
//   SoundFont            MIDI only: a .sf2 file name in Music/SoundFonts ("" = the style's)
//   Auto                 true when the loop was found by findLoop (not by a person / the ripping tool)
//   Title                shown instead of the file name
// Loop points, first found wins: sidecar, Ogg LOOPSTART / LOOPLENGTH (or LOOPEND) comments, MIDI loop markers,
// findLoop. Credits: Music/<Game>/credits.json ({"game", "hack_authors", "music_porters", "tracks": [{"file","title",
// "porter",...}]}) or credits.txt (one line each).
//
// Levels: stage key "MVRMusic" = song id; BGM Area "BGM" = "Music/<id>". A Custom MIDI travels in the stage as
// "MVRMidis": {id: base64} (small); OGG / MP3 stay local and a level without the file plays the style's music.
struct SongInfo {
    std::string id, game, title, path;
    bool midi = false;
};

struct SongMeta {
    std::optional<LoopPoints> loop;  // from the sidecar
    std::string soundFont, title;
    bool autoLoop = false;
};

namespace musiclib {

constexpr const char* kAreaPrefix = "Music/";  // BGM Area value for a library song

std::vector<std::string> roots();   // existing Music folders, exe's first
std::string userRoot();             // <user dir>/Music (made on demand)
std::string customDir();            // <user dir>/Music/Custom (made on demand)
std::string soundFontDir();         // the first Music/SoundFonts that exists ("" = none)

void rescan();
const std::vector<SongInfo>& songs();      // sorted by game, then title
const SongInfo* find(const std::string& id);
std::vector<std::string> games();          // in list order
// Credits lines for a game folder (empty when it has none), and for the credits screen: heading + lines per game.
std::vector<std::string> credits(const std::string& game);
std::vector<std::pair<std::string, bool>> creditsScreenLines();  // text, heading (game lines, then one line per track)
// One track's entry in its game's credits.json "tracks" (matched by file name). A song without a sidecar Title takes this
// title (with " (?)" when unconfirmed).
struct TrackCredit {
    std::string title, original, composer, porter;  // "" = unknown
    bool unconfirmed = false;
};
std::optional<TrackCredit> trackCredit(const SongInfo& song);
// "Rude Buster - Deltarune, Toby Fox, ported by X (unconfirmed)"
std::string creditLine(const TrackCredit& c, const std::string& fallbackTitle);
// True when the path is inside a Music folder (findLoop applies to these only).
bool isLibraryPath(const std::string& path);

std::string sidecarPath(const std::string& songPath);
// Every sidecar read / write holds this one lock (a worker's decode reads a song's sidecar while the main thread may
// write it); recursive so a caller can hold it across a read-modify-write.
std::recursive_mutex& metaMutex();
SongMeta readMeta(const std::string& songPath);
bool writeMeta(const std::string& songPath, const SongMeta& meta);

// LOOPSTART / LOOPLENGTH / LOOPEND (samples) from an Ogg Vorbis file's comment header, converted to ms.
std::optional<LoopPoints> oggLoopTags(const std::vector<uint8_t>& bytes);

// Finds a loop in decoded PCM (16-bit, interleaved): a later point whose following music matches an earlier point's.
// quality 0..1 (1 = the two stretches are the same). Empty loop when nothing repeats well (quality < 0.25).
struct FoundLoop { int64_t begin = 0, end = 0; double quality = 0; };
FoundLoop findLoop(const int16_t* pcm, int64_t frames, int channels, int rate);

// SoundFont for a MIDI: the song's override, else the style's (Music/SoundFonts/soundfonts.json "styles", else the
// built-in families: NES / Game Boy styles -> a chip font, SNES styles -> a SNES font), else the data folders'
// Resources/Soundfont/default.SF2. dataRoots = the game's data folders. "" = none found.
std::string soundFontFor(const std::string& style, const std::string& songOverride, const std::vector<std::string>& dataRoots);
std::vector<std::string> soundFontNames();  // .sf2 files in Music/SoundFonts
std::shared_ptr<SoundFont> loadSoundFont(const std::string& path);  // cached (the last two)

// Copies a file into Music/Custom (WAV / AIF become OGG through ffmpeg when it is installed). Returns the new song id,
// "" on failure with `error` set. `note` gets a remark for the user (e.g. kept as WAV).
std::string importSong(const std::string& srcPath, std::string& error, std::string& note);

std::string base64Encode(const std::vector<uint8_t>& bytes);
std::vector<uint8_t> base64Decode(const std::string& text);

// The file to play for song `id` in a level whose stage JSON may carry "MVRMidis": the local file, or the embedded MIDI
// written to <user dir>/Music/Downloaded (also when a local file of that id has other bytes). "" = not available.
std::string resolve(const std::string& id, const std::string& embeddedBase64 = std::string());

}  // namespace musiclib

}  // namespace mvr
