#include "engine/audio/MidiSynth.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstring>

namespace mvr {

namespace {

constexpr double kPi = 3.14159265358979323846;

uint32_t rd32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | (uint32_t(p[3]) << 24); }
uint16_t rd16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }
uint32_t be32(const uint8_t* p) { return (uint32_t(p[0]) << 24) | (p[1] << 16) | (p[2] << 8) | p[3]; }
uint16_t be16(const uint8_t* p) { return static_cast<uint16_t>((p[0] << 8) | p[1]); }
double tc2sec(int tc) { return tc <= -12000 ? 0.0 : std::pow(2.0, tc / 1200.0); }

// SF2 generator numbers (spec 2.04 §8.1.2).
enum Gen {
    StartOfs = 0, EndOfs = 1, LoopStartOfs = 2, LoopEndOfs = 3, StartCoarse = 4, FilterFc = 8, FilterQ = 9,
    EndCoarse = 12, Pan = 17, DelayVol = 33, AttackVol = 34, HoldVol = 35, DecayVol = 36, SustainVol = 37,
    ReleaseVol = 38, KeyToHold = 39, KeyToDecay = 40, Instrument = 41, KeyRange = 43, VelRange = 44,
    LoopStartCoarse = 45, Keynum = 46, Velocity = 47, Attenuation = 48, LoopEndCoarse = 50, Coarse = 51, Fine = 52,
    SampleId = 53, SampleModes = 54, ScaleTuning = 56, ExclusiveClass = 57, RootKey = 58, GenCount = 61
};

struct Zone {
    std::array<int16_t, GenCount> gen{};
    int keyLo = 0, keyHi = 127, velLo = 0, velHi = 127;
    int ref = -1;  // instrument (preset zone) or sample (instrument zone)
};

struct Sample {
    uint32_t start = 0, end = 0, loopStart = 0, loopEnd = 0, rate = 44100;
    int root = 60, corr = 0;
};

struct Preset {
    int bank = 0, program = 0;
    std::string name;
    std::vector<Zone> zones;
};

void instrumentDefaults(Zone& z) {
    z.gen.fill(0);
    z.gen[FilterFc] = 13500;
    for (int g : {21, 23, 25, 26, 27, 28, 30, 33, 34, 35, 36, 38}) z.gen[g] = -12000;
    z.gen[ScaleTuning] = 100;
    z.gen[RootKey] = -1;
    z.gen[Keynum] = -1;
    z.gen[Velocity] = -1;
}

// Generators a preset zone may not add to (spec 8.1.3: address offsets, ranges, sample modes, ...).
bool presetAdditive(int g) {
    switch (g) {
        case StartOfs: case EndOfs: case LoopStartOfs: case LoopEndOfs: case StartCoarse: case EndCoarse:
        case LoopStartCoarse: case LoopEndCoarse: case Instrument: case KeyRange: case VelRange: case Keynum:
        case Velocity: case SampleId: case SampleModes: case ExclusiveClass: case RootKey: return false;
        default: return true;
    }
}

}  // namespace

struct SoundFont::Data {
    std::vector<int16_t> smpl;
    std::vector<Sample> samples;
    std::vector<std::vector<Zone>> instruments;
    std::vector<Preset> presets;
    std::string name;

    const Preset* find(int bank, int program) const {
        for (const Preset& p : presets) if (p.bank == bank && p.program == program) return &p;
        if (bank == 128) {  // drums: the standard kit
            for (const Preset& p : presets) if (p.bank == 128 && p.program == 0) return &p;
            for (const Preset& p : presets) if (p.bank == 128) return &p;
            return nullptr;
        }
        for (const Preset& p : presets) if (p.bank == 0 && p.program == program) return &p;
        for (const Preset& p : presets) if (p.bank != 128 && p.program == program) return &p;
        for (const Preset& p : presets) if (p.bank == 0 && p.program == 0) return &p;
        return presets.empty() ? nullptr : &presets.front();
    }
};

int SoundFont::presetCount() const { return d ? static_cast<int>(d->presets.size()) : 0; }
std::string SoundFont::name() const { return d ? d->name : std::string(); }

