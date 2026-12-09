#pragma once
#include <cstdint>
#include <atomic>
#include <memory>
#include <thread>
#include <string>
#include <unordered_map>
#include <vector>

#include "engine/audio/SoundLibrary.h"

struct Mix_Chunk;

namespace mvr {

// Sound effects and background music (SDL_mixer). One BGM channel and a pool of SE channels, like the
// original's FModManager (v7.8 @ 0053fc80: FMOD channel 0 = BGM, SEs on the rest).
// - SE: Resources/Sound/<name>.wav (also .ogg / .mp3), looked up through soundDirs.
// - BGM: Resources/BGM/<name>.ogg (also .mp3 / .wav) with optional <name>.bgm loop points (milliseconds,
//   confirmed). Music is decoded whole and looped here, so the loop is sample-exact.
// Volumes are the config's VolumeBGM / VolumeSE (0..100). Every call is a no-op when there is no audio
// device (tests, snapshots), so callers never check.
class Audio {
public:
    static Audio& get();

    bool init();      // after SDL_Init; false (and silent) without a device
    void shutdown();
    bool enabled() const { return open_; }

    void setVolumes(int bgm, int se);
    // Folder lists in lookup order (see SoundLibrary::styleDirs). Set again for each stage's style.
    void setSearchDirs(std::vector<std::string> soundDirs, std::vector<std::string> bgmDirs);

