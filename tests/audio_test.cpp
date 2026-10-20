// Audio checks without a sound device: .bgm loop points and the sound / BGM file lookup order.
// Builds a throw-away folder tree under the temp folder (empty stand-in files, no game audio).
// With game data folders as arguments it also decodes real files on SDL's dummy audio device (no sound out):
// build/mvr_audio_tests [data folder ...]   (exit code 0 = all passed)
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include "engine/audio/Audio.h"
#include "engine/audio/SoundLibrary.h"

using namespace mvr;
namespace fs = std::filesystem;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

static void touch(const fs::path& p, const std::string& text = "") {
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << text;
}

int main(int argc, char** argv) {
    {
        auto p = parseLoopPoints("{\n\t\"LoopBegin\" : 2402,\n\t\"LoopEnd\" : 88818\n}\n");  // v7.8 Overworld.bgm
        CHECK(p && p->beginMs == 2402 && p->endMs == 88818, "Loop points read as milliseconds");
        auto bom = parseLoopPoints("\xEF\xBB\xBF{\"LoopBegin\":4000,\"LoopEnd\":36001}");
        CHECK(bom && bom->beginMs == 4000 && bom->endMs == 36001, "UTF-8 BOM is skipped");
        CHECK(!parseLoopPoints("{\"LoopBegin\":100,\"LoopEnd\":0}"), "LoopEnd 0: no loop points (whole file loops)");
        CHECK(!parseLoopPoints("{\"LoopBegin\":500,\"LoopEnd\":400}"), "End before begin is rejected");
        auto noBegin = parseLoopPoints("{\"LoopEnd\":1000}");
        CHECK(noBegin && noBegin->beginMs == 0 && noBegin->endMs == 1000, "Missing LoopBegin = 0");
        CHECK(!parseLoopPoints("not json"), "Bad text is ignored");
        CHECK(!parseLoopPoints("[1,2]"), "Non-object is ignored");
    }

    const fs::path tmp = fs::temp_directory_path() / "mvr_audio_test";
    fs::remove_all(tmp);
    const fs::path main = tmp / "Main", extra = tmp / "Extra";
    // Main data folder: shared sounds + an SMB3 style with its own jump and Overworld music.
    touch(main / "Resources/Sound/JumpSmall.wav");
    touch(main / "Resources/Sound/Coin.wav");
    touch(main / "Resources/BGM/Overworld.ogg");
    touch(main / "Resources/BGM/Overworld.bgm", "{\"LoopBegin\":1,\"LoopEnd\":2}");
    touch(main / "Resources/BGM/Title.ogg");
    touch(main / "Resources/GameThemes/SMB3/Sound/JumpSmall.wav");
    touch(main / "Resources/GameThemes/SMB3/BGM/Overworld.ogg");
    touch(main / "Resources/GameThemes/SMB/BGM/Castle.ogg");
    touch(main / "Resources/GameThemes/SMW/BGM/Underwater.ogg");  // spelled lower-case w
    touch(main / "Resources/GameThemes/SMW/BGM/Underwater.bgm", "{\"LoopBegin\":10,\"LoopEnd\":20}");
    // Second data folder: a style only it has, and a sound only it has.
    touch(extra / "Resources/GameThemes/NSMBU/BGM/HurryUp.wav");
    touch(extra / "Resources/GameThemes/NSMBU/BGM/Overworld.mp3");
    touch(extra / "Resources/Sound/YoshiTongue.wav");

    const std::vector<std::string> roots{main.string(), extra.string()};
    SoundLibrary lib;
    {
        const auto se = SoundLibrary::styleDirs(roots, "SMB3", "", "Sound");
        CHECK(se.size() == 3, "SMB3 sound folders: style, then shared Main, shared Extra (missing ones dropped)");
        CHECK(fs::path(lib.findSound("JumpSmall", se)).parent_path() == main / "Resources/GameThemes/SMB3/Sound",
              "Style's own sound wins over the shared one");
        CHECK(fs::path(lib.findSound("Coin", se)).parent_path() == main / "Resources/Sound", "Falls back to shared Resources/Sound");
        CHECK(fs::path(lib.findSound("YoshiTongue", se)).parent_path() == extra / "Resources/Sound", "Then the other data folders");
        CHECK(lib.findSound("Nope", se).empty(), "Missing sound = empty path");
        CHECK(lib.findSound("", se).empty(), "Empty name = empty path");
    }
    {
        const auto bgm = SoundLibrary::styleDirs(roots, "SMB3", "", "BGM");
        CHECK(fs::path(lib.findMusic("Overworld", bgm)).parent_path() == main / "Resources/GameThemes/SMB3/BGM", "Style BGM first");
        CHECK(fs::path(lib.findMusic("Castle", bgm)).parent_path() == main / "Resources/GameThemes/SMB/BGM", "Then SMB's");
        CHECK(fs::path(lib.findMusic("Title", bgm)).parent_path() == main / "Resources/BGM", "Then shared Resources/BGM");
        CHECK(lib.loopFileFor(lib.findMusic("Overworld", bgm)).empty(), "No .bgm beside the style track: whole file loops");
        const auto shared = lib.findMusic("Overworld", SoundLibrary::styleDirs(roots, "", "", "BGM"));
        auto lp = loadLoopPoints(lib.loopFileFor(shared));
        CHECK(lp && lp->beginMs == 1 && lp->endMs == 2, "Shared Overworld picks up its .bgm");
    }
    {
        const auto bgm = SoundLibrary::styleDirs(roots, "Yoshi", "SMW", "BGM");  // style without folders, BaseTheme SMW
        const std::string uw = lib.findMusic("UnderWater", bgm);
        CHECK(fs::path(uw).parent_path() == main / "Resources/GameThemes/SMW/BGM", "BaseTheme folder, name without case");
        auto lp = loadLoopPoints(lib.loopFileFor(uw));
        CHECK(lp && lp->beginMs == 10, ".bgm found without case too");
    }
    {
        const auto bgm = SoundLibrary::styleDirs(roots, "NSMBU", "", "BGM");
        CHECK(fs::path(lib.findMusic("HurryUp", bgm)).extension() == ".wav", "WAV music works (NSMBU HurryUp.wav)");
        CHECK(fs::path(lib.findMusic("Overworld", bgm)).parent_path() == extra / "Resources/GameThemes/NSMBU/BGM",
              "Every folder's style track beats the shared Overworld; MP3 works");
    }
    {
        Audio& a = Audio::get();  // never init(): no device
        a.playSE("Coin");
        a.playBGM("Overworld");
        CHECK(!a.enabled() && a.bgm() == "Overworld", "Without a device every call is a safe no-op");
        a.stopBGM();
        CHECK(a.bgm().empty(), "stopBGM clears the current track");
    }

    fs::remove_all(tmp);

    if (argc > 1) {  // real data: decode, loop, end of a jingle
        std::vector<std::string> data(argv + 1, argv + argc);
        SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
        Audio& a = Audio::get();
        CHECK(a.init(), "Dummy audio device opens");
        a.setSearchDirs(SoundLibrary::styleDirs(data, "SMB3", "", "Sound"), SoundLibrary::styleDirs(data, "SMB3", "", "BGM"));
        a.playSE("JumpSmall");
        a.playSE("Coin");
        a.restartBGM("Overworld");
        const LoopPoints lp = a.bgmLoop();
        std::printf("      Overworld loop %d..%d ms\n", lp.beginMs, lp.endMs);
        CHECK(!a.bgmFinished() && a.bgmPositionMs() >= 0, "Real Overworld BGM decodes");
        if (lp.valid()) {
            a.seekBGM(lp.endMs - 100);
            SDL_Delay(400);
            const int pos = a.bgmPositionMs();
            std::printf("      100 ms before loop end + 400 ms -> %d ms\n", pos);
            CHECK(pos >= lp.beginMs && pos < lp.beginMs + 1000, "Music jumps from LoopEnd back to LoopBegin");
        } else {
            std::printf("      (no .bgm for this Overworld, loop check skipped)\n");
        }
        a.restartBGM("Death", false);
        CHECK(!a.bgmFinished(), "Death jingle starts");
        a.seekBGM(1 << 30);  // jump to the end
        SDL_Delay(200);
        CHECK(a.bgmFinished(), "A jingle stops at its end (no loop)");
        a.pauseBGM(true);
        a.restartBGM("Title");
        const int t0 = a.bgmPositionMs();
        SDL_Delay(200);
        CHECK(a.bgmPositionMs() > t0, "Title plays (new track is not paused)");
        a.pauseBGM(true);
        const int t1 = a.bgmPositionMs();
        SDL_Delay(200);
        CHECK(a.bgmPositionMs() == t1, "Paused BGM holds its place");
        a.shutdown();
    }
    std::printf(failures ? "\n%d FAILED\n" : "\nall passed\n", failures);
    return failures ? 1 : 0;
}