std::shared_ptr<SoundFont> SoundFont::load(const std::vector<uint8_t>& b) {
    if (b.size() < 12 || std::memcmp(b.data(), "RIFF", 4) != 0 || std::memcmp(b.data() + 8, "sfbk", 4) != 0) return nullptr;
    auto data = std::make_shared<Data>();
    const uint8_t *phdr = nullptr, *pbag = nullptr, *pgen = nullptr, *inst = nullptr, *ibag = nullptr, *igen = nullptr,
                  *shdr = nullptr;
    size_t nPhdr = 0, nPbag = 0, nPgen = 0, nInst = 0, nIbag = 0, nIgen = 0, nShdr = 0;
    const size_t total = std::min<size_t>(b.size(), 8 + size_t(rd32(b.data() + 4)));
    size_t p = 12;
    while (p + 8 <= total) {
        const uint32_t sz = rd32(b.data() + p + 4);
        if (p + 8 + sz > total) break;
        if (std::memcmp(b.data() + p, "LIST", 4) == 0 && sz >= 4) {
            const char* kind = reinterpret_cast<const char*>(b.data() + p + 8);
            size_t q = p + 12;
            const size_t qend = p + 8 + sz;
            while (q + 8 <= qend) {
                const uint32_t s2 = rd32(b.data() + q + 4);
                if (q + 8 + s2 > qend) break;
                const uint8_t* c = b.data() + q + 8;
                auto id = [&](const char* t) { return std::memcmp(b.data() + q, t, 4) == 0; };
                if (std::memcmp(kind, "INFO", 4) == 0 && id("INAM")) data->name.assign(reinterpret_cast<const char*>(c), strnlen(reinterpret_cast<const char*>(c), s2));
                else if (std::memcmp(kind, "sdta", 4) == 0 && id("smpl")) {
                    data->smpl.resize(s2 / 2);
                    std::memcpy(data->smpl.data(), c, data->smpl.size() * 2);  // little-endian hosts (Windows, Android, 3DS)
                } else if (id("phdr")) { phdr = c; nPhdr = s2 / 38; }
                else if (id("pbag")) { pbag = c; nPbag = s2 / 4; }
                else if (id("pgen")) { pgen = c; nPgen = s2 / 4; }
                else if (id("inst")) { inst = c; nInst = s2 / 22; }
                else if (id("ibag")) { ibag = c; nIbag = s2 / 4; }
                else if (id("igen")) { igen = c; nIgen = s2 / 4; }
                else if (id("shdr")) { shdr = c; nShdr = s2 / 46; }
                q += 8 + s2 + (s2 & 1);
            }
        }
        p += 8 + sz + (sz & 1);
    }
    if (!phdr || !pbag || !pgen || !inst || !ibag || !igen || !shdr || data->smpl.empty() || nPhdr < 2 || nInst < 2) return nullptr;

    for (size_t i = 0; i + 1 < nShdr; ++i) {  // the last record is the terminal "EOS"
        const uint8_t* s = shdr + i * 46;
        Sample sm;
        sm.start = rd32(s + 20); sm.end = rd32(s + 24); sm.loopStart = rd32(s + 28); sm.loopEnd = rd32(s + 32);
        sm.rate = std::max<uint32_t>(1, rd32(s + 36));
        sm.root = s[40] > 127 ? 60 : s[40];
        sm.corr = static_cast<int8_t>(s[41]);
        data->samples.push_back(sm);
    }

    // Reads the generators of bag `bag` into z (ranges and the reference go to their own fields).
    auto readBag = [](const uint8_t* bags, size_t nBags, const uint8_t* gens, size_t nGens, size_t bag, Zone& z, int refGen) {
        if (bag + 1 >= nBags) return false;
        const size_t g0 = rd16(bags + bag * 4), g1 = std::min<size_t>(rd16(bags + (bag + 1) * 4), nGens);
        bool hasRef = false;
        for (size_t g = g0; g < g1; ++g) {
            const uint16_t op = rd16(gens + g * 4);
            const uint8_t* amt = gens + g * 4 + 2;
            if (op == KeyRange) { z.keyLo = amt[0]; z.keyHi = amt[1]; }
            else if (op == VelRange) { z.velLo = amt[0]; z.velHi = amt[1]; }
            else if (op == refGen) { z.ref = rd16(amt); hasRef = true; }
            else if (op < GenCount) z.gen[op] = static_cast<int16_t>(rd16(amt));
        }
        return hasRef;
    };

    data->instruments.resize(nInst - 1);
    for (size_t i = 0; i + 1 < nInst; ++i) {
        const size_t b0 = rd16(inst + i * 22 + 20), b1 = rd16(inst + (i + 1) * 22 + 20);
        Zone global;
        instrumentDefaults(global);
        for (size_t bag = b0; bag < b1; ++bag) {
            Zone z = global;
            z.ref = -1;
            const bool ref = readBag(ibag, nIbag, igen, nIgen, bag, z, SampleId);
            if (!ref) { if (bag == b0) global = z; continue; }  // first zone without a sample = global zone
            if (z.ref >= 0 && z.ref < static_cast<int>(data->samples.size())) data->instruments[i].push_back(z);
        }
    }
    for (size_t i = 0; i + 1 < nPhdr; ++i) {
        const uint8_t* h = phdr + i * 38;
        Preset pr;
        pr.name.assign(reinterpret_cast<const char*>(h), strnlen(reinterpret_cast<const char*>(h), 20));
        pr.program = rd16(h + 20);
        pr.bank = rd16(h + 22);
        const size_t b0 = rd16(h + 24), b1 = rd16(phdr + (i + 1) * 38 + 24);
        Zone global;  // preset generators are offsets: default 0
        for (size_t bag = b0; bag < b1; ++bag) {
            Zone z = global;
            z.ref = -1;
            const bool ref = readBag(pbag, nPbag, pgen, nPgen, bag, z, Instrument);
            if (!ref) { if (bag == b0) global = z; continue; }
            if (z.ref >= 0 && z.ref < static_cast<int>(data->instruments.size())) pr.zones.push_back(z);
        }
        data->presets.push_back(std::move(pr));
    }
    auto sf = std::make_shared<SoundFont>();
    sf->d = std::move(data);
    return sf;
}

