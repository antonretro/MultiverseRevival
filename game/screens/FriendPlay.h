#pragma once

#include "engine/render/RenderTarget.h"
#include "engine/assets/AbilityFlag.h"
#include <filesystem>
#include "game/screens/AppContext.h"
#include "game/net/LocalCoop.h"
#include "game/net/Rematch.h"
#include "engine/audio/Audio.h"
#include "game/levels/PlayModes.h"
#include "game/net/FriendRoom.h"
#include "game/net/CharacterPicker.h"
#include "game/profile/Profile.h"
#include "game/levels/ClearReplay.h"
#include "game/packs/PackCrypto.h"
#include "game/levels/ServerList.h"
#include "engine/platform/Relaunch.h"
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
    enum Page { Modes, Levels, Setup, Size, ChallengeSetup, Invite, Notice, Lobby, Characters, Countdown, Race, Paused, Result };
    Page page = Modes;
    int choice = 0, action = 0, click = -1, countdown = 0;
    size_t course = 0;
    // LAN rooms (2.0): in every build that has friend rooms. Online stays the default network.
#ifdef MVR_FRIEND_ROOMS
    static constexpr bool offerLan = true;
#else
    static constexpr bool offerLan = false;
#endif
    bool lanHost=false, retryRoom=false;
    int lanPick=0;  // which open game on the network is shown
    std::array<kit::FRect, 6> hits{};
    std::string message;
    SDL_Texture *art = nullptr;
    bool together = true;
    LocalCoop team;
    std::array<std::unique_ptr<LevelViewer>, 4> lanes;
    std::array<SDL_Texture*, 2> targets{};
    std::array<SDL_JoystickID, 2> pads{-1,-1};
    bool loaded = false;

    std::unique_ptr<FriendRoom> room;
    FriendRoom::View info;
    int partySize=2;
    bool stageReady=false;
    Rematch rematch;
    LanMode hostMode=LanMode::Coop;
    LanRace race, standings;
    RaceCourse route;
    std::vector<std::string> challengePool, personalPool;
    bool usePersonal=false, releaseDirection=false;
    int camera=0;
    bool challengeEntry=false;
    bool racingLan() const { return room && info.mode!=LanMode::Coop; }
    ChallengeRules courseRules() const {
        return challengeRules(ChallengeDifficulty(route.difficulty),
                              route.oneLife?ChallengeLifeMode::OneLife:ChallengeLifeMode::Lives);
    }
    int stall=0;
    unsigned played=0;
    static std::string server(const AppContext& a) {
        if(!a.args.padScript.empty())
            if(const char* test=std::getenv("MVR_ONLINE_SERVER");test && *test) return test;
        return a.onlineCfg.onlineServer;
    }
    std::string digest(AppContext& a, std::vector<uint8_t>* snapshot=nullptr) const {
        std::vector<uint8_t> bytes;
        if(course>=a.viewer.levelCount() || !vfs::read(a.viewer.levelPath(course),bytes) || bytes.empty()) return {};
        packs::Sha256 sha;
        sha.update(bytes.data(),bytes.size());
        if(snapshot) *snapshot=std::move(bytes);
        return sha.hex();
    }
    static unsigned stageFlags(const std::string& path) {
        const auto dir=std::filesystem::path(path).parent_path();
        const bool classic=dir.filename()=="Classic" && dir.parent_path().filename()=="Map" &&
                           dir.parent_path().parent_path().filename()=="Resources";
        return (ability::ourLevelFile(path)?FriendRoom::legacyAbilities:0u) | (classic?FriendRoom::classicPhysics:0u);
    }
    static std::string sessionPath(unsigned flags) {
        // The viewer derives legacy abilities and Classic physics from these local folder names.
        std::string path="LAN/";
        if(flags&FriendRoom::legacyAbilities) path+="MyLevels/";
        if(flags&FriendRoom::classicPhysics) path+="Resources/Map/Classic/";
        return path+"stage.map";
    }
    void acceptHost(AppContext& a, int index) {
        const auto& host=info.hosts[index];
        std::string installed;
        if(host.sharesStage && host.mode!=LanMode::Challenge) {
            for(course=0; course<a.viewer.levelCount(); ++course)
                if(a.viewer.levelLabel(course)==host.level) { installed=digest(a); break; }
        }
        room->acceptLan(index,std::move(installed));
    }
    void leave(std::string reason={}) {
        retryRoom = !reason.empty() && room != nullptr;
        rematch = {};
        room.reset();
        race={};
        route={};
        camera=0;
        platform::lanHosting(false);
        info={};
        stageReady=false;
        played=0;
        stall=0;
        release();
        set(reason.empty()?(challengeEntry?ChallengeSetup:Modes):Notice);
        message=std::move(reason);
    }
    void findRoom(AppContext& a,bool watch) {
        room=std::make_unique<FriendRoom>();
        lanPick=0;
        room->findLan(watch,!a.args.padScript.empty());
        set(Lobby);
    }
    void hostChallenge(AppContext& a) {
        ChallengeRun draw;
        draw.start(usePersonal?personalPool:challengePool,a.challengeScreen.difficulty(),a.challengeScreen.lifeMode(),SDL_GetTicks());
        route.difficulty=int(draw.difficulty());
        route.oneLife=draw.lifeMode()==ChallengeLifeMode::OneLife;
        size_t used=0;
        for(auto& stage:route.stages) {
            while(!draw.finished()) {
                const auto file=draw.current();
                draw.cleared();
                if(!vfs::read(file,stage.bytes) || stage.bytes.empty() || stage.bytes.size()>FriendRoom::maxLanStage-used) {
                    stage.bytes.clear();
                    continue;
                }
                if(!levelBytesReadable(stage.bytes.data(),stage.bytes.size())) { stage.bytes.clear(); continue; }
                used+=stage.bytes.size();
                stage.flags=stageFlags(file);
                break;
            }
            if(stage.bytes.empty()) { leave("Hosting needs three playable stages. Check the No HD filter."); return; }
        }
        auto bytes=route.pack(FriendRoom::maxLanStage);
        if(bytes.empty()) { leave("The three stages must fit in 16 MiB."); return; }
        packs::Sha256 sha;
        sha.update(bytes.data(),bytes.size());
        const auto rules=courseRules();
        const auto title=std::string(challengeDifficultyName(draw.difficulty()))+" / 3 planets / "+
                         std::to_string(std::max(1,rules.startLives))+(rules.startLives<=1?" life":" lives");
        room=std::make_unique<FriendRoom>();
        platform::lanHosting(true);
        room->hostLan(partySize,title,sha.hex(),playerName(0),!a.args.padScript.empty(),std::move(bytes),0,LanMode::Challenge);
        set(Lobby);
    }
    void hostRoom(AppContext& a) {
        std::vector<uint8_t> stage;
        const auto hash=digest(a,lanHost?&stage:nullptr);
        if(hash.empty()){ leave("Cannot read this stage."); return; }
        room=std::make_unique<FriendRoom>();
        if(lanHost) platform::lanHosting(true);
        if(lanHost) room->hostLan(partySize,a.viewer.levelLabel(course),hash,playerName(0),!a.args.padScript.empty(),
                                 std::move(stage),stageFlags(a.viewer.levelPath(course)),hostMode);
        else room->host(server(a),partySize,a.viewer.levelLabel(course),hash);
        set(Lobby);
    }
    void invite(AppContext& a) {
        a.osk.open("Enter a room code","",12,OnScreenKeyboard::Kind::Code,
            [this,&a](std::string code) {
                std::erase(code,'-');
                for(auto& c:code) if(c>='a' && c<='z') c=char(c-'a'+'A');
                if(code.size()!=10 || code.find_first_not_of("ABCDEFGHJKLMNPQRSTUVWXYZ23456789")!=std::string::npos) {
                    leave("Enter the ten characters shown by the host.");
                    return;
                }
                room=std::make_unique<FriendRoom>();
                room->join(server(a),code);
                set(Lobby);
            });
    }
    std::string stageHash;
    std::vector<int> roster;
    int picker=0;
    std::array<int,4> picks=FriendRoom::defaults;
    std::string playerName(int id) const {
        const auto& name=profile::current().name;
        return !name.empty() && (room || id==0)?name:"Player "+std::to_string(id+1);
    }
    void broadcast(bool ready) {
        if(room) room->choose(stageHash,playerName(picker),picks[picker],ready);
    }
    void characterMenu() {
        set(Characters);
        action=1;
        picker=room?info.slot:0;
        picks=FriendRoom::defaults;
        auto& v=*lanes[0];
        roster={0};
        for(int id:{1,3,2,4})
            if((id!=4 || v.characterAvailable("Peach")) && team.available(v,id)) roster.push_back(id);
        for(int id:costume::installed(v.dataDirs()))
            if(id>=0 && id<=costume::kOursLast) roster.push_back(10000+id);
        for(auto& id:picks) if(std::find(roster.begin(),roster.end(),id)==roster.end()) id=0;
        broadcast(false);
    }
    void pickCharacter(const UiInput& in,int pressed) {
        if(in.confirm || in.left || in.right || in.nextTab || in.prevTab || pressed>=0) action=1;
        if(in.cancel) {
            if(room) leave();
            else if(picker) --picker;
            else { release(); set(Setup); }
            return;
        }
        const int direction=in.left || pressed==0?-1:in.right || pressed==2?1:0;
        const int step=direction?direction:in.prevTab?-8:in.nextTab?8:0;
        characterInput(roster,picks[picker],room && info.ready[picker],step,in.confirm || pressed==1,
            [&](int id){return team.available(*lanes[0],id);},
            [&](bool ready){
                if(room || !ready) broadcast(ready);
                else if(picker==0) picker=1;
                else { team.choose(picks); set(Countdown); countdown=180; }
            });
    }
    void updateRoom(AppContext& a) {
        info=room->view();
        if(!info.error.empty()) { leave(info.error); return; }
        if(!info.linked) return;
        if(!stageReady) {
            if(info.mode==LanMode::Challenge) {
                if((info.slot || info.watching) && (!info.stage || !route.unpack(*info.stage,FriendRoom::maxLanStage))) {
                    leave("Invalid Challenge course."); return;
                }
            } else if(!info.stage && (info.slot || info.watching)) {
                // A downloaded stage stays in the room. Otherwise use only our own stage list.
                course=0;
                // Two packs can use one name: the digest decides.
                while(course<a.viewer.levelCount() && (a.viewer.levelLabel(course)!=info.level || digest(a)!=info.digest)) ++course;
            }
            if(info.mode!=LanMode::Challenge && !info.stage && digest(a)!=info.digest) { leave("Install the same stage pack as your host."); return; }
            together=true;
            partySize=info.size;
            if(racingLan()) {
                race.start(info.mode,partySize,courseRules().startLives);
                camera=info.slot;
            }
            start(a);
            if(!lanes[0]) { leave(message.empty()?"Stage unavailable.":message); return; }
            set(Lobby);
            stageReady=true;
            const auto rules=team.rules(*lanes[0]);
            packs::Sha256 sha;
            sha.update(info.digest.data(),info.digest.size());
            sha.update(rules.data(),rules.size());
            stageHash=sha.hex();
            if(info.watching) room->ready(stageHash);
            else characterMenu();
        }
        if(info.running) { team.choose(info.characters); set(Countdown); countdown=180; }
    }
    uint32_t frameCheck() const {
        if(!racingLan()) return team.check(*lanes[0]);
        uint32_t h=2166136261u;
        auto add=[&](uint32_t value){ h=(h^value)*16777619u; };
        add(race.planet); add(race.clock);
        for(int i=0;i<info.size;++i) {
            const auto& p=race.runners[i];
            const auto& v=*lanes[i];
            add(p.left); add(p.lives); add(p.total); add(p.split);
            add(v.stage()); add(v.timeLeft());
            add(int(std::lround(v.playerX()*16))); add(int(std::lround(v.playerY()*16)));
        }
        return h;
    }
    bool following() const { return info.watching || !race.runners[info.slot].active(); }
    void follow(int direction=0) {
        if(!following()) { camera=info.slot; return; }
        if(!direction && race.runners[camera].active()) return;
        for(int n=1;n<=info.size;++n) {
            const int i=(camera+(direction<0?-n:n)+info.size)%info.size;
            if(race.runners[i].active()) { camera=i; break; }
        }
    }
    void runLanes(const FriendRoom::Frame& masks) {
        std::array<LanRace::Event,4> events{};
        for(int i=0;i<info.size;++i) {
            if(masks[i]==FriendRoom::departed) { events[i]=LanRace::Leave; continue; }
            auto& p=race.runners[i];
            if(!p.active()) continue;
            auto& v=*lanes[i];
            auto input=inputFromMask(uint8_t(masks[i]));
            input.spin=(masks[i]&128)!=0;
            v.setTestInput(input);
            const bool dying=v.dyingTicksForTests()>0;
            Audio::get().setSeMuted(i!=camera);
            if(v.dialogueBlocking() && input.jump) v.advanceDialogue();
            v.tick();
            const auto e=v.takeEvent();
            const bool respawn=e==LevelViewer::Event::Died || e==LevelViewer::Event::TimeUp ||
                               e==LevelViewer::Event::GameOver;
            if(e==LevelViewer::Event::Cleared || LocalCoop::finishLine(v)) events[i]=LanRace::Goal;
            else if(!dying && (respawn || v.dyingTicksForTests()>0)) events[i]=LanRace::Death;
            const int lives=p.lives-(events[i]==LanRace::Death);
            if(respawn && lives>0) v.continueAfterDeath();
            LocalCoop::raceLives(v,lives);
            Audio::get().setSeMuted(false);
        }
        race.advance(events);
        follow();
        if(race.complete) showStandings();
    }
    void showStandings() {
        set(Result);
        releaseDirection=true;
        rematch={};
        standings=race; // Leaving the final board cannot change the result.
        const int first=race.winner();
        message=!race.final?"Planet "+std::to_string(race.planet+1)+" complete":
            first<0?"Draw":info.names[first]+" wins!";
    }
    int eligibleVoters() const {
        int votes=0;
        for(int i=0;i<race.count;++i) {
            const auto& p=race.runners[i];
            if(!p.left && (race.final || p.lives)) ++votes;
        }
        return votes;
    }
    bool canVote() const {
        return !info.watching && (race.final || race.runners[info.slot].lives) && eligibleVoters()>1;
    }
    void onlineTick() {
        const auto pad=controls(0);
        FriendRoom::Frame masks{};
        const uint16_t mask=inputMask(pad) | (pad.spin?128:0) | (bubbleKey(0)?256:0);
        if(!room->step(mask,masks,frameCheck())) {
            ++stall;
            const auto error=room->view().error;
            if(!error.empty()) leave(error);
            return;
        }
        stall=0;
        if(racingLan()) { runLanes(masks); ++played; return; }
        std::array<PlayerInput,4> input{};
        std::array<bool,4> bubbles{};
        for(int i=0;i<info.size;++i) {
            input[i]=inputFromMask(uint8_t(masks[i]));
            input[i].spin=(masks[i]&128)!=0;
            bubbles[i]=(masks[i]&256)!=0;
        }
        const auto result=team.advance(*lanes[0],input,bubbles);
        ++played;
        if(result!=LocalCoop::Playing) {
            set(Result);
            rematch = {};
            message = result==LocalCoop::Win ? "Team cleared!" : "Team out";
        }
    }
    void voteTick(AppContext& a, const UiInput& in, int pressed) {
        // A held run direction must not carry through to the Leave button.
        if (racingLan() && releaseDirection) {
            const auto held=controls(0);
            if(!held.left && !held.right && !held.up && !held.down) {
                a.padRepeat.clear();
                releaseDirection=false;
            }
        } else if (!info.watching && (in.left || in.right || in.up || in.down)) action ^= 1;
        if (pressed >= 0) action = pressed;
        if (in.confirm || pressed >= 0) {
            if (info.watching || action == 1 || (racingLan() && !canVote())) { leave(); return; }
            rematch.submitted = true;
        }
        FriendRoom::Frame frame{};
        if (!room->step(rematch.input(info.watching),frame,frameCheck())) {
            const auto error = room->view().error;
            if (!error.empty()) leave(error);
            return;
        }
        if(racingLan()) {
            for(int i=0;i<info.size;++i) {
                if(frame[i]==FriendRoom::departed) race.runners[i].left=true;
                const auto& p=race.runners[i];
                if(p.left || (!race.final && !p.lives)) frame[i]=1;
            }
            if(!race.final && eligibleVoters()<2) {
                race.final=true; // A departure between planets can decide the last survivor.
                showStandings();
                return;
            }
            if(eligibleVoters()<2) return; // Keep the result visible until the host leaves.
        }
        switch (rematch.advance(frame,info.size)) {
        case Rematch::Waiting: break;
        case Rematch::Expired: leave("Vote expired. Host or join another room."); break;
        case Rematch::Restart:
            if (info.mode!=LanMode::Challenge && !info.stage && digest(a) != info.digest) { leave("Stage changed. Create a new room."); return; }
            if(racingLan()) {
                race.restart(race.final);
                follow();
            }
            start(a);
            if (!lanes[0]) { leave(message.empty() ? "Cannot reload this stage." : message); return; }
            team.choose(info.characters);
            played = 0;
            rematch = {};
            break;
        }
    }

    struct Practice {
        bool prior = stats::frozen();
        Practice() { stats::setFrozen(true); }
        ~Practice() { stats::setFrozen(prior); }
    };

    void release() {
        team.clearLooks();
        for (auto& v : lanes) v.reset();
        for (auto& t : targets) { if (t) SDL_DestroyTexture(t); t = nullptr; }
    }
    void set(Page next) {
        page = next;
        action = next==Size ? partySize-2 : next == Setup && !together ? 1 : 0;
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
        if (room && pads[0]<0) i=1;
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
        if (room && pads[0]<0) i=1;
        if (pads[i] >= 0)
            if (auto* p = SDL_GameControllerFromInstanceID(pads[i]))
                if (SDL_GameControllerGetButton(p, SDL_CONTROLLER_BUTTON_LEFTSHOULDER)) return true;
#endif
        return SDL_GetKeyboardState(nullptr)[i && !room ? SDL_SCANCODE_T : SDL_SCANCODE_R];
    }
    void start(AppContext& a) {
        const bool challenge=info.mode==LanMode::Challenge;
        if (!challenge && !info.stage && course >= a.viewer.levelCount()) { message = "Install a stage pack to play."; return; }
        release();
        auto* r = a.window.renderer();
        const auto& sl = screenLayout();
        Practice guard;
        try {
            const int worlds=racingLan()?partySize:together?1:2;
            for (int i = 0; i < worlds; ++i) {
                auto& v = lanes[i];
                v = std::make_unique<LevelViewer>(r, a.args.dataDirs, true);
                v->setStopAtGoal(true);
                v->newGame();
                if(challenge) v->setTimePercent(courseRules().timePercent);
                const auto& stage=route.stages[race.planet];
                const auto* bytes=challenge?&stage.bytes:info.stage.get();
                const auto path=bytes?sessionPath(challenge?stage.flags:info.stageFlags):a.viewer.levelPath(course);
                if (!v->openLevel(v->addLevelFile(path),bytes) || !v->missingStylePack().empty()) {
                    message = v->missingStylePack().empty() ? "Could not open this stage." : "Missing style: " + v->missingStylePack();
                    release();
                    return;
                }
                v->setDemo(true); // leave the title music alone
                v->setPlaying(true);
                if(racingLan()) {
                    LocalCoop::raceLives(*v,race.runners[i].lives);
                    if(i) continue; // the selected camera uses one shared render target
                }
                targets[i] = SDL_CreateTexture(r, mvr::kRenderTargetFormat, SDL_TEXTUREACCESS_TARGET, sl.worldW, sl.worldH);
                if (!targets[i]) { release(); message = "Rendering is unavailable on this device."; return; }
            }
        } catch (const std::exception&) {
            release(); message = "Could not start this stage."; return;
        }
        if (together && !racingLan()) team.start(*lanes[0],room?partySize:2);
        controllers();
        set(Countdown);
        countdown = 180;
    }
    void tickRace() {
        Practice guard;
        if(room) { onlineTick(); return; }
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
    void openChallengeRace(std::vector<std::string> pool, std::vector<std::string> personal) {
        challengePool=std::move(pool);
        personalPool=std::move(personal);
        challengeEntry=true;
        choice=1;
        set(ChallengeSetup);
    }
    bool raceResult() const { return racingLan() && page==Result; }
    bool nextPlanet() const { return raceResult() && !race.final; }
    FriendPlay(const FriendPlay&) = delete;
    ~FriendPlay() {
        release();
        if (art) SDL_DestroyTexture(art);
    }
    bool browsing() const { return page == Levels; }
    bool choosing() const { return page==Characters; }
    bool onlinePlaying() const { return room && played>0; }
    bool foundLan() const { return page==Lobby && info.found; }
    bool watchingLan() const { return page==Lobby && info.watching && stageReady; }
    bool inStage() const { return lanes[0] && page!=Lobby && page!=Characters; }
    bool racing() const { return page == Countdown || page == Race; }
    void backDuringPlay() { if(room) leave(); else pause(); }
    void pause() { if (racing() && !room) set(Paused); }
    void pointer(float x, float y, bool down) {
        for (int i = 0; i < int(hits.size()); ++i) if (hits[i].w && hits[i].contains(x,y)) {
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
                lanHost=false; hostMode=LanMode::Coop;
                set(choice==1?Size:Setup);
            }
            return true;
        }
        if(choosing()) {
            if(room) updateRoom(a);
            if(choosing()) pickCharacter(in,pressed);
            return true;
        }
        if(room) {
            if(page==Lobby && info.found) {
                const int n=int(info.hosts.size());
                if(in.left || in.up || pressed==1) lanPick=(lanPick+n-1)%n;
                if(in.right || in.down || pressed==2) lanPick=(lanPick+1)%n;
                if(in.confirm || pressed==0) acceptHost(a,std::min(lanPick,n-1));
                if(in.cancel) leave();
                else updateRoom(a);
                return true;
            }
            if(in.cancel || (page==Lobby && pressed>=0)) { leave(); return true; }
            if(page==Lobby) { updateRoom(a); return true; }
            if(page==Result) { voteTick(a,in,pressed); return true; }
        }
        if (in.cancel) {
            if (page == Modes) return false;
            if (page == ChallengeSetup) { a.openChallenge(); return false; }
            if (racing()) pause();
            else if (page == Paused || page == Result || page == Setup || page == Size) browse(a);
            else set(Modes);
            return true;
        }
        if (racing()) {
            auto before = pads;
            controllers();
            if (!room && pads != before) { pause(); return true; }
            if(racingLan() && following() && (in.left || in.right)) follow(in.left?-1:1);
            if (page == Countdown) {
                // Synchronize the start after every machine has loaded its lanes.
                if(racingLan()) {
                    FriendRoom::Frame neutral{};
                    if(!room->step(0,neutral,frameCheck())) {
                        auto error=room->view().error;
                        if(!error.empty()) leave(error);
                        return true;
                    }
                }
                if (--countdown <= 0) set(Race);
            }
            else tickRace();
            return true;
        }
        if (page == Setup) controllers();
        int& selected = page == Modes ? choice : action;
        const int count = page == Notice ? (retryRoom ? 2 : 1) :
                          page == ChallengeSetup ? 6 :
                          page == Size ? (lanHost ? 5 : offerLan ? 4 : 3) :
                          page == Invite ? (offerLan ? 3 : 1) : page == Modes ? 3 : 2;
        if (in.left || in.up) selected = (selected + count - 1) % count;
        if (in.right || in.down) selected = (selected + 1) % count;
        if (pressed >= 0) selected = pressed;
        const bool confirm = in.confirm || pressed >= 0;
        if (!confirm) return true;
        if (page == Modes) {
#ifndef MVR_FRIEND_ROOMS
            if(choice) { leave("Online play requires a WebRTC build."); return true; }
#endif
            if (choice<2) browse(a);
            else set(Invite);
        } else if(page==Invite) {
            if(!offerLan || !action) invite(a);
            else {
                findRoom(a,action==2);
            }
        }
        else if(page==Notice) {
            if(challengeEntry) set(ChallengeSetup);
            else if (retryRoom && !action) set(choice == 1 ? Size : Invite);
            else set(Modes);
        }
        else if(page==ChallengeSetup) {
            if(action<3) { partySize=action+2; hostChallenge(a); }
            else if(action==5) { usePersonal=!usePersonal; action=0; }
            else findRoom(a,action==4);
        }
        else if(offerLan && page==Size && action==3) { lanHost=!lanHost; hostMode=LanMode::Coop; action=partySize-2; }
        else if(lanHost && page==Size && action==4) {
            hostMode=hostMode==LanMode::Coop?LanMode::Royale:LanMode::Coop;
            action=partySize-2;
        }
        else if(page==Size) { partySize=action+2; hostRoom(a); }
        else if (page == Setup) { together = action == 0; start(a); if(lanes[0]) characterMenu(); }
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
        if (lanes[0] && page!=Lobby && page!=Characters) {
            auto* prior = SDL_GetRenderTarget(r);
            if(racingLan()) {
                if(SDL_SetRenderTarget(r,targets[0])==0) {
                    auto& view=*lanes[camera];
                    team.render(view,camera);
                    for(int j=0;j<info.size;++j) {
                        if(j==camera || !race.runners[j].active()) continue;
                        const auto& other=*lanes[j];
                        if(std::abs(view.playerX()-other.playerX())<3 && std::abs(view.playerY()-other.playerY())<3) continue;
                        team.drawRacer(view,r,j,other,camera);
                    }
                }
            } else for (int i = 0; i < 2; ++i) {
                if (lanes[i] && SDL_SetRenderTarget(r,targets[i]) == 0) {
                    team.render(*lanes[i],together?-1:i);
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
        if (lanes[0] && page!=Lobby && page!=Characters) {
            const auto& sl = screenLayout();
            const float width = std::min((cv.w-12)/(together?1:2),(cv.h-48)*sl.worldW/sl.worldH);
            const float h = width*sl.worldH/sl.worldW;
            fill(r,{0,0,cv.w,cv.h},argb(0x0c1020));
            for (int i=0;i<(together?1:2);++i) {
                FRect box{x+(together?-width/2:i?3:-width-3),y-h/2,width,h};
                const auto tint = argb(i?0x62cfff:0xff806c);
                roundFrame(r,box.inset(-1),1,1,tint);
                image(targets[i],nullptr,box);
                if(room) {
                    const float part=std::min(100.f,(cv.w-52)/info.size);
                    for(int j=0;j<info.size;++j) {
                        const auto c=LocalCoop::color(j);
                        std::string id=(!info.watching && j==info.slot?"YOU   P":"P")+std::to_string(j+1)+"   "+platformLabel(info.platforms[j]);
                        if(racingLan()) {
                            const auto& p=race.runners[j];
                            id=(j==camera?"> ":"")+info.names[j]+"   "+
                                (p.left?"Left":!p.lives?"Out":p.split?LanRace::time(p.split):std::to_string(p.lives)+(p.lives==1?" life":" lives"));
                            if(j!=camera && p.active() && lanes[camera]->stage()==lanes[j]->stage()) {
                                const auto& v=*lanes[j];
                                const float px=box.x+float(v.playerX()-lanes[camera]->cameraX())*width/sl.worldW;
                                const float py=box.y+float(v.playerY()-v.playerHeight()-lanes[camera]->cameraY())*h/sl.worldH-8;
                                if(px>box.x+18 && px<box.r()-18 && py>box.y+6 && py<box.b()-6 &&
                                   std::abs(lanes[camera]->playerX()-v.playerX())>8) {
                                    roundFill(r,{px-18,py-5,36,10},2,argb(0x071122,204));
                                    label(info.names[j],px,py,5.2f,argb(0xffffff),34);
                                }
                            }
                        }
                        label(id,x+part*(j-(info.size-1)*.5f),box.y-11,6.5f,
                              argb((int(c.r)<<16)|(int(c.g)<<8)|c.b),part-5);
                    }
                } else if (together) {
                    label("PLAYER 1",x-42,box.y-11,7,tint,80);
                    label("PLAYER 2",x+42,box.y-11,7,argb(0x62cfff),80);
                } else label(i?"PLAYER 2":"PLAYER 1",box.cx(),box.y-11,7,tint,width);
            }
            if(racingLan()) {
                const auto title=race.mode==LanMode::Royale?std::string("Royale"):"Planet "+std::to_string(race.planet+1)+" / 3";
                if(page==Countdown || page==Race) {
                    const auto status=page==Countdown?"Ready   "+std::to_string((countdown+59)/60):
                        stall>30?std::string("Waiting for a racer..."):
                        following()?"Watching "+info.names[camera]+"   /   Left or right to switch":"Back to leave";
                    label(title+"     "+LanRace::time(race.clock)+"     "+status,x,y+h/2+13,7,l.text,cv.w-18);
                } else {
                    const float top=y-82;
                    panel(r,{x-145,top,290,164});
                    label(message,x,top+16,10,l.text,270);
                    label(title,x-81,top+33,6,l.textDim,108);
                    label("Lives",x+3,top+33,6,l.textDim,36);
                    label("Stage",x+51,top+33,6,l.textDim,52);
                    label("Total",x+108,top+33,6,l.textDim,52);
                    std::array<int,4> order{0,1,2,3};
                    std::stable_sort(order.begin(),order.begin()+race.count,[&](int i,int j) {
                        const auto place=[&](int k){ return standings.rank(k)?standings.rank(k):5; };
                        return place(i)<place(j);
                    });
                    const int eligible=eligibleVoters();
                    for(int j=0;j<race.count;++j) {
                        const int i=order[j], place=standings.rank(i);
                        const auto& p=race.runners[i];
                        const auto color=place==1?argb(0xffcf53):place?l.text:l.textDim;
                        const float row=top+48+15*j;
                        label((standings.runners[i].left?"Left  ":!place?"Out  ":"#"+std::to_string(place)+"  ")+info.names[i],x-80,row,6.8f,color,106);
                        label(std::to_string(p.lives),x+3,row,6.8f,color,30);
                        label(p.split?LanRace::time(p.split):"-",x+51,row,6.8f,color,52);
                        label(p.total?LanRace::time(p.total):"-",x+108,row,6.8f,color,52);
                    }
                    const auto votes=std::max(0,rematch.votes-race.count+eligible);
                    label(eligible<2?"The other racers left.":rematch.drain?"Starting...":std::to_string(votes)+" / "+std::to_string(eligible)+" ready     "+
                          std::to_string(60-rematch.ticks/60)+"s",x,top+114,6.5f,l.textDim,256);
                    const bool voting=canVote();
                    if(voting) pill(0,{x-114,top+129,110,22},rematch.submitted?"Ready":race.final?"Replay":"Next planet",Icon::Play);
                    pill(1,{x+(voting?4.f:-55.f),top+129,110,22},"Leave",Icon::Back);
                }
            } else if (racing()) {
                label(page==Countdown ? std::to_string((countdown+59)/60) : room ? info.watching?"Watching   /   Back to leave":(stall>30?"Waiting for a friend...":"R / L shoulder to bubble    Jump to return    Back to leave") : together ? "Bubble: R / T or L shoulder     Jump to return" : "First to the goal wins. One life each.",
                      x,y+h/2+14,page==Countdown ? 11 : 6,argb(0xffffff),cv.w-20);
            } else {
                panel(r,{x-94,y-32,188,64});
                if (room && page==Result) {
                    label(message,x,y-20,9,l.text,170);
                    const auto status = rematch.drain ? std::string("Restarting...") :
                        std::to_string(rematch.votes)+" / "+std::to_string(info.size)+" voted to retry   "+std::to_string(60-rematch.ticks/60)+"s";
                    label(status,x,y-6,6,l.textDim,170);
                    if (!info.watching)
                        pill(0,{x-85,y+6,81,18},rematch.submitted ? "Voted" : "Retry",Icon::Play);
                    pill(1,{x+(info.watching?-40.f:4.f),y+6,81,18},"Leave",Icon::Back);
                } else {
                label(page==Paused?"Paused":message,x,y-12,10,l.text,170);
                pill(0,{x-85,y+4,81,18},page==Paused?"Resume":together?"Retry":"Rematch",Icon::Play);
                pill(1,{x+4,y+4,81,18},"Change stage",Icon::Flag);
                }
            }
            backButton(r,{},true);
            end(r);
            return;
        }
        const float hh = std::min(185.f,cv.h-34);
        FRect frame{x-w/2,y-hh/2+5,w,hh};
        panel(r,frame);
        const float top=frame.y, bottom=frame.b();
        label(page==ChallengeSetup?"LAN Challenge":page==Characters?"Choose your character":page==Setup?"Local play":page==Size?"Host a room":page==Invite?"Join a friend":page==Lobby?(info.lan?"Local network":"Private room"):"Multiplayer",
              x,top+15,10,l.text,w-20);
        if (page==Modes) {
            const char* titles[]={"Local play","Host a room","Join a friend"};
            const char* detail[]={"Choose a level for co-op or a split-screen race","Host a private stage for 2 to 4 players",offerLan ? "Use a room code, join on LAN or watch" : "Enter the room code from your friend"};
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
        } else if(page==Characters) {
            const int n=room?info.size:2;
            const float cw=(w-20)/n;
            const bool locked=room && info.ready[picker];
            for(int i=0;i<n;++i) {
                const bool mine=i==picker;
                const bool ready=room?info.ready[i]:i<picker;
                const int hero=room && !mine?info.characters[i]:picks[i];
                const auto c=LocalCoop::color(i);
                const auto tint=argb((int(c.r)<<16)|(int(c.g)<<8)|c.b);
                FRect card{frame.x+13+i*cw,top+27,cw-6,hh-84};
                roundFill(r,card,5,l.panelAlt);
                const float mid=card.cx(), maxW=card.w-6;
                if(mine) focusRing(r,card.inset(-2),6);
                const auto who=room && !mine?info.names[i]:playerName(i);
                const auto device=room && !mine?info.platforms[i]:localPlatform();
                label("P"+std::to_string(i+1)+"  "+(who.empty()?"Joining...":who),mid,card.y+9,6.2f,tint,maxW);
                label(mine && room?std::string("YOU  /  ")+platformLabel(device):platformLabel(device),mid,card.y+19,5,l.textDim,maxW);
                SDL_Rect src{};
                auto& v=*lanes[0];
                if(auto* tex=team.portrait(v,hero,src);tex && src.w>0 && src.h>0) {
                    const float scale=std::min((card.h-53)/src.h,(card.w-10)/src.w);
                    image(tex,&src,{mid-src.w*scale*.5f,card.y+24+(card.h-53-src.h*scale)*.5f,src.w*scale,src.h*scale});
                }
                label(team.available(v,hero)?LocalCoop::heroName(hero):"Default (missing)",mid,card.b()-19,6.3f,l.text,maxW);
                label(ready?"READY":mine?"CHOOSING":"WAITING",mid,card.b()-8,5.3f,ready?argb(0x30bc74):l.textDim,maxW);
            }
            if(locked) label("Ready! Waiting for friends...",x,bottom-28,7,l.text,w-20);
            else {
                const auto title=room?"Ready":picker?"Start":"P1 ready";
                pill(0,{x-92,bottom-45,30,20},"",Icon::Left);
                pill(1,{x-54,bottom-45,108,20},title,Icon::Play);
                pill(2,{x+62,bottom-45,30,20},"",Icon::Right);
                label("Left / Right   Change character     L / R   Skip 8",x,bottom-12,5.5f,l.textDim,w-16);
            }
        } else if(page==ChallengeSetup) {
            const auto d=a.challengeScreen.difficulty();
            const auto rules=challengeRules(d,a.challengeScreen.lifeMode());
            const auto detail=std::string(challengeDifficultyName(d))+"   /   "+std::to_string(std::max(1,rules.startLives))+
                (rules.startLives<=1?" life":" lives")+"   /   "+std::to_string(rules.timePercent)+"% time";
            label("Fastest total across three planets wins",x,top+34,7.4f,l.text,w-16);
            label(detail,x,top+49,6.5f,l.textDim,w-20);
            const auto poolSize=usePersonal?personalPool.size():challengePool.size();
            const auto source=std::string(usePersonal?"My levels":"Game levels")+"  ("+std::to_string(poolSize)+")";
            pill(5,{x-74,top+58,148,17},source.c_str(),Icon::Flag);
            const float part=(w-28)/3;
            for(int i=0;i<3;++i) {
                const auto title="Host "+std::to_string(i+2)+" players";
                pill(i,{x+(i-1.5f)*part+3,top+80,part-6,22},title.c_str(),Icon::Friends);
            }
            label("Join another room",x,top+113,7,l.text,w-24);
            pill(3,{x-109,top+123,106,21},"Join LAN",Icon::Door);
            pill(4,{x+3,top+123,106,21},"Watch LAN",Icon::Play);
            label(usePersonal?"Hosting shares three random maps from My levels.":"Trusted Wi-Fi only. Hosting shares three game stages.",x,bottom-13,5.8f,l.textDim,w-18);
        } else if(page==Size) {
            label(a.viewer.levelLabel(course),x,top+hh*.25f,7,l.text,w-20);
            label(lanHost && hostMode==LanMode::Royale?"3 lives each. Finish first or be the last standing.":"How many players, including you?",x,top+hh*.40f,6.5f,l.text,w-20);
            const float part=(w-28)/3;
            for(int i=0;i<3;++i) {
                const std::string title=std::to_string(i+2)+" players";
                pill(i,{x+(i-1.5f)*part+3,top+hh*.52f,part-6,24},title.c_str(),Icon::Friends);
            }
            if (lanHost) {
                pill(3,{x-136,bottom-40,130,18},"Network: LAN",Icon::Door);
                pill(4,{x+6,bottom-40,130,18},hostMode==LanMode::Royale?"Mode: Royale":"Mode: Co-op",Icon::Flag);
            } else if (offerLan) pill(3,{x-78,bottom-40,156,18},"Network: Online",Icon::Door);
            label(lanHost?"Trusted Wi-Fi only. Players and viewers can get this stage.":"Options > Server   /   "+serverHost(server(a)),x,bottom-12,5.8f,l.text,w-18);
        } else if(page==Lobby) {
            if(info.found) {
                const int n=int(info.hosts.size()), at=std::min(lanPick,n-1);
                const auto& h=info.hosts[at];
                label(std::string(lanModeName(h.mode))+(h.mode==LanMode::Challenge?"   /   Receive all three stages":h.sharesStage?"   /   Receive the stage if needed":"   /   Matching stage required"),x,top+hh*.24f,6.5f,l.text,w-22);
                label(h.name,x,top+hh*.40f,12,l.text,w-60);
                label(h.level,x,top+hh*.53f,7,l.text,w-60);
                label(n>1?"Game "+std::to_string(at+1)+" of "+std::to_string(n):"Play only on a network you trust.",x,top+hh*.66f,6,l.textDim,w-20);
                if(n>1) {
                    pill(1,{frame.x+8,top+hh*.42f,30,20},"",Icon::Left);
                    pill(2,{frame.r()-38,top+hh*.42f,30,20},"",Icon::Right);
                }
                pill(0,{x-54,bottom-32,108,19},info.watching?"Watch":"Join",Icon::Play);
            } else {
            label(info.status,x,top+hh*.25f,6.5f,l.text,w-22);
            std::string code=racingLan()?lanModeName(info.mode):info.code;
            if(!info.lan && code.size()==10) code.insert(5," - ");
            label(code.empty()?"...":code,x,top+hh*.41f,13,l.text,w-22);
            const std::string count=std::to_string(info.connected)+" / "+std::to_string(info.size)+" players";
            label(info.size?count:"Connecting...",x,top+hh*.57f,7,l.text,w-20);
            label(info.lan?"Same Wi-Fi only   /   Back to leave":serverHost(server(a)),x,top+hh*.69f,5.8f,l.textDim,w-20);
            pill(0,{x-54,bottom-32,108,19},"Leave room",Icon::Back);
            }
        } else if(page==Invite) {
            const SDL_Rect src{160,0,80,80};
            image(art,&src,{x-23,top+27,46,46});
            label(action==2?"Watch before the last player joins.":action?"Find a host on your local network.":"Use the same server as your host.",x,top+hh*.49f,6.6f,l.text,w-18);
            label(action?"Same Wi-Fi only. No account or server needed.":"Options > Server   /   "+serverHost(server(a)),x,top+hh*.60f,6,l.text,w-18);
            label(action ? "LAN play built with Grayski (grayskidevlab)" : "Direct connections share network addresses.",x,top+hh*.70f,5.6f,l.textDim,w-18);
            if (!offerLan) {
                pill(0,{x-64,bottom-34,128,20},"Enter room code",Icon::Door);
            } else {
                const float part=(w-20)/3;
                const char* titles[]={"Room code","Join LAN","Watch LAN"};
                for(int i=0;i<3;++i) pill(i,{x+(i-1.5f)*part+2,bottom-34,part-4,20},titles[i],Icon::Door);
            }
        } else {
            label(message,x,y,7,l.text,w-22);
            if (retryRoom) {
                pill(0,{x-112,bottom-32,108,19},choice==1?"Host again":offerLan?"Join or watch":"Join again",Icon::Door);
                pill(1,{x+4,bottom-32,108,19},"Back to modes",Icon::Back);
            } else pill(0,{x-54,bottom-32,108,19},"Back to modes",Icon::Back);
        }
        backButton(r,{},true);
        end(r);
    }
};
} // namespace mvr::screens
