// Behaviour checks for Note Block (tile 4), Music Block (168), Marimba Block (256) and the Music Block Tuner (6061),
// against the numbers quoted in game/objects/NoteBlock.h.
// Run: build/mvr_noteblock_tests [game data folder ...]   (exit code 0 = all passed; the folders add the checks that play
// the blocks inside the game: landing bounce, head bonk, side bump, pitch by row, tuned instrument)
#include <SDL.h>
#include <SDL_image.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include "engine/audio/NoteSynth.h"
#include "game/objects/NoteBlock.h"
#include "engine/audio/Audio.h"
#include "game/states/LevelViewer.h"

using namespace mvr;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

static void rules() {
    CHECK(noteKind(4) == NoteKind::Note && noteKind(168) == NoteKind::Music && noteKind(256) == NoteKind::Marimba, "Tiles 4 / 168 / 256 are the note, music and marimba blocks");
    CHECK(noteKind(2) == NoteKind::None && noteKind(172) == NoteKind::None && noteKind(163) == NoteKind::None && noteKind(0) == NoteKind::None, "Other tiles are not");
    for (int id : {164, 165, 166, 167}) CHECK(noteKind(static_cast<uint16_t>(id)) == NoteKind::Note && tileCollision(static_cast<uint16_t>(id)) == TileCollision::Solid, "Jump1-4 (164-167) are solid Note Blocks [I]");
    for (int id : {169, 170, 171}) CHECK(noteKind(static_cast<uint16_t>(id)) == NoteKind::Music && tileCollision(static_cast<uint16_t>(id)) == TileCollision::Solid, "Music Block2-4 (169-171) are solid Music Blocks [I]");
    CHECK(tileCollision(4) == TileCollision::Solid && tileCollision(168) == TileCollision::Solid && tileCollision(256) == TileCollision::Solid, "All three are solid");
    // FUN_0058cc60: key = octave * 12 + (levelHeight - ty - 3); small Mario octave 4, big octave 2.
    CHECK(noteKey(15, 12, false) == 48 && noteKey(15, 11, false) == 49 && noteKey(15, 10, false) == 50, "One semitone per row, higher up is higher (small Mario: 48 at row 12 of 15)");
    CHECK(noteKey(15, 12, true) == 24 && noteKey(15, 12, false) - noteKey(15, 12, true) == 24, "Big Mario plays two octaves lower");
    CHECK(note::kLength == 30 && note::kMarimba == 12, "Length 30 ticks; Marimba is General MIDI program 12");
    CHECK(std::string(programName(0)) == "Piano 1" && std::string(programName(12)) == "Marimba" && std::string(programName(127)) == "Gun Shot" && std::string(programName(128)).empty(), "The 128 General MIDI names (first / Marimba / last)");
    CHECK(programByName("marimba") == 12 && programByName("Honky Tonk") == 3 && programByName("33") == 33 && programByName("nope") == -1 && programByName("200") == -1, "Names are read without case; numbers 0..127 pass; the rest fails");
    int distinct = 0;
    for (int i = 0; i < 128; ++i) distinct += programByName(programName(i)) == i;
    CHECK(distinct == 128, "Every name maps back to its own program");
    std::vector<NoteTuner> tuners{{100, 0, 12}, {200, 0, 40}};
    CHECK(tunedProgram(tuners, 50) == -1 && tunedProgram(tuners, 100) == 12 && tunedProgram(tuners, 150) == 12 && tunedProgram(tuners, 300) == 40, "Our Tuner instrument: the nearest Tuner to its left; none before any (the hitter's instrument plays)");
    tuners.push_back({250, 0, -1});  // a 2.1 Tuner (only an Octave): no instrument of its own
    CHECK(tunedProgram(tuners, 300) == 40, "A Tuner without an instrument does not hide the one before it");

    // N-5: Demo 2.1 FUN_005578b0, the hitter's type -> General MIDI program [C].
    CHECK(hitterProgram(7001) == 114 && hitterProgram(kPlayerHitterType) == 114, "Mario (7001) plays program 114, Steel Drums");
    for (int t : {7002, 7003, 7004, 7005, 7006, 7800, 7990}) CHECK(hitterProgram(t) == 114, "The other player types play Steel Drums too");
    CHECK(hitterProgram(2001) == 115 && hitterProgram(2002) == 80 && hitterProgram(2035) == 19 && hitterProgram(3015) == 29 &&
              hitterProgram(3043) == 6 && hitterProgram(6065) == 20 && hitterProgram(8007) == 60,
          "Table spot checks: plain cases, a break case (2035 -> 19, 3015 -> 29), a goto case (3043), the Crate (6065 -> 20)");
    CHECK(hitterProgram(0) == -1 && hitterProgram(2006) == -1 && hitterProgram(6061) == -1 && hitterProgram(9999) == -1, "Types the table does not list: -1 (silent)");
    CHECK(drumChannel(9) && drumChannel(25) && drumChannel(121) && !drumChannel(114) && !drumChannel(0) && !drumChannel(-1), "Programs on the 10th channel of each 16 are drum channels");
    // Key = octave * 12 + (levelHeight - ty - 3), the octave from the Tuner's "Octave" pairs or 4 small / 2 big [C].
    CHECK(noteKeyAt(15, 12, 4) == noteKey(15, 12, false) && noteKeyAt(15, 12, 2) == noteKey(15, 12, true) && noteKeyAt(15, 10, 5) == 62, "Key formula with a given octave");
    std::vector<std::pair<int, int>> oct;
    parseTunerOctaves("1|1,127|1", oct);  // SMBSA_1-Castle's Tuner (the one archive level that sets one)
    CHECK(oct.size() == 2 && tunedOctave(oct, 1, 4) == 1 && tunedOctave(oct, 127, 4) == 1 && tunedOctave(oct, 114, 4) == 4, "Octave pairs: listed programs take the octave, others keep the default");
    parseTunerOctaves("114|6,bad,1|2|3,114|5,7|-1", oct);
    CHECK(tunedOctave(oct, 114, 4) == 5 && tunedOctave(oct, 7, 2) == 2 && tunedOctave(oct, 1, 4) == 1, "Later pairs win; -1 = the default; a pair must have exactly two parts");
    parseTunerOctaves("114|999999999,2|-999999999999", oct);  // hostile text from an online level: no overflow
    CHECK(tunedOctave(oct, 114, 4) == 10 && noteKeyAt(15, 12, tunedOctave(oct, 114, 4)) == 120 && noteKeyAt(15, 12, 999999999) == 120 &&
              noteKeyAt(15, 12, -999999999) == 0 && tunedOctave(oct, 2, 4) == 4,
          "Huge octaves are clamped (0..10) before octave * 12; a key stays 0..127");
    NoteState s;
    s.anims.push_back({3, 4, 4, -1});
    s.anims.push_back({5, 6, 3, 1});
    CHECK(s.offset(3, 4) == -4 && s.offset(5, 6) == note::kDip && s.offset(0, 0) == 0, "Hit from below goes up 4, landing dips 2");
}