bool isMidi(const std::vector<uint8_t>& b) {
    return b.size() >= 14 && (std::memcmp(b.data(), "MThd", 4) == 0 ||
                              (std::memcmp(b.data(), "RIFF", 4) == 0 && std::memcmp(b.data() + 8, "RMID", 4) == 0));
}

namespace {

struct Ev {
    uint32_t tick = 0;
    uint32_t order = 0;
    uint8_t status = 0, a = 0, b = 0;  // status 0xFF = meta: a = meta type
    std::string text;                  // meta text / tempo bytes
};

struct Song {
    std::vector<Ev> events;
    int division = 480;
    uint32_t lastTick = 0;
    uint32_t lastNoteTick = 0;  // the last note off (or on)
    int barTicks = 0;           // from the first time signature (0 = none)
};

bool parseSmf(const std::vector<uint8_t>& in, Song& song) {
    size_t off = 0;
    if (std::memcmp(in.data(), "RIFF", 4) == 0) {  // RMID: find the "data" chunk
        size_t p = 12;
        off = SIZE_MAX;
        while (p + 8 <= in.size()) {
            const uint32_t sz = rd32(in.data() + p + 4);
            if (std::memcmp(in.data() + p, "data", 4) == 0) { off = p + 8; break; }
            p += 8 + sz + (sz & 1);
        }
        if (off == SIZE_MAX) return false;
    }
    if (off + 14 > in.size() || std::memcmp(in.data() + off, "MThd", 4) != 0) return false;
    const uint32_t hl = be32(in.data() + off + 4);
    const int ntracks = be16(in.data() + off + 10);
    const int16_t div = static_cast<int16_t>(be16(in.data() + off + 12));
    if (div > 0) song.division = div;
    else {  // SMPTE: ticks per second = fps * ticks per frame; expressed as division at 120 bpm-free tempo (handled below)
        const int fps = -(div >> 8), tpf = div & 0xFF;
        song.division = std::max(1, fps * tpf) / 2;  // with the default 500000 us tempo this is ticks per second
    }
    size_t p = off + 8 + hl;
    uint32_t order = 0;
    for (int t = 0; t < ntracks && p + 8 <= in.size(); ++t) {
        if (std::memcmp(in.data() + p, "MTrk", 4) != 0) { p += 8 + be32(in.data() + p + 4); --t; continue; }
        const uint32_t len = be32(in.data() + p + 4);
        size_t q = p + 8;
        const size_t end = std::min(in.size(), q + static_cast<size_t>(len));
        uint32_t tick = 0;
        uint8_t running = 0;
        auto vlq = [&](uint32_t& v) {
            v = 0;
            for (int i = 0; i < 4 && q < end; ++i) {
                const uint8_t c = in[q++];
                v = (v << 7) | (c & 0x7F);
                if (!(c & 0x80)) return true;
            }
            return q < end;
        };
        while (q < end) {
            uint32_t dt;
            if (!vlq(dt)) break;
            tick += dt;
            uint8_t st = in[q];
            if (st & 0x80) ++q; else st = running;
            if (!(st & 0x80)) break;
            Ev e;
            e.tick = tick;
            e.order = order++;
            e.status = st;
            if (st == 0xFF) {
                if (q >= end) break;
                e.a = in[q++];
                uint32_t l;
                if (!vlq(l) || q + l > end) break;
                e.text.assign(reinterpret_cast<const char*>(in.data() + q), l);
                q += l;
                if (e.a == 0x2F) { song.lastTick = std::max(song.lastTick, tick); break; }
                if (e.a == 0x58 && e.text.size() >= 2 && song.barTicks == 0)
                    song.barTicks = song.division * 4 * uint8_t(e.text[0]) / (1 << std::min<int>(uint8_t(e.text[1]), 6));
                song.events.push_back(std::move(e));
            } else if (st == 0xF0 || st == 0xF7) {
                uint32_t l;
                if (!vlq(l)) break;
                q += l;
            } else {
                running = st;
                const int hi = st & 0xF0;
                e.a = q < end ? in[q++] & 0x7F : 0;
                if (hi != 0xC0 && hi != 0xD0) e.b = q < end ? in[q++] & 0x7F : 0;
                if (hi == 0x80 || hi == 0x90) song.lastNoteTick = std::max(song.lastNoteTick, tick);
                song.events.push_back(std::move(e));
            }
            song.lastTick = std::max(song.lastTick, tick);
        }
        p = end;
    }
    std::stable_sort(song.events.begin(), song.events.end(), [](const Ev& x, const Ev& y) {
        return x.tick != y.tick ? x.tick < y.tick : x.order < y.order;
    });
    return !song.events.empty();
}

struct Channel {
    int program = 0, bankMsb = 0, bankLsb = 0;
    int volume = 100, expression = 127, pan = 64;
    bool sustain = false;
    int bend = 8192, bendRange = 2;  // semitones
    int rpnMsb = 127, rpnLsb = 127;
};

struct Voice {
    bool active = false;
    int ch = 0, key = 0, exclusive = 0;
    bool released = false, sustained = false;
    uint64_t age = 0;
    const int16_t* data = nullptr;
    double pos = 0, step = 0;
    uint32_t end = 0, loopStart = 0, loopEnd = 0;
    int loopMode = 0;
    float baseGain = 1, panL = 0.7f, panR = 0.7f;
    // envelope
    int stage = 0;  // 0 delay, 1 attack, 2 hold, 3 decay, 4 sustain, 5 release
    double stageLeft = 0;   // samples left in delay / attack / hold
    double attackLen = 1;
    double att = 0;         // cB below full, decay / sustain / release
    double sustainCb = 0, decayRate = 0, releaseRate = 0;
    double attackAmp = 0;
    double extraHold_ = 0;  // hold length (samples)
    double pos_bend_ = 1;   // pitch-bend factor already in step
    int chGain_ = 0;
    // filter
    bool filt = false;
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    double envAmp() const {
        switch (stage) {
            case 0: return 0;
            case 1: return attackAmp;
            case 2: return 1;
            default: return std::pow(10.0, -att / 200.0);
        }
    }
};

class Synth {
public:
    Synth(const SoundFont::Data& sf, int rate) : sf_(sf), rate_(rate) { voices_.resize(96); }

