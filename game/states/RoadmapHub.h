#pragma once
#include "game/levels/RoadmapData.h"
#include "game/editor/Palette.h"
#include "engine/ui/Kit.h"
#include <SDL.h>
#include <memory>
namespace mvr {
class LevelViewer; class UiSkin;
// Revival's local roadmap workspace. No remote service or original-file writes.
class RoadmapHub {
public:
    RoadmapHub(LevelViewer& viewer, std::vector<std::string> dataDirs);
    ~RoadmapHub();
    void shutdown();
    void open();
    bool active() const{return active_;}
    void key(SDL_Keycode key);
    void draw(SDL_Renderer* r,const UiSkin& skin);
    // Mouse / touch (D13): `x`, `y` are UI-canvas points (what window.toUi gives); a click presses what is under it.
    void pointer(int x,int y,bool click);
    void wheel(int dy);
    int takeLaunch(){int n=launch_;launch_=-1;return n;}
    bool cleared();
    void cancelRun(){runNode_=-1;}
    void started(){runNode_=node_;}
private:
    LevelViewer& viewer_;
    roadmap::WorldMap world_;
    std::string file_,message_;
    bool active_=false,edit_=false;
    int tab_=0,node_=0,level_=0,connect_=-1,launch_=-1,runNode_=-1,gallery_=0,galleryKind_=0,character_=0;
    roadmap::Point cursor_;
    roadmap::Track draft_;
    std::vector<PaletteEntry> enemies_;
    std::vector<std::string> styles_;
    SDL_Texture* preview_=nullptr;
    std::vector<std::string> dataDirs_;
    std::unique_ptr<LevelViewer> galleryViewer_;
    int previewIndex_=-1;
    void save();
    // The kit layout (D13): rectangles of the last draw, so pointer() hits what the player saw.
    struct Hit{kit::FRect rc;int id;};
    std::vector<Hit> hits_;
    kit::FRect trackMap_;
    float trackOx_=0,trackScale_=1;
    float ptrX_=-1,ptrY_=-1,openAt_=0;
    int hover_=-1;
    kit::Layer layer_;
    void hit(int id);
};
}
