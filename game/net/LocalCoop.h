#pragma once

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
    Player partner;
    int leader = 0, bubble = 0, grace = 0;
    std::array<bool,2> held{};
    void spawnBeside(LevelViewer& v) {
        const auto& p = v.player_;
        partner = p;
        partner.setBig(false);
        float x = p.x();
        for (float dx : {18.f,-18.f}) {
            const float candidate = p.x()+dx;
            if (candidate < 8 || candidate > v.level_.widthTiles*16-8) continue;
            bool clear = true;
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
    void transfer(LevelViewer& v) {
        v.dropCarry();
        v.clearForm();
        v.player_ = partner;
        v.prevPX_ = partner.x();
        v.prevPY_ = partner.y();
        v.dyingTicks_ = 0;
        v.deathReported_ = false;
        v.invincibleTicks_ = 90;
        leader = 1-leader;
        bubble = 1;
    }

public:
    enum Outcome { Playing, Win, Lost };
    void start(LevelViewer& v) {
        held = {};
        leader = 0;
        spawnBeside(v);
    }
    const Player& companion() const { return partner; }
    int inBubble() const { return bubble ? 1-leader : -1; }
    Outcome tick(LevelViewer& v, const std::array<PlayerInput,2>& input, std::array<bool,2> request) {
        const int other = 1-leader;
        const auto& p = input[other];
        const auto previous = held;
        held = request;
        v.setTestInput(input[leader]);
        if (v.dialogueBlocking() && (input[leader].jump || p.jump)) v.advanceDialogue();
        v.tick();
        const auto event = v.takeEvent();
        if (event==LevelViewer::Event::Cleared || v.goalSequenceRunning()) return Win;
        if (event==LevelViewer::Event::TimeUp) return Lost;
        const bool down = v.dyingTicks_>0 || event==LevelViewer::Event::Died || event==LevelViewer::Event::GameOver;
        if (down && bubble) return Lost;
        if (!down && v.dialogueBlocking()) return Playing;
        if (!down && (v.pipeEnterTicks_ || v.pipeExitTicks_)) { bubble=1; return Playing; }
        if (bubble) {
            ++bubble;
            if (v.player_.onGround() && (bubble>=90 || (bubble>12 && p.jump))) spawnBeside(v);
            return Playing;
        }

        const float prevY = partner.y();
        partner.tick(p,[&](int tx,int ty){return v.collisionFor(tx,ty,v.kMoverPlayer);},v.stageGravity_);
        const float half = partner.halfWidth();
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
            if (down) return Lost;
            bubble=1;
            return Playing;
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
        if (v.flagX_>=0 && std::fabs(x-v.flagX_)<half+1 && (!v.flagCanJumpOver_ || y>v.flagBaseY_-160) && v.goalAllowed())
            return Win;
        if (down || (request[leader] && !previous[leader])) transfer(v);
        else if (request[other] && !previous[other]) bubble=1;
        else {
            // Keep the trailing player visible while there is room for both.
            const double right = x - sl.worldW*.72;
            if (!v.autoScrollRight_ && right>v.camX_ && v.playerX()>v.camX_+32)
                v.panCamera(std::min<double>(right,v.playerX()-32),v.camY_);
            if (x>v.camX_+sl.worldW-half) partner.setFeetX(float(v.camX_)+sl.worldW-half);
        }
        return Playing;
    }

    void draw(LevelViewer& v, SDL_Renderer* r) const {
        const int cx=int(std::lround(v.camX_)), cy=int(std::lround(v.camY_));
        SDL_BlendMode blend;
        Uint8 red,green,blue,alpha;
        SDL_GetRenderDrawBlendMode(r,&blend);
        SDL_GetRenderDrawColor(r,&red,&green,&blue,&alpha);
        SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
        const float x=bubble ? v.playerX() : partner.x();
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
        const auto& sheet=partner.big() && !bubble && !v.marioBig_.frames.empty()?v.marioBig_:v.mario_;
        if (auto* tex=v.textures_->get(sheet.image)) {
            auto* anim=sheet.animation(bubble || !partner.onGround()?"Jump":std::fabs(partner.vx())>.1f?"Walk":"Idle");
            if (!anim || anim->frames.empty()) anim=sheet.animation("Idle");
            int frame=0;
            if (anim && !anim->frames.empty()) frame=anim->frames[(v.tick_/std::max(1,anim->delay))%anim->frames.size()];
            Uint8 tr,tg,tb;
            SDL_GetTextureColorMod(tex,&tr,&tg,&tb);
            if (!leader) SDL_SetTextureColorMod(tex,115,220,255);
            v.drawFrame(&sheet,tex,frame,x,y,cx,cy,partner.facing()<0);
            SDL_SetTextureColorMod(tex,tr,tg,tb);
        }
        auto marker=[&](int id,int px,int py) {
            for (int d=4;d>=0;--d) {
                if (d==4) SDL_SetRenderDrawColor(r,18,29,51,255);
                else SDL_SetRenderDrawColor(r,id?98:255,id?207:128,id?255:108,255);
                SDL_RenderDrawLine(r,px-d,py-d,px+d,py-d);
            }
        };
        marker(leader,int(std::lround(v.playerX()))-cx,int(std::lround(v.playerY()-v.playerHeight()))-cy-3);
        marker(1-leader,bx,by-(bubble?16:int(partner.height())-5));
        SDL_SetRenderDrawColor(r,red,green,blue,alpha);
        SDL_SetRenderDrawBlendMode(r,blend);
    }
};
} // namespace mvr