    void event(const Ev& e) {
        const int ch = e.status & 0x0F;
        Channel& c = ch_[ch];
        switch (e.status & 0xF0) {
            case 0x90: if (e.b > 0) { noteOn(ch, e.a, e.b); break; } [[fallthrough]];
            case 0x80: noteOff(ch, e.a); break;
            case 0xC0: c.program = e.a; break;
            case 0xE0: c.bend = e.a | (e.b << 7); updatePitch(ch); break;
            case 0xB0:
                switch (e.a) {
                    case 0: c.bankMsb = e.b; break;
                    case 32: c.bankLsb = e.b; break;
                    case 7: c.volume = e.b; break;
                    case 10: c.pan = e.b; break;
                    case 11: c.expression = e.b; break;
                    case 64:
                        c.sustain = e.b >= 64;
                        if (!c.sustain)
                            for (Voice& v : voices_) if (v.active && v.ch == ch && v.sustained) { v.sustained = false; release(v); }
                        break;
                    case 100: c.rpnLsb = e.b; break;
                    case 101: c.rpnMsb = e.b; break;
                    case 6: if (c.rpnMsb == 0 && c.rpnLsb == 0) c.bendRange = e.b; break;
                    case 120: case 123:
                        for (Voice& v : voices_) if (v.active && v.ch == ch) release(v);
                        break;
                    case 121: c.expression = 127; c.bend = 8192; c.sustain = false; updatePitch(ch); break;
                    default: break;
                }
                break;
            default: break;
        }
    }

    // Mixes `frames` stereo frames into out (float, interleaved), adding.
    void render(float* out, int frames) {
        constexpr int kBlock = 64;
        for (int f0 = 0; f0 < frames; f0 += kBlock) {
            const int n = std::min(kBlock, frames - f0);
            for (Voice& v : voices_) if (v.active) mixVoice(v, out + f0 * 2, n);
        }
    }

    bool silent() const {
        for (const Voice& v : voices_) if (v.active) return false;
        return true;
    }

private:
    double chanGain(const Channel& c) const {
        const double vol = c.volume / 127.0, ex = c.expression / 127.0;
        return vol * vol * ex * ex;
    }

    void updatePitch(int ch) {
        const double f = bendFactor(ch_[ch]);
        for (Voice& v : voices_)
            if (v.active && v.ch == ch) { v.step = v.step / v.pos_bend_ * f; v.pos_bend_ = f; }
    }
    double bendFactor(const Channel& c) const { return std::pow(2.0, (c.bend - 8192) / 8192.0 * c.bendRange / 12.0); }

