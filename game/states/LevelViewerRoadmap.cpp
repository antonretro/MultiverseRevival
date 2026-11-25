#include "game/states/LevelViewer.h"
#include "engine/platform/Window.h"
#include <SDL.h>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace mvr {
// All behavior here is a Revival addition to neoarc's roadmap, not recovered
// original code. File formats are deliberately namespaced MVR*.
static std::string ghostPath(const std::string& key) {
    char* p=SDL_GetPrefPath("MultiverseRevival","MultiverseRevival");
    if(!p)return {};
    std::filesystem::path dir=std::filesystem::path(p)/"Ghosts";SDL_free(p);
    std::error_code ec;std::filesystem::create_directories(dir,ec);if(ec)return {};
    uint64_t hash=14695981039346656037ull;for(unsigned char c:key){hash^=c;hash*=1099511628211ull;}
    std::ostringstream name;name<<std::hex<<hash;return(dir/(name.str()+".json")).string();
}
void LevelViewer::resetRoadmap() {
    tracks_.clear();trackRider_=-1;flutterTicks_=0;roadmapPrevRun_=false;
    if(auto it=level_.raw.find("MVRTracks");it!=level_.raw.end()&&it->is_array())for(auto& j:*it)try{tracks_.push_back(roadmap::Track::load(j));}catch(const std::exception& e){SDL_Log("Track ignored: %s",e.what());}
    ghost_.reset();ghost_.best.clear();ghostFinished_=false;
    ghostKey_=level_.path+"|"+std::to_string(stage_)+"|"+level_.raw.dump()+"|"+std::to_string(roadmapCharacter_)+"|spawn="+std::to_string(spawnX_)+","+std::to_string(spawnY_);
    if(ghost_.enabled)try{std::ifstream f(ghostPath(ghostKey_));if(f){nlohmann::json j;f>>j;if(j.value("Level",std::string())==ghostKey_)ghost_.load(j);}}catch(const std::exception& e){SDL_Log("Ghost ignored: %s",e.what());}
}
void LevelViewer::enableGhost(bool enabled){ghost_.enabled=enabled;resetRoadmap();}
bool LevelViewer::setRoadmapCharacter(int character) {
    character=std::clamp(character,0,2);
    std::array<costume::Sheet,2> sheets;
    if(character){
        const int id=character==1?16:13;
        if(!costume::load(dataDirs_,id,sheets[0]))return false;
        const int mirrored=costume::sheetFor(id,true);
        if(mirrored!=id)costume::load(dataDirs_,mirrored,sheets[1]);
    }
    // Wario / Yoshi wear their costume art at both sizes: the box is their drawn height (head top to feet), so a
    // bonk and a ceiling meet the sprite's head (before, a small Wario had the 16 px Mario box under a taller body).
    float boxH=0,crouchH=0;
    if(character&&!sheets[0].sheet.frames.empty()){
        boxH=costume::headHeight(sheets[0].sheet,costume::animationFor("Idle"));
        crouchH=costume::headHeight(sheets[0].sheet,costume::animationFor("Crouch"));
    }
    player_.setCharacterHeight(boxH>=8?boxH:0.0f);
    player_.setCrouchHeights(crouchH>=6&&crouchH<boxH?std::min(crouchH,16.0f):0.0f,crouchH>=6&&crouchH<boxH?crouchH:0.0f);
    if(!character)fitBoxToSprites();
    characterSheets_=std::move(sheets);
    roadmapCharacter_=character;flutterTicks_=0;resetRoadmap();return true;
}
void LevelViewer::finishGhost() {
    if(ghostFinished_)return;ghostFinished_=true;
    if(!ghost_.finish())return;
    try{const std::string p=ghostPath(ghostKey_);if(p.empty())return;auto j=ghost_.json();j["Level"]=ghostKey_;std::ofstream f(p+".tmp");f<<j.dump();f.close();if(!f)throw std::runtime_error("Cannot save ghost");std::error_code ec;std::filesystem::copy_file(p+".tmp",p,std::filesystem::copy_options::overwrite_existing,ec);if(ec)SDL_Log("Ghost save: %s",ec.message().c_str());std::filesystem::remove(p+".tmp",ec);}catch(const std::exception& e){SDL_Log("Ghost save: %s",e.what());}
}
void LevelViewer::updateRoadmap() {
    if(dyingTicks_>0)return;
    const bool wasGround=player_.onGround();
    if(roadmapCharacter_==2){
        if(wasGround||player_.inWater())flutterTicks_=0;
        else if(input_.jump&&player_.vy()>0&&flutterTicks_<30){player_.push(player_.vx(),-.6f);++flutterTicks_;}
        if(input_.run&&!roadmapPrevRun_){for(Enemy& e:enemies_)if(e.active()&&e.harmful()&&!e.fireproof()&&e.stompable()&&std::abs(e.y()-player_.y())<20&&(e.x()-player_.x())*player_.facing()>0&&(e.x()-player_.x())*player_.facing()<40){e.remove();score_+=100;break;}}
    }
    if(roadmapCharacter_==1 && input_.run&&input_.down&&wasGround){
        player_.slide(player_.facing()*3.2f);
        for(Enemy& e:enemies_)if(e.active()&&e.harmful()&&!e.fireproof()&&std::abs(e.x()-player_.x())<24&&std::abs(e.y()-player_.y())<24)e.knockAway(player_.x());
    }
    roadmapPrevRun_=input_.run;
    const float oldFeet=prevPY_;
    for(size_t i=0;i<tracks_.size();++i){
        auto& t=tracks_[i];const auto before=t.position();t.tick();const auto after=t.position();
        const bool over=player_.x()+Player::kHalfWidth>before.x-t.width/2&&player_.x()-Player::kHalfWidth<before.x+t.width/2;
        if((trackRider_==(int)i&&over&&player_.vy()>=0)||(trackRider_<0&&over&&player_.vy()>=0&&oldFeet<=before.y+1&&player_.y()>=after.y)){
            const float dx=after.x-before.x,dy=after.y-player_.y();
            auto free=[&](float px,float py){for(int ty=(int)std::floor((py-player_.height())/16);ty<=(int)std::floor((py-.01f)/16);++ty)for(int tx=(int)std::floor((px-Player::kHalfWidth)/16);tx<=(int)std::floor((px+Player::kHalfWidth-.01f)/16);++tx)if(collisionAt(tx,ty)==TileCollision::Solid)return false;return true;};
            if(free(player_.x()+dx,player_.y()+dy)){player_.shift(dx,0);player_.standOn(after.y);trackRider_=(int)i;}else trackRider_=-1;
        }else if(trackRider_==(int)i)trackRider_=-1;
    }
    if(!ghostFinished_)ghost_.record({player_.x(),player_.y(),player_.height(),stage_,player_.facing()});
}
void LevelViewer::drawRoadmap(int cx,int cy) {
    for(const auto& t:tracks_){
        SDL_SetRenderDrawColor(renderer_,145,145,160,255);
        for(size_t i=1;i<t.points.size();++i)SDL_RenderDrawLine(renderer_,(int)t.points[i-1].x-cx,(int)t.points[i-1].y-cy,(int)t.points[i].x-cx,(int)t.points[i].y-cy);
        if(t.loop)SDL_RenderDrawLine(renderer_,(int)t.points.back().x-cx,(int)t.points.back().y-cy,(int)t.points.front().x-cx,(int)t.points.front().y-cy);
        noteFallback("STANDIN","Track platform: gold bar drawn by us (roadmap extension)");
        auto p=t.position();SDL_Rect r{(int)(p.x-t.width/2)-cx,(int)p.y-cy,(int)t.width,7};SDL_SetRenderDrawColor(renderer_,220,175,65,255);SDL_RenderFillRect(renderer_,&r);
    }
    if(playing_)if(const auto* f=ghost_.frame();f&&f->stage==stage_){
        SDL_SetRenderDrawBlendMode(renderer_,SDL_BLENDMODE_BLEND);SDL_SetRenderDrawColor(renderer_,100,225,255,110);
        SDL_Rect r{(int)f->x-6-cx,(int)(f->y-f->height)-cy,12,(int)f->height};SDL_RenderFillRect(renderer_,&r);SDL_SetRenderDrawColor(renderer_,200,255,255,180);SDL_RenderDrawRect(renderer_,&r);SDL_SetRenderDrawBlendMode(renderer_,SDL_BLENDMODE_NONE);
    }
}
}
