// Renders the title icon row's new screens to PNG for eyeballing: Messages and Friends (more screens are added as they land).
// Run: build/mvr_social_preview <out folder> <game data folder> [more folders]   (the first folder's Sprite = the UI skin)
#include <SDL.h>
#include <SDL_image.h>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>
#include "engine/render/TextureCache.h"
#include "engine/ui/Kit.h"
#include "engine/ui/UiKit.h"
#include "game/profile/AvatarPresets.h"
#include "game/profile/Profile.h"
#include "game/states/StatsScreen.h"
#include "game/profile/Stats.h"
#include "game/profile/Shop.h"
#include "game/states/ProfileHub.h"
#include "game/states/GalleryScreen.h"
#include "game/states/HelpScreen.h"
#include "game/states/MailScreen.h"
#include "game/states/MenuScreens.h"
#include "game/states/SocialScreen.h"
#include "game/ui/Changelog.h"

using namespace mvr;
namespace fs = std::filesystem;

int main(int argc, char** argv) {
    if (argc < 3) { std::printf("usage: mvr_social_preview <out folder> <game data folder>...\n"); return 2; }
    const std::string out = argv[1];
    std::vector<std::string> sprites;
    std::vector<std::string> roots;
    for (int i = 2; i < argc; ++i) roots.push_back(argv[i]);
    for (int i = 2; i < argc; ++i) sprites.push_back((fs::path(argv[i]) / "Resources" / "Sprite").string());
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    fs::create_directories(out);
    int rc = 0;
    struct Size { const char* name; int w, h; };
    for (const Size sz : {Size{"720p", 1280, 720}, Size{"1080p", 1920, 1080}, Size{"small", 400, 240}, Size{"3ds", 320, 240}}) {
        SDL_Window* win = SDL_CreateWindow("social preview", 0, 0, sz.w, sz.h, SDL_WINDOW_HIDDEN);
        SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
        SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, sz.w, sz.h);
        SDL_SetRenderTarget(r, target);
        {
            TextureCache tex(r);
            tex.setSearchPaths({sprites.front()});
            UiSkin skin = UiSkin::load(tex, sprites.front());
            kit::setStyle("SMW");
            // the player card: a real built-in icon as the avatar
            const auto presets = profile::avatarPresets(sprites);
            profile::Profile p;
            p.name = "AntonRetro";
            if (!presets.empty()) p.avatar = presets[presets.size() > 8 ? 8 : 0].bitmap;
            p.avatarBg = 4;
            profile::setCurrent(p);
            for (SocialScreen::Kind k : {SocialScreen::Kind::Chat, SocialScreen::Kind::Friends}) {
                SocialScreen s;
                s.open(k);
                for (int f = 0; f < 30; ++f) {
                    SDL_SetRenderDrawColor(r, 92, 148, 252, 255);
                    SDL_RenderClear(r);
                    s.draw(r, skin);
                    anim::tick(1.0f / 60);
                }
                SDL_Surface* surf = SDL_CreateRGBSurfaceWithFormat(0, sz.w, sz.h, 32, SDL_PIXELFORMAT_ARGB8888);
                SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, surf->pixels, surf->pitch);
                const std::string path = (fs::path(out) / (std::string(k == SocialScreen::Kind::Chat ? "messages_" : "friends_") + sz.name + ".png")).string();
                if (IMG_SavePNG(surf, path.c_str()) != 0) rc = 1;
                SDL_FreeSurface(surf);
                std::printf("%s\n", path.c_str());
            }
            // The title with the keyboard / pad focus on the top icon row (Up from the tiles, Right once: Music)
            {
                TitleScreen title;
                title.load(sprites.front());
                title.showMenu();
                for (int i = 0; i < 90; ++i) title.update(UiInput{});
                UiInput up, right;
                up.up = true;
                right.right = true;
                title.update(up);
                title.update(right);
                for (int f = 0; f < 40; ++f) {
                    SDL_SetRenderDrawColor(r, 92, 148, 252, 255);
                    SDL_RenderClear(r);
                    title.draw(r, skin);
                    anim::tick(1.0f / 60);
                }
                SDL_Surface* surf = SDL_CreateRGBSurfaceWithFormat(0, sz.w, sz.h, 32, SDL_PIXELFORMAT_ARGB8888);
                SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, surf->pixels, surf->pitch);
                const std::string path = (fs::path(out) / (std::string("title_icon_focus_") + sz.name + ".png")).string();
                if (IMG_SavePNG(surf, path.c_str()) != 0) rc = 1;
                SDL_FreeSurface(surf);
                std::printf("%s (zone %d, top %d)\n", path.c_str(), static_cast<int>(title.zone()), title.topFocus());
            }
            // Gallery: the installed styles, the stage packs, and screenshots (real pictures: the shots this tool just rendered)
            {
                const fs::path shotDir = fs::path(out) / "gallery_shots";
                fs::create_directories(shotDir);
                for (const char* n : {"friends_", "messages_", "title_icon_focus_"}) {
                    std::error_code ec;
                    fs::copy_file(fs::path(out) / (std::string(n) + sz.name + ".png"), shotDir / (std::string("MultiverseRevival_20261130_1200") + (n[0] == 'f' ? "01" : n[0] == 'm' ? "02" : "03") + ".png"),
                                  fs::copy_options::overwrite_existing, ec);
                }
                GalleryScreen gs;
                gs.open(shotDir.string());
                for (int f = 0; f < 40; ++f) {
                    SDL_SetRenderDrawColor(r, 92, 148, 252, 255);
                    SDL_RenderClear(r);
                    gs.draw(r, skin);
                    anim::tick(1.0f / 60);
                }
                {
                    SDL_Surface* surf = SDL_CreateRGBSurfaceWithFormat(0, sz.w, sz.h, 32, SDL_PIXELFORMAT_ARGB8888);
                    SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, surf->pixels, surf->pitch);
                    const std::string path = (fs::path(out) / (std::string("gallery_1_") + sz.name + ".png")).string();
                    if (IMG_SavePNG(surf, path.c_str()) != 0) rc = 1;
                    SDL_FreeSurface(surf);
                    std::printf("%s (%zu shots)\n", path.c_str(), gs.shots().size());
                }
                gs.close();
            }
            // Stats: the list + preview (some counters filled in so the numbers show)
            {
                stats::Stats st;
                const uint64_t vals[] = {6120, 38, 214, 1578, 49, 90210, 269, 12, 7, 0};
                for (int i = 0; i < stats::kCount; ++i) st.n[static_cast<size_t>(i)] = vals[i];
                stats::setCurrent(st);
                for (int pick = 0; pick < 2; ++pick) {
                    StatsScreen ss;
                    ss.load(sprites.front());
                    std::vector<std::string> artDirs;
                    for (const std::string& rt : roots) artDirs.push_back((fs::path(rt) / "Resources").string());
                    for (const std::string& rt : roots) artDirs.push_back(rt);
                    ss.setArtDirs(artDirs);
                    ss.open();
                    for (int k = 0; k < (pick == 0 ? 0 : 5); ++k) ss.key(SDLK_DOWN);
                    for (int f = 0; f < 90; ++f) {
                        SDL_SetRenderDrawColor(r, 92, 148, 252, 255);
                        SDL_RenderClear(r);
                        ss.draw(r, skin);
                        anim::tick(1.0f / 60);
                    }
                    SDL_Surface* surf = SDL_CreateRGBSurfaceWithFormat(0, sz.w, sz.h, 32, SDL_PIXELFORMAT_ARGB8888);
                    SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, surf->pixels, surf->pitch);
                    const std::string path = (fs::path(out) / (std::string("stats_") + std::to_string(pick + 1) + "_" + sz.name + ".png")).string();
                    if (IMG_SavePNG(surf, path.c_str()) != 0) rc = 1;
                    SDL_FreeSurface(surf);
                    std::printf("%s\n", path.c_str());
                }
            }
            // Profile hub: the three tabs
            {
                StatsScreen sst;
                sst.load(sprites.front());
                std::vector<std::string> artDirs2;
                for (const std::string& rt : roots) artDirs2.push_back((fs::path(rt) / "Resources").string());
                for (const std::string& rt : roots) artDirs2.push_back(rt);
                sst.setArtDirs(artDirs2);
                for (int tab = 0; tab < ProfileHub::kTabCount; ++tab) {
                    ProfileHub hub;
                    hub.load(sprites.front());
                    hub.setStats(&sst);
                    hub.setDataDirs(roots);
                    { shop::State bought; bought.coupons = 1; bought.costumes = {164, 167}; shop::setState(bought); }
                    hub.open(tab);
                    for (int k = 0; k < 2 && tab == ProfileHub::kStats; ++k) hub.update(UiInput{});
                    for (int f = 0; f < 60; ++f) {
                        SDL_SetRenderDrawColor(r, 92, 148, 252, 255);
                        SDL_RenderClear(r);
                        hub.draw(r, skin);
                        anim::tick(1.0f / 60);
                    }
                    SDL_Surface* surf = SDL_CreateRGBSurfaceWithFormat(0, sz.w, sz.h, 32, SDL_PIXELFORMAT_ARGB8888);
                    SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, surf->pixels, surf->pitch);
                    const std::string path = (fs::path(out) / (std::string("profile_") + std::to_string(tab + 1) + "_" + sz.name + ".png")).string();
                    if (IMG_SavePNG(surf, path.c_str()) != 0) rc = 1;
                    SDL_FreeSurface(surf);
                    std::printf("%s\n", path.c_str());
                }
            }
            // Help: every page (Controls with the default bindings, scrolled to the top)
            {
                HelpScreen hs;
                GameConfig cfg;
                hs.open(cfg);
                for (int pg = 0; pg < static_cast<int>(hs.pages().size()); ++pg) {
                    hs.setPage(pg);
                    for (int f = 0; f < 30; ++f) {
                        SDL_SetRenderDrawColor(r, 92, 148, 252, 255);
                        SDL_RenderClear(r);
                        hs.draw(r, skin);
                        anim::tick(1.0f / 60);
                    }
                    SDL_Surface* surf = SDL_CreateRGBSurfaceWithFormat(0, sz.w, sz.h, 32, SDL_PIXELFORMAT_ARGB8888);
                    SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, surf->pixels, surf->pitch);
                    const std::string path = (fs::path(out) / (std::string("help_") + std::to_string(pg + 1) + "_" + sz.name + ".png")).string();
                    if (IMG_SavePNG(surf, path.c_str()) != 0) rc = 1;
                    SDL_FreeSurface(surf);
                    std::printf("%s (scroll max %.0f)\n", path.c_str(), hs.maxScroll());
                }
            }
            // Mail over the game's real changelog: the newest mail open, one other read, one unread
            {
                const auto entries = changelog::load(changelog::searchDirs());
                mail::setState({});
                MailScreen ms;
                const auto all = mail::build(entries, p.name);
                if (all.size() > 2) mail::markRead(all[2].id);
                ms.open(all);
                for (int f = 0; f < 30; ++f) {
                    SDL_SetRenderDrawColor(r, 92, 148, 252, 255);
                    SDL_RenderClear(r);
                    ms.draw(r, skin);
                    anim::tick(1.0f / 60);
                }
                SDL_Surface* surf = SDL_CreateRGBSurfaceWithFormat(0, sz.w, sz.h, 32, SDL_PIXELFORMAT_ARGB8888);
                SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, surf->pixels, surf->pitch);
                const std::string path = (fs::path(out) / (std::string("mail_") + sz.name + ".png")).string();
                if (IMG_SavePNG(surf, path.c_str()) != 0) rc = 1;
                SDL_FreeSurface(surf);
                std::printf("%s (%zu mails)\n", path.c_str(), all.size());
            }
        }
        mvr::kit::shutdown();
        SDL_DestroyRenderer(r);
        SDL_DestroyWindow(win);
    }
    IMG_Quit();
    SDL_Quit();
    return rc;
}