    void release(Voice& v) {
        if (v.released) return;
        v.released = true;
        if (v.stage == 1) v.att = v.attackAmp > 1e-5 ? -200.0 * std::log10(v.attackAmp) : 960;
        else if (v.stage == 0) v.att = 960;
        else if (v.stage == 2) v.att = 0;
        v.stage = 5;
    }

    void noteOff(int ch, int key) {
        for (Voice& v : voices_)
            if (v.active && v.ch == ch && v.key == key && !v.released) {
                if (ch_[ch].sustain) v.sustained = true;
                else release(v);
            }
    }

    Voice& freeVoice() {
        for (Voice& v : voices_) if (!v.active) return v;
        Voice* best = nullptr;  // steal: the quietest released voice, else the oldest
        for (Voice& v : voices_) if (v.released && (!best || v.att > best->att)) best = &v;
        if (!best) for (Voice& v : voices_) if (!best || v.age < best->age) best = &v;
        return *best;
    }

    void noteOn(int ch, int key, int vel) {
        const Channel& c = ch_[ch];
        const int bank = ch == 9 ? 128 : (c.bankMsb == 120 || c.bankMsb == 127 ? 128 : c.bankMsb);
        const Preset* pr = sf_.find(bank, c.program);
        if (!pr) return;
        for (const Zone& pz : pr->zones) {
            if (key < pz.keyLo || key > pz.keyHi || vel < pz.velLo || vel > pz.velHi) continue;
            for (const Zone& iz : sf_.instruments[static_cast<size_t>(pz.ref)]) {
                if (key < iz.keyLo || key > iz.keyHi || vel < iz.velLo || vel > iz.velHi) continue;
                startVoice(ch, key, vel, pz, iz);
            }
        }
    }

    void startVoice(int ch, int key, int vel, const Zone& pz, const Zone& iz) {
        std::array<int, GenCount> g{};
        for (int i = 0; i < GenCount; ++i) g[i] = iz.gen[i] + (presetAdditive(i) ? pz.gen[i] : 0);
        const Sample& s = sf_.samples[static_cast<size_t>(iz.ref)];
        const int64_t n = static_cast<int64_t>(sf_.smpl.size());
        auto clampAddr = [n](int64_t a) { return static_cast<uint32_t>(std::clamp<int64_t>(a, 0, n)); };
        const uint32_t start = clampAddr(int64_t(s.start) + g[StartOfs] + int64_t(g[StartCoarse]) * 32768);
        const uint32_t end = clampAddr(int64_t(s.end) + g[EndOfs] + int64_t(g[EndCoarse]) * 32768);
        uint32_t ls = clampAddr(int64_t(s.loopStart) + g[LoopStartOfs] + int64_t(g[LoopStartCoarse]) * 32768);
        uint32_t le = clampAddr(int64_t(s.loopEnd) + g[LoopEndOfs] + int64_t(g[LoopEndCoarse]) * 32768);
        if (end <= start + 1) return;
        const int excl = g[ExclusiveClass];
        if (excl != 0)
            for (Voice& o : voices_)
                if (o.active && o.ch == ch && o.exclusive == excl) { release(o); o.releaseRate = 1440.0 / (0.005 * rate_); }

        Voice& v = freeVoice();
        v = Voice{};
        v.active = true;
        v.ch = ch;
        v.key = key;
        v.exclusive = excl;
        v.age = ++age_;
        v.data = sf_.smpl.data() + start;
        v.end = end - start;
        v.loopMode = g[SampleModes] & 3;
        if (v.loopMode == 1 || v.loopMode == 3) {
            if (le > ls + 1 && ls >= start && le <= end) { v.loopStart = ls - start; v.loopEnd = le - start; }
            else v.loopMode = 0;
        }
        const int k = g[Keynum] >= 0 ? g[Keynum] : key;
        const int ve = g[Velocity] >= 0 ? g[Velocity] : vel;
        const int root = g[RootKey] >= 0 ? g[RootKey] : s.root;
        const double cents = (k - root) * g[ScaleTuning] + g[Coarse] * 100.0 + g[Fine] + s.corr;
        v.pos_bend_ = bendFactor(ch_[ch]);
        v.step = double(s.rate) / rate_ * std::pow(2.0, cents / 1200.0) * v.pos_bend_;

        const double attCb = std::clamp(g[Attenuation], 0, 1440) * 0.4;  // FluidSynth's EMU-compatible scale
        const double velAmp = (ve / 127.0) * (ve / 127.0);
        v.baseGain = static_cast<float>(std::pow(10.0, -attCb / 200.0) * velAmp);
        v.chGain_ = ch_[ch].volume;  // marker only
        const double chPan = (ch_[ch].pan - 64) / 64.0 * 500.0;
        const double pan = std::clamp(g[Pan] + chPan, -500.0, 500.0);
        const double ang = (pan + 500.0) / 1000.0 * kPi / 2;
        v.panL = static_cast<float>(std::cos(ang));
        v.panR = static_cast<float>(std::sin(ang));

        // envelope
        const double delay = tc2sec(g[DelayVol]) * rate_;
        const double attack = tc2sec(g[AttackVol]) * rate_;
        const double hold = tc2sec(g[HoldVol] + g[KeyToHold] * (60 - k)) * rate_;
        const double decay = std::max(1.0, tc2sec(g[DecayVol] + g[KeyToDecay] * (60 - k)) * rate_);
        const double rel = std::max(0.002 * rate_, tc2sec(g[ReleaseVol]) * rate_);
        v.sustainCb = std::clamp(g[SustainVol], 0, 1440);
        v.decayRate = 1440.0 / decay;
        v.releaseRate = 1440.0 / rel;
        v.attackLen = std::max(1.0, attack);
        v.extraHold_ = hold;
        if (delay >= 1) { v.stage = 0; v.stageLeft = delay; }
        else { v.stage = 1; v.stageLeft = v.attackLen; }

        // static low-pass (initialFilterFc absolute cents, Q in cB)
        const int fc = g[FilterFc];
        if (fc < 13500) {
            const double hz = std::min(8.176 * std::pow(2.0, fc / 1200.0), rate_ * 0.45);
            const double qdb = std::max(0.0, g[FilterQ] / 10.0 - 3.01);
            const double q = std::pow(10.0, qdb / 20.0) * 0.7071;
            const double w = 2 * kPi * hz / rate_, alpha = std::sin(w) / (2 * q), cw = std::cos(w);
            const double a0 = 1 + alpha;
            v.b0 = static_cast<float>((1 - cw) / 2 / a0);
            v.b1 = static_cast<float>((1 - cw) / a0);
            v.b2 = v.b0;
            v.a1 = static_cast<float>(-2 * cw / a0);
            v.a2 = static_cast<float>((1 - alpha) / a0);
            v.filt = true;
        }
    }

