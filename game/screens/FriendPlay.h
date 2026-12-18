#pragma once

#include "game/screens/AppContext.h"
#include "game/net/LocalCoop.h"
#include "game/net/PeerHello.h"
#include "game/levels/ServerList.h"
#include "engine/platform/Screen.h"
#include "engine/platform/Vfs.h"
#include "engine/ui/Kit.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace mvr::screens {

// Local races deliberately use two independent simulations. Neither runner can
// change a block, consume an item, or advance a checkpoint in the other lane.
class FriendPlay {
    enum Page { Modes, Levels, Setup, Preview, Countdown, Race, Paused, Result };
    Page page = Modes;
    int choice = 0, action = 0, click = -1, countdown = 0;
    size_t course = 0;
    std::array<kit::FRect, 3> hits{};
    std::string message;
    SDL_Texture *art = nullptr;
    bool together = true;
    LocalCoop team;
    std::array<std::unique_ptr<LevelViewer>, 2> lanes;
    std::array<SDL_Texture*, 2> targets{};
    std::array<SDL_JoystickID, 2> pads{-1,-1};
    bool loaded = false;

    struct Practice {
        bool prior = stats::frozen();
        Practice() { stats::setFrozen(true); }
        ~Practice() { stats::setFrozen(prior); }
    };

    void release() {
        for (auto& v : lanes) v.reset();
        for (auto& t : targets) { if (t) SDL_DestroyTexture(t); t = nullptr; }
    }
    void set(Page next) {
        page = next;
        action = next == Setup && !together ? 1 : 0;
        click = -1;
        hits = {};
        message.clear();
    }
    void controllers() {
        pads = {-1,-1};
#if !defined(__3DS__) && !defined(__WII__) && !defined(__WIIU__)
        for (int i = 0; i < SDL_NumJoysticks(); ++i) {
            auto id = SDL_JoystickGetDeviceInstanceID(i);
            if (id < 0 || !SDL_GameControllerFromInstanceID(id)) continue;
            if (pads[1] == -1) pads[1] = id;
            else { pads[0] = pads[1]; pads[1] = id; break; }
        }
#endif
    }
    PlayerInput controls(int i) const {
        PlayerInput p{};
        const auto* keys = SDL_GetKeyboardState(nullptr);
        p.left = keys[i ? SDL_SCANCODE_A : SDL_SCANCODE_LEFT];
        p.right = keys[i ? SDL_SCANCODE_D : SDL_SCANCODE_RIGHT];
        p.up = keys[i ? SDL_SCANCODE_W : SDL_SCANCODE_UP];
        p.down = keys[i ? SDL_SCANCODE_S : SDL_SCANCODE_DOWN];
        p.jump = keys[i ? SDL_SCANCODE_G : SDL_SCANCODE_Z];
        p.run = keys[i ? SDL_SCANCODE_H : SDL_SCANCODE_X];
        p.spin = keys[i ? SDL_SCANCODE_J : SDL_SCANCODE_C];
        p.item = keys[i ? SDL_SCANCODE_Y : SDL_SCANCODE_V];
#if !defined(__3DS__) && !defined(__WII__) && !defined(__WIIU__)
        if (pads[i] != -1) {
            if (auto* pad = SDL_GameControllerFromInstanceID(pads[i])) {
                auto held = [&](SDL_GameControllerButton b) { return SDL_GameControllerGetButton(pad,b) != 0; };
                int x = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTX);
                int y = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTY);
                p.left |= x < -16000 || held(SDL_CONTROLLER_BUTTON_DPAD_LEFT);
                p.right |= x > 16000 || held(SDL_CONTROLLER_BUTTON_DPAD_RIGHT);
                p.up |= y < -16000 || held(SDL_CONTROLLER_BUTTON_DPAD_UP);
                p.down |= y > 16000 || held(SDL_CONTROLLER_BUTTON_DPAD_DOWN);
                p.jump |= held(SDL_CONTROLLER_BUTTON_A);
                p.run |= held(SDL_CONTROLLER_BUTTON_X) || held(SDL_CONTROLLER_BUTTON_B);
                p.spin |= held(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);
                p.item |= held(SDL_CONTROLLER_BUTTON_Y);
            }
        }