static void synth() {
    const std::vector<int16_t> a = renderNote(0, 60, 500, 100, 44100), b = renderNote(12, 72, 500, 100, 44100);
    CHECK(a.size() > 44100 / 2 && a.size() < 44100, "A 500 ms note renders about 0.56 s of audio");
    int peak = 0;
    for (int16_t v : a) peak = std::max(peak, std::abs(static_cast<int>(v)));
    CHECK(peak > 1000 && peak < 32767, "...audible but not clipping");
    int zeroA = 0, zeroB = 0;
    for (size_t i = 1; i < a.size(); ++i) zeroA += (a[i - 1] < 0) != (a[i] < 0);
    for (size_t i = 1; i < b.size(); ++i) zeroB += (b[i - 1] < 0) != (b[i] < 0);
    CHECK(zeroB > zeroA * 3 / 2, "An octave up crosses zero about twice as often");
    CHECK(std::fabs(noteFrequency(69) - 440.0f) < 0.01f && std::fabs(noteFrequency(81) - 880.0f) < 0.1f, "A4 = 440 Hz");
}

// --- Inside the game: a blank level (ground top at y = 208) ---
static void key(LevelViewer& v, SDL_Keycode k, bool down) {
    SDL_Event e{};
    e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
    e.key.keysym.sym = k;
    e.key.keysym.scancode = SDL_GetScancodeFromKey(k);
    v.handleEvent(e);
}