    // Advances the envelope by n samples; returns the amplitude at the end.
    double stepEnvelope(Voice& v, int n) {
        double left = n;
        while (left > 0) {
            switch (v.stage) {
                case 0: {
                    const double d = std::min(left, v.stageLeft);
                    v.stageLeft -= d; left -= d;
                    if (v.stageLeft <= 0) { v.stage = 1; v.stageLeft = v.attackLen; }
                    break;
                }
                case 1: {
                    const double d = std::min(left, v.stageLeft);
                    v.stageLeft -= d; left -= d;
                    v.attackAmp = 1.0 - v.stageLeft / v.attackLen;
                    if (v.stageLeft <= 0) { v.stage = 2; v.stageLeft = v.extraHold_; v.attackAmp = 1; }
                    break;
                }
                case 2: {
                    const double d = std::min(left, v.stageLeft);
                    v.stageLeft -= d; left -= d;
                    if (v.stageLeft <= 0) { v.stage = 3; v.att = 0; }
                    break;
                }
                case 3:
                    v.att += v.decayRate * left;
                    left = 0;
                    if (v.att >= v.sustainCb) { v.att = v.sustainCb; v.stage = 4; }
                    if (v.att >= 960) v.active = false;
                    break;
                case 4: left = 0; break;
                default:
                    v.att += v.releaseRate * left;
                    left = 0;
                    if (v.att >= 960) v.active = false;
                    break;
            }
        }
        return v.active ? v.envAmp() : 0.0;
    }

    void mixVoice(Voice& v, float* out, int n) {
        const double a0 = v.envAmp();
        const double a1 = stepEnvelope(v, n);
        const double g = v.baseGain * chanGain(ch_[v.ch]) * 0.9;  // master (the soft knee catches dense passages)
        const float gl = static_cast<float>(g * v.panL), gr = static_cast<float>(g * v.panR);
        const bool loop = v.loopMode == 1 || (v.loopMode == 3 && !v.released);
        for (int i = 0; i < n; ++i) {
            uint32_t ip = static_cast<uint32_t>(v.pos);
            if (loop) {
                while (ip >= v.loopEnd) { v.pos -= (v.loopEnd - v.loopStart); ip = static_cast<uint32_t>(v.pos); }
            } else if (ip + 1 >= v.end) { v.active = false; return; }
            const float fr = static_cast<float>(v.pos - ip);
            const uint32_t ip2 = (loop && ip + 1 >= v.loopEnd) ? v.loopStart : ip + 1;
            float s = (v.data[ip] + (v.data[ip2] - v.data[ip]) * fr) * (1.0f / 32768.0f);
            if (v.filt) {
                const float y = v.b0 * s + v.z1;
                v.z1 = v.b1 * s - v.a1 * y + v.z2;
                v.z2 = v.b2 * s - v.a2 * y;
                s = y;
            }
            const float amp = static_cast<float>(a0 + (a1 - a0) * (i + 1) / n);
            out[i * 2] += s * amp * gl;
            out[i * 2 + 1] += s * amp * gr;
            v.pos += v.step;
        }
    }

