#include "engine/audio/Audio.h"
#include "engine/platform/Vfs.h"
#include "engine/ui/Loading.h"

#include <SDL.h>
#include <SDL_mixer.h>
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <thread>
#include <cstring>
#include <cstdlib>

#include "engine/audio/MidiSynth.h"
#include "engine/audio/MusicLibrary.h"
#include "engine/audio/NoteSynth.h"
#include <atomic>
#include <mutex>

namespace mvr {

// One decoded track. pos/finished/paused belong to the audio thread while it is current.
// A MIDI (music library) is rendered by a worker thread into `buf` while it plays: `ready` frames are done and the hook
// waits (silence) if it catches up. After the main track the worker renders the loop "seam" (MidiSynth.h).
struct Audio::Music {
    Mix_Chunk* pcm = nullptr;     // whole file, device format (16-bit)
    std::vector<int16_t> buf;     // MIDI render, device channels
    const int16_t* data = nullptr;
    int64_t frames = 0;
    int64_t loopBegin = 0, loopEnd = 0;  // frames; loopEnd 0 = loop the whole file
    int64_t pos = 0;
    bool loop = true, finished = false, paused = false;
    std::string path;
    bool autoLoopPending = false;  // a loop found by a worker, still to be remembered in the sidecar (main thread)
    LoopPoints autoLoop;
    float autoLoopQuality = 0;
    // MIDI rendering
    std::atomic<int64_t> ready{INT64_MAX};
    std::vector<int16_t> seam;
    std::atomic<int64_t> seamReady{0};
    int64_t seamFrames = 0;
    bool inSeam = false;
    std::atomic<bool> cancel{false};
    SDL_Thread* worker = nullptr;
    std::unique_ptr<MidiRenderer> renderer;
    int channels = 2;
    ~Music() {
        cancel = true;
        if (worker) SDL_WaitThread(worker, nullptr);
        if (pcm) Mix_FreeChunk(pcm);
    }
};

namespace {
SDL_mutex* g_lock = nullptr;
constexpr int kSeChannels = 16;    // inferred: the original's FMOD system is created for 32 channels in all
#if defined(__3DS__) || defined(__WII__)
constexpr size_t kMusicCache = 1;  // 3DS / Wii (~88 MB): a decoded track is ~10 MB even at 22 kHz; keep only the one playing
constexpr int kRate = 22050;       // 3DS: half the PCM (tracks are decoded whole) and half the mixing work
#else
constexpr size_t kMusicCache = 4;  // star / hurry-up / jingles come back to the stage track without decoding again
constexpr int kRate = 44100;
#endif
}  // namespace

Audio& Audio::get() {
    static Audio a;
    return a;
}

bool Audio::init() {
    if (open_) return true;
#ifdef __3DS__
    if (SDL_RWops* off = SDL_RWFromFile("sdmc:/3ds/MultiverseRevival/noaudio.txt", "rb")) {  // speed tests
        SDL_RWclose(off);
        return false;
    }
#endif
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) { SDL_Log("Audio: no device (%s)", SDL_GetError()); return false; }
    Mix_Init(MIX_INIT_OGG | MIX_INIT_MP3);
    if (Mix_OpenAudio(kRate, AUDIO_S16SYS, 2, 1024) != 0) {
        SDL_Log("Audio: Mix_OpenAudio failed (%s)", Mix_GetError());
        Mix_Quit();
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        return false;
    }
    Uint16 fmt = 0;
    Mix_QuerySpec(&freq_, &fmt, &channels_);
    if (fmt != AUDIO_S16SYS) SDL_Log("Audio: device format 0x%x is not 16-bit; music may be silent", fmt);
    Mix_AllocateChannels(kSeChannels);
    {  // SDL_mixer sets its decoder tables up on first use: decode a one-sample WAV here, on the main thread, so the
       // background decodes (prepareFile / playBGMAsync) never race that first-use setup. (Mix_Init above loaded OGG / MP3.)
        static const uint8_t kWav[] = {'R', 'I', 'F', 'F', 38, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16, 0, 0, 0, 1, 0, 1, 0,
                                       0x44, 0xAC, 0, 0, 0x88, 0x58, 1, 0, 2, 0, 16, 0, 'd', 'a', 't', 'a', 2, 0, 0, 0, 0, 0};
        if (Mix_Chunk* warm = Mix_LoadWAV_RW(SDL_RWFromConstMem(kWav, sizeof kWav), 1)) Mix_FreeChunk(warm);
    }
    g_lock = SDL_CreateMutex();
    Mix_HookMusic(&Audio::hook, this);
    open_ = true;
    setVolumes(volumeBGM_, volumeSE_);
    return true;
}

