#include "engine/audio/Audio.h"
#include "engine/platform/Vfs.h"

#include <SDL.h>
#include <SDL_mixer.h>
#include <algorithm>
#include <cstring>

#include "engine/audio/NoteSynth.h"

namespace mvr {

// One decoded track. pos/finished/paused belong to the audio thread while it is current.
struct Audio::Music {
    Mix_Chunk* pcm = nullptr;     // whole file, device format (16-bit)
    int64_t frames = 0;
    int64_t loopBegin = 0, loopEnd = 0;  // frames; loopEnd 0 = loop the whole file
    int64_t pos = 0;
    bool loop = true, finished = false, paused = false;
    ~Music() { if (pcm) Mix_FreeChunk(pcm); }
};

namespace {
SDL_mutex* g_lock = nullptr;
constexpr int kSeChannels = 16;    // inferred: the original's FMOD system is created for 32 channels in all
#ifdef __3DS__
constexpr size_t kMusicCache = 1;  // 3DS: a decoded track is ~10 MB even at 22 kHz; keep only the one playing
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
        // The current track keeps playing; only tracks looked up from now on change.
        musicCache_.erase(std::remove_if(musicCache_.begin(), musicCache_.end(),
                                         [this](const auto& m) { return m.second != music_; }),
                          musicCache_.end());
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
    if (!open_ || name.empty() || volumeSE_ == 0) return;
    Mix_Chunk* c = chunk(name);
    if (!c) return;
    // The same effect again cuts the previous one off instead of stacking (coins, stomps). Status: inferred.
    if (auto it = lastChannel_.find(name); it != lastChannel_.end() && Mix_Playing(it->second) && Mix_GetChunk(it->second) == c)
        Mix_HaltChannel(it->second);
    const int ch = Mix_PlayChannel(-1, c, 0);
    if (ch >= 0) lastChannel_[name] = ch;
}

// Music-block notes: rendered once (mono), then expanded to the device format. Not cut off by the same note again.
void Audio::playNote(int program, int note, int lengthMs, int velocity) {
    if (!open_ || volumeSE_ == 0) return;
    const uint64_t key = (static_cast<uint64_t>(program & 127) << 40) | (static_cast<uint64_t>(note & 127) << 32) |
                         (static_cast<uint64_t>(lengthMs & 0xFFFF) << 16) | static_cast<uint64_t>(velocity & 127);
    Mix_Chunk*& c = notes_[key];
    if (!c) {
        const std::vector<int16_t> mono = renderNote(program, note, lengthMs, velocity, freq_);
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
    Mix_PlayChannel(-1, c, 0);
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
    SDL_RWops* rw = vfs::openRW(path);
    Mix_Chunk* pcm = rw ? Mix_LoadWAV_RW(rw, 1) : nullptr;
    if (!pcm) { SDL_Log("Audio: %s: %s", path.c_str(), Mix_GetError()); return nullptr; }
    auto m = std::make_shared<Music>();
    m->pcm = pcm;
    const int frameBytes = 2 * std::max(1, channels_);
    m->frames = pcm->alen / frameBytes;
    if (const std::string loopFile = lib_.loopFileFor(path); !loopFile.empty())
        if (auto lp = loadLoopPoints(loopFile)) {
            m->loopBegin = std::min<int64_t>(m->frames, int64_t(lp->beginMs) * freq_ / 1000);
            m->loopEnd = std::min<int64_t>(m->frames, int64_t(lp->endMs) * freq_ / 1000);
            if (m->loopEnd <= m->loopBegin) m->loopBegin = m->loopEnd = 0;
        }
    musicCache_.insert(musicCache_.begin(), {name, m});
    while (musicCache_.size() > kMusicCache) musicCache_.pop_back();
    return m;
}

void Audio::playBGM(const std::string& name, bool loop) {
    if (name == bgmName_) return;  // also when it was not found: don't look again every frame
    restartBGM(name, loop);
}

void Audio::restartBGM(const std::string& name, bool loop) {
    bgmName_ = name;
    if (!open_) return;
    std::shared_ptr<Music> m = name.empty() ? nullptr : loadMusic(name);
    SDL_LockMutex(g_lock);
    if (m) { m->pos = 0; m->loop = loop; m->finished = false; m->paused = false; }
    music_ = m;
    SDL_UnlockMutex(g_lock);
}

void Audio::stopBGM() {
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

bool Audio::bgmFinished() const {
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
        const int vol = a->volumeBGM_ * 256 / 100;
        auto* out = reinterpret_cast<int16_t*>(stream);
        const auto* src = reinterpret_cast<const int16_t*>(m->pcm->abuf);
        const int64_t outFrames = len / (2 * ch);
        const int64_t end = m->loop && m->loopEnd > 0 ? m->loopEnd : m->frames;
        for (int64_t f = 0; f < outFrames; ++f) {
            if (m->pos >= end) {
                if (!m->loop) { m->finished = true; break; }
                m->pos = m->loopEnd > 0 ? m->loopBegin : 0;
            }
            const int16_t* s = src + m->pos * ch;
            for (int c = 0; c < ch; ++c) out[f * ch + c] = static_cast<int16_t>(s[c] * vol / 256);
            ++m->pos;
        }
    }
    SDL_UnlockMutex(g_lock);
}

}  // namespace mvr