    const SoundFont::Data& sf_;
    int rate_;
    std::array<Channel, 16> ch_{};
    std::vector<Voice> voices_;
    uint64_t age_ = 0;
};

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

}  // namespace

struct MidiRenderer::Impl {
    Song song;
    std::vector<double> at;  // sample time of each event
    std::shared_ptr<SoundFont> sf;
    std::unique_ptr<Synth> syn;
    int rate = 44100;
    int64_t loopStartIdx = -1;
    int64_t loopA = 0, loopB = 0, total = 0, seamTotal = 0;
    bool looping = false;
    int phase = 0;      // 0 main, 1 seam, 2 done
    size_t next = 0;    // next event
    int64_t pos = 0;    // synth time (samples)
    int64_t outPos = 0; // frames written in the current phase
    int64_t shift = 0;  // seam phase: event time offset
    std::vector<float> buf;

    int run(int16_t* out, int n, int64_t limitFrames) {
        n = static_cast<int>(std::min<int64_t>(n, limitFrames - outPos));
        if (n <= 0) return 0;
        buf.assign(size_t(n) * 2, 0.0f);
        int done = 0;
        const int64_t end = pos + n;
        while (done < n) {
            int64_t until = end;
            while (next < song.events.size()) {
                const int64_t raw = static_cast<int64_t>(at[next]);
                if (looping && raw >= loopB) { next = song.events.size(); break; }  // the body ends at loopEnd
                const int64_t et = raw + shift;
                if (et > pos) { until = std::min(until, et); break; }
                syn->event(song.events[next++]);
            }
            const int k = static_cast<int>(until - pos);
            if (k > 0) { syn->render(buf.data() + done * 2, k); done += k; pos += k; }
        }
        for (int i = 0; i < n * 2; ++i) {  // master: a soft knee above 0.7 instead of clipping
            float x = buf[size_t(i)];
            const float a = std::fabs(x);
            if (a > 0.7f) x = std::copysign(0.7f + 0.3f * std::tanh((a - 0.7f) / 0.3f), x);
            out[i] = static_cast<int16_t>(std::lround(x * 32767.0f));
        }
        outPos += n;
        return n;
    }
};

MidiRenderer::MidiRenderer() : d_(std::make_unique<Impl>()) {}
MidiRenderer::~MidiRenderer() = default;