void Audio::shutdown() {
    if (!open_) return;
    Mix_HookMusic(nullptr, nullptr);
    Mix_HaltChannel(-1);
    music_.reset();
    for (Task& t : tasks_) if (t.thread.joinable()) t.thread.join();
    tasks_.clear();
    musicCache_.clear();
    for (auto& [n, c] : chunks_) if (c) Mix_FreeChunk(c);
    chunks_.clear();
    for (auto& [k, c] : notes_) if (c) Mix_FreeChunk(c);
    notes_.clear();
    Mix_CloseAudio();
    Mix_Quit();
    SDL_DestroyMutex(g_lock);
    g_lock = nullptr;
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    open_ = false;
}

void Audio::setVolumes(int bgm, int se) {
    volumeBGM_ = std::clamp(bgm, 0, 100);
    volumeSE_ = std::clamp(se, 0, 100);
    if (open_) Mix_Volume(-1, volumeSE_ * MIX_MAX_VOLUME / 100);
}

void Audio::setSearchDirs(std::vector<std::string> soundDirs, std::vector<std::string> bgmDirs) {
    if (soundDirs != soundDirs_) {
        soundDirs_ = std::move(soundDirs);
        if (open_) Mix_HaltChannel(-1);
        for (auto& [n, c] : chunks_) if (c) Mix_FreeChunk(c);
        chunks_.clear();
        lastChannel_.clear();
    }
    if (bgmDirs != bgmDirs_) {
        bgmDirs_ = std::move(bgmDirs);
        // Two styles can use the same logical name for different recordings.
        // Keep a playing track only as a match if the new style resolves it
        // to the same path. The mixer owns its reference until the next cue.
        lib_ = SoundLibrary{};
        if (!bgmName_.empty() && bgmName_.find_first_of("/\\") == std::string::npos) {
            const auto next = lib_.findMusic(bgmName_, bgmDirs_);
            if (next.empty() || (pendingName_.empty() ? !music_ || music_->path != next : pendingPath_ != next)) {
                pendingName_.clear();
                bgmName_.clear();
            }
        }
        musicCache_.clear();
    }
}

Mix_Chunk* Audio::chunk(const std::string& name) {
    if (auto it = chunks_.find(name); it != chunks_.end()) return it->second;
    Mix_Chunk* c = nullptr;
    const std::string path = lib_.findSound(name, soundDirs_);
    if (!path.empty()) {
        if (SDL_RWops* rw = vfs::openRW(path)) c = Mix_LoadWAV_RW(rw, 1);
        if (!c) SDL_Log("Audio: %s: %s", path.c_str(), Mix_GetError());
    }
    chunks_[name] = c;
    return c;
}

void Audio::playSE(const std::string& name) {
    if (!open_ || name.empty() || volumeSE_ == 0 || seMuted_) return;
    Mix_Chunk* c = chunk(name);
    if (!c) return;
    // The same effect again cuts the previous one off instead of stacking (coins, stomps). Status: inferred.
    if (auto it = lastChannel_.find(name); it != lastChannel_.end() && Mix_Playing(it->second) && Mix_GetChunk(it->second) == c)
        Mix_HaltChannel(it->second);
    const int ch = Mix_PlayChannel(-1, c, 0);
    if (ch >= 0) Mix_Volume(ch, volumeSE_ * MIX_MAX_VOLUME / 100);  // the channel may have carried a music-block note at the music volume
    if (ch >= 0) lastChannel_[name] = ch;
}