#endif
        return p;
    }
    void browse(AppContext& a) {
        release();
        std::vector<std::string> names, paths;
        for (size_t i=0;i<a.viewer.levelCount();++i) {
            names.push_back(a.viewer.levelLabel(i));
            paths.push_back(a.viewer.levelPath(i));
        }
        a.stageSelect.open(std::move(names),static_cast<int>(course));
        a.stageSelect.setSource(std::move(paths),a.thumbs.get());
        set(Levels);
    }
    bool bubbleKey(int i) const {
#if !defined(__3DS__) && !defined(__WII__) && !defined(__WIIU__)
        if (pads[i] >= 0)
            if (auto* p = SDL_GameControllerFromInstanceID(pads[i]))
                if (SDL_GameControllerGetButton(p, SDL_CONTROLLER_BUTTON_LEFTSHOULDER)) return true;
#endif
        return SDL_GetKeyboardState(nullptr)[i ? SDL_SCANCODE_T : SDL_SCANCODE_R];
    }
    void start(AppContext& a) {
        if (course >= a.viewer.levelCount()) { message = "Install a stage pack to play."; return; }
        release();
        auto* r = a.window.renderer();
        const auto& sl = screenLayout();
        Practice guard;
        try {
            for (int i = 0; i < (together ? 1 : 2); ++i) {
                auto& v = lanes[i];
                v = std::make_unique<LevelViewer>(r, a.args.dataDirs, true);
                v->setStopAtGoal(true);
                v->newGame();
                if (!v->openLevel(v->addLevelFile(a.viewer.levelPath(course))) || !v->missingStylePack().empty()) {
                    message = v->missingStylePack().empty() ? "Could not open this stage." : "Missing style: " + v->missingStylePack();
                    release();
                    return;
                }
                v->setDemo(true); // leave the title music alone
                v->setPlaying(true);
                targets[i] = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, sl.worldW, sl.worldH);
                if (!targets[i]) { release(); message = "Rendering is unavailable on this device."; return; }
            }
        } catch (const std::exception&) {
            release(); message = "Could not start this stage."; return;
        }
        if (together) team.start(*lanes[0]);
        controllers();
        set(Countdown);
        countdown = 180;
    }
    void tickRace() {
        Practice guard;
        if (together) {
            auto result = team.tick(*lanes[0], {controls(0), controls(1)}, {bubbleKey(0), bubbleKey(1)});
            if (result != LocalCoop::Playing) {
                set(Result);
                message = result == LocalCoop::Win ? "Team cleared!" : "Try again!";
            }
            return;
        }
        bool won[2]{}, lost[2]{};
        for (int i = 0; i < 2; ++i) {
            auto& v = *lanes[i];
            const auto input = controls(i);
            v.setTestInput(input);
            if (v.dialogueBlocking() && input.jump) v.advanceDialogue();
            v.tick();
            const auto event = v.takeEvent();
            won[i] = v.goalSequenceRunning() || event == LevelViewer::Event::Cleared;
            lost[i] = v.dyingTicksForTests() > 0 || event == LevelViewer::Event::Died ||
                      event == LevelViewer::Event::GameOver || event == LevelViewer::Event::TimeUp;
        }
        if (won[0] || won[1] || lost[0] || lost[1]) {
            set(Result);
            const bool first = won[0] || lost[1], second = won[1] || lost[0];
            message = first == second ? "Draw!" : first ? "Player 1 wins!" : "Player 2 wins!";
        }
    }