bool MidiRenderer::open(const std::vector<uint8_t>& midi, std::shared_ptr<SoundFont> sf, int rate, int maxSeconds) {
    Impl& d = *d_;
    if (!sf || !sf->d || !isMidi(midi) || !parseSmf(midi, d.song)) return false;
    d.sf = std::move(sf);
    d.rate = rate;
    d.at.resize(d.song.events.size());
    double t = 0, usPerQn = 500000;
    uint32_t lastTick = 0;
    int64_t loopEndIdx = -1;
    for (size_t i = 0; i < d.song.events.size(); ++i) {
        const Ev& e = d.song.events[i];
        t += double(e.tick - lastTick) * usPerQn / d.song.division / 1e6 * rate;
        lastTick = e.tick;
        d.at[i] = t;
        if (e.status == 0xFF && e.a == 0x51 && e.text.size() == 3)
            usPerQn = std::max(1.0, double((uint8_t(e.text[0]) << 16) | (uint8_t(e.text[1]) << 8) | uint8_t(e.text[2])));
        if (e.status == 0xFF && (e.a == 1 || e.a == 6 || e.a == 7)) {
            const std::string m = lower(e.text);
            if ((m == "loopstart" || m == "loop start" || m == "[") && d.loopStartIdx < 0) d.loopStartIdx = int64_t(i);
            if ((m == "loopend" || m == "loop end" || m == "]") && loopEndIdx < 0 && d.loopStartIdx >= 0) loopEndIdx = int64_t(i);
        }
        if ((e.status & 0xF0) == 0xB0 && e.a == 111 && d.loopStartIdx < 0) d.loopStartIdx = int64_t(i);
    }
    // A long silent stretch after the last note (exported MIDIs often have one) is cut at the end of the bar the last
    // note ends in, so the song loops in time.
    uint32_t endTick = d.song.lastTick;
    const int bar = d.song.barTicks > 0 ? d.song.barTicks : d.song.division * 4;
    if (d.song.lastNoteTick > 0 && endTick > d.song.lastNoteTick + uint32_t(bar)) {
        endTick = (d.song.lastNoteTick + uint32_t(bar) - 1) / uint32_t(bar) * uint32_t(bar);
        if (endTick < d.song.lastNoteTick) endTick = d.song.lastNoteTick;
    }
    double endTime = t;  // (tempo after the last event holds to the end)
    if (endTick >= lastTick) endTime += double(endTick - lastTick) * usPerQn / d.song.division / 1e6 * rate;
    else {  // endTick inside the event list: walk back to its time
        double tt = 0, us = 500000;
        uint32_t lt = 0;
        for (const Ev& e : d.song.events) {
            if (e.tick > endTick) break;
            tt += double(e.tick - lt) * us / d.song.division / 1e6 * rate;
            lt = e.tick;
            if (e.status == 0xFF && e.a == 0x51 && e.text.size() == 3)
                us = std::max(1.0, double((uint8_t(e.text[0]) << 16) | (uint8_t(e.text[1]) << 8) | uint8_t(e.text[2])));
        }
        endTime = tt + double(endTick - lt) * us / d.song.division / 1e6 * rate;
    }
    const int64_t songEnd = std::min<int64_t>(int64_t(maxSeconds) * rate, static_cast<int64_t>(endTime));
    if (d.loopStartIdx >= 0) {
        d.loopA = static_cast<int64_t>(d.at[size_t(d.loopStartIdx)]);
        d.loopB = loopEndIdx >= 0 ? static_cast<int64_t>(d.at[size_t(loopEndIdx)]) : songEnd;
        d.looping = d.loopB > d.loopA + rate / 10;
    }
    if (d.looping) {
        d.total = d.loopB;
        d.seamTotal = std::min<int64_t>(4LL * rate, d.loopB - d.loopA);
    } else {
        d.loopA = 0;
        d.loopB = songEnd;
        d.total = songEnd + 2LL * rate;  // release tail (plays when the track is not looped)
    }
    d.syn = std::make_unique<Synth>(*d.sf->d, rate);
    return d.total > 0;
}

int64_t MidiRenderer::totalFrames() const { return d_->total; }
int64_t MidiRenderer::loopBegin() const { return d_->loopA; }
int64_t MidiRenderer::loopEnd() const { return d_->loopB; }
bool MidiRenderer::hasLoopMarkers() const { return d_->looping; }
int64_t MidiRenderer::seamFrames() const { return d_->seamTotal; }

int MidiRenderer::renderMain(int16_t* out, int n) {
    Impl& d = *d_;
    if (d.phase != 0) return 0;
    const int k = d.run(out, n, d.total);
    if (d.outPos >= d.total) {
        d.phase = d.looping ? 1 : 2;
        d.outPos = 0;
        if (d.looping) {  // replay the loop body from its start, as the game will after the jump
            d.next = size_t(d.loopStartIdx);
            d.shift = d.loopB - d.loopA;
            d.pos = d.loopB;
        }
    }
    return k;
}

int MidiRenderer::renderSeam(int16_t* out, int n) {
    Impl& d = *d_;
    if (d.phase != 1) return 0;
    const int k = d.run(out, n, d.seamTotal);
    if (d.outPos >= d.seamTotal) d.phase = 2;
    return k;
}

MidiRender renderMidi(const std::vector<uint8_t>& midi, std::shared_ptr<SoundFont> sf, int rate, int maxSeconds) {
    MidiRender out;
    MidiRenderer r;
    if (!r.open(midi, std::move(sf), rate, maxSeconds)) return out;
    out.frames = r.totalFrames();
    out.pcm.resize(size_t(out.frames) * 2);
    for (int64_t p = 0; p < out.frames;) {
        const int k = r.renderMain(out.pcm.data() + p * 2, 4096);
        if (k <= 0) break;
        p += k;
    }
    out.hasLoopMarkers = r.hasLoopMarkers();
    out.loopBegin = r.hasLoopMarkers() ? r.loopBegin() : 0;
    out.loopEnd = r.loopEnd() < out.frames ? r.loopEnd() : 0;
    if (r.hasLoopMarkers()) {  // splice the seam over the body's start, so the file loops cleanly in any player
        std::vector<int16_t> seam(size_t(r.seamFrames()) * 2);
        for (int64_t p = 0; p < r.seamFrames();) {
            const int k = r.renderSeam(seam.data() + p * 2, 4096);
            if (k <= 0) break;
            p += k;
        }
        std::copy(seam.begin(), seam.end(), out.pcm.begin() + out.loopBegin * 2);
    }
    return out;
}

}  // namespace mvr
