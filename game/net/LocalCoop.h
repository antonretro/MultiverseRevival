#pragma once
#include <SDL.h>
#include <map>
#include "game/player/Character.h"

#include "game/states/LevelViewer.h"
#include "engine/platform/Screen.h"
#include "engine/audio/Audio.h"
#include <array>
#include <cmath>

namespace mvr {

// The viewer advances the stage and camera exactly once. The companion uses the
// same terrain and live object lists. Player numbers stay tied to the devices
// even when the camera changes hands during a rescue.
class LocalCoop {
    struct Member { Player body; int bubble=0, grace=0; };
    std::array<Member,4> members{};
    int leader=0, count=2;
    std::array<bool,4> held{};
    void spawnBeside(LevelViewer& v,int id) {
        auto& [partner,bubble,grace]=members[id];
        const auto& p = v.player_;
        partner = p;
        partner.setBig(false);
        float x = p.x();
        for (float dx : {18.f,-18.f,36.f,-36.f,54.f,-54.f}) {
            const float candidate = p.x()+dx;
            if (candidate < 8 || candidate > v.level_.widthTiles*16-8) continue;
            bool clear = true;
            for(int i=0;i<count;++i)
                if(i!=id && i!=leader && !members[i].bubble && std::fabs(members[i].body.x()-candidate)<16) clear=false;
            for (float edge : {-partner.halfWidth(),partner.halfWidth()})
                for (float y : {p.y()-1,p.y()-partner.height()+1})
                    if (v.collisionFor(int((candidate+edge)/16),int(y/16),v.kMoverPlayer)==TileCollision::Solid)
                        clear = false;
            const auto below=v.collisionFor(int(candidate/16),int((p.y()+1)/16),v.kMoverPlayer);
            if (clear && (below==TileCollision::Solid || below==TileCollision::SemiSolid)) {
                x = candidate;
                break;
            }
        }
        partner.spawn(x,p.y());
        bubble = 0;
        grace = 60;
    }
    void transfer(LevelViewer& v,int id) {
        auto& partner=members[id].body;
        v.dropCarry();
        v.clearForm();
        v.player_ = partner;
        v.prevPX_ = partner.x();
        v.prevPY_ = partner.y();
        v.dyingTicks_ = 0;
        v.deathReported_ = false;
        v.invincibleTicks_ = 90;
        members[leader].bubble=1;
        leader=id;
    }

