#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <SDL_image.h>
#include "game/states/LevelViewer.h"
#include "game/states/RoadmapHub.h"
#include "engine/ui/UiKit.h"
#include "engine/render/TextureCache.h"
#include <filesystem>
#include <cstdio>
int main(int argc,char** argv){
    if(argc<3)return 2;
    SDL_SetMainReady();SDL_SetHint(SDL_HINT_RENDER_DRIVER,"software");
    if(SDL_Init(SDL_INIT_VIDEO)!=0)return 3;IMG_Init(IMG_INIT_PNG);
    SDL_Window* w=SDL_CreateWindow("Roadmap smoke",0,0,416,240,SDL_WINDOW_HIDDEN);
    SDL_Renderer* r=SDL_CreateRenderer(w,-1,SDL_RENDERER_SOFTWARE|SDL_RENDERER_TARGETTEXTURE);if(!r)return 4;
    int failures=0;auto check=[&](bool c,const char* name){std::printf("%s %s\n",c?"PASS":"FAIL",name);if(!c)++failures;};
    {
        mvr::LevelViewer viewer(r,{argv[1]});viewer.newLevel("Roadmap smoke");
        viewer.levelData()["Enemy"]=nlohmann::json::array({{{"Type",3049},{"X",160},{"Y",224}},{{"Type",3001},{"X",240},{"Y",224},{"MVRFrozen",true}}});
        viewer.levelData()["MVRTracks"]=nlohmann::json::array({{{"Points",{{100,176},{220,176},{220,144}}},{"Speed",1},{"Width",48},{"Loop",false}}});viewer.objectsChanged();viewer.startPlaytest();
        for(int i=0;i<120;++i)viewer.tick();check(viewer.levelData()["MVRTracks"].size()==1,"track data survives gameplay");
        check(viewer.setRoadmapCharacter(1),"Wario supplied costume loads");check(viewer.setRoadmapCharacter(2),"Yoshi supplied costume loads");check(viewer.setRoadmapCharacter(0),"Mario restores");
        mvr::TextureCache textures(r);const auto sprite=(std::filesystem::path(argv[1])/"Resources/Sprite").string();textures.setSearchPaths({sprite});auto skin=mvr::UiSkin::load(textures,sprite);
        mvr::RoadmapHub hub(viewer,{argv[1]});hub.open();check(hub.active(),"workshop opens");
        const auto original=viewer.documentJson();const float px=viewer.playerX(),py=viewer.playerY();
        std::filesystem::create_directories(argv[2]);
        const char* names[]={"world","track","enemy-gallery","characters","style-gallery"};
        for(int i=0;i<5;++i){
            hub.key(i==4?SDLK_3:SDLK_1+i);if(i==4)hub.key(SDLK_TAB);
            if(i==1){hub.key(SDLK_RETURN);hub.key(SDLK_RIGHT);hub.key(SDLK_RIGHT);hub.key(SDLK_RETURN);hub.key(SDLK_l);}
            SDL_SetRenderDrawColor(r,0,0,0,255);SDL_RenderClear(r);hub.draw(r,skin);
            auto* surface=SDL_CreateRGBSurfaceWithFormat(0,416,240,32,SDL_PIXELFORMAT_RGBA32);
            SDL_RenderReadPixels(r,nullptr,SDL_PIXELFORMAT_RGBA32,surface->pixels,surface->pitch);
            const auto path=(std::filesystem::path(argv[2])/(std::string(names[i])+".png")).string();check(IMG_SavePNG(surface,path.c_str())==0,names[i]);SDL_FreeSurface(surface);
        }
        hub.key(SDLK_ESCAPE);check(!hub.active(),"Escape closes workshop");
        check(viewer.documentJson()==original,"gallery preserves edited level and sub-stages");
        check(viewer.playerX()==px&&viewer.playerY()==py,"gallery preserves player position");
        viewer.render(1);SDL_RenderPresent(r);
    }
    SDL_DestroyRenderer(r);SDL_DestroyWindow(w);IMG_Quit();SDL_Quit();return failures?1:0;
}
