// Music library (engine/audio/MusicLibrary.h, MidiSynth.h): base64, Ogg loop tags, the loop finder, a MIDI rendered
// through a tiny SoundFont made here (one sine sample), MIDI loop markers and the seam render.
// build/mvr_music_tests
#include <SDL.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "engine/audio/MidiSynth.h"
#include "engine/audio/MusicLibrary.h"

using namespace mvr;

static int g_fail = 0;
#define CHECK(c)                                                       \
    do {                                                               \
        if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++g_fail; } \
    } while (0)

namespace {

void put32(std::vector<uint8_t>& b, uint32_t v) { for (int i = 0; i < 4; ++i) b.push_back(uint8_t(v >> (8 * i))); }
void put16(std::vector<uint8_t>& b, uint16_t v) { b.push_back(uint8_t(v)); b.push_back(uint8_t(v >> 8)); }
void putId(std::vector<uint8_t>& b, const char* id) { b.insert(b.end(), id, id + 4); }
void chunk(std::vector<uint8_t>& b, const char* id, const std::vector<uint8_t>& data) {
    putId(b, id);
    put32(b, uint32_t(data.size()));
    b.insert(b.end(), data.begin(), data.end());
    if (data.size() & 1) b.push_back(0);
}
std::vector<uint8_t> list(const char* kind, const std::vector<uint8_t>& body) {
    std::vector<uint8_t> d;
    putId(d, kind);
    d.insert(d.end(), body.begin(), body.end());
    std::vector<uint8_t> out;
    chunk(out, "LIST", d);
    return out;
}
void name20(std::vector<uint8_t>& b, const char* n) {
    char buf[20] = {};
    std::strncpy(buf, n, 19);
    b.insert(b.end(), buf, buf + 20);
}

// A SoundFont with one preset (bank 0 program 0, and bank 128 for drums) playing a looped 440 Hz sine (root key 69).
std::vector<uint8_t> tinySf2() {
    const int rate = 44100, len = 4410;  // 0.1 s = 44 whole cycles at 440 Hz -> a clean loop
    std::vector<uint8_t> smpl;
    for (int i = 0; i < len + 46; ++i) put16(smpl, uint16_t(int16_t(i < len ? 16000 * std::sin(2 * 3.14159265358979 * 440 * i / rate) : 0)));
    std::vector<uint8_t> pdta;
    std::vector<uint8_t> phdr;
    for (int p = 0; p < 3; ++p) {  // preset 0/0, drums 128/0, EOP
        name20(phdr, p == 2 ? "EOP" : "Sine");
        put16(phdr, 0);
        put16(phdr, p == 1 ? 128 : 0);
        put16(phdr, uint16_t(p < 2 ? p : 2));
        put32(phdr, 0); put32(phdr, 0); put32(phdr, 0);
    }
    std::vector<uint8_t> pbag;
    for (int i = 0; i < 3; ++i) { put16(pbag, uint16_t(i)); put16(pbag, 0); }  // bag i -> gen i
    std::vector<uint8_t> pmod(10, 0);
    std::vector<uint8_t> pgen;
    put16(pgen, 41); put16(pgen, 0);  // instrument 0
    put16(pgen, 41); put16(pgen, 0);
    put16(pgen, 0); put16(pgen, 0);   // terminal
    std::vector<uint8_t> inst;
    name20(inst, "Sine"); put16(inst, 0);
    name20(inst, "EOI"); put16(inst, 1);
    std::vector<uint8_t> ibag;
    put16(ibag, 0); put16(ibag, 0);
    put16(ibag, 2); put16(ibag, 0);
    std::vector<uint8_t> imod(10, 0);
    std::vector<uint8_t> igen;
    put16(igen, 54); put16(igen, 1);  // sampleModes: loop
    put16(igen, 53); put16(igen, 0);  // sampleID 0
    put16(igen, 0); put16(igen, 0);
    std::vector<uint8_t> shdr;
    name20(shdr, "sine"); put32(shdr, 0); put32(shdr, len); put32(shdr, 0); put32(shdr, len); put32(shdr, rate);
    shdr.push_back(69); shdr.push_back(0); put16(shdr, 0); put16(shdr, 1);
    name20(shdr, "EOS"); for (int i = 0; i < 5; ++i) put32(shdr, 0); shdr.push_back(0); shdr.push_back(0); put16(shdr, 0); put16(shdr, 0);
    chunk(pdta, "phdr", phdr); chunk(pdta, "pbag", pbag); chunk(pdta, "pmod", pmod); chunk(pdta, "pgen", pgen);
    chunk(pdta, "inst", inst); chunk(pdta, "ibag", ibag); chunk(pdta, "imod", imod); chunk(pdta, "igen", igen);
    chunk(pdta, "shdr", shdr);
    std::vector<uint8_t> sdta;
    chunk(sdta, "smpl", smpl);
    std::vector<uint8_t> info;
    chunk(info, "INAM", {'T', 'i', 'n', 'y', 0, 0});
    std::vector<uint8_t> body;
    putId(body, "sfbk");
    for (auto& l : {list("INFO", info), list("sdta", sdta), list("pdta", pdta)}) body.insert(body.end(), l.begin(), l.end());
    std::vector<uint8_t> out;
    putId(out, "RIFF");
    put32(out, uint32_t(body.size()));
    out.insert(out.end(), body.begin(), body.end());
    return out;
}

void vlq(std::vector<uint8_t>& b, uint32_t v) {
    uint8_t tmp[5];
    int n = 0;
    do { tmp[n++] = v & 0x7F; v >>= 7; } while (v);
    while (n--) b.push_back(uint8_t(tmp[n] | (n ? 0x80 : 0)));
}

// 120 bpm, 480 ppq: a note every beat for 8 beats; markers at beat 2 (loopStart) and beat 6 (loopEnd) when asked.
std::vector<uint8_t> tinyMidi(bool markers) {
    std::vector<uint8_t> trk;
    auto meta = [&](uint32_t dt, uint8_t type, const std::string& text) {
        vlq(trk, dt); trk.push_back(0xFF); trk.push_back(type); vlq(trk, uint32_t(text.size())); trk.insert(trk.end(), text.begin(), text.end());
    };
    meta(0, 0x51, std::string("\x07\xA1\x20", 3));  // 500000 us per beat
    uint32_t pending = 0;
    for (int beat = 0; beat < 8; ++beat) {
        if (markers && beat == 2) { meta(pending, 0x06, "loopStart"); pending = 0; }
        if (markers && beat == 6) { meta(pending, 0x06, "loopEnd"); pending = 0; }
        vlq(trk, pending); trk.push_back(0x90); trk.push_back(69); trk.push_back(100);
        vlq(trk, 240); trk.push_back(0x80); trk.push_back(69); trk.push_back(0);
        pending = 240;
    }
    meta(pending, 0x2F, "");
    std::vector<uint8_t> f;
    f.insert(f.end(), {'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0x01, 0xE0});
    f.insert(f.end(), {'M', 'T', 'r', 'k'});
    const uint32_t n = uint32_t(trk.size());
    f.push_back(uint8_t(n >> 24)); f.push_back(uint8_t(n >> 16)); f.push_back(uint8_t(n >> 8)); f.push_back(uint8_t(n));
    f.insert(f.end(), trk.begin(), trk.end());
    return f;
}

double rms(const std::vector<int16_t>& pcm, int64_t from, int64_t to) {
    double s = 0;
    for (int64_t i = from; i < to; ++i) s += double(pcm[size_t(i) * 2]) * pcm[size_t(i) * 2];
    return to > from ? std::sqrt(s / double(to - from)) : 0;
}

}  // namespace

int main(int, char**) {
    // BGM fallback names (SoundLibrary::bgmFallbacks): the release check's silent themes
    {
        auto f = [](const char* t) { return SoundLibrary::bgmFallbacks(t); };
        auto first = [&](const char* t) { auto v = f(t); return v.empty() ? std::string() : v.front(); };
        CHECK(first("IceLand2") == "IceLand");
        CHECK(first("ClassicSnow") == "Snow");
        CHECK(first("Sky") == "Sky" && f("Sky")[1] == "SkyLand");
        CHECK(first("Gray") == "Athletic");
        CHECK(first("Mushroom") == "Athletic");
        CHECK(first("3DWorld") == "Athletic");
        CHECK(first("SnowNight") == "Snow");
        // Airships are not the sky family (InsideAirship played Sky, WoodenAirShip... matched "air"): an airship track first
        CHECK(first("InsideAirship") == "InsideAirship" && f("InsideAirship")[1] == "AirShip");
        CHECK(first("WoodenAirShip") == "InsideAirship" && f("WoodenAirShip")[1] == "AirShip");
        for (const std::string& n : f("WoodenAirShip")) CHECK(n != "Sky");
        CHECK(first("BowserWorld") == "Castle");
        CHECK(first("InsidePyramid") == "Desert");
        for (const char* t : {"IceLand", "Sky", "Gray", "Whatever"}) CHECK(f(t).back() == "Overworld");
    }
    // base64
    {
        const std::vector<uint8_t> b{0, 1, 2, 250, 251, 252, 'M', 'T'};
        for (size_t n = 0; n <= b.size(); ++n) {
            std::vector<uint8_t> part(b.begin(), b.begin() + long(n));
            CHECK(musiclib::base64Decode(musiclib::base64Encode(part)) == part);
        }
        CHECK(musiclib::base64Encode({'M', 'a', 'n'}) == "TWFu");
    }
    // Ogg loop tags: a fake identification header (44100 Hz) and a comment header
    {
        std::vector<uint8_t> ogg{'O', 'g', 'g', 'S'};
        ogg.resize(28, 0);
        const uint8_t id[] = {1, 'v', 'o', 'r', 'b', 'i', 's', 0, 0, 0, 0, 2, 0x44, 0xAC, 0, 0};
        ogg.insert(ogg.end(), id, id + sizeof id);
        const std::string tags = "....LOOPSTART=44100....LOOPLENGTH=441000....";
        ogg.insert(ogg.end(), tags.begin(), tags.end());
        ogg.resize(200, 0);
        auto lp = musiclib::oggLoopTags(ogg);
        CHECK(lp.has_value());
        if (lp) { CHECK(lp->beginMs == 1000); CHECK(lp->endMs == 11000); }
        CHECK(!musiclib::oggLoopTags(std::vector<uint8_t>(100, 0)).has_value());
    }
    // findLoop: 5 s intro of noise, then a 12 s phrase played three times
    {
        const int rate = 8000;
        std::vector<int16_t> phrase;
        uint32_t seed = 1;
        auto rnd = [&] { seed = seed * 1664525u + 1013904223u; return int((seed >> 16) & 0x7FFF) - 16384; };
        for (int i = 0; i < rate * 12; ++i) {
            const double t = double(i) / rate;
            const int beat = int(t * 4);
            const double f = 220.0 * (1 + (beat * 7 % 12) / 12.0);
            phrase.push_back(int16_t(8000 * std::sin(2 * 3.14159 * f * t) * (0.5 + 0.5 * ((beat % 3) == 0)) + rnd() / 32));
        }
        std::vector<int16_t> mono;
        for (int i = 0; i < rate * 5; ++i) mono.push_back(int16_t(rnd() / 4));
        for (int k = 0; k < 3; ++k) mono.insert(mono.end(), phrase.begin(), phrase.end());
        const auto found = musiclib::findLoop(mono.data(), int64_t(mono.size()), 1, rate);
        std::printf("findLoop: %.3f .. %.3f s, quality %.2f\n", double(found.begin) / rate, double(found.end) / rate, found.quality);
        CHECK(found.end > found.begin);
        const double len = double(found.end - found.begin) / rate;
        CHECK(std::fabs(len - 12.0) < 0.01 || std::fabs(len - 24.0) < 0.01);
        CHECK(found.begin >= rate * 5 - rate / 10);
        CHECK(found.quality > 0.5);
    }
    // SoundFont + MIDI
    {
        auto sf = SoundFont::load(tinySf2());
        CHECK(sf != nullptr);
        if (sf) {
            CHECK(sf->presetCount() == 2);
            CHECK(sf->name() == "Tiny");
            const int rate = 22050;
            auto plain = renderMidi(tinyMidi(false), sf, rate);
            CHECK(!plain.hasLoopMarkers);
            // 8 beats at 120 bpm = 4 s, plus the 2 s release tail
            CHECK(std::llabs(plain.frames - 6LL * rate) < rate / 50);
            CHECK(rms(plain.pcm, 0, rate / 4) > 500);              // the first note sounds
            CHECK(rms(plain.pcm, rate / 4 + rate / 20, rate / 2) < 300);  // gap after its note off
            auto looped = renderMidi(tinyMidi(true), sf, rate);
            CHECK(looped.hasLoopMarkers);
            CHECK(std::llabs(looped.loopBegin - 1LL * rate) < rate / 100);  // beat 2 = 1 s
            CHECK(looped.loopEnd == 0 || std::llabs(looped.loopEnd - 3LL * rate) < rate / 100);
            CHECK(std::llabs(looped.frames - 3LL * rate) < rate / 100);  // ends at the loop end
            MidiRenderer r;
            CHECK(r.open(tinyMidi(true), sf, rate));
            CHECK(r.seamFrames() > 0);
            std::vector<int16_t> buf(4096 * 2);
            int64_t main = 0, seam = 0;
            for (int k; (k = r.renderMain(buf.data(), 4096)) > 0;) main += k;
            for (int k; (k = r.renderSeam(buf.data(), 4096)) > 0;) seam += k;
            CHECK(main == r.totalFrames());
            CHECK(seam == r.seamFrames());
        }
        CHECK(!isMidi({'R', 'I', 'F', 'F'}));
        CHECK(isMidi(tinyMidi(false)));
        CHECK(SoundFont::load({1, 2, 3}) == nullptr);
    }
    // Library scan: <exe dir>/Music/<Game>/..., ogg beats mid for the same name, credits, an embedded MIDI.
    {
        namespace fs = std::filesystem;
        const fs::path music = fs::path(musiclib::userRoot());
        const fs::path game = music / "ZzTestGame";
        std::error_code ec;
        fs::create_directories(game, ec);
        auto write = [](const fs::path& p, const std::vector<uint8_t>& b) {
            std::ofstream f(p, std::ios::binary);
            f.write(reinterpret_cast<const char*>(b.data()), std::streamsize(b.size()));
        };
        write(game / "Song A.ogg", {'O', 'g', 'g', 'S'});
        write(game / "Song A.mid", tinyMidi(false));
        write(game / "Song B.mid", tinyMidi(true));
        const std::string cj = R"({"game":"Test","hack_authors":["Alice","unknown"],"music_porters":["Bob"],
            "tracks":[{"file":"Song B.mid","title":"Real B","original_game":"Game X","composer":"Comp","porter":"unknown",
                       "confidence":"unconfirmed"}]})";
        write(game / "credits.json", std::vector<uint8_t>(cj.begin(), cj.end()));
        musiclib::rescan();
        const SongInfo* a = musiclib::find("ZzTestGame/Song A");
        CHECK(a && !a->midi && fs::path(a->path).extension() == ".ogg");
        const SongInfo* b = musiclib::find("zztestgame/song b");  // ids match without case
        CHECK(b && b->midi && b->game == "ZzTestGame");
        CHECK(b && b->title == "Real B (?)");  // credits.json title, marked unconfirmed
        if (b) {
            auto tc = musiclib::trackCredit(*b);
            CHECK(tc && musiclib::creditLine(*tc, b->title) == "Real B - Game X, Comp (unconfirmed)");
        }
        {
            bool listed = false;
            for (const auto& [text, heading] : musiclib::creditsScreenLines()) listed |= text == "Real B - Game X, Comp (unconfirmed)";
            CHECK(listed);
        }
        const auto cr = musiclib::credits("ZzTestGame");
        CHECK(cr.size() == 2 && cr[0] == "Hack: Alice" && cr[1] == "Music ports: Bob");
        CHECK(musiclib::isLibraryPath((game / "Song A.ogg").string()));
        // sidecar
        SongMeta m;
        m.loop = LoopPoints{1000, 5000};
        m.soundFont = "x.sf2";
        CHECK(musiclib::writeMeta(b->path, m));
        const SongMeta back = musiclib::readMeta(b->path);
        CHECK(back.loop && back.loop->beginMs == 1000 && back.loop->endMs == 5000 && back.soundFont == "x.sf2");
        // an embedded MIDI with other bytes than the local file is written to Music/Downloaded
        const std::string emb = musiclib::base64Encode(tinyMidi(true));
        CHECK(musiclib::resolve("ZzTestGame/Song B", emb) == b->path);  // same bytes: the local file
        const std::string other = musiclib::resolve("ZzTestGame/Song A", emb);
        CHECK(other.find("Downloaded") != std::string::npos && fs::exists(other));
        CHECK(musiclib::resolve("Nope/Missing").empty());
        fs::remove_all(game, ec);
        fs::remove(other, ec);
        musiclib::rescan();
        CHECK(musiclib::find("ZzTestGame/Song A") == nullptr);
    }
    if (g_fail) { std::printf("%d check(s) failed\n", g_fail); return 1; }
    std::printf("music library tests ok\n");
    return 0;
}