    // Appearance is independent of the active physics player, including after
    // a bubble rescue. Resolve only local sheet IDs, never a path from a peer.
    struct Look {
        SpriteSheet small,big;
        std::array<costume::Sheet,2> costumeSheets{};
        std::map<int,SpriteSheet> forms;
        bool custom=false,missing=false;
    };
    std::map<int,Look> looks;
    std::array<int,4> ids{0,1,3,2};
    uint64_t generation=0;
    void refresh(LevelViewer& v) {
        if(generation!=v.texturesGen_) { looks.clear(); generation=v.texturesGen_; }
    }
    Look& lookFor(LevelViewer& v,int id) {
        refresh(v);
        auto [it,added]=looks.try_emplace(id);
        auto& art=it->second;
        if(!added) return art;
        if(id>=10000 && id<=10000+costume::kOursLast) {
            const int n=id-10000;
            if(costume::load(v.dataDirs_,n,art.costumeSheets[0])) {
                art.small=art.costumeSheets[0].sheet;
                art.custom=true;
                int alt=costume::sheetFor(n,true);
                if(alt!=n) costume::load(v.dataDirs_,alt,art.costumeSheets[1]);
            }
        } else if(id>=0 && id<character::kCount) {
            const auto* name=character::kNames[id];
            art.small=v.loadCharacterSheet("MarioSmall",name);
            art.big=v.loadCharacterSheet("MarioBig",name);
        }
        art.missing=art.small.frames.empty() || !v.textures_->get(art.small.image);
        if(id>0 && id<character::kCount && !art.missing) {
            const auto& basic=lookFor(v,0);
            if(art.small.image==basic.small.image) art.missing=true;
        }
        if(art.missing) {
            art.custom=false;
            art.small=v.mario_;
            art.big=v.marioBig_;
        }
        if(art.big.frames.empty()) art.big=art.small;
        return art;
    }
public:
    void clearLooks() { looks.clear(); }
    static std::string heroName(int id) {
        if(id>=10000 && id<=10000+costume::kOursLast) return costume::name(id-10000);
        return id>=0 && id<character::kCount?character::displayName(character::kNames[id]):"Player";
    }
    bool available(LevelViewer& v,int id) { return !lookFor(v,id).missing; }
    void choose(const std::array<int,4>& selected) { ids=selected; }
    SDL_Texture* portrait(LevelViewer& v,int id,SDL_Rect& src) {
        const auto& s=lookFor(v,id).small;
        if(s.frames.empty()) return nullptr;
        const auto* idle=s.animation("Idle");
        int index=idle && !idle->frames.empty()?idle->frames.front():0;
        if(index<0 || index>=int(s.frames.size())) return nullptr;
        const auto& f=s.frames[index];
        src={f.x,f.y,f.w,f.h};
        return v.textures_->get(s.image);
    }
    void render(LevelViewer& v,int slot=-1) {
        const int id=ids[slot<0?leader:slot];
        auto& art=lookFor(v,id);
        // Save and restore the single-player renderer's sheets. No setCharacter()
        // here: that also changes the character-specific hitbox and jump rules.
        if(art.custom) {
            const int prior=v.roadmapCharacter_;
            std::swap(v.characterSheets_,art.costumeSheets);
            v.roadmapCharacter_=1;
            v.render(1.0);
            v.roadmapCharacter_=prior;
            std::swap(v.characterSheets_,art.costumeSheets);
            return;
        }
        SpriteSheet* form=nullptr;
        const int f=int(v.form_);
        if(f && !art.missing && id>=0 && id<character::kCount) {
            v.formSheet();
            auto [it,added]=art.forms.try_emplace(f);
            if(added) it->second=v.loadCharacterSheet(powerup::sheetName(v.form_),character::kNames[id]);
            if(!it->second.frames.empty()) form=&it->second;
        }
        auto change=[&] {
            std::swap(v.mario_,art.small);
            std::swap(v.marioBig_,art.big);
            if(form) std::swap(v.formSheets_[f],*form);
        };
        change();
        v.render(1.0);
        change();
    }
    enum Outcome { Playing, Win, Lost };
    void start(LevelViewer& v,int size=2) {
        held = {};
        leader = 0;
        count=std::clamp(size,2,4);
        for(auto& m:members) m.bubble=1;
        members[0].bubble=0;
        for(int i=1;i<count;++i) spawnBeside(v,i);
    }
    const Player& companion() const { return members[1-leader].body; } // two-player tests
    int inBubble() const {
        for(int i=0;i<count;++i) if(members[i].bubble) return i;
        return -1;
    }
    int cameraPlayer() const { return leader; }
    std::string rules(const LevelViewer& v) const { return v.themeSettings_.raw().dump(); }
    uint32_t check(const LevelViewer& v) const {
        uint32_t hash=2166136261u;
        auto mix=[&](int x){hash=(hash^uint32_t(x))*16777619u;};
        mix(leader); mix(v.timeLeft()); mix(v.coins_); mix(v.score_);
        for(int i=0;i<count;++i) {
            const auto& p=player(v,i);
            mix(members[i].bubble);
            if(!bubbled(i)) { mix(int(std::lround(p.x()*16))); mix(int(std::lround(p.y()*16))); mix(p.big()); }
        }
        return hash;
    }
    bool bubbled(int id) const { return members[id].bubble!=0; }
    const Player& player(const LevelViewer& v,int id) const { return id==leader?v.player():members[id].body; }
    Outcome tick(LevelViewer& v,const std::array<PlayerInput,2>& input,std::array<bool,2> request) {
        return advance(v,{input[0],input[1]},{request[0],request[1]});
    }
    Outcome advance(LevelViewer& v,const std::array<PlayerInput,4>& input,std::array<bool,4> request) {
        const auto previous=held;
        held=request;
        v.setTestInput(input[leader]);
        if (v.dialogueBlocking() && std::any_of(input.begin(),input.begin()+count,[](auto& p){return p.jump;})) v.advanceDialogue();
        v.tick();
        const auto event = v.takeEvent();
        if (event==LevelViewer::Event::Cleared || v.goalSequenceRunning()) return Win;
        if (event==LevelViewer::Event::TimeUp) return Lost;
        const bool down = v.dyingTicks_>0 || event==LevelViewer::Event::Died || event==LevelViewer::Event::GameOver;
        if (!down && v.dialogueBlocking()) return Playing;
        if (!down && (v.pipeEnterTicks_ || v.pipeExitTicks_)) {
            for(int i=0;i<count;++i) if(i!=leader) members[i].bubble=1;
            return Playing;
        }
        int survivor=-1;
        for(int i=0;i<count;++i) if(i!=leader) {
            if(down && members[i].bubble) continue;
            if(stepMember(v,i,input[i],request[i] && !previous[i])) return Win;
            if(!members[i].bubble && survivor<0) survivor=i;
        }
        if(down && survivor<0) return Lost;
        if(survivor>=0 && (down || (request[leader] && !previous[leader]))) transfer(v,survivor);
        return Playing;
    }
private:
    bool stepMember(LevelViewer& v,int id,const PlayerInput& p,bool request) {
        auto& [partner,bubble,grace]=members[id];
        if (bubble) {
            ++bubble;
            if (v.player_.onGround() && (bubble>=90 || (bubble>12 && p.jump))) spawnBeside(v,id);
            return false;
        }

        const float prevX = partner.x(), prevY = partner.y();
        partner.tick(p,[&](int tx,int ty){return v.collisionFor(tx,ty,v.kMoverPlayer);},v.stageGravity_);
        const float half = partner.halfWidth();
        if (v.flagX_>=0 && !v.flagCanJumpOver_) {
            const float wx = goalseq::poleWallX(prevX,partner.x(),partner.y(),half,v.flagX_,v.flagBaseY_-goalseq::kPoleHeight);
            if (wx!=partner.x()) {
                if ((wx<partner.x())==(partner.vx()>0)) partner.slide(0.f);
                partner.setFeetX(wx);
            }
        }
        partner.setFeetX(std::clamp(partner.x(),half,std::max(half,v.level_.widthTiles*16.f-half)));
        const float x=partner.x(), y=partner.y();
        const auto& sl=screenLayout();
        const bool fell = y>v.level_.heightTiles*16+24 || x<v.camX_-12 || y>v.camY_+sl.worldH+24;
        bool hit = false;
        if (grace>0) --grace;
        for (int tx,ty;partner.takeHeadHit(tx,ty);) v.hitBlock(tx,ty);
        for (auto& e : v.enemies_) {
            if (!e.active() || !e.harmful() || e.held() || e.bubbled() || e.frozen()) continue;
            if (std::fabs(e.x()-x)>=e.halfWidth()+half || y<=e.y()-e.height() || y-partner.height()>=e.y()) continue;
            if (prevY<=e.y()-e.height()+3 && partner.vy()>=0 && e.stomp(x)) {
                partner.bounce(p.jump);
                v.score_+=100;
            } else if (!grace) hit=true;
        }
        if (hit && partner.big()) {
            partner.setBig(false);
            grace=90;
            hit=false;
        }
        if (fell || hit) {
            bubble=1;
            return false;
        }
        for (auto& it : v.items_) {
            if (!it.collectable()) continue;
            if (std::fabs(it.x()-x)>=half+7 || it.y()<=y-partner.height() || it.y()-14>=y) continue;
            if (it.kind()==Item::Kind::Mushroom) {
                it.collect();
                partner.setBig(true);
                v.score_+=1000;
                playSE("PowerUp");
                continue;
            }
            if (it.kind()==Item::Kind::Key) {
                it.collect();
                ++v.keys_;
                ++v.cc_.keys;
                playSE("DoorKey");
                continue;
            }
            if (it.kind()!=Item::Kind::Coin || (v.pSwitchTicks_>0 && it.type()!=2024)) continue;
            if (it.type()==2024) {
                const int id=v.keyIdOf(it);
                it.popUp();
                v.countKeyCoin(it.x(),it.y(),id);
            } else it.collect();
            ++v.cc_.coins;
            ++v.coins_;
            v.score_+=200;
            playSE("Coin");
            if (v.coins_>=100) { v.coins_-=100; ++v.lives_; playSE("1UP"); }
        }
        if (v.flagX_>=0 && std::fabs(x-v.flagX_)<half+1 && y>v.flagBaseY_-160 && v.goalAllowed())
            return true;
        if (request) bubble=1;
        else {
            // Keep the trailing player visible while there is room for both.
            const double right = x - sl.worldW*.72;
            if (!v.autoScrollRight_ && right>v.camX_ && v.playerX()>v.camX_+32)
                v.panCamera(std::min<double>(right,v.playerX()-32),v.camY_);
            if (x>v.camX_+sl.worldW-half) partner.setFeetX(float(v.camX_)+sl.worldW-half);
        }
        return false;
    }

public:
    static SDL_Color color(int slot) {
        constexpr SDL_Color colors[]={{255,128,108,255},{98,207,255,255},{114,238,136,255},{255,211,73,255}};
        return colors[slot];
    }
    void draw(LevelViewer& v, SDL_Renderer* r) {
        for(int i=0;i<count;++i) if(i!=leader) drawMember(v,r,i,members[i].body,members[i].bubble);
    }
    // Other runners are drawn in this view but keep their own physics, camera and terrain.
    void drawRacer(LevelViewer& v,SDL_Renderer* r,int slot,const LevelViewer& other,int camera) {
        if(v.stage()!=other.stage()) return;
        leader=camera;
        drawMember(v,r,slot,other.player_,0);
    }
    static void raceLives(LevelViewer& v,int lives) {
        v.infiniteLives_=false;
        v.lives_=lives;
    }
    static bool finishLine(const LevelViewer& v) {
        if(!v.goalSequenceRunning()) return false;
        auto next=v.level_.raw.value("NextStageName",std::string{});
        if(next.empty() && v.stage_!=0 && v.mainStage_.raw.is_object()) next=v.mainStage_.raw.value("NextStageName",std::string{});
        return !v.isOwnStage(next);
    }
private:
    void drawMember(LevelViewer& v,SDL_Renderer* r,int slot,const Player& partner,int bubble) {
        const int cx=int(std::lround(v.camX_)), cy=int(std::lround(v.camY_));
        SDL_BlendMode blend;
        Uint8 red,green,blue,alpha;
        SDL_GetRenderDrawBlendMode(r,&blend);
        SDL_GetRenderDrawColor(r,&red,&green,&blue,&alpha);
        SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
        const float x=bubble ? v.playerX()+((slot-leader+count)%count-count*.5f)*28.f : partner.x();
        const float y=bubble ? v.playerY()-v.playerHeight()-17+2*std::sin(bubble*.09f) : partner.y();
        const int bx=int(std::lround(x))-cx, by=int(std::lround(y))-cy-8;
        if (bubble) {
            for (int h=-13;h<=13;++h) {
                const int dx=int(std::sqrt(169-h*h));
                SDL_SetRenderDrawColor(r,85,196,255,130);
                SDL_RenderDrawLine(r,bx-dx,by+h,bx+dx,by+h);
                SDL_SetRenderDrawColor(r,205,248,255,255);
                SDL_RenderDrawPoint(r,bx-dx,by+h);
                SDL_RenderDrawPoint(r,bx+dx,by+h);
            }
            SDL_RenderDrawLine(r,bx-7,by-8,bx-4,by-10);
        }
        auto& art=lookFor(v,ids[slot]);
        const auto& sheet=art.custom && partner.facing()<0 && !art.costumeSheets[1].sheet.frames.empty()
                          ?art.costumeSheets[1].sheet:partner.big() && !bubble?art.big:art.small;
        if (auto* tex=v.textures_->get(sheet.image)) {
            auto* anim=sheet.animation(bubble || !partner.onGround()?"Jump":std::fabs(partner.vx())>.1f?"Walk":"Idle");
            if (!anim || anim->frames.empty()) anim=sheet.animation("Idle");
            int frame=0;
            if (anim && !anim->frames.empty()) frame=anim->frames[(v.tick_/std::max(1,anim->delay))%anim->frames.size()];
            Uint8 tr,tg,tb;
            SDL_GetTextureColorMod(tex,&tr,&tg,&tb);
            const auto tint=color(slot);
            if(art.missing || ids[leader]==ids[slot]) SDL_SetTextureColorMod(tex,Uint8(155+tint.r*100/255),Uint8(155+tint.g*100/255),Uint8(155+tint.b*100/255));
            v.drawFrame(&sheet,tex,frame,x,y,cx,cy,partner.facing()<0);
            SDL_SetTextureColorMod(tex,tr,tg,tb);
        }
        auto marker=[&](int id,int px,int py) {
            for (int d=4;d>=0;--d) {
                if (d==4) SDL_SetRenderDrawColor(r,18,29,51,255);
                else { const auto c=color(id); SDL_SetRenderDrawColor(r,c.r,c.g,c.b,255); }
                SDL_RenderDrawLine(r,px-d,py-d,px+d,py-d);
            }
        };
        marker(leader,int(std::lround(v.playerX()))-cx,int(std::lround(v.playerY()-v.playerHeight()))-cy-3);
        marker(slot,bx,by-(bubble?16:int(partner.height())-5));
        SDL_SetRenderDrawColor(r,red,green,blue,alpha);
        SDL_SetRenderDrawBlendMode(r,blend);
    }
};
} // namespace mvr
