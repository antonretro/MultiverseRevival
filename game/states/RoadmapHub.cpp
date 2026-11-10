#include "game/states/RoadmapHub.h"
#include "game/states/LevelViewer.h"
#include "engine/ui/UiKit.h"
#include "engine/render/TextureCache.h"
#include <filesystem>
#include <fstream>
#include <set>

namespace mvr {
RoadmapHub::RoadmapHub(LevelViewer& viewer,std::vector<std::string> dirs):viewer_(viewer),dataDirs_(std::move(dirs)){
    if(char* p=SDL_GetPrefPath("MultiverseRevival","MultiverseRevival")){file_=(std::filesystem::path(p)/"world.json").string();SDL_free(p);}
    try{std::ifstream f(file_);if(f){nlohmann::json j;f>>j;world_=roadmap::WorldMap::load(j);}}catch(const std::exception& e){message_=std::string("World load failed: ")+e.what();}
    std::set<int> seen;
    for(auto& tab:paletteTabs())for(auto& panel:tab.panels)for(auto& button:panel.buttons)for(auto e:button.variants)if(e.type>=3000&&e.type<4000&&seen.insert(e.type).second)enemies_.push_back(e);
    styles_=viewer_.styleNames();
}
RoadmapHub::~RoadmapHub(){shutdown();}
void RoadmapHub::shutdown(){if(preview_)SDL_DestroyTexture(preview_);preview_=nullptr;galleryViewer_.reset();}
void RoadmapHub::open(){active_=true;viewer_.releaseInput();cursor_={std::floor(viewer_.playerX()/16)*16,std::floor(viewer_.playerY()/16)*16};}
void RoadmapHub::save(){
    try{if(file_.empty())throw std::runtime_error("No writable settings folder");std::ofstream f(file_+".tmp");f<<world_.json().dump(2);f.close();if(!f)throw std::runtime_error("Cannot write world file");std::filesystem::copy_file(file_+".tmp",file_,std::filesystem::copy_options::overwrite_existing);std::filesystem::remove(file_+".tmp");message_="World saved";}catch(const std::exception& e){message_=e.what();}
}
void RoadmapHub::key(SDL_Keycode k){
    if(k==SDLK_ESCAPE||k==SDLK_F6){active_=false;return;}
    if(k>=SDLK_1&&k<=SDLK_4){tab_=int(k-SDLK_1);message_.clear();return;}
    if(k==SDLK_g){viewer_.enableGhost(!viewer_.ghostEnabled());message_=viewer_.ghostEnabled()?"Ghost race ON: restart for a full run":"Ghost race OFF";return;}
    if(tab_==0){
        const int count=(int)viewer_.levelCount();
        if(k==SDLK_e){edit_=!edit_;connect_=-1;}
        if(k==SDLK_F2){world_.style=(world_.style+1)%3;message_="Style changed; S saves";}
        if(k==SDLK_s)save();
        if(k==SDLK_LEFTBRACKET&&count)level_=(level_+count-1)%count;
        if(k==SDLK_RIGHTBRACKET&&count)level_=(level_+1)%count;
        if(edit_&&k==SDLK_a&&count&&world_.nodes.size()<256){const int old=node_;world_.nodes.push_back({(int)world_.nodes.size()%12*2,(int)world_.nodes.size()/12*2,viewer_.levelPath(level_),false});node_=(int)world_.nodes.size()-1;if(node_>0&&world_.style==0)world_.connect(old,node_);}
        if(world_.nodes.empty())return;
        node_=std::clamp(node_,0,(int)world_.nodes.size()-1);
        if(k==SDLK_TAB){node_=(node_+1)%(int)world_.nodes.size();return;}
        if(edit_){
            auto& n=world_.nodes[node_];
            if(k==SDLK_LEFT)n.x=std::max(0,n.x-1);if(k==SDLK_RIGHT)n.x=std::min(24,n.x+1);
            if(k==SDLK_UP)n.y=std::max(0,n.y-1);if(k==SDLK_DOWN)n.y=std::min(9,n.y+1);
            if(k==SDLK_c){if(connect_<0){connect_=node_;message_="Tab to destination, then C";}else{world_.connect(connect_,node_);connect_=-1;message_="Path connected";}}
            if(k==SDLK_RETURN&&count){n.level=viewer_.levelPath(level_);message_="Level assigned";}
            if(k==SDLK_DELETE){world_.erase(node_);node_=std::max(0,node_-1);connect_=-1;}
        }else{
            if(k==SDLK_LEFT)node_=world_.neighbor(node_,-1,0);if(k==SDLK_RIGHT)node_=world_.neighbor(node_,1,0);
            if(k==SDLK_UP)node_=world_.neighbor(node_,0,-1);if(k==SDLK_DOWN)node_=world_.neighbor(node_,0,1);
            if(k==SDLK_RETURN||k==SDLK_z){
                if(!world_.unlocked(node_)){message_="Clear a connected stage first";return;}
                const auto& path=world_.nodes[node_].level;
                for(size_t i=0;i<viewer_.levelCount();++i)if(viewer_.levelPath(i)==path){launch_=(int)i;runNode_=node_;active_=false;return;}
                message_="Stage missing: reassign it in Edit mode";
            }
        }
    }else if(tab_==1){
        if(k==SDLK_LEFT)cursor_.x=std::max(8.0f,cursor_.x-16);if(k==SDLK_RIGHT)cursor_.x=std::min(float(viewer_.level().widthTiles*16-8),cursor_.x+16);
        if(k==SDLK_UP)cursor_.y=std::max(16.0f,cursor_.y-16);if(k==SDLK_DOWN)cursor_.y=std::min(float(viewer_.level().heightTiles*16-16),cursor_.y+16);
        if(k==SDLK_RETURN){if(draft_.points.size()<256){draft_.points.push_back(cursor_);message_="Point added";}}
        if(k==SDLK_BACKSPACE&&!draft_.points.empty())draft_.points.pop_back();
        if(k==SDLK_l)draft_.loop=!draft_.loop;
        if(k==SDLK_MINUS)draft_.speed=std::max(.1f,draft_.speed-.1f);if(k==SDLK_EQUALS)draft_.speed=std::min(8.0f,draft_.speed+.1f);
        if(k==SDLK_s){
            if(draft_.points.size()<2){message_="Add at least two points";return;}
            auto& j=viewer_.levelData()["MVRTracks"];if(!j.is_array())j=nlohmann::json::array();j.push_back(draft_.json());viewer_.objectsChanged();draft_.points.clear();message_="Track added. Save level in editor to keep it.";
        }
        if(k==SDLK_DELETE){auto& j=viewer_.levelData()["MVRTracks"];if(j.is_array()&&!j.empty()){j.erase(j.size()-1);viewer_.objectsChanged();message_="Last track removed. Save level in editor.";}}
    }else if(tab_==2){
        if(k==SDLK_TAB){galleryKind_=(galleryKind_+1)%2;gallery_=0;previewIndex_=-1;}
        const int count=galleryKind_?(int)styles_.size():(int)enemies_.size();
        if(count){if(k==SDLK_DOWN||k==SDLK_RIGHT)gallery_=(gallery_+1)%count;if(k==SDLK_UP||k==SDLK_LEFT)gallery_=(gallery_+count-1)%count;}
    }else{
        if(k==SDLK_UP||k==SDLK_LEFT)character_=(character_+2)%3;if(k==SDLK_DOWN||k==SDLK_RIGHT)character_=(character_+1)%3;
        if(k==SDLK_RETURN||k==SDLK_z){message_=viewer_.setRoadmapCharacter(character_)?"Character selected":"Required costume art is missing from your data";}
    }
}
bool RoadmapHub::cleared(){
    if(runNode_<0)return false;
    if(runNode_<(int)world_.nodes.size()){world_.nodes[runNode_].cleared=true;node_=runNode_;save();}
    runNode_=-1;active_=true;tab_=0;return true;
}
void RoadmapHub::draw(SDL_Renderer* r,const UiSkin& skin){
    if(!active_)return;
    skin.panel(r,{4,4,408,232},PanelStyle::Navy,0xF0101828);
    skin.text(r,"REVIVAL WORKSHOP",12,10,UiColor::TextFocus);
    skin.text(r,"1 Worlds  2 Tracks  3 Gallery  4 Characters",12,27);
    skin.text(r,viewer_.ghostEnabled()?"G: Ghost ON":"G: Ghost OFF",282,10);
    auto text=[&](const std::string& s,int y){skin.text(r,s,12,y);};
    if(tab_==0){
        static const char* names[]={"SMB1","SMB3","SMW"};text(std::string(names[world_.style])+" world / "+(edit_?"EDIT":"PLAY")+"  E: toggle  F2: style  S: save",45);
        const SDL_Color backgrounds[]={{45,90,155,255},{175,130,55,255},{55,140,90,255}};
        const auto c=backgrounds[world_.style];SDL_SetRenderDrawColor(r,c.r,c.g,c.b,255);SDL_Rect bg{12,64,392,126};SDL_RenderFillRect(r,&bg);
        auto pos=[](const roadmap::WorldNode& n){return SDL_Point{22+n.x*15,74+n.y*12};};
        SDL_SetRenderDrawColor(r,245,220,145,255);for(auto [a,b]:world_.links){auto p=pos(world_.nodes[a]),q=pos(world_.nodes[b]);SDL_RenderDrawLine(r,p.x,p.y,q.x,q.y);}
        for(int i=0;i<(int)world_.nodes.size();++i){auto p=pos(world_.nodes[i]);SDL_Rect n{p.x-4,p.y-4,9,9};SDL_SetRenderDrawColor(r,world_.nodes[i].cleared?70:world_.unlocked(i)?245:90,world_.nodes[i].cleared?240:190,world_.nodes[i].cleared?100:70,255);SDL_RenderFillRect(r,&n);if(i==node_){SDL_SetRenderDrawColor(r,255,255,255,255);SDL_Rect box{p.x-6,p.y-6,13,13};SDL_RenderDrawRect(r,&box);}}
        if(edit_){text("A: add  Tab: node  Arrows: move  C: connect",194);text("[ ]: stage  Enter: assign  Delete: remove",207);}
        else{text(world_.nodes.empty()?"E then A adds your first stage":"Arrows: follow paths  Enter: play  Tab: inspect",194);}
        std::string label;if(edit_&&viewer_.levelCount())label=viewer_.levelLabel(level_);else if(!world_.nodes.empty())label=std::filesystem::path(world_.nodes[node_].level).stem().string();
        if(!label.empty())skin.text(r,label.substr(0,48),12,edit_?219:207);
    }else if(tab_==1){
        text("TRACK EDITOR / current stage (Revival extension)",46);
        const int x=(int)cursor_.x,y=(int)cursor_.y;
        text("Cursor: "+std::to_string(x)+", "+std::to_string(y)+"  Points: "+std::to_string(draft_.points.size()),66);
        text(std::string("Route: ")+(draft_.loop?"Loop":"Ping-pong")+" / Speed: "+std::to_string(draft_.speed).substr(0,4),82);
        SDL_SetRenderDrawColor(r,230,190,80,255);
        auto dot=[&](roadmap::Point p){return SDL_Point{24+(int)(p.x*360/std::max(16,viewer_.level().widthTiles*16)),104+(int)(p.y*65/std::max(16,viewer_.level().heightTiles*16))};};
        for(size_t i=1;i<draft_.points.size();++i){auto p=dot(draft_.points[i-1]),q=dot(draft_.points[i]);SDL_RenderDrawLine(r,p.x,p.y,q.x,q.y);}
        auto p=dot(cursor_);SDL_Rect marker{p.x-2,p.y-2,5,5};SDL_RenderFillRect(r,&marker);
        text("Arrows: move  Enter: point  Backspace: undo",178);
        text("L: loop  -/+: speed  S: add track",192);
        text("Delete: remove last track. Then save level.",206);
    }else if(tab_==2){
        text(galleryKind_?"STYLE GALLERY / Tab: enemies":"ENEMY GALLERY / Tab: styles",46);
        const int count=galleryKind_?(int)styles_.size():(int)enemies_.size();
        if(count){
            const std::string label=galleryKind_?styles_[gallery_]:enemies_[gallery_].name;text(label,66);text(std::to_string(gallery_+1)+" / "+std::to_string(count)+" / Arrows to browse",84);
            if(galleryKind_){
                if(!preview_)preview_=SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA8888,SDL_TEXTUREACCESS_TARGET,416,240);
                if(preview_&&previewIndex_!=gallery_){
                    if(!galleryViewer_)galleryViewer_=std::make_unique<LevelViewer>(r,dataDirs_);
                    const auto themes=galleryViewer_->previewThemes(styles_[gallery_]);
                    if(!themes.empty()&&galleryViewer_->renderPreview(styles_[gallery_],themes.front(),preview_))previewIndex_=gallery_;
                }
                if(preview_&&previewIndex_==gallery_){SDL_Rect d{112,101,192,111};SDL_RenderCopy(r,preview_,nullptr,&d);}
            }else{
                const auto& e=enemies_[gallery_];if(SDL_Texture* t=skin.textures().get("DesignPalette")){SDL_Rect src{(e.icon%16)*32,(e.icon/16)*32,32,32},dst{176,108,64,64};SDL_RenderCopy(r,t,&src,&dst);}
                text("Type "+std::to_string(e.type)+" / "+(objectStatus(e.type)==ObjectStatus::Done?"Implemented (accuracy unverified)":"Unfinished or partial"),190);
            }
        }
    }else{
        static const char* names[]={"Mario","Wario","Yoshi"};
        text("CHARACTERS / Revival abilities",46);
        for(int i=0;i<3;++i)skin.text(r,std::string(i==character_?"> ":"  ")+names[i]+(viewer_.roadmapCharacter()==i?" (selected)":""),24,76+i*21,i==character_?UiColor::TextFocus:UiColor::Text);
        text("Wario: Run + Down on ground shoulder-charges",151);
        text("Yoshi: hold Jump to flutter; Run to eat ahead",166);
        text("Uses supplied Wario/Yoshi costume art.",184);
        text("Arrows: choose  Enter: select",202);
    }
    if(!message_.empty())skin.text(r,message_.substr(0,51),12,tab_==0?57:220,UiColor::TextFocus);
}
}