public:
    FriendPlay() = default;
    FriendPlay(const FriendPlay&) = delete;
    ~FriendPlay() {
        release();
        if (art) SDL_DestroyTexture(art);
    }
    bool browsing() const { return page == Levels; }
    bool inStage() const { return lanes[0] != nullptr; }
    bool racing() const { return page == Countdown || page == Race; }
    void pause() { if (racing()) set(Paused); }
    void pointer(float x, float y, bool down) {
        for (int i = 0; i < 3; ++i) if (hits[i].w && hits[i].contains(x,y)) {
            (page == Modes ? choice : action) = i;
            if (down) click = i;
        }
    }
    bool update(AppContext& a, const UiInput& in) {
        const int pressed = click;
        click = -1;
        if (page == Levels) {
            const auto event = a.stageSelect.update(in);
            if (event == StageSelectScreen::Action::Back) set(Modes);
            else if (event == StageSelectScreen::Action::Play && a.stageSelect.selected() >= 0) {
                course = static_cast<size_t>(a.stageSelect.selected());
                controllers();
                set(Setup);
            }
            return true;
        }
        if (in.cancel) {
            if (page == Modes) return false;
            if (racing()) pause();
            else if (page == Paused || page == Result || page == Setup) browse(a);
            else set(Modes);
            return true;
        }
        if (racing()) {
            auto before = pads;
            controllers();
            if (pads != before) { pause(); return true; }
            if (page == Countdown) { if (--countdown <= 0) set(Race); }
            else tickRace();
            return true;
        }
        if (page == Setup) controllers();
        int& selected = page == Modes ? choice : action;
        const int count = page == Preview ? 1 : page == Modes ? 3 : 2;
        if (in.left || in.up) selected = (selected + count - 1) % count;
        if (in.right || in.down) selected = (selected + 1) % count;
        if (pressed >= 0) selected = pressed;
        const bool confirm = in.confirm || pressed >= 0;
        if (!confirm) return true;
        if (page == Modes) {
            if (!choice) browse(a);
            else set(Preview);
        } else if (page == Preview) set(Modes);
        else if (page == Setup) { together = action == 0; start(a); }
        else if (action == 1) browse(a);
        else if (page == Paused) { controllers(); set(Countdown); countdown = 120; }
        else { set(Setup); start(a); }
        return true;
    }
    void draw(AppContext& a, SDL_Renderer* r) {
        using namespace kit;
        if (page == Levels) { a.stageSelect.draw(r,a.skin); return; }
        if (!loaded) {
            loaded = true;
            for (const auto& dir : a.logoDirs) {
                const auto file = dir / "FriendCards.png";
                if (vfs::exists(file) && (art = vfs::loadTexture(r, file.string()))) break;
            }
        }
        if (lanes[0]) {
            auto* prior = SDL_GetRenderTarget(r);
            for (int i = 0; i < 2; ++i) {
                if (lanes[i] && SDL_SetRenderTarget(r,targets[i]) == 0) {
                    lanes[i]->render(1.0);
                    if (together) team.draw(*lanes[i],r);
                }
            }
            SDL_SetRenderTarget(r,prior);
        }
        const auto cv = begin(r);
        const auto& l = look();
        const float x = cv.w/2, y = cv.h/2, w = std::min(354.f,cv.w-18);
        fill(r,{0,0,cv.w,cv.h},argb(0x071122,184));
        auto label = [&](std::string s, float cx, float cy, float size, Argb color, float width) {
            textMid(r,fit(s,size,width,Weight::Heavy),cx,cy-6,12,size,color,Align::Center,Weight::Heavy);
        };
        auto image = [&](SDL_Texture* t, const SDL_Rect* src, FRect rect) {
            SDL_FRect dst{rect.x,rect.y,rect.w,rect.h};
            if (t) SDL_RenderCopyF(r,t,src,&dst);
        };
        auto pill = [&](int i, FRect rect, const char* title, Icon glyph) {
            hits[i] = rect;
            button(r,0x772200u+i,rect,title,i==action,{false,false,i==action,false},glyph);
        };
        hits = {};
        if (lanes[0]) {
            const auto& sl = screenLayout();
            const float width = std::min((cv.w-12)/(together?1:2),(cv.h-48)*sl.worldW/sl.worldH);
            const float h = width*sl.worldH/sl.worldW;
            fill(r,{0,0,cv.w,cv.h},argb(0x0c1020));
            for (int i=0;i<(together?1:2);++i) {
                FRect box{x+(together?-width/2:i?3:-width-3),y-h/2,width,h};
                const auto tint = argb(i?0x62cfff:0xff806c);
                roundFrame(r,box.inset(-1),1,1,tint);
                image(targets[i],nullptr,box);
                if (together) {
                    label("PLAYER 1",x-42,box.y-11,7,tint,80);
                    label("PLAYER 2",x+42,box.y-11,7,argb(0x62cfff),80);
                } else label(i?"PLAYER 2":"PLAYER 1",box.cx(),box.y-11,7,tint,width);
            }
            if (racing()) {
                label(page==Countdown ? std::to_string((countdown+59)/60) : together ? "Bubble: R / T or L shoulder     Jump to return" : "First to the goal wins. One life each.",
                      x,y+h/2+14,page==Countdown ? 11 : 6,argb(0xffffff),cv.w-20);
            } else {
                panel(r,{x-94,y-32,188,64});
                label(page==Paused?"Paused":message,x,y-12,10,l.text,170);
                pill(0,{x-85,y+4,81,18},page==Paused?"Resume":together?"Retry":"Rematch",Icon::Play);
                pill(1,{x+4,y+4,81,18},"Change stage",Icon::Flag);
            }
            backButton(r,{},true);
            end(r);
            return;
        }
        const float hh = std::min(185.f,cv.h-34);
        FRect frame{x-w/2,y-hh/2+5,w,hh};
        panel(r,frame);
        const float top=frame.y, bottom=frame.b();
        label(page==Setup?"Local play":page==Preview?(choice==1?"Host a room":"Join a friend"):"Multiplayer",
              x,top+15,10,l.text,w-20);
        if (page==Modes) {
            const char* titles[]={"Local play","Host a room","Join a friend"};
            const char* detail[]={"Choose a level for co-op or a split-screen race","Online hosting is in development","Online invites are in development"};
            const float cw=(w-36)/3, ch=hh-64, side=std::min(cw-6,ch-22);
            for(int i=0;i<3;++i) {
                const bool focus=i==choice;
                FRect tile{frame.x+10+i*(cw+8),top+32-(focus?2.f:0.f),cw,ch};
                hits[i]=tile;
                roundFill(r,tile,4,focus?l.accent:l.panelAlt);
                const SDL_Rect src{i*80,0,80,80};
                const float center=tile.cx(), ty=tile.y+3;
                image(art,&src,{center-side/2,ty,side,side});
                if (!art) icon(r,i==0?Icon::Pad:i==1?Icon::Friends:Icon::Door,center,ty+side/2,25,l.text);
                label(titles[i],center,tile.b()-10,6.6f,focus?l.accentText:l.text,cw-5);
                if (focus) focusRing(r,tile.inset(-2),5);
            }
            label(detail[choice],x,bottom-14,6.3f,l.text,w-16);
        } else if (page==Setup) {
            const float row=top+hh*.26f;
            const std::string name=course<a.viewer.levelCount()?a.viewer.levelLabel(course):"No stages installed";
            label(name,x,row,8,l.text,w-24);
            const std::string system=platformLabel(localPlatform());
            label("P1   "+system+(pads[0]>=0?"   Controller 1":"   Arrow keys   /   Z jump   /   X run"),x,row+23,6,l.text,w-14);
            label("P2   "+system+(pads[1]>=0?(pads[0]>=0?"   Controller 2":"   Controller 1 or WASD + G / H"):
                  "   WASD   /   G jump   /   H run"),x,row+38,6,l.text,w-14);
            label(message.empty()?(action?"Split screen. First to the goal wins. One life each.":"One screen. Reach the goal together and rescue your partner."):message,
                  x,bottom-51,5.6f,message.empty()?l.textDim:l.warn,w-14);
            pill(0,{x-w*.43f,bottom-36,w*.43f-4,22},"Co-op",Icon::Friends);
            pill(1,{x+4,bottom-36,w*.43f-4,22},"Local race",Icon::Flag);
        } else {
            const SDL_Rect src{choice*80,0,80,80};
            image(art,&src,{x-23,top+27,46,46});
            label("Online play is in development",x,top+hh*.48f,7,l.text,w-18);
            label(choice==1?"Choose a stage and share a private room code.":"Enter a friend's code and check the required packs.",
                  x,top+hh*.58f,5.7f,l.textDim,w-18);
            label("Options > Server   /   "+serverHost(a.onlineCfg.onlineServer),x,top+hh*.70f,5.7f,l.text,w-18);
            pill(0,{x-54,bottom-32,108,19},"Back to modes",Icon::Back);
        }
        backButton(r,{},true);
        end(r);
    }
};
} // namespace mvr::screens