void Audio::playSEPitched(const std::string& name, int pitchPct) {
    pitchPct = std::clamp(pitchPct, 50, 200);
    if (pitchPct == 100) return playSE(name);
    if (!open_ || name.empty() || volumeSE_ == 0 || seMuted_) return;
    // Cached beside the plain effect (chunks_ is cleared when the style's sound folders change); the key can't be a file name.
    const std::string key = name + "\x01" + std::to_string(pitchPct);
    Mix_Chunk* c = nullptr;
    if (auto it = chunks_.find(key); it != chunks_.end()) {
        c = it->second;
    } else {
        Mix_Chunk* src = chunk(name);
        const size_t chans = static_cast<size_t>(std::max(1, channels_));
        const size_t frames = src ? src->alen / (sizeof(int16_t) * chans) : 0;
        if (frames > 1) {
            // Linear resampling of the device-format (16-bit) PCM: pitch up = fewer frames.
            const size_t out = std::max<size_t>(1, frames * 100 / static_cast<size_t>(pitchPct));
            c = static_cast<Mix_Chunk*>(SDL_calloc(1, sizeof(Mix_Chunk)));
            if (c) {
                c->alen = static_cast<Uint32>(out * chans * sizeof(int16_t));
                c->abuf = static_cast<Uint8*>(SDL_malloc(c->alen));
                c->allocated = 1;
                c->volume = src->volume;
                if (!c->abuf) { SDL_free(c); c = nullptr; }
            }
            if (c) {
                const auto* in = reinterpret_cast<const int16_t*>(src->abuf);
                auto* dst = reinterpret_cast<int16_t*>(c->abuf);
                for (size_t j = 0; j < out; ++j) {
                    const double pos = static_cast<double>(j) * pitchPct / 100.0;
                    const size_t i0 = std::min(static_cast<size_t>(pos), frames - 1), i1 = std::min(i0 + 1, frames - 1);
                    const double f = pos - static_cast<double>(i0);
                    for (size_t k = 0; k < chans; ++k) {
                        const double a = in[i0 * chans + k], b = in[i1 * chans + k];
                        dst[j * chans + k] = static_cast<int16_t>(a + (b - a) * f);
                    }
                }
            }
        }
        chunks_[key] = c;
    }
    if (!c) return playSE(name);  // nothing to resample: the plain effect (or silence when it is missing)
    // A blip cuts the last one off (as playSE does for the same effect), only if that channel still plays this effect.
    if (auto it = lastChannel_.find(name); it != lastChannel_.end() && Mix_Playing(it->second)) {
        const Mix_Chunk* playing = Mix_GetChunk(it->second);
        if (playing == c || playing == chunks_[name]) Mix_HaltChannel(it->second);
    }
    const int ch = Mix_PlayChannel(-1, c, 0);
    if (ch >= 0) Mix_Volume(ch, volumeSE_ * MIX_MAX_VOLUME / 100);  // the channel may have carried a music-block note at the music volume
    if (ch >= 0) lastChannel_[name] = ch;
}

