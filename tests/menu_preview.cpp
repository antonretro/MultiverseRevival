// Renders each menu screen once to <out>/menu_<name>.bmp at 416x240, for checking the look.
// Run: build/mvr_menu_preview <path/to/Resources/Sprite> <out folder> [logo Resources/Sprite]
// The output contains original art: keep it out of git.
#include <SDL.h>
#include <SDL_image.h>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>
#include <filesystem>
#include "engine/render/TextureCache.h"
#include "game/abilities/AbilityCards.h"
#include "engine/ui/UiKit.h"
#include "game/states/MenuScreens.h"
#include "game/states/PlayModeScreens.h"
#include "game/ui/Hud.h"
#include "engine/ui/Kit.h"
#include "engine/platform/Screen.h"
#include "game/levels/ClearCondition.h"
#include "engine/ui/Loading.h"
#include "game/editor/EditorLook.h"

using namespace mvr;

int main(int argc, char** argv) {
    if (argc < 3) {
        std::printf("usage: mvr_menu_preview <Resources/Sprite> <out folder>\n");
        return 2;
    }
    const std::string spriteDir = argv[1], out = argv[2], logoDir = argc > 3 ? argv[3] : "";
    constexpr int W = Hud::kScreenW, H = Hud::kScreenH;
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("menu preview", 0, 0, W, H, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, W, H);
    SDL_SetRenderTarget(r, target);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    int rc = 0;
    {
        TextureCache tex(r);
        tex.setSearchPaths({spriteDir});
        UiSkin skin = UiSkin::load(tex, spriteDir);
        Hud hud = Hud::load(spriteDir);
        HudValues hv;
        hv.coins = 12; hv.score = 4200; hv.time = 287;

        // Stand-in for the level the screens sit on: a sky colour and a ground strip.
        auto backdrop = [&] {
            SDL_SetRenderDrawColor(r, 92, 148, 252, 255);
            SDL_RenderClear(r);
            SDL_SetRenderDrawColor(r, 200, 76, 12, 255);
            SDL_Rect ground{0, H - 32, W, 32};
            SDL_RenderFillRect(r, &ground);
        };
        auto shot = [&](const char* name, const std::function<void()>& draw) {
            // Advance the UI clock so opening windows are visible in single-frame previews.
            for (int i = 0; i < 32; ++i) anim::tick(1.0f / 60);
            draw();
            SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, W, H, 32, SDL_PIXELFORMAT_ARGB8888);
            SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
            const std::string path = out + "/menu_" + name + ".bmp";
            if (SDL_SaveBMP(s, path.c_str()) != 0) rc = 1;
            SDL_FreeSurface(s);
            std::printf("%s\n", path.c_str());
        };
        const UiInput down{false, true};

        UiInput any;
        any.any = true;

        TitleScreen title;
        title.load(spriteDir, logoDir);
        if (const char* card = std::getenv("MVR_EDITOR_CARD")) title.loadEditorCard(card);  // optional EditorCard.png
        shot("title_press", [&] { backdrop(); title.draw(r, skin); });
        title.update(any);
        title.update(down);
        for (int i = 0; i < 200; ++i) title.update(UiInput{});  // let the logo land and the cards slide in
        shot("title", [&] { backdrop(); title.draw(r, skin); });

        StageSelectScreen stages;
        std::vector<std::string> levels;
        for (int i = 0; i < 60; ++i) levels.push_back(std::to_string(i + 1) + ". SMB/" + std::to_string(i / 4 + 1) + "-" + std::to_string(i % 4 + 1));
        stages.open(levels, 6);
        shot("stageselect", [&] { backdrop(); skin.dim(r, W, H); stages.draw(r, skin); });
        {
            std::vector<StagePackInfo> packs(4);
            const char* names[] = {"Classic SuperMarioBros. StagePack", "Beginner Brothers", "SMB4 - Demo 1", "My pack"};
            for (int i = 0; i < 4; ++i) { packs[i].name = names[i]; packs[i].group = "Demo 2.1"; packs[i].stages.resize(8 + i); }
            packs[1].creator = "Pixelcraftian";
            StagePackScreen ps;
            ps.open(packs, 1);
            shot("stagepack", [&] { backdrop(); skin.dim(r, W, H); ps.draw(r, skin); });
            ChallengeRecords rec;
            rec.submit(ChallengeDifficulty::Normal, ChallengeLifeMode::Lives, 4, "2026-10-21");
            ChallengeScreen cs;
            cs.open(&rec);
            shot("challenge", [&] { backdrop(); skin.dim(r, W, H); cs.draw(r, skin); });
            ChallengeRun run;
            run.start({"a", "b", "c"}, ChallengeDifficulty::Normal, ChallengeLifeMode::Lives, 1);
            ChallengePlanetScreen pl;
            run.cleared();
            pl.open(run, true);
            shot("planet", [&] { backdrop(); skin.dim(r, W, H); pl.draw(r, skin); });
            RunSummaryScreen sum;
            sum.open("STAGE PACK CLEAR!", {"Beginner Brothers", "Score 12345", "Coins 42   Lives 3"});
            for (int i = 0; i < 40; ++i) sum.update({});
            shot("packclear", [&] { backdrop(); sum.draw(r, skin); });
        }

        PauseMenu pause;
        pause.open();
        for (int i = 0; i < 20; ++i) pause.update({});
        pause.update(down);
        shot("pause", [&] { backdrop(); hud.draw(r, tex, hv, 0); pause.draw(r, skin); });
        // Classic box style: the style's own window art is the whole box (square pixel corners, nothing round round it)...
        shot("pause_classic", [&] { backdrop(); hud.draw(r, tex, hv, 0); pause.draw(r, skin, true); });
        {
            PauseMenu guide;
            guide.setLevelInfo("Ability guide", "Tester", "Sub-area 1");
            guide.open();
            for (int i = 0; i < 20; ++i) guide.update({});
            UiInput up, select;
            up.up = select.confirm = true;
            guide.update(up);
            guide.update(up);
            shot("pause_cards", [&] { backdrop(); guide.draw(r, skin); });
            guide.update(select);
            SpriteSheet cards;
            abilities::loadImprovedSheet({std::filesystem::path(spriteDir).parent_path().parent_path().string()}, cards);
            shot("ability_guide", [&] { backdrop(); guide.draw(r, skin, false, 35, &cards); });
        }
        {  // ...and the Classic / Retro Orange UI themes: square kit windows (kit::Shapes::squareWindows)
            const kit::Shapes keep = kit::shapes();
            kit::Shapes sq = keep;
            sq.pills = sq.roundIcons = false;
            sq.squareWindows = true;
            kit::setShapes(sq);
            shot("pause_square", [&] { backdrop(); hud.draw(r, tex, hv, 0); pause.draw(r, skin); });
            kit::setShapes(keep);
        }
        {  // Loading screens follow the UI theme: dark ink on the Light theme's panel, light ink on Dark (was white on both)
            const int id = LoadingIndicator::get().begin("Loading level", true);
            for (const int th : {static_cast<int>(edlook::Light), static_cast<int>(edlook::Dark)}) {
                edlook::applyToKit(th);
                const std::string name = th == edlook::Light ? "loading_light" : "loading_dark";
                shot(name.c_str(), [&] { backdrop(); loading::drawBlocking(r); loading::drawOverlay(r); });
            }
            LoadingIndicator::get().end(id);
            edlook::applyToKit(edlook::Dark);
        }

        ConfirmDialog confirm;
        confirm.open("ARE YOU SURE TO RESTART ?!?");
        shot("confirm", [&] { backdrop(); hud.draw(r, tex, hv, 0); pause.draw(r, skin); confirm.draw(r, skin); });

        OptionsScreen options;
        options.open();
        options.config.volumeBGM = 70;
        shot("options", [&] { backdrop(); skin.dim(r, W, H); options.draw(r, skin); });
        UiInput enter{};
        enter.confirm = true;
        options.update(down);
        options.update(down);
        options.update(enter);  // Options > Display
        shot("options_display", [&] { backdrop(); skin.dim(r, W, H); options.draw(r, skin); });

        ControlsScreen controls;
        controls.open();
        controls.update(down);
        shot("controls", [&] { backdrop(); skin.dim(r, W, H); controls.draw(r, skin); });

        CreditsScreen credits;
        credits.open();
        shot("credits", [&] { backdrop(); skin.dim(r, W, H); credits.draw(r, skin); });
        for (int page = 1; page <= 16; ++page) {  // the whole roll, a screen at a time
            credits.wheel(-8);
            for (int i = 0; i < 40; ++i) credits.update({});
            shot(("credits_" + std::to_string(page)).c_str(), [&] { backdrop(); skin.dim(r, W, H); credits.draw(r, skin); });
        }

        StageIntroCard intro;
        intro.load(spriteDir);
        intro.open("1-1", 5);
        shot("intro", [&] { intro.draw(r, skin); hud.draw(r, tex, hv, 0); });
        {   // The ability cartridges of the Demo sheet on the intro, mid-spin (the middle cards started first).
            SpriteSheet cards;
            const std::filesystem::path dataDir = std::filesystem::path(spriteDir).parent_path().parent_path();
            if (abilities::loadImprovedSheet({dataDir.string()}, cards)) {
                intro.setCards(std::move(cards));
                intro.setAbilities(0x7f);  // 7 cards: the row is wide enough for each name under its card
                intro.open("1-1", 5);
                for (int i = 0; i < StageIntroCard::kCardStart + 90; ++i) intro.update(UiInput{});
                SDL_Texture* busy = nullptr;
                if (const char* bp = std::getenv("MVR_INTRO_BG")) busy = IMG_LoadTexture(r, bp);
                for (const int th : {static_cast<int>(edlook::Light), static_cast<int>(edlook::Dark)}) {
                    edlook::applyToKit(th);
                    shot(th == edlook::Light ? "intro_cartridges_light" : "intro_cartridges_dark",
                         [&] { if (busy) SDL_RenderCopy(r, busy, nullptr, nullptr); intro.draw(r, skin); });
                }
                edlook::applyToKit(edlook::Dark);
            }
        }
        // Names the card has to cope with (ours): short, long, a number, non-ASCII, escape codes.
        const char* names[][2] = {{"intro_short", "Mushroom Forest"},
                                  {"intro_long", "The Incredibly Long Level Name That Goes On And On, Part 2: Return of the Extremely Long Subtitle"},
                                  {"intro_number", "World 8-13"},
                                  {"intro_korean", "\xEB\xA7\x88\xEB\xA6\xAC\xEC\x98\xA4 Caf\xC3\xA9 \xEC\x9B\x94\xEB\x93\x9C"},
                                  {"intro_codes", "Bad\x1B[31m\x07Name\x01\x02 with\ttabs"}};
        for (auto& n : names) {
            intro.open(n[1], 3);
            shot(n[0], [&] { intro.draw(r, skin); hud.draw(r, tex, hv, 0); });
        }
        // The 1.0 "Spotlight" intro at real screen sizes over a level picture (MVR_INTRO_BG: a PNG of a level; MVR_INTRO_STYLE: the
        // style its title letters are coloured for, default SMB): <out>/intro_spotlight_<w>x<h>.png, 60 frames in.
        if (const char* bgPath = std::getenv("MVR_INTRO_BG")) {
            const char* style = std::getenv("MVR_INTRO_STYLE");
            kit::setStyle(style ? style : "SMB");
            SpriteSheet cards;
            const std::filesystem::path dataDir = std::filesystem::path(spriteDir).parent_path().parent_path();
            const bool haveCards = abilities::loadImprovedSheet({dataDir.string()}, cards);
            const std::pair<int, int> sizes[] = {{1280, 720}, {400, 240}};
            for (const int th : {static_cast<int>(edlook::Light), static_cast<int>(edlook::Dark)})
            for (const auto& [sw, sh] : sizes) {
                edlook::applyToKit(th);
                screenLayout() = ScreenLayout{};
                screenLayout().update(sw, sh);
                SDL_Texture* t2 = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, sw, sh);
                SDL_SetRenderTarget(r, t2);
                SDL_Texture* bg = IMG_LoadTexture(r, bgPath);
                StageIntroCard spot;
                spot.load(spriteDir);
                if (haveCards) spot.setCards(cards);
                spot.setRoster({0, 1, 2, 3});
                spot.setAbilities(0x7f);
                spot.setClearConditions({clearcond::Condition{clearcond::Type::Coins, 30, 0}});
                spot.open("Mushroom Gorge", 5, false, "Speedy", "Mario");
                spot.setWorldLabel("WORLD 1-3");
                for (int i = 0; i < 200; ++i) spot.update(UiInput{});
                SDL_RenderCopy(r, bg, nullptr, nullptr);
                spot.draw(r, skin);
                SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, sw, sh, 32, SDL_PIXELFORMAT_ARGB8888);
                SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
                const std::string path = out + "/intro_spotlight_" + std::string(th == edlook::Light ? "light_" : "dark_") + std::to_string(sw) + "x" + std::to_string(sh) + ".png";
                if (IMG_SavePNG(s, path.c_str()) != 0) rc = 1;
                std::printf("%s\n", path.c_str());
                SDL_FreeSurface(s);
                if (bg) SDL_DestroyTexture(bg);
                SDL_SetRenderTarget(r, target);
                SDL_DestroyTexture(t2);
            }
            screenLayout() = ScreenLayout{};
            screenLayout().update(W, H);
        }

        ResultBanner banner;
        banner.open(ResultBanner::Kind::TimeUp);
        shot("timeup", [&] { backdrop(); hud.draw(r, tex, hv, 0); banner.draw(r, skin, hud); });
        banner.open(ResultBanner::Kind::GameOver);
        shot("gameover", [&] { backdrop(); banner.draw(r, skin, hud); });
    }
    abilities::forgetCardTextures();
    kit::shutdown();
    SDL_DestroyTexture(target);
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    IMG_Quit();
    SDL_Quit();
    return rc;
}