    void playSE(const std::string& name);
    // The same effect at another pitch (100 = as recorded; 125 = higher and shorter): the dialogue's talk blips give each speaker
    // a voice from the style's own "Text" sound (ours). The pitched copy is made once (resampled) and cached with the effect.
    void playSEPitched(const std::string& name, int pitchPct);
    // Sound effects muted (the title's demo play behind the menu, ours); the music is not affected.
    void setSeMuted(bool on) { seMuted_ = on; }
    // A synthesized General MIDI note (music blocks; engine/audio/NoteSynth.h). Cached per program / note / length / velocity.
    void playNote(int program, int note, int lengthMs, int velocity);
    // The PCM of one such note (mono, the mixer rate; works without a device): through the style's SoundFont, like the
    // original's music-block stream (BASS MIDI + Resources/Soundfont), else NoteSynth. *soundFont = which one was used.
    std::vector<int16_t> notePcm(int program, int note, int lengthMs, int velocity, bool* soundFont = nullptr) const;
    // Full path of the sound effect `name` in the current style's Sound folders ("" = none). Works without a device.
    std::string sePath(const std::string& name) { return lib_.findSound(name, soundDirs_); }
    // Starts a track unless it is already the current one. loop = false plays it once (jingles).
    // An empty name or a missing file stops the music.
    void playBGM(const std::string& name, bool loop = true);
    void restartBGM(const std::string& name, bool loop = true);
    // Like playBGM, but never blocks the caller: a track already decoded starts at once; any other decodes on a worker
    // thread and starts a few frames later (pump()); silence until then. Stage music uses it (a style switch used to
    // stall the first play frames ~150 ms decoding the song). MIDI songs still load through playBGM's path.
    void playBGMAsync(const std::string& name, bool loop = true);
    void pump();  // once per frame: starts the track a playBGMAsync is waiting for
    // Decodes the music file (OGG / MP3 / WAV) in the background now, so a later playBGMAsync / playBGM of it is instant.
    // The theme picker calls it for the focused card's song. Up to 3 are kept.
    void prepareFile(const std::string& path);
    // The file a track name resolves to in the given BGM folders (those of another style): "" = none.
    std::string findBgmIn(const std::string& name, const std::vector<std::string>& bgmDirs) { return lib_.findMusic(name, bgmDirs); }
    void stopBGM();
    void pauseBGM(bool paused);  // GameStatePause: FMOD Channel::setPaused on the BGM channel (confirmed)
    // A factor on the Music volume, 0..1 (ours: the pause menu's "Lower", engine/audio/PauseMusic.h). 1 = unchanged.
    void setBgmGain(float gain);
    float bgmGain() const { return bgmGain_; }
    const std::string& bgm() const { return bgmName_; }
    // Full path of the track `name` in the current BGM folders ("" = none). Works without a device (release check).
    std::string bgmPath(const std::string& name) { return lib_.findMusic(name, bgmDirs_); }
    bool bgmFinished() const;    // a loop = false track ran to its end
    // Play position / loop points of the current track in ms (-1 = none). For tests.
    int bgmPositionMs() const;
    LoopPoints bgmLoop() const;
    void seekBGM(int ms);
    // Music library (engine/audio/MusicLibrary.h): the stage's style picks the SoundFont a MIDI plays through;
    // dataRoots = the data folders (their Resources/Soundfont/default.SF2 is the fallback font).
    void setMusicStyle(const std::string& style, const std::vector<std::string>& dataRoots);
    const std::string& musicStyle() const { return musicStyle_; }
    std::string soundFontFor(const std::string& songOverride) const;
    int bgmLengthMs() const;              // length of the current track (-1 = none)
    bool bgmRendering() const;            // a MIDI is still being rendered
    void setBgmLoop(LoopPoints p);        // change the current track's loop (picker); endMs 0 = whole track
    // Drops cached decodes of `path` (after its loop or SoundFont changed).
    void forget(const std::string& path);

private:
    Audio() = default;
    struct Music;
    static void hook(void* self, uint8_t* stream, int len);
    Mix_Chunk* chunk(const std::string& name);
    std::shared_ptr<Music> loadMusic(const std::string& name);
    // deferMeta: a loop found in the audio is not written to the song's sidecar here (a worker); takePrepared writes it.
    std::shared_ptr<Music> decodePcm(const std::string& path, const std::vector<uint8_t>& bytes, bool deferMeta) const;  // thread-safe
    std::shared_ptr<Music> takePrepared(const std::string& path);  // a background decode of `path` (waits for it)
    struct Task {
        std::string path;
        std::shared_ptr<std::atomic<bool>> done = std::make_shared<std::atomic<bool>>(false);
        std::shared_ptr<std::shared_ptr<Music>> result = std::make_shared<std::shared_ptr<Music>>();  // set before done
        std::thread thread;
        Task() = default;
        Task(Task&&) = default;
        Task& operator=(Task&&) = default;
        ~Task() { if (thread.joinable()) thread.join(); }  // never terminate() on a running decode
    };
    std::vector<Task> tasks_;
    std::string pendingName_, pendingPath_;  // a playBGMAsync waiting for its decode
    bool pendingLoop_ = true;
    int loadingId_ = 0;  // the "Loading music" wait (engine/ui/Loading.h) while a playBGMAsync decode is pending
    void syncLoading();
    std::shared_ptr<Music> loadMidi(const std::string& path, const std::vector<uint8_t>& bytes);
    static int renderThread(void* music);

    bool open_ = false;
    int freq_ = 44100, channels_ = 2;
    int volumeBGM_ = 100, volumeSE_ = 100;
    float bgmGain_ = 1.0f;  // setBgmGain; read by the audio thread under the lock
    SoundLibrary lib_;
    std::vector<std::string> soundDirs_, bgmDirs_;
    std::unordered_map<std::string, Mix_Chunk*> chunks_;          // SE cache (nullptr = not found)
    std::unordered_map<std::string, Mix_Chunk*> notes_;           // rendered notes, per SoundFont + program / key / length / velocity
    std::unordered_map<std::string, int> lastChannel_;            // SE name -> channel it last played on
    std::vector<std::pair<std::string, std::shared_ptr<Music>>> musicCache_;  // a few recent tracks
    std::shared_ptr<Music> music_;                                // read by the audio thread under SDL_LockAudio
    bool seMuted_ = false;
    std::string bgmName_;
    std::string musicStyle_;
    std::vector<std::string> dataRoots_;
};

inline void playSE(const std::string& name) { Audio::get().playSE(name); }
inline void playSEPitched(const std::string& name, int pitchPct) { Audio::get().playSEPitched(name, pitchPct); }

}  // namespace mvr
