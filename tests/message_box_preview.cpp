// Message box look over a real level (game/ui/MessageBox.h): Demo 2.1 BeginnerBrothers/1 ("Brothers Super") at its first
// Message Block, the block's own text, in both styles (cream SMB-era / dark), top and bottom placement.
// Run: build/mvr_message_box_preview <out folder> <Demo 2.1 data folder>
#include <SDL.h>
#include <SDL_image.h>
#include <cstdio>
#include <filesystem>
#include <string>
#include "engine/render/TextureCache.h"
#include "engine/ui/BitmapFont.h"
#include "game/states/LevelViewer.h"
#include "game/ui/LevelText.h"
#include "game/ui/MessageBox.h"

using namespace mvr;
namespace fs = std::filesystem;

int main(int argc, char** argv) {
    if (argc < 3) { std::printf("usage: mvr_message_box_preview <out folder> <Demo 2.1 data folder>\n"); return 2; }
    const std::string outDir = argv[1];
    const fs::path data = argv[2];
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("message box preview", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 416, 240);
    fs::create_directories(outDir);
    LevelViewer v(r, {data.string()});
    const size_t idx = v.addLevelFile((data / "Resources" / "Map" / "BeginnerBrothers" / "1.sfmb_map").string());
    v.openLevel(idx);
    std::string message = "Watch out for Poison Mushrooms!";
    int bx = 20, by = 10;
    if (auto it = v.level().raw.find("MapObject"); it != v.level().raw.end() && it->is_array())
        for (const auto& o : *it)
            if (o.is_object() && o.value("Type", 0) == 1022) {
                message = unescapeLevelText(o.value("Message", std::string()));
                bx = o.value("X", 0);
                by = o.value("Y", 0);
                break;
            }
    v.setCamera(bx * 16 - 160, by * 16 - 140);
    BitmapFont font = BitmapFont::load((data / "Resources" / "Sprite").string(), true);
    struct Shot { const char* name; const char* style; int playerY; };
    const Shot shots[] = {{"box_smb_top", "SMB", 200}, {"box_smb_bottom", "SMB", 40}, {"box_dark_top", "SMW", 200}, {"box_short", "SMB3", 200}};
    for (const Shot& s : shots) {
        SDL_SetRenderTarget(r, target);
        v.render(1.0);
        MessageBoxParams p;
        p.playerY = s.playerY;
        p.sourceX = bx * 16 + 8 - static_cast<int>(v.cameraX());
        p.sourceY = by * 16 - static_cast<int>(v.cameraY());
        p.prompt = true;
        const std::string text = std::string(s.name) == "box_short" ? "Watch out for Poison Mushrooms!" : message;
        const SDL_Rect box = drawMessageBox(r, *v.textures(), font, text, messageBoxStyle(s.style), p);
        SDL_Surface* surf = SDL_CreateRGBSurfaceWithFormat(0, 416, 240, 32, SDL_PIXELFORMAT_ARGB8888);
        SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, surf->pixels, surf->pitch);
        SDL_SetRenderTarget(r, nullptr);
        IMG_SavePNG(surf, (fs::path(outDir) / (std::string(s.name) + ".png")).string().c_str());
        SDL_FreeSurface(surf);
        std::printf("%s: box %d,%d %dx%d\n", s.name, box.x, box.y, box.w, box.h);
    }
    std::printf("message: %s\n", message.c_str());
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    return 0;
}