static void put(LevelViewer& v, const char* group, nlohmann::json o) {
    nlohmann::json& list = v.levelData()[group];
    if (!list.is_array()) list = nlohmann::json::array();
    list.push_back(std::move(o));
    v.objectsChanged();
}

static void dump(const LevelViewer& v) {
    std::printf("info: y %.1f hits %d:", v.playerY(), v.notes().hits);
    for (const NoteState::Hit& h : v.notes().log) std::printf(" (%d,%d d%d k%d p%d)", h.tx, h.ty, h.dir, h.key, h.program);
    std::puts("");
}

static float minYAfter(LevelViewer& v, int ticks, int skip) {
    float minY = 1e9f;
    for (int i = 0; i < ticks; ++i) {
        v.tick();
        if (i > skip) minY = std::fmin(minY, v.playerY());
    }
    return minY;
}

static void inGame(const std::vector<std::string>& dirs) {
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("note block test", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    {
        LevelViewer v(r, dirs);

        // Landing on a Note Block: it bounces Mario; holding jump bounces higher.
        float low = 0, high = 0;
        for (int held = 0; held < 2; ++held) {
            v.newLevel("noteland");
            v.editTile(10, 11, 4);  // top at y = 176
            v.startPlaytest(168, 120);
            if (held) key(v, SDLK_z, true);
            const float minY = minYAfter(v, 90, 40);
            key(v, SDLK_z, false);
            (held ? high : low) = minY;
            CHECK(!v.notes().log.empty() && v.notes().log[0].kind == NoteKind::Note && v.notes().log[0].dir == 1, held ? "Landing on a Note Block hits it (jump held)" : "Landing on a Note Block hits it");
            CHECK(!v.notes().log.empty() && v.notes().log[0].key == 0 && v.notes().log[0].program == 0, "A Note Block (tile 4) sends no MIDI note: only the HitBlock bump (FUN_0058cc60, C)");
        }
        CHECK(low < 176 - 40, "Landing bounces Mario up (vy -7.4, about 4 tiles)");
        CHECK(high < low - 20, "Holding jump bounces him higher (-10.7)");

        // Red Music blocks (168-171) launch 1.5x higher than tan ones [I]; enemies standing on a block hop [I].
        {
            const float tanLow = low;  // tile 4, jump not held
            v.newLevel("noteland3");
            v.editTile(10, 11, 168);
            v.startPlaytest(168, 120);
            const float redMin = minYAfter(v, 90, 40);
            CHECK((176 - redMin) > (176 - tanLow) * 1.25f, "Landing on a red Music Block (168) launches clearly higher than a tan Note Block");
            CHECK(isRedNote(168) && isRedNote(171) && !isRedNote(4) && !isRedNote(256), "Red = 168-171; tan 4 and the Marimba are not red");
            v.newLevel("noteenemy");
            v.editTile(10, 11, 4);
            put(v, "Enemy", {{"Type", 3001}, {"X", 168.0}, {"Y", 176.0}});
            v.startPlaytest(40, 208);
            float goombaMin = 1e9f;
            for (int i = 0; i < 40; ++i) {
                v.tick();
                for (const Enemy& e : v.enemies()) goombaMin = std::fmin(goombaMin, e.y());
            }
            CHECK(goombaMin < 176 - 4, "A Goomba standing on a Note Block hops off it");
        }

        // Newer-build ids (164-167 Jump1-4, 169-171 Music Block2-4) hold Mario up and bounce him like their siblings [I].
        for (int id : {164, 165, 166, 167, 169, 170, 171}) {
            v.newLevel("noteland2");
            v.editTile(10, 11, static_cast<uint16_t>(id));
            v.startPlaytest(168, 120);
            const float minY = minYAfter(v, 90, 40);
            CHECK(!v.notes().log.empty() && v.notes().log[0].dir == 1 && v.notes().log[0].kind == noteKind(static_cast<uint16_t>(id)),
                  "Landing on tile 164-171 hits it (no fall-through)");
            CHECK(minY < 176 - 40, "...and bounces Mario up like a Note Block");
        }

        // Head bonk from below: Mario jumps into a Note Block over him.
        v.newLevel("notehead");
        v.editTile(10, 10, 4);  // underside at y = 176
        v.startPlaytest(168, 208);
        for (int i = 0; i < 5; ++i) v.tick();  // settle on the ground
        key(v, SDLK_z, true);
        for (int i = 0; i < 30; ++i) v.tick();
        key(v, SDLK_z, false);
        dump(v);
        bool below = false;
        for (const NoteState::Hit& h : v.notes().log) below = below || (h.dir == -1 && h.tx == 10 && h.ty == 10);
        CHECK(below, "Jumping into a Note Block from below bonks it");
        CHECK(v.level().tileAt(10, 10) == 4, "...and the block stays a Note Block");

        // Message Block (1022): a head hit bumps it like any block and opens its popup [I: tile 0x14 uses the generic block hit].
        v.newLevel("msgbump");
        put(v, "MapObject", {{"Type", 1022}, {"X", 10}, {"Y", 10}, {"Message", "Hi"}});
        v.startPlaytest(168, 208);
        for (int i = 0; i < 5; ++i) v.tick();
        // What is drawn just above the block (world y 156..159, x 160..175): sky at rest, the block while it hops. The
        // bump used to be set but not drawn (the block is a structure piece, not a tile): Anthony's silent "speaker" block.
        SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 416, 240);
        auto aboveBlock = [&]() {
            std::vector<uint32_t> px(416 * 240);
            SDL_SetRenderTarget(r, target);
            v.render(1.0);
            SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, px.data(), 416 * 4);
            SDL_SetRenderTarget(r, nullptr);
            std::vector<uint32_t> strip;
            const int sx = 160 - static_cast<int>(v.cameraX()), sy = 156 - static_cast<int>(v.cameraY());
            for (int y = sy; y < sy + 4; ++y)
                for (int x = sx; x < sx + 16; ++x)
                    strip.push_back(x >= 0 && x < 416 && y >= 0 && y < 240 ? px[static_cast<size_t>(y) * 416 + x] : 0);
            return strip;
        };
        const std::vector<uint32_t> atRest = aboveBlock();
        bool drawnHop = false;
        key(v, SDLK_z, true);
        int deepest = 0, bumpTick = -1, popupTick = -1;
        for (int i = 0; i < 40; ++i) {
            v.tick();
            deepest = std::min(deepest, v.blockBump(10, 10));
            if (bumpTick < 0 && v.blockBump(10, 10) < 0) bumpTick = i;
            if (v.blockBump(10, 10) <= -4 && !drawnHop) drawnHop = aboveBlock() != atRest;
            if (popupTick < 0 && !v.batch3().messageBlocks.empty() && v.batch3().messageBlocks[0].activePopup()) popupTick = i;
        }
        key(v, SDLK_z, false);
        SDL_DestroyTexture(target);
        CHECK(popupTick >= 0, "Hitting a Message Block from below opens its message");
        CHECK(deepest <= -2 && bumpTick >= 0, "...the block bounces up (bump offset <= -2 px) like a ? block");
        CHECK(drawnHop, "...and the hop is drawn: the block shows above its cell while it bounces");
        CHECK(popupTick >= bumpTick + 4, "...and the message opens only after the hop has started and run (about 8 ticks)");

        // Marimba Block (256) in NSMBU: tile 256 is past the end of every 16-row NSMB-family sheet, so it was not drawn at
        // all (Anthony: hitting it showed nothing). Now it comes from the fallback chain and hops when hit from below.
        if (!v.catalog().themes("NSMBU").empty()) {
            SDL_Texture* tgt = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 416, 240);
            auto cellPixels = [&](int wx, int wy, int w, int h) {
                std::vector<uint32_t> px(416 * 240);
                SDL_SetRenderTarget(r, tgt);
                v.render(1.0);
                SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, px.data(), 416 * 4);
                SDL_SetRenderTarget(r, nullptr);
                std::vector<uint32_t> out;
                const int sx = wx - static_cast<int>(v.cameraX()), sy = wy - static_cast<int>(v.cameraY());
                for (int y = sy; y < sy + h; ++y)
                    for (int x = sx; x < sx + w; ++x) out.push_back(x >= 0 && x < 416 && y >= 0 && y < 240 ? px[static_cast<size_t>(y) * 416 + x] : 0);
                return out;
            };
            auto stage = [&](bool withBlock) {
                v.newLevel("marimba");
                v.levelData()["GameTheme"] = "NSMBU";
                v.levelData()["Theme"] = "Overworld";
                v.applySettings();
                if (withBlock) v.editTile(10, 10, 256);
                v.startPlaytest(168, 208);
                for (int i = 0; i < 5; ++i) v.tick();
            };
            stage(false);
            const auto empty = cellPixels(160, 160, 16, 16);
            stage(true);
            const auto block = cellPixels(160, 160, 16, 16);
            CHECK(block != empty, "Marimba Block in NSMBU is drawn (the fallback chain's picture), not left invisible");
            const auto above = cellPixels(160, 156, 16, 4);
            key(v, SDLK_z, true);
            bool hop = false;
            for (int i = 0; i < 40 && !hop; ++i) {
                v.tick();
                if (v.blockBump(10, 10) <= -4) hop = cellPixels(160, 156, 16, 4) != above;
            }
            key(v, SDLK_z, false);
            SDL_DestroyTexture(tgt);
            CHECK(hop, "...and hitting it from below makes it hop on screen, like a ? block");
        }

        // Costume Mario hit by a Goomba: the costume flies off (ours) and is gone again later.
        v.newLevel("costhit");
        put(v, "Enemy", {{"Type", 3001}, {"X", 196.0}, {"Y", 208.0}});
        v.startPlaytest(168, 208);
        v.wearCostume(1);
        int most = 0;
        for (int i = 0; i < 60; ++i) { v.tick(); most = std::max(most, v.flyingCostumeCount()); }
        CHECK(most > 0, "A costume Mario hit spawns the flying costume (ours)");
        for (int i = 0; i < 200; ++i) v.tick();
        CHECK(v.flyingCostumeCount() == 0, "...and it is gone again after 150 ticks at the latest");

        // Side bump: walking into a Marimba Block.
        v.newLevel("noteside");
        v.editTile(11, 12, 256);  // beside Mario, on the ground row
        v.startPlaytest(168, 208);
        key(v, SDLK_RIGHT, true);
        for (int i = 0; i < 30; ++i) v.tick();
        key(v, SDLK_RIGHT, false);
        bool side = false;
        for (const NoteState::Hit& h : v.notes().log) side = side || (h.dir == 0 && h.tx == 11);
        CHECK(side, "Walking into a block bumps it from the side");
        CHECK(v.playerX() < 11 * 16, "...and Mario cannot pass it");

        // Pitch by row: the higher block plays a higher key; Marimba block uses program 12 whatever the Tuner says.
        v.newLevel("notepitch");
        put(v, "EventObject", {{"Type", 6061}, {"X", 16.0}, {"Y", 208.0}, {"Instrument", "Harp"}});
        v.editTile(10, 11, 168);
        v.editTile(10, 8, 168);
        v.startPlaytest(168, 150);  // falls on the low block, bounces into the high one
        key(v, SDLK_z, true);
        for (int i = 0; i < 60; ++i) v.tick();
        key(v, SDLK_z, false);
        dump(v);
        const NoteState::Hit *lowHit = nullptr, *highHit = nullptr;
        for (const NoteState::Hit& h : v.notes().log) {
            if (h.ty == 11 && !lowHit) lowHit = &h;
            if (h.ty == 8 && !highHit) highHit = &h;
        }
        CHECK(lowHit && lowHit->kind == NoteKind::Music && lowHit->program == 46 && lowHit->key == noteKey(v.level().heightTiles, 11, false), "Music Block: tuned to Harp (46), key by row");
        CHECK(lowHit && highHit && highHit->dir == -1 && highHit->key == lowHit->key + 3, "...the block three rows up (hit from below) plays three semitones higher");
        CHECK(v.notes().tuners.size() == 1 && v.notes().tuners[0].program == 46, "The Tuner's Instrument name is read");

        v.newLevel("notemarimba");
        put(v, "EventObject", {{"Type", 6061}, {"X", 16.0}, {"Y", 208.0}, {"Instrument", "Harp"}});
        v.editTile(10, 11, 256);
        v.startPlaytest(168, 120);
        for (int i = 0; i < 60; ++i) v.tick();
        CHECK(!v.notes().log.empty() && v.notes().log[0].kind == NoteKind::Marimba && v.notes().log[0].program == note::kMarimba, "Marimba Block: always the Marimba, the Tuner does not change it");

        // N-5: no Tuner instrument -> the hitter's (Mario 7001 -> 114 Steel Drums); a 2.1 Tuner "Octave" moves its octave [C].
        v.newLevel("notehitter");
        v.editTile(10, 11, 168);
        v.startPlaytest(168, 120);
        for (int i = 0; i < 60; ++i) v.tick();
        CHECK(!v.notes().log.empty() && v.notes().log[0].program == 114 && v.notes().log[0].key == noteKey(v.level().heightTiles, 11, false),
              "Music Block with no Tuner: Mario plays Steel Drums (114), small octave 4 (2.1 FUN_005578b0)");
        v.newLevel("noteoctave");
        put(v, "EventObject", {{"Type", 6061}, {"X", 400.0}, {"Y", 208.0}, {"Octave", "114|6"}});  // right of the block: stage-wide
        v.editTile(10, 11, 168);
        v.startPlaytest(168, 120);
        for (int i = 0; i < 60; ++i) v.tick();
        CHECK(!v.notes().log.empty() && v.notes().log[0].program == 114 && v.notes().log[0].key == noteKeyAt(v.level().heightTiles, 11, 6),
              "A 2.1 Tuner \"Octave\" 114|6 puts Mario's notes in octave 6, for every block in the stage");

        // A kicked shell that slides into a Music Block plays ITS enemy's instrument (hitter type 3002 -> program 12) [C].
        v.newLevel("noteshell");
        put(v, "Enemy", {{"Type", 3002}, {"X", 100.0}, {"Y", 208.0}});
        v.editTile(15, 12, 168);  // in the shell's row (feet 208 -> body 192..208)
        v.startPlaytest(60, 208);
        v.setTestInput({}); v.tick();
        v.testMakeShell(0);
        PlayerInput right;
        right.right = true;
        v.setTestInput(right);  // walk into the resting shell: a side touch kicks it toward the block
        bool kicked = false;
        for (int i = 0; i < 80 && !kicked; ++i) {
            v.tick();
            kicked = !v.enemies().empty() && v.enemies()[0].state() == Enemy::State::ShellSliding;
        }
        v.setTestInput({});
        for (int i = 0; i < 60; ++i) v.tick();
        const NoteState::Hit* shellHit = nullptr;
        for (const NoteState::Hit& h : v.notes().log)
            if (h.tx == 15 && h.ty == 12 && !shellHit) shellHit = &h;
        CHECK(kicked && shellHit && shellHit->program == hitterProgram(3002) && hitterProgram(3002) == 12,
              "A kicked shell (3002) into a Music Block plays the shell's instrument, program 12");

        // Every style (Anthony: "the right sounds in all the themes, and they work correctly"): Note 4, Music 168, Marimba 256,
        // on land and under water. Landing hits it and bounces Mario 40+ px, a jump from below hits it, the Note Block's
        // "HitBlock" is found in the style's sound folders, and a Music / Marimba note renders through the style's SoundFont.
        {
            int runs = 0, bad = 0;
            for (const std::string& st : v.catalog().styles()) {
                for (int water = 0; water < 2; ++water) {
                    for (int id : {4, 168, 256}) {
                        auto setup = [&](const char* name) {
                            v.newLevel(name);
                            v.levelData()["GameTheme"] = st;
                            if (water) { v.levelData()["LiquidLayer"] = 2; v.levelData()["LiquidLayerHeight"] = v.level().heightTiles - 2; }
                            v.applySettings();
                        };
                        ++runs;
                        setup("noteland");
                        v.editTile(10, 11, static_cast<uint16_t>(id));
                        v.startPlaytest(168, 120);
                        const float minY = minYAfter(v, 150, 60);
                        bool landed = false;
                        for (const NoteState::Hit& h : v.notes().log) landed = landed || (h.dir == 1 && h.tx == 10 && h.ty == 11);
                        const bool bounced = minY < 176 - (water ? 8 : 40);

                        setup("notebelow");
                        v.editTile(10, 10, static_cast<uint16_t>(id));  // underside at y = 176
                        v.startPlaytest(168, 208);
                        for (int i = 0; i < 5; ++i) v.tick();
                        bool below = false;
                        for (int t = 0; t < 4 && !below; ++t) {
                            key(v, SDLK_z, true);
                            for (int i = 0; i < 25; ++i) v.tick();
                            key(v, SDLK_z, false);
                            for (int i = 0; i < 25; ++i) v.tick();
                            for (const NoteState::Hit& h : v.notes().log) below = below || (h.dir == -1 && h.tx == 10 && h.ty == 10);
                        }

                        bool sound = false;
                        if (id == 4) sound = !Audio::get().sePath("HitBlock").empty();
                        else {
                            bool sf = false;
                            const std::vector<int16_t> pcm = Audio::get().notePcm(id == 256 ? note::kMarimba : 0, 60, 500, 100, &sf);
                            int peak = 0;
                            for (int16_t x : pcm) peak = std::max(peak, std::abs(static_cast<int>(x)));
                            sound = sf && peak > 200;
                        }
                        if (!(landed && bounced && below && sound)) {
                            ++bad;
                            std::printf("      note BAD: %-14s %-5s tile %3d landed %d bounced %d (minY %.0f) below %d sound %d\n", st.c_str(),
                                        water ? "water" : "land", id, landed, bounced, minY, below, sound);
                        }
                    }
                }
            }
            const std::string m = "note blocks: land / bounce / hit from below / own sound in " + std::to_string(runs - bad) + " of " +
                                  std::to_string(runs) + " style x land/water x tile cases";
            CHECK(bad == 0 && runs > 0, m.c_str());
        }

        // Plain tiles do nothing.
        v.newLevel("noteplain");
        v.editTile(10, 11, 6);
        v.startPlaytest(168, 120);
        for (int i = 0; i < 90; ++i) v.tick();
        CHECK(v.notes().hits == 0, "A hard block is not a note block");
    }
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
}

int main(int argc, char** argv) {
    rules();
    synth();
    if (argc > 1) inGame(std::vector<std::string>(argv + 1, argv + argc));
    std::printf("\n%s (%d failures)\n", failures ? "FAILED" : "all passed", failures);
    return failures ? 1 : 0;
}