// Music-block notes: rendered once (mono), then expanded to the device format. Not cut off by the same note again.
// A one-note Standard MIDI File: program change, note on, note off after lengthMs (120 bpm, 480 ticks per quarter).
static std::vector<uint8_t> oneNoteMidi(int program, int note, int lengthMs, int velocity) {
    std::vector<uint8_t> trk;
    auto vlq = [&](uint32_t v) {
        uint8_t b[5]; int n = 0;
        b[n++] = v & 0x7f;
        while (v >>= 7) b[n++] = 0x80 | (v & 0x7f);
        while (n) trk.push_back(b[--n]);
    };
    // 2.1 plays each program on the MIDI channel of the same number (N-5, FUN_0058cc60) [C]: one whose channel is the 10th
    // of its 16 (9, 25, 41, ...) is a drum channel, so it plays the drum kit, the rest are melodic. Channel 9 or 0 here.
    const uint8_t ch = (program & 127) % 16 == 9 ? 9 : 0;
    vlq(0); trk.insert(trk.end(), {static_cast<uint8_t>(0xC0 | ch), static_cast<uint8_t>(program & 127)});
    vlq(0); trk.insert(trk.end(), {static_cast<uint8_t>(0x90 | ch), static_cast<uint8_t>(note & 127), static_cast<uint8_t>(std::clamp(velocity, 1, 127))});
    vlq(static_cast<uint32_t>(std::max(1, lengthMs) * 480 / 500)); trk.insert(trk.end(), {static_cast<uint8_t>(0x80 | ch), static_cast<uint8_t>(note & 127), 0});
    vlq(0); trk.insert(trk.end(), {0xFF, 0x2F, 0x00});
    std::vector<uint8_t> m = {'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0x01, 0xE0, 'M', 'T', 'r', 'k'};
    const uint32_t len = static_cast<uint32_t>(trk.size());
    m.insert(m.end(), {static_cast<uint8_t>(len >> 24), static_cast<uint8_t>(len >> 16), static_cast<uint8_t>(len >> 8), static_cast<uint8_t>(len)});
    m.insert(m.end(), trk.begin(), trk.end());
    return m;
}

// Music / Marimba Block notes (game/objects/NoteBlock.h): the original sends them to a BASS MIDI stream played through the
// SoundFont (FUN_0060be00, Resources/Soundfont) [C]; ours renders the note through the style's SoundFont (soundFontFor), so
// each style sounds like its own music, and falls back to NoteSynth when no SoundFont loads [O].
std::vector<int16_t> Audio::notePcm(int program, int note, int lengthMs, int velocity, bool* soundFont) const {
    const int rate = freq_ > 0 ? freq_ : 44100;
    if (soundFont) *soundFont = false;
    if (auto sf = musiclib::loadSoundFont(soundFontFor("default"))) {  // 2.1 plays the music-block stream through Resources/Soundfont/default.SF2 for EVERY style [C], never the style font (8bitsf for SMB1 sounded wrong, Anthony #61)
        const MidiRender r = renderMidi(oneNoteMidi(program, note, lengthMs, velocity), sf, rate, 5);
        if (r.frames > 0) {
            std::vector<int16_t> mono(static_cast<size_t>(r.frames));
            for (int64_t i = 0; i < r.frames; ++i)
                mono[static_cast<size_t>(i)] = static_cast<int16_t>((static_cast<int>(r.pcm[2 * i]) + r.pcm[2 * i + 1]) / 2);
            size_t end = mono.size();  // trim the silent part of the release tail
            while (end > 0 && std::abs(mono[end - 1]) < 8) --end;
            mono.resize(std::max<size_t>(end, 1));
            if (soundFont) *soundFont = true;
            return mono;
        }
    }
    return renderNote(program, note, lengthMs, velocity, rate);
}

void Audio::playNote(int program, int note, int lengthMs, int velocity) {
    if (!open_ || volumeBGM_ == 0) return;  // the notes are music (the music-block stream), so the MUSIC volume governs them (Anthony #58)
    const std::string key = soundFontFor("default") + "|" + std::to_string(program & 127) + "|" + std::to_string(note & 127) + "|" +
                            std::to_string(lengthMs) + "|" + std::to_string(velocity & 127);
    Mix_Chunk*& c = notes_[key];
    if (!c) {
        const std::vector<int16_t> mono = notePcm(program, note, lengthMs, velocity);
        const int ch = std::max(1, channels_);
        c = static_cast<Mix_Chunk*>(SDL_calloc(1, sizeof(Mix_Chunk)));
        if (!c) return;
        c->alen = static_cast<Uint32>(mono.size() * ch * sizeof(int16_t));
        c->abuf = static_cast<Uint8*>(SDL_malloc(c->alen));
        c->allocated = 1;
        c->volume = MIX_MAX_VOLUME;
        auto* dst = reinterpret_cast<int16_t*>(c->abuf);
        for (size_t i = 0; i < mono.size(); ++i)
            for (int k = 0; k < ch; ++k) dst[i * ch + k] = mono[i];
    }
    const int pch = Mix_PlayChannel(-1, c, 0);
    if (pch >= 0) Mix_Volume(pch, volumeBGM_ * MIX_MAX_VOLUME / 100);
}

std::shared_ptr<Audio::Music> Audio::loadMusic(const std::string& name) {
    for (auto it = musicCache_.begin(); it != musicCache_.end(); ++it)
        if (it->first == name) {
            auto m = it->second;
            musicCache_.erase(it);
            musicCache_.insert(musicCache_.begin(), {name, m});
            return m;
        }
    // A name with a folder in it is a file path (6050 BGM Area "Style:Name" tracks, resolved by the caller).
    const bool isPath = name.find_first_of("/\\") != std::string::npos;
    const std::string path = isPath ? name : lib_.findMusic(name, bgmDirs_);
    if (path.empty()) { SDL_Log("Audio: no BGM \"%s\"", name.c_str()); return nullptr; }
    // Which file a track name became (Beta 6.5 #16: proof that a theme plays its own music; bug reports name the file).
    // Once per load: a cached track is not logged again.
    SDL_Log("Audio: BGM \"%s\" -> %s", name.c_str(), path.c_str());
    std::shared_ptr<Music> m = takePrepared(path);  // decoded in the background already (theme picker / playBGMAsync)
    if (!m) {
        std::vector<uint8_t> bytes;
        if (!vfs::read(path, bytes)) { SDL_Log("Audio: cannot read %s", path.c_str()); return nullptr; }
        if (isMidi(bytes)) {
            m = loadMidi(path, bytes);
            if (!m) return nullptr;
        } else {
            m = decodePcm(path, bytes, false);
            if (!m) return nullptr;
        }
    }
    musicCache_.insert(musicCache_.begin(), {name, m});
    while (musicCache_.size() > kMusicCache) musicCache_.pop_back();
    return m;
}

// An OGG / MP3 / WAV decoded whole, with its loop points. Reads only settings that do not change after init, so a worker
// thread may run it (prepareFile / playBGMAsync).
// (Sidecar reads / writes are locked by musiclib::metaMutex(); the pairs below hold it across read-modify-write.)
std::shared_ptr<Audio::Music> Audio::decodePcm(const std::string& path, const std::vector<uint8_t>& bytes, bool deferMeta) const {
    SDL_RWops* rw = SDL_RWFromConstMem(bytes.data(), static_cast<int>(bytes.size()));
    Mix_Chunk* pcm = rw ? Mix_LoadWAV_RW(rw, 1) : nullptr;
    if (!pcm) { SDL_Log("Audio: %s: %s", path.c_str(), Mix_GetError()); return nullptr; }
    auto m = std::make_shared<Music>();
    m->pcm = pcm;
    m->data = reinterpret_cast<const int16_t*>(pcm->abuf);
    const int frameBytes = 2 * std::max(1, channels_);
    m->frames = pcm->alen / frameBytes;
    m->path = path;
    // Loop points: the .bgm beside the file (the original's), else Ogg LOOPSTART tags, else (music library songs)
    // a loop found in the audio, remembered in a .bgm when the folder can be written.
    std::optional<LoopPoints> lp;
    SoundLibrary threadLib;  // its own folder listings: lib_ belongs to the main thread
    if (const std::string loopFile = threadLib.loopFileFor(path); !loopFile.empty()) lp = loadLoopPoints(loopFile);
    else if (const SongMeta meta = musiclib::readMeta(path); meta.loop) lp = meta.loop;
    if (!lp) lp = musiclib::oggLoopTags(bytes);
    if (!lp && musiclib::isLibraryPath(path)) {
        const auto found = musiclib::findLoop(m->data, m->frames, std::max(1, channels_), freq_);
        if (found.end > found.begin) {
            lp = LoopPoints{static_cast<int>(found.begin * 1000 / freq_), static_cast<int>(found.end * 1000 / freq_)};
            if (deferMeta) {  // a worker: the main thread remembers it when it takes the song (takePrepared)
                m->autoLoopPending = true;
                m->autoLoop = *lp;
                m->autoLoopQuality = static_cast<float>(found.quality);
            } else {
                std::lock_guard<std::recursive_mutex> lock(musiclib::metaMutex());
                SongMeta meta = musiclib::readMeta(path);
                meta.loop = lp;
                meta.autoLoop = true;
                musiclib::writeMeta(path, meta);  // fails quietly inside the one-file pack
                SDL_Log("Audio: loop found for %s: %d..%d ms (quality %.2f)", path.c_str(), lp->beginMs, lp->endMs, found.quality);
            }
        }
    }
    if (lp) {
        m->loopBegin = std::min<int64_t>(m->frames, int64_t(lp->beginMs) * freq_ / 1000);
        m->loopEnd = std::min<int64_t>(m->frames, int64_t(lp->endMs) * freq_ / 1000);
        if (m->loopEnd <= m->loopBegin) m->loopBegin = m->loopEnd = 0;
    }
    return m;
}

static bool midiName(const std::string& path) {
    std::string e = std::filesystem::path(path).extension().string();
    for (char& c : e) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return e == ".mid" || e == ".midi" || e == ".rmi";
}

void Audio::prepareFile(const std::string& path) {
#if defined(__3DS__) || defined(__EMSCRIPTEN__)  // browser proof: no threads either
    (void)path;  // 3DS: a decoded song is ~10 MB of 64, and same-priority threads on the app core are not time-sliced
    return;
#else
    if (!open_ || path.empty() || midiName(path)) return;
    for (const Task& t : tasks_) if (t.path == path) return;
    for (const auto& [n, m] : musicCache_) if (m && m->path == path) return;
    // A new card has the focus: finished decodes of other songs nobody is waiting for go (their 10 MB each).
    for (auto it = tasks_.begin(); it != tasks_.end();)
        if (it->done->load() && it->path != pendingPath_) {
            if (it->thread.joinable()) it->thread.join();
            it = tasks_.erase(it);
        } else {
            ++it;
        }
    while (tasks_.size() >= 3) {  // keep the newest three: drop the oldest finished one (a running one is left alone)
        auto old = std::find_if(tasks_.begin(), tasks_.end(), [](const Task& t) { return t.done->load(); });
        if (old == tasks_.end()) return;
        if (old->thread.joinable()) old->thread.join();
        tasks_.erase(old);
    }
    tasks_.emplace_back();
    Task& t = tasks_.back();
    t.path = path;
    t.thread = std::thread([this, path, done = t.done, result = t.result] {
        std::vector<uint8_t> bytes;
        if (vfs::read(path, bytes) && !isMidi(bytes)) *result = decodePcm(path, bytes, true);
        done->store(true);
    });
#endif
}

std::shared_ptr<Audio::Music> Audio::takePrepared(const std::string& path) {
    for (auto it = tasks_.begin(); it != tasks_.end(); ++it)
        if (it->path == path) {
            if (it->thread.joinable()) it->thread.join();  // only the rest of a decode already running
            auto m = *it->result;
            tasks_.erase(it);
            if (m && m->autoLoopPending) {  // the loop a worker found: remembered here, on the main thread
                m->autoLoopPending = false;
                std::lock_guard<std::recursive_mutex> lock(musiclib::metaMutex());
                SongMeta meta = musiclib::readMeta(path);
                meta.loop = m->autoLoop;
                meta.autoLoop = true;
                musiclib::writeMeta(path, meta);  // fails quietly inside the one-file pack
                SDL_Log("Audio: loop found for %s: %d..%d ms (quality %.2f)", path.c_str(), m->autoLoop.beginMs, m->autoLoop.endMs, m->autoLoopQuality);
            }
            return m;
        }
    return nullptr;
}

void Audio::playBGMAsync(const std::string& name, bool loop) {
#if defined(__3DS__) || defined(__EMSCRIPTEN__)
    playBGM(name, loop);  // 3DS: no decode threads
    return;
#else
    if (name == bgmName_) return;
    const bool isPath = name.find_first_of("/\\") != std::string::npos;
    const std::string path = !open_ || name.empty() ? std::string() : (isPath ? name : lib_.findMusic(name, bgmDirs_));
    bool cached = false;
    for (const auto& [n, m] : musicCache_) cached = cached || n == name;
    bool prepared = false;
    for (const Task& t : tasks_) prepared = prepared || (t.path == path && t.done->load());
    if (!open_ || path.empty() || cached || prepared || midiName(path)) {  // nothing slow to wait for
        if (open_ && !path.empty() && !cached && !prepared) {  // a MIDI: its SoundFont loads here, on the main thread, so say so
            LoadingScope wait("Loading music", true);
            restartBGM(name, loop);
            return;
        }
        restartBGM(name, loop);
        return;
    }
    stopBGM();  // silence until the decode is ready
    bgmName_ = name;
    pendingName_ = name;
    pendingPath_ = path;
    pendingLoop_ = loop;
    prepareFile(path);
#endif
}

// The "Loading music" spinner follows pendingName_: open while a song waits for its decode (the screen keeps running).
void Audio::syncLoading() {
    if (!pendingName_.empty() && !loadingId_) loadingId_ = LoadingIndicator::get().begin("Loading music");
    else if (pendingName_.empty() && loadingId_) { LoadingIndicator::get().end(loadingId_); loadingId_ = 0; }
}

void Audio::pump() {
    syncLoading();
    if (!open_ || pendingName_.empty()) return;
    if (pendingName_ != bgmName_) { pendingName_.clear(); syncLoading(); return; }  // something else was asked for meanwhile
    bool queued = false;
    for (const Task& t : tasks_)
        if (t.path == pendingPath_) {
            queued = true;
            if (!t.done->load()) return;  // still decoding: try next frame
        }
    const std::string name = pendingName_;
    pendingName_.clear();
    restartBGM(name, pendingLoop_);  // the finished decode is taken from tasks_ (or, if it was dropped, loaded here)
    syncLoading();
    (void)queued;
}

// A MIDI: rendered through the style's (or the song's) SoundFont by a worker thread while it plays.
std::shared_ptr<Audio::Music> Audio::loadMidi(const std::string& path, const std::vector<uint8_t>& bytes) {
    const SongMeta meta = musiclib::readMeta(path);
    auto sf = musiclib::loadSoundFont(soundFontFor(meta.soundFont));
    if (!sf) { SDL_Log("Audio: no SoundFont for %s", path.c_str()); return nullptr; }
    auto r = std::make_unique<MidiRenderer>();
    if (!r->open(bytes, sf, freq_)) { SDL_Log("Audio: %s is not a playable MIDI", path.c_str()); return nullptr; }
    auto m = std::make_shared<Music>();
    m->path = path;
    m->channels = std::max(1, channels_);
    m->frames = r->totalFrames();
    m->buf.assign(size_t(m->frames) * m->channels, 0);
    m->data = m->buf.data();
    m->loopBegin = r->loopBegin();
    m->loopEnd = r->loopEnd() < m->frames ? r->loopEnd() : 0;
    m->seamFrames = r->seamFrames();
    if (meta.loop && meta.loop->valid()) {  // a loop set by hand wins (the seam then does not apply)
        m->loopBegin = std::min<int64_t>(m->frames, int64_t(meta.loop->beginMs) * freq_ / 1000);
        m->loopEnd = std::min<int64_t>(m->frames, int64_t(meta.loop->endMs) * freq_ / 1000);
        if (m->loopEnd <= m->loopBegin) m->loopBegin = m->loopEnd = 0;
        m->seamFrames = 0;
    }
    m->seam.assign(size_t(r->seamFrames()) * m->channels, 0);
    m->ready = 0;
    m->renderer = std::move(r);
    m->worker = SDL_CreateThread(&Audio::renderThread, "midi", m.get());
    if (!m->worker) renderThread(m.get());  // no threads: render it all now
    return m;
}

int Audio::renderThread(void* p) {
    auto* m = static_cast<Music*>(p);
    const int ch = m->channels;
    std::vector<int16_t> st(4096 * 2);
    auto put = [&](int16_t* dst, int k) {
        for (int i = 0; i < k; ++i)
            for (int c = 0; c < ch; ++c)
                dst[size_t(i) * ch + c] = ch == 1 ? static_cast<int16_t>((st[size_t(i) * 2] + st[size_t(i) * 2 + 1]) / 2)
                                                  : st[size_t(i) * 2 + (c & 1)];
    };
    int64_t done = 0;
    while (!m->cancel && done < m->frames) {
        const int k = m->renderer->renderMain(st.data(), 4096);
        if (k <= 0) break;
        put(m->buf.data() + done * ch, k);
        done += k;
        m->ready = done;
    }
    m->ready = m->frames;  // (cancelled or short: the rest stays silent)
    int64_t sdone = 0;
    const int64_t sTotal = static_cast<int64_t>(m->seam.size()) / ch;
    while (!m->cancel && sdone < sTotal) {
        const int k = m->renderer->renderSeam(st.data(), 4096);
        if (k <= 0) break;
        put(m->seam.data() + sdone * ch, k);
        sdone += k;
        m->seamReady = sdone;
    }
    return 0;
}

void Audio::setMusicStyle(const std::string& style, const std::vector<std::string>& dataRoots) {
    if (style == musicStyle_ && dataRoots == dataRoots_) return;
    musicStyle_ = style;
    dataRoots_ = dataRoots;
    if (!open_) return;
    // MIDIs were rendered with the old style's SoundFont
    musicCache_.erase(std::remove_if(musicCache_.begin(), musicCache_.end(),
                                     [this](const auto& m) { return !m.second->buf.empty() && m.second != music_; }),
                      musicCache_.end());
}

std::string Audio::soundFontFor(const std::string& songOverride) const {
    return musiclib::soundFontFor(musicStyle_, songOverride, dataRoots_);
}

int Audio::bgmLengthMs() const {
    if (!open_) return -1;
    SDL_LockMutex(g_lock);
    const int ms = music_ ? static_cast<int>(music_->frames * 1000 / freq_) : -1;
    SDL_UnlockMutex(g_lock);
    return ms;
}

bool Audio::bgmRendering() const {
    if (!open_) return false;
    SDL_LockMutex(g_lock);
    const bool r = music_ && music_->ready < music_->frames;
    SDL_UnlockMutex(g_lock);
    return r;
}

void Audio::setBgmLoop(LoopPoints p) {
    if (!open_) return;
    SDL_LockMutex(g_lock);
    if (music_) {
        music_->loopBegin = std::clamp<int64_t>(int64_t(p.beginMs) * freq_ / 1000, 0, music_->frames);
        music_->loopEnd = std::clamp<int64_t>(int64_t(p.endMs) * freq_ / 1000, 0, music_->frames);
        if (music_->loopEnd <= music_->loopBegin) music_->loopBegin = music_->loopEnd = 0;
        music_->seamFrames = 0;
        music_->inSeam = false;
    }
    SDL_UnlockMutex(g_lock);
}

void Audio::forget(const std::string& path) {
    for (auto it = tasks_.begin(); it != tasks_.end();)  // a decode of the old file must not come back
        if (it->path == path) {
            if (it->thread.joinable()) it->thread.join();
            if (pendingPath_ == path) { pendingName_.clear(); bgmName_.clear(); }  // playBGM(sameName) plays again
            it = tasks_.erase(it);
        } else {
            ++it;
        }
    musicCache_.erase(std::remove_if(musicCache_.begin(), musicCache_.end(),
                                     [&](const auto& m) { return m.second->path == path && m.second != music_; }),
                      musicCache_.end());
    if (music_ && music_->path == path) {  // the next playBGM loads it again
        musicCache_.erase(std::remove_if(musicCache_.begin(), musicCache_.end(), [&](const auto& m) { return m.second == music_; }),
                          musicCache_.end());
        bgmName_.clear();
    }
}

void Audio::playBGM(const std::string& name, bool loop) {
    if (name == bgmName_) return;  // also when it was not found: don't look again every frame
    restartBGM(name, loop);
}

void Audio::restartBGM(const std::string& name, bool loop) {
    pendingName_.clear();
    bgmName_ = name;
    if (!open_) return;
    std::shared_ptr<Music> m = name.empty() ? nullptr : loadMusic(name);
    SDL_LockMutex(g_lock);
    if (m) { m->pos = 0; m->loop = loop; m->finished = false; m->paused = false; }
    music_ = m;
    SDL_UnlockMutex(g_lock);
}

void Audio::stopBGM() {
    pendingName_.clear();
    bgmName_.clear();
    if (!open_) return;
    SDL_LockMutex(g_lock);
    music_.reset();
    SDL_UnlockMutex(g_lock);
}

void Audio::pauseBGM(bool paused) {
    if (!open_) return;
    SDL_LockMutex(g_lock);
    if (music_) music_->paused = paused;
    SDL_UnlockMutex(g_lock);
}

void Audio::setBgmGain(float gain) {
    gain = std::clamp(gain, 0.0f, 1.0f);
    if (gain == bgmGain_) return;
    if (!open_) { bgmGain_ = gain; return; }
    SDL_LockMutex(g_lock);
    bgmGain_ = gain;
    SDL_UnlockMutex(g_lock);
}

bool Audio::bgmFinished() const {
    if (!pendingName_.empty()) return false;  // a song still decoding is not "finished" (callers would restart it)
    if (!open_) return !bgmName_.empty();  // no device: jingles "end" at once so the game moves on
    SDL_LockMutex(g_lock);
    const bool done = !music_ || music_->finished;
    SDL_UnlockMutex(g_lock);
    return done;
}

int Audio::bgmPositionMs() const {
    if (!open_) return -1;
    SDL_LockMutex(g_lock);
    const int ms = music_ ? static_cast<int>(music_->pos * 1000 / freq_) : -1;
    SDL_UnlockMutex(g_lock);
    return ms;
}

LoopPoints Audio::bgmLoop() const {
    LoopPoints p;
    if (!open_) return p;
    SDL_LockMutex(g_lock);
    if (music_) p = {static_cast<int>(music_->loopBegin * 1000 / freq_), static_cast<int>(music_->loopEnd * 1000 / freq_)};
    SDL_UnlockMutex(g_lock);
    return p;
}

void Audio::seekBGM(int ms) {
    if (!open_) return;
    SDL_LockMutex(g_lock);
    if (music_) music_->pos = std::clamp<int64_t>(int64_t(ms) * freq_ / 1000, 0, music_->frames);
    SDL_UnlockMutex(g_lock);
}

// Audio thread. The stream is already silence; write the music into it at the BGM volume.
void Audio::hook(void* self, uint8_t* stream, int len) {
    auto* a = static_cast<Audio*>(self);
    SDL_LockMutex(g_lock);
    Music* m = a->music_.get();
    if (m && !m->paused && !m->finished && m->frames > 0) {
        const int ch = std::max(1, a->channels_);
        const int vol = static_cast<int>(a->volumeBGM_ * 256 / 100 * a->bgmGain_);  // bgmGain_: the pause menu's Lower
        auto* out = reinterpret_cast<int16_t*>(stream);
        const int16_t* src = m->data;
        const int64_t outFrames = len / (2 * ch);
        const int64_t end = m->loop && m->loopEnd > 0 ? m->loopEnd : m->frames;
        const int64_t ready = m->ready.load();
        const int64_t seamReady = m->seamReady.load();
        for (int64_t f = 0; f < outFrames; ++f) {
            if (m->pos >= end) {
                if (!m->loop) { m->finished = true; break; }
                m->pos = m->loopEnd > 0 ? m->loopBegin : 0;
                m->inSeam = m->seamFrames > 0;
            }
            if (m->pos >= ready) break;  // a MIDI still rendering: wait for it
            const int16_t* s = src + m->pos * ch;
            if (m->inSeam) {  // after a loop jump: the seam render (notes ringing over the jump)
                const int64_t off = m->pos - m->loopBegin;
                if (off < 0 || off >= m->seamFrames) m->inSeam = false;
                else if (off < seamReady) s = m->seam.data() + off * ch;
            }
            for (int c = 0; c < ch; ++c) out[f * ch + c] = static_cast<int16_t>(s[c] * vol / 256);
            ++m->pos;
        }
    }
    SDL_UnlockMutex(g_lock);
}

}  // namespace mvr
