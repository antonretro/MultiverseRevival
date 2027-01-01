// LevelViewer: the objects added around v7.8 — Ice Bros (3054), Ball 'N' Chain (3056), Roto Disc (3064), Grinder (3048),
// Bumper (6045 / 6034), Snow (6046), BGM Area (6050), Speech Point (6043), the HP system and Boomerang Mario.
// Behaviour lives in game/objects/* and game/player/HealthPoint.h (with the evidence labels); this file places the
// objects, runs their contact rules against Mario and draws them.
#include "engine/audio/MusicLibrary.h"
#include "engine/core/Prof.h"
#include "game/objects/HitRules.h"
#include "game/states/LevelViewer.h"
#include <cstdlib>
#include "game/ui/LevelText.h"
#include "engine/platform/Vfs.h"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include "engine/audio/Audio.h"
#include "engine/platform/Window.h"
#include "engine/render/TextureCache.h"
#include "engine/assets/JsonSafe.h"
#include "engine/assets/PackArtFixes.h"

namespace mvr {

namespace fs = std::filesystem;
static constexpr int T = Level::kTileSize;

// MSVC rand() (the original's random source): seed * 214013 + 2531011, bits 16..30.
unsigned LevelViewer::objRand() {
    objRand_ = objRand_ * 214013u + 2531011u;
    return (objRand_ >> 16) & 0x7fff;
}

bool LevelViewer::isV78Object(const std::string& group, int type) {
    if (group == "Enemy") return type == 3054 || type == 3056 || type == 3064 || type == 3048 || type == 3027;
    if (group == "EventObject")
        return type == 6045 || type == 6034 || type == 6046 || type == 6991 || type == 6050 || type == 6043 || type == 6009 ||
               type == 6016 || type == 6056 || type == 6055 || type == 6058;
    return false;
}

static bool boxesOverlap(float l1, float t1, float r1, float b1, float l2, float t2, float r2, float b2) {
    return l1 <= r2 && l2 <= r1 && t1 <= b2 && t2 <= b1;
}

// Placed objects with their properties come straight from the level data (top-level Enemy / EventObject lists, the
// same lists level_.objects is built from). Property defaults are the originals' (see each class).
void LevelViewer::spawnV78Objects() {
    iceBros_.clear();
    iceBalls_.clear();
    ballNChains_.clear();
    rotoDiscs_.clear();
    grinders_.clear();
    spawnBatch1();
    spawnBatch2();
    spawnBatch3();
    spawnFinal();
    spawnPlatforms();
    spawnNotes();
    spawnDoors();  // EventObject 6023 doors, 6020 P-switches (LevelViewerDoors.cpp)
    bumpers_.clear();
    snows_.clear();
    auto num = [](const nlohmann::json& o, const char* key, double def) {
        auto it = o.find(key);
        return it != o.end() && it->is_number() ? it->get<double>() : def;
    };
    auto flag = [](const nlohmann::json& o, const char* key, bool def) {
        auto it = o.find(key);
        return it != o.end() && it->is_boolean() ? it->get<bool>() : def;
    };
    snowy_ = flag(level_.raw, "MVRSnow", false);
    if (snowy_) snows_.emplace_back(0, 0);
    zoomAreas_.clear();
    areaZoom_ = 1;
    jets_.clear();
    if (auto pipes = level_.raw.find("MapObject"); pipes != level_.raw.end() && pipes->is_array()) {
        for (const auto& pipe : *pipes) {
            if (!pipe.is_object()) continue;
            const double type = num(pipe, "Type", 0);
            if (type != 1001 && type != 1009) continue;
            const float length = float(std::clamp(num(pipe, "MVRBubbleJet", 0), 0.0, 32.0)) * T;
            if (!length) continue;
            int d = type == 1009 ? (flag(pipe, "LeftToRight", true) ? 2 : 5) : int(num(pipe, "Direction", 0));
            if (!d) d = flag(pipe,"UpToDown",true) ? 1 : 4;
            const float dx = d == 2 ? -1.f : d == 5 || d == 3 ? 1.f : 0.f;
            const float dy = dx ? 0.f : d == 4 ? 1.f : -1.f;
            // Pipe positions are tile coordinates of the top-left mouth cell.
            const float x = float(num(pipe,"X",0)) * T + (dx < 0 ? 0 : T);
            const float y = float(num(pipe,"Y",0)) * T + (dy < 0 ? 0 : T);
            jets_.push_back({x, y, dx, dy, length});
        }
    }
    bgmAreas_.clear();
    speechPoints_.clear();
    warpTexts_.clear();
    warpFlags_.clear();
    boundaryWarps_.clear();
    environmentSwitches_.clear();
    teleporters_.clear();
    environmentNow_.reset();
    teleportRule_.reset();
    cardGame_.close();
    warpCooldown_ = 0;
    boomerangs_.clear();
    skulls_.clear();
    loseHpTicks_ = 0;
    if (shapeActive_) showShape(shapeTo_);  // a level reload mid-change keeps the new shape
    shapeActive_ = false;
    frozenStand_ = -1;
    frozenTicks_ = 0;
    areaBgm_.clear();
    areaBgmFile_.clear();
    hp_.setup(level_.raw.value("AbilityFlag", 0), level_.raw.value("InitialHP", 3), level_.raw.value("MaxHP", 3));
    if (const int wedges = themeSettings_.rawValue("PowerMeter", 0); wedges > 0) hp_.setupMeter(wedges);  // SM64 style (ours)

    auto str = [](const nlohmann::json& o, const char* key) {
        auto it = o.find(key);
        return it != o.end() && it->is_string() ? it->get<std::string>() : std::string();
    };
    const float bottom = static_cast<float>(level_.heightTiles * T);
    if (auto it = level_.raw.find("Enemy"); it != level_.raw.end() && it->is_array()) {
        unsigned seed = 3054;
        for (const auto& o : *it) {
            if (!o.is_object()) continue;
            const int type = o.value("Type", 0);
            const float x = static_cast<float>(num(o, "X", 0)), y = static_cast<float>(num(o, "Y", 0));
            switch (type) {
                case 3054:
                    iceBros_.emplace_back(x, y, seed++);
                    iceBros_.back().setLevelBottom(bottom);
                    break;
                case 3056: {
                    const int mode = static_cast<int>(num(o, "MoveMode", 0));
                    ballNChains_.emplace_back(x, y, static_cast<int>(num(o, "Length", 3)), static_cast<float>(num(o, "Speed", 1.0)),
                                              static_cast<float>(num(o, "InitialAngle", 45)),
                                              static_cast<BallNChain::MoveMode>(std::clamp(mode, 0, 2)));
                    if (textures_ && themeSettings_.rawValue("UseChainSpriteSizeForBallNChainGap", false)) {
                        // the picture the chain is drawn with: E_BallNChain "Chain", else Enemy.sprite 0xb6
                        const ESheet* es = enemySheet(3056);
                        const SpriteAnimation* a = es ? es->sheet.animation("Chain") : nullptr;
                        const SpriteSheet* sheet = nullptr;
                        SDL_Texture* tex = nullptr;
                        if (a && !a->frames.empty() && a->frames[0] >= 0 && a->frames[0] < static_cast<int>(es->sheet.frames.size())) {
                            const auto& f = es->sheet.frames[static_cast<size_t>(a->frames[0])];
                            ballNChains_.back().setLinkPicture(f.w, f.h);
                        } else if (sheetWithFrame("Enemy", 0xb6, sheet, tex)) {
                            ballNChains_.back().setLinkPicture(sheet->frames[0xb6].w, sheet->frames[0xb6].h);
                        }
                    }
                    break;
                }
                case 3064:
                    rotoDiscs_.emplace_back(x, y, static_cast<int>(num(o, "Length", 3)), static_cast<float>(num(o, "Speed", 2.25)),
                                            static_cast<float>(num(o, "InitialAngle", 45)));
                    break;
                case 3027:  // Grinder V1: same saw (GrinderV1.h)
                case 3048:
                    grinders_.emplace_back(x, y);
                    grinders_.back().takeTrack(plat_.rails, o);  // on a track it rides it (ours, TrackRail.h)
                    break;
                default: break;
            }
        }
    }
    if (auto it = level_.raw.find("EventObject"); it != level_.raw.end() && it->is_array()) {
        for (const auto& o : *it) {
            if (!o.is_object()) continue;
            const int type = o.value("Type", 0);
            const float x = static_cast<float>(num(o, "X", 0)), y = static_cast<float>(num(o, "Y", 0));
            const int w = static_cast<int>(num(o, "Width", type == 6043 ? 1 : 10));
            const int h = static_cast<int>(num(o, "Height", type == 6043 ? 1 : 16));
            switch (type) {
                case 6045: bumpers_.emplace_back(x, y, false); break;
                case 6034: bumpers_.emplace_back(x, y, true); break;
                case 6991:
                    zoomAreas_.push_back({x, y, std::clamp(w,1,256)*8.f, std::clamp(h,1,256)*16.f,
                        float(std::clamp(double(num(o,"Zoom",150)),100.0,200.0) / 100.0)});
                    break;
                case 6046: snows_.emplace_back(x, y, w, h); break;
                case 6050: {
                    BgmArea a(x, y, w, h, str(o, "BGM"), flag(o, "WholeStage", false));
                    // Overlapping another BGM Area that has a BGM: disabled (the editor's rule; later one loses, inferred).
                    for (const BgmArea& b : bgmAreas_)
                        if (!b.bgm().empty() && b.overlaps(a)) a.enabled = false;
                    bgmAreas_.push_back(std::move(a));
                    break;
                }
                case 6043:
                    speechPoints_.emplace_back(x, y, w, h, unescapeLevelText(str(o, "Message")), static_cast<int>(num(o, "SpeechType", 0)),
                                               flag(o, "ShowHint", true), flag(o, "Repeat", false),
                                               static_cast<int>(num(o, "DelayForEachCharacter", 4)), flag(o, "PauseGame", false));
                    break;
                case 6009: {
                    const long long color = static_cast<long long>(num(o, "Color", -1));
                    warpTexts_.emplace_back(x, y, unescapeLevelText(str(o, "Text")), flag(o, "IsFront", false), flag(o, "Shadow", false),
                                            static_cast<int>(num(o, "ActionType", 0)), static_cast<unsigned>(color),
                                            static_cast<float>(num(o, "Scale", 1.0)));
                    if (const auto sh = o.find("ShinyColor"); sh != o.end() && sh->is_number()) {
                        warpTexts_.back().shiny = true;
                        warpTexts_.back().shinyColor = static_cast<unsigned>(static_cast<long long>(sh->get<double>()));
                    }
                    break;
                }
                case 6055:
                case 6058: {
                    StageArea a;
                    a.x = x;
                    a.y = y;
                    a.widthTiles = std::max(1, static_cast<int>(num(o, "Width", type == 6055 ? 10 : 2)));
                    a.heightTiles = std::max(1, static_cast<int>(num(o, "Height", type == 6055 ? 15 : 2)));
                    if (type == 6055)
                        environmentSwitches_.push_back({a, static_cast<int>(num(o, "Environment", 0)), flag(o, "KeepEnvironment", false)});
                    else
                        teleporters_.push_back({a, static_cast<int>(num(o, "Index", 0)), static_cast<int>(num(o, "TargetIndex", 0))});
                    break;
                }
                case 6016:
                    warpFlags_.push_back({x, y, false});
                    break;
                case 6056: {
                    BoundaryWarp b;
                    b.x = x;
                    b.y = y;
                    b.widthTiles = std::max(1, static_cast<int>(num(o, "Width", 16)));
                    b.heightTiles = std::max(1, static_cast<int>(num(o, "Height", 1)));
                    b.direction = static_cast<int>(num(o, "Direction", 0)) == 1 ? 1 : 0;
                    b.index = static_cast<int>(num(o, "Index", 0));
                    b.targetIndex = static_cast<int>(num(o, "TargetIndex", 0));
                    b.stage = str(o, "StageName");
                    b.endOfStage = flag(o, "IsEndOfStage", false);
                    boundaryWarps_.push_back(std::move(b));
                    break;
                }
                default: break;
            }
        }
    }
}

// "Name" = a track of the stage's style (the normal BGM lookup); "Style:Name" = that style's BGM folder, across the
// data folders (the level's own first), then the shared Resources/BGM.
std::string LevelViewer::librarySongFile(const std::string& id) const {
    if (auto c = songFileCache_.find(id); c != songFileCache_.end()) return c->second;
    std::string embedded;
    if (auto it = level_.raw.find("MVRMidis"); it != level_.raw.end() && it->is_object())
        if (auto e = it->find(id); e != it->end() && e->is_string()) embedded = e->get<std::string>();
    return songFileCache_[id] = musiclib::resolve(id, embedded);
}

void LevelViewer::refreshStageMusic() {
    stageMusic_.clear();
    songFileCache_.clear();
    const auto it = level_.raw.find("MVRMusic");
    if (it == level_.raw.end() || !it->is_string() || it->get<std::string>().empty()) {
        // Ours: a style's theme may name a music-library song ("MvrMusic" in its ThemeDefinition: the SM64 style's
        // course songs). The stage's own MVRMusic wins; a song not on this PC leaves the theme's BGM playing.
        if (auto td = themeSettings_.definitions().find("ThemeDefinition"); td != themeSettings_.definitions().end() && td->is_array())
            for (const auto& t : *td) {
                if (!t.is_object() || !t.contains("MvrMusic")) continue;
                std::string a = jsonGet(t, "Name", std::string()), b = theme_.name;  // wrong types: none (A-86)
                for (auto* s : {&a, &b}) std::transform(s->begin(), s->end(), s->begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                if (a == b) { stageMusic_ = librarySongFile(jsonGet(t, "MvrMusic", std::string())); break; }
            }
        return;
    }
    stageMusic_ = librarySongFile(it->get<std::string>());
    if (stageMusic_.empty()) SDL_Log("Music: \"%s\" is not on this PC; playing the style's music", it->get<std::string>().c_str());
}

std::string LevelViewer::resolveAreaBgm(const BgmArea& a) const {
    // "Music/<id>": a music library song (ours); missing -> "" (the stage music keeps playing)
    if (a.bgm().rfind(musiclib::kAreaPrefix, 0) == 0) return librarySongFile(a.bgm().substr(std::string(musiclib::kAreaPrefix).size()));
    if (a.style().empty() || levelFiles_.empty()) return a.track();
    std::vector<std::string> roots{dataDirs_[levelRoots_[current_]]};
    for (const auto& d : dataDirs_) if (d != roots.front()) roots.push_back(d);
    SoundLibrary lib;
    const std::string path = lib.findMusic(a.track(), SoundLibrary::styleDirs(roots, a.style(), "", "BGM"));
    return path.empty() ? a.track() : path;
}

bool LevelViewer::updateSpeech() {
    const float px = player_.x(), py = player_.y(), ph = player_.height();
    bool pause = false;
    for (SpeechPoint& s : speechPoints_) {
        // The original overlaps Mario's box with the area; Mario's centre is used here (inferred, same for 1-tile areas).
        const bool inside = !s.gone() && dyingTicks_ == 0 && s.contains(px, py - ph * 0.5f);
        s.tick(inside, pressToTalk_, talkPress_);  // Press to talk: waits for Up / a tap (cutscenes stay automatic)
        if (s.pausing()) pause = true;
    }
    return pause;
}

LevelViewer::TalkPrompt LevelViewer::talkPrompt() const {
    // Which speaker (if any) wants the prompt right now, and where it stands in the world.
    int id = -1;
    float wx = 0, wy = 0;
    if (playing_ && dyingTicks_ == 0 && !dlg_.on) {
        int i = 0;
        for (const NonPlayerCharacter& npc : b3_.npcs) {
            if (!npc.isTalking() && npc.inRange() && npc.waitsForPress(pressToTalk_)) {
                id = i; wx = npc.x(); wy = npc.y() - 32.0f;  // over a 2-tile speaker
                break;
            }
            ++i;
        }
        if (id < 0 && pressToTalk_) {
            int j = 0;
            for (const SpeechPoint& s : speechPoints_) {
                if (s.waitingForPress()) { id = 100000 + j; wx = s.x(); wy = s.top(); break; }
                ++j;
            }
        }
    }
    // Smoothing (wall clock, so it is the same at any frame rate): fade in / out over 0.15 s; after the speaker is gone it is
    // held 0.12 s before fading, so stepping on and off the edge of the range does not flicker.
    constexpr float kFade = 0.15f, kHold = 0.12f;
    TalkSmooth& t = talkSmooth_;
    const double now = static_cast<double>(SDL_GetTicks64()) / 1000.0;
    const float dt = t.last > 0 ? std::clamp(static_cast<float>(now - t.last), 0.0f, 0.1f) : 0.0f;
    t.last = now;
    if (id >= 0) {
        if (t.id != id && t.a <= 0) t.a = 0;  // a new speaker after it had gone: fade in fresh
        t.id = id; t.wx = wx; t.wy = wy; t.lostFor = 0; t.want = true;
    } else {
        t.lostFor += dt;
        if (t.lostFor > kHold) t.want = false;
    }
    t.a = t.want ? std::min(1.0f, t.a + dt / kFade) : std::max(0.0f, t.a - dt / kFade);
    TalkPrompt p;
    if (t.id < 0 || (!t.want && t.a <= 0.0f)) { t.id = -1; return p; }
    p.on = true;
    p.alpha = t.a;
    p.screenX = static_cast<float>(t.wx - camDrawX_);
    p.screenY = static_cast<float>(t.wy - camDrawY_);
    return p;
}

void LevelViewer::updateBoomerangs(bool runPressed) {
    if (form_ == powerup::Form::Boomerang && runPressed && boomerangs_.empty() && dyingTicks_ == 0 && frozenTicks_ == 0 && !yoshiMounted()) {
        const float dir = static_cast<float>(player_.facing());
        boomerangs_.emplace_back(player_.x() + dir * 8.0f, player_.y() - player_.height() * 0.6f, player_.facing(), player_.vx());
        throwTicks_ = 8;
    }
    const float px = player_.x(), py = player_.y(), ph = player_.height();
    for (Boomerang& b : boomerangs_) {
        b.tick();
        if (b.spinSound()) playSE("BoomerangSpin");
        if (b.x() < camX_ - 2 * T || b.x() > camX_ + screenLayout().worldW + 2 * T || b.y() < camY_ - 4 * T ||
            b.y() > camY_ + screenLayout().worldH + 2 * T) { b.pop(); continue; }
        if (b.catchable() && boxesOverlap(b.x() - 6, b.y() - 6, b.x() + 6, b.y() + 6, px - player_.halfWidth(), py - ph, px + player_.halfWidth(), py)) {
            b.pop();  // caught
            continue;
        }
        // Hits: knocks out what it touches. The original boomerang then bounces off and drops (vx ±1, vy -2); here it
        // just ends (simplified).
        for (Enemy& e : enemies_) {
            if (e.state() == Enemy::State::Gone || e.state() == Enemy::State::KnockedAway || e.state() == Enemy::State::Squashed) continue;
            if (std::fabs(e.x() - b.x()) < e.halfWidth() + 6 && b.y() > e.y() - e.height() - 6 && b.y() < e.y() + 6) {
                e.knockAway(b.x());
                score_ += 200;
                playSE("Kicked");
                b.pop();
                break;
            }
        }
        if (!b.alive()) continue;
        for (IceBrothers& i : iceBros_)
            if (!i.knockedAway() && std::fabs(i.x() - b.x()) < i.halfWidth() + 6 && b.y() > i.y() - i.height() - 6 && b.y() < i.y() + 6) {
                i.knockAway(b.x());
                score_ += 1000;
                playSE("Kicked");
                b.pop();
                break;
            }
    }
    boomerangs_.erase(std::remove_if(boomerangs_.begin(), boomerangs_.end(), [](const Boomerang& b) { return !b.alive(); }), boomerangs_.end());
}

void LevelViewer::updateV78Objects() {
    auto collide = [this](int tx, int ty) { return collisionAt(tx, ty); };
    const float px = player_.x(), py = player_.y(), ph = player_.height();
    // fl / ft / fr: the terrain box (bumpers); ml / mt / mr: the hurt box for enemies and hazards.
    const float fl = px - player_.halfWidth(), fr = px + player_.halfWidth(), ft = py - ph, mb = py;
    float ml, mt, mr;
    hurtBox(ml, mt, mr);
    const bool alive = dyingTicks_ == 0;

    // Frozen Mario: 120 ticks, counting twice as fast in the last 60 (FrozenIce @ 0x0045e640, confirmed).
    if (frozenTicks_ > 0) frozenTicks_ = std::max(0, frozenTicks_ - (frozenTicks_ < 60 ? 2 : 1));

    // Ice Bros: woken near the screen (activation range inferred, like the walkers).
    for (IceBrothers& b : iceBros_) {
        if (b.gone() || b.x() < camX_ - 4 * T || b.x() > camX_ + screenLayout().worldW + 4 * T) continue;
        if (b.tick(collide, px, stageGravity_)) iceBalls_.emplace_back(b.handX(), b.handY(), b.facing());
        if (!alive || b.knockedAway()) continue;
        // Fireballs knock it out.
        for (Fireball& f : fireballs_)
            if (f.alive() && std::fabs(b.x() - f.x()) < b.halfWidth() + 4 && f.y() > b.y() - b.height() - 4 && f.y() < b.y() + 4) {
                b.knockAway(f.x());
                f.pop();
                score_ += 1000;
                playSE("Kicked");
                break;
            }
        if (b.knockedAway()) continue;
        if (!boxesOverlap(ml, mt, mr, mb, b.x() - b.halfWidth(), b.y() - b.height(), b.x() + b.halfWidth(), b.y())) continue;
        if (starTicks_ > 0) { b.knockAway(px); awardKill(1000); playSE("Kicked"); continue; }
        if (player_.vy() > 0 && prevPY_ <= b.y() - b.height() * 0.5f) {
            b.knockAway(px);  // stomped: one hit (inferred)
            player_.bounce(input_.jump);
            score_ += 1000;
            playSE("Pressed");
        } else {
            hurtPlayer();
            if (dyingTicks_ > 0) return;
        }
    }
    for (IceBall& ball : iceBalls_) {
        ball.tick(collide);
        if (ball.x() < camX_ - 4 * T || ball.x() > camX_ + screenLayout().worldW + 4 * T) ball.pop();
        if (!ball.alive() || !alive) continue;
        if (boxesOverlap(ml, mt, mr, mb, ball.x() - 4, ball.y() - 8, ball.x() + 4, ball.y())) {
            // Freeze unless Mario can't be frozen (vfunction197 @ 0x00672a90): dying, starred, blinking, already frozen.
            if (starTicks_ <= 0 && invincibleTicks_ <= 0 && frozenTicks_ == 0) {
                frozenTicks_ = 120;
                playSE("Freeze");
            } else {
                playSE("IceBallBreak");
            }
            ball.pop();
        }
    }
    iceBalls_.erase(std::remove_if(iceBalls_.begin(), iceBalls_.end(), [](const IceBall& b) { return !b.alive(); }), iceBalls_.end());

    // Rotating / standing hazards: always harmful.
    auto hazard = [&] {
        hurtPlayer();
        return dyingTicks_ > 0;
    };
    // Giant Mario: both take his kind 0x10 and go (attackEnemies, after these ticks); a ball that swings into him this tick
    // must not hurt him first (review: he stood still and shrank).
    const bool giant = form_ == powerup::Form::Giant && player_.giant();
    for (BallNChain& b : ballNChains_) {
        b.tick();
        float l, t, r, bt;
        b.hitbox(l, t, r, bt);
        if (alive && !giant && boxesOverlap(ml, mt, mr, mb, l, t, r, bt) && hazard()) return;
    }
    for (RotoDisc& d : rotoDiscs_) {
        d.tick();
        const float h = RotoDisc::kSize / 2;
        if (alive && !giant && boxesOverlap(ml, mt, mr, mb, d.x() - h, d.y() - RotoDisc::kSize, d.x() + h, d.y()) && hazard()) return;
    }
    if (giant)
        attackEnemies(player_.x() - player_.halfWidth() - 1.0f, player_.y() - player_.height() - 1.0f, player_.x() + player_.halfWidth() + 1.0f,
                      player_.y() + 1.0f, hit::Giant, player_.x(), AttackLists::Hazards);
    for (Grinder& g : grinders_) {
        g.tick(&plat_.rails, static_cast<float>(level_.heightTiles * T));
        if (alive && g.touches(ml, mt, mr, mb) && hazard()) return;
    }

    // Bumpers push Mario away from their centre.
    for (Bumper& b : bumpers_) {
        b.tick(objRand());
        float l, t, r, bt;
        b.hitbox(l, t, r, bt);
        if (!alive || !boxesOverlap(fl, ft, fr, mb, l, t, r, bt)) continue;
        Bumper::Push p;
        if (b.touch(px, py - ph * 0.5f, player_.vx(), player_.vy(), player_.facing(), p)) {
            if (p.fromAbove) {
                // On top of it (FUN_005e1bf0, then state 0x22's entry in FUN_005d2b50) [C]: a hop of 6, or 9.2 with Jump held; a
                // direction held against the push turns it by 1. The gravity of that state is ours (the normal fall).
                const float dx = px - b.x();
                p.vx = dx / 16.0f;
                if (input_.left && dx > 0) p.vx -= 1.0f;
                if (input_.right && dx < 0) p.vx += 1.0f;
                p.vy = input_.jump ? -9.2f : -6.0f;
            }
            player_.push(p.vx, p.vy);
            playSE(p.fromAbove && input_.jump ? "JumpBumperLong" : "JumpBumper");
        }
    }

    // Weather and music areas.
    const float mid = py - ph * 0.5f;
    float zoom = 1;
    for (const auto& zone : zoomAreas_) {
        if (zone.contains(px, mid)) { zoom = zone.scale; break; }
    }
    areaZoom_ += std::clamp(zoom - areaZoom_, -0.025f, 0.025f);
    for (const auto& j : jets_) {
        const float dist = (px-j.x)*j.dx + (mid-j.y)*j.dy;
        const float side = (px-j.x)*j.dy - (mid-j.y)*j.dx;
        if (dist < 0 || dist > j.length || std::fabs(side) > 13) continue;
        const float along = player_.vx()*j.dx + player_.vy()*j.dy;
        if (along < 3.5f) {
            const float impulse = std::min(3.5f-along, .65f);
            player_.push(player_.vx()+j.dx*impulse, player_.vy()+j.dy*impulse);
        }
        break;
    }
    for (Snow& s : snows_)
        s.tick((snowy_ && &s == &snows_.front()) || s.contains(px, mid), tick_, static_cast<float>(camX_), static_cast<float>(camY_),
               static_cast<float>(screenLayout().worldW), static_cast<float>(screenLayout().worldH));
    std::string area;
    for (const BgmArea& a : bgmAreas_)
        if (a.enabled && !a.bgm().empty() && a.contains(px, py - ph * 0.5f)) {
            const std::string file = resolveAreaBgm(a);
            if (file.empty() && a.bgm().rfind(musiclib::kAreaPrefix, 0) == 0) continue;  // song not on this PC: stage music
            area = a.bgm();
            areaBgmFile_ = file;
            break;
        }
    areaBgm_ = area;
    if (area.empty()) areaBgmFile_.clear();

    // Poison skulls float up and fade (5065 EffectPoisonSkull @ 0x00444160: vy -0.5, x0.9 per tick for 60 ticks,
    // removed at 80; confirmed).
    for (PoisonSkull& s : skulls_) {
        ++s.t;
        if (s.t <= 60) { s.y += s.vy; s.vy *= 0.9f; }
    }
    skulls_.erase(std::remove_if(skulls_.begin(), skulls_.end(), [](const PoisonSkull& s) { return s.t >= 80; }), skulls_.end());

    updateBatch1();  // Fire Bar, Podoboo, Thwomp, Dry Bone, Hammer Bro, Checkpoint (LevelViewerBatch1.cpp)
    updateFinal();   // Vine item growth, Frozen Ice, Loop Resetter (LevelViewerFinal.cpp)
    updateBatch3();  // Enemy Generator, Loop Handler / Flag (LevelViewerBatch3.cpp)
    updatePlatforms();  // Lift, Sky Lift (LevelViewerPlatforms.cpp)
    updateClouds();     // Cloud Flower: the clouds and their platforms (LevelViewerClouds.cpp)
    updateBatch2();  // Axe, Bowser, Bill Blaster, Chain Chomp, Goal Post, Princess, Spring (LevelViewerBatch2.cpp)
    updateNotes();   // Note / Music / Marimba blocks: landing bounce, side bumps (LevelViewerNotes.cpp)
    updateDoors();   // doors / P-switch timer (LevelViewerDoors.cpp)
    updateEffects();
    updateBlockTiles();  // Donut 64, Flip 152, Death 136, Spike 66 (LevelViewerBlockTiles.cpp)
    updateOnOff();   // On/Off switch busy timer and 6062 button (LevelViewerOnOff.cpp)
    updateWarpZones();  // 6009 text show/blink/fall, 6016 flag spawn, 6056 boundary warp
    updateStageAreas();  // 6055 Environment Switcher, 6058 Teleporter
}

// 6009 text / 6016 flag / 6056 boundary warp. Text pages and the camera page are 256 px, like the original
// (the show rule in WarpZoneText::vfunction32). The boundary warp's exact trigger band is off-screen in the
// original's collision box; here the object's own top/bottom line is used, which is where the shipped levels
// put it (inferred from the five Demo 2.1 warps: all have Y at the line they enter from).
void LevelViewer::updateWarpZones() {
    const float worldW = static_cast<float>(screenLayout().worldW);
    for (WarpZoneText& t : warpTexts_) t.tick(static_cast<float>(camX_), worldW);

    for (WarpZoneFlag& f : warpFlags_) {
        if (f.fired) continue;
        const int page = static_cast<int>(std::floor(f.x / 256.0f));
        if (static_cast<int>(std::floor(camX_ / 256.0)) < page) continue;
        warpTexts_.emplace_back(static_cast<float>(page * 256 + 40), 112.0f, "WELCOME TO WARP ZONE!", false, false, 0,
                                0xFFFFFFFFu, 1.0f);
        f.fired = true;
    }

    if (warpCooldown_ > 0) --warpCooldown_;
    if (warpCooldown_ > 0 || dyingTicks_ > 0 || !playing_) return;

    const float px = player_.x(), py = player_.y(), ph = player_.height();
    const float ml = px - player_.halfWidth(), mr = px + player_.halfWidth(), mt = py - ph, mb = py;
    for (BoundaryWarp& b : boundaryWarps_) {
        if (b.used) continue;
        const float half = b.widthTiles * T * 0.5f;
        if (mr < b.x - half || ml > b.x + half) continue;
        const bool hit = b.direction == 0 ? (mt <= b.y) : (mb >= b.y + b.heightTiles * T);
        if (!hit) continue;
        if (b.endOfStage) {  // GameStateBoundaryWarp with IsEndOfStage (FUN_00638380): the stage is cleared [C]
            if (endStageHere()) b.used = true;
            return;
        }
        b.used = true;
        if (!b.stage.empty()) {
            const KeepClock clock(*this);
            if (goToSubStage(b.stage, b.targetIndex)) { warpCooldown_ = 80; return; }
            continue;
        }
        for (const BoundaryWarp& other : boundaryWarps_) {
            if (&other == &b) continue;
            if (other.index != b.targetIndex || other.targetIndex != b.index) continue;
            player_.spawn(other.x, other.direction == 0 ? other.y + 16.0f : other.y);
            prevPX_ = player_.x();
            prevPY_ = player_.y();
            warpCooldown_ = 80;
            followCamera(true);
            return;
        }
    }
}

// 6055 Environment Switcher and 6058 Teleporter (ours, StageAreas.h).
void LevelViewer::updateStageAreas() {
    if (!playing_ || dyingTicks_ > 0) return;
    const float px = player_.x(), py = player_.y(), ph = player_.height();
    environmentNow_.tick(environmentSwitches_, px, py - ph * 0.5f);
    if (teleporters_.empty()) return;
    // A soft shimmer shows where a teleporter is: the original's own sparkle.
    if (stageTick_ % 14 == 0)
        for (const Teleporter& t : teleporters_) {
            if (t.right() < camX_ - 16 || t.left() > camX_ + screenLayout().worldW + 16) continue;
            const int n = static_cast<int>(stageTick_ / 14);
            const float fx = static_cast<float>((n * 5) % 8 + 0.5f) / 8.0f, fy = static_cast<float>((n * 3) % 5 + 0.5f) / 5.0f;
            spawnPiece(FxKind::MegaStar, t.left() + (t.right() - t.left()) * fx, t.top() + (t.y - t.top()) * fy + 8.0f, 0, -0.35f);
        }
    const Teleporter* to = teleportRule_.tick(teleporters_, px - player_.halfWidth(), py - ph, px + player_.halfWidth(), py);
    if (!to) return;
    dustPuff(px, py - ph * 0.5f, 4);
    player_.spawn(to->x, to->y);
    prevPX_ = player_.x();
    prevPY_ = player_.y();
    followCamera(true);
    dustPuff(to->x, to->y - ph * 0.5f, 4);
    playSE("PipeEnter");
}

// The editor's marks: half day, half night; and two rings with a way between them. The original has no picture for either.
void LevelViewer::drawAreaIcon(SDL_Renderer* r, int type, int x, int y) {
    const auto box = [&](int bx, int by, int w, int h, uint32_t c) {
        SDL_SetRenderDrawColor(r, (c >> 16) & 255, (c >> 8) & 255, c & 255, 255);
        const SDL_Rect rc{x + bx, y + by, w, h};
        SDL_RenderFillRect(r, &rc);
    };
    if (type == 6991) {
        box(1,1,14,14,0x112946);
        box(2,2,10,10,0x64eada); box(3,3,8,8,0x194765);
        box(6,4,2,6,0xffffff); box(4,6,6,2,0xffffff);
        box(11,11,3,3,0x64eada); box(13,13,3,3,0x64eada);
        return;
    }
    if (type == 2991) {
        box(3,1,10,14,0x132030); box(1,3,14,10,0x132030);
        box(4,2,8,12,0xffbe30); box(2,4,12,8,0xffbe30);
        box(5,3,6,10,0x34305e); box(3,5,10,6,0x34305e);
        box(5,5,3,2,0xffffff); box(9,10,2,1,0xed65a1);
        return;
    }
    if (type == 3991 || type == -3991) {
        const uint32_t c = type < 0 ? 0xff482d : 0x17b7b0;
        box(2,6,12,7,0x142338); box(3,5,10,7,c);
        for (int i : {0,1}) {
            box(i*12,3,4,5,c); box(i*14,3,2,2,0x142338);
            box(4+i*5,3,3,5,0xffffdb); box(5+i*5,5,1,2,0x142338);
            box(2+i*9,12,3,2,0x142338); box(1+i*11,14,3,1,c);
        }
        box(6,9,4,1,0x142338);
        return;
    }
    if (type == 6055) {
        box(1, 1, 7, 14, 0x58B0F8); box(8, 1, 7, 14, 0x182048);
        box(5, 5, 3, 6, 0xF8D038); box(4, 6, 1, 4, 0xF8D038);
        box(8, 5, 3, 6, 0xE8E8F8); box(11, 6, 1, 4, 0xE8E8F8);
        box(3, 3, 1, 1, 0xF8D038); box(3, 12, 1, 1, 0xF8D038); box(2, 8, 1, 1, 0xF8D038);
        box(12, 3, 1, 1, 0xFFFFFF); box(13, 11, 1, 1, 0xFFFFFF); box(10, 13, 1, 1, 0xFFFFFF);
        return;
    }
    box(1, 1, 14, 14, 0x382070);
    const auto ring = [&](int rx, int ry, uint32_t c) {
        box(rx + 1, ry, 4, 1, c); box(rx + 1, ry + 5, 4, 1, c); box(rx, ry + 1, 1, 4, c); box(rx + 5, ry + 1, 1, 4, c);
    };
    ring(2, 8, 0x58E8F8);
    ring(8, 2, 0xF8A0F8);
    box(7, 8, 1, 1, 0xFFFFFF); box(8, 7, 1, 1, 0xFFFFFF);
}

// Text objects use the fixed-pitch Font grid (8 px a character, spaces included), not the proportional FontPP of the
// Speech Point bubbles: Demo 2.1's draw queue for "+Let's Go!+" puts "Collect The Red Coins!" at x0 + 8 * i, frame =
// character code, shadow at (+1, +1) [C, measured 2026-12-09]. Loaded on first use.
const BitmapFont& LevelViewer::gridFont() {
    if (!warpTextFontTried_) {
        warpTextFontTried_ = true;
        // The shared Resources/Sprite/Font.png, never a style's own Font.png (SMB's has other lowercase letters): all 3,462
        // level-text glyphs in Demo 2.1's first frames come from the shared sheet [I: draw check, E:/mvr_tmp/parity/draw2/orig].
        // TextureCache::get takes the full path as the name; without that file, the style-searched "Font" is used.
        const fs::path shared = fs::path(dataDir_) / "Resources" / "Sprite" / "Font";
        warpTextFont_ = BitmapFont::fixedGrid(vfs::exists(fs::path(shared).concat(".png")) ? shared.string() : std::string("Font"));
    }
    return warpTextFont_;
}

void LevelViewer::drawWarpZoneText(int cx, int cy, bool front) {
    if (warpTexts_.empty()) return;
    if (!gridFont().loaded()) return;
    const int worldW = screenLayout().worldW, worldH = screenLayout().worldH;
    for (const WarpZoneText& t : warpTexts_) {
        if (t.front != front || !t.visible() || t.text.empty()) continue;
        const float sxf = t.x - 8.0f - static_cast<float>(cx);
        const float syf = t.y - 16.0f - static_cast<float>(cy);
        const int tw = warpTextFont_.textWidth(t.text), th = warpTextFont_.textHeight(t.text);
        if (sxf + tw * t.scale < -16 || syf + th * t.scale < -16 || sxf > worldW + 16 || syf > worldH + 16) continue;
        const unsigned argb = t.color | 0xFF000000u;
        if (t.scale <= 0.0f) continue;
        // Beta 6: text moves at sub-pixel positions like sprites (free world pass): the camera's fraction (worldSubpixel), the
        // between-ticks position of a rising text (Action 2), and the exact x / y go into the glyphs as a float offset.
        const bool smooth = worldFree();
        double subX = 0.0, subY = 0.0;
        if (smooth) {
            worldSubpixel(subX, subY);
            double lx = 0.0, ly = 0.0;
            worldLerp(lx, ly);  // the same per-object shift sprites and bubbles carry (snapped() adds it too)
            subX += lx;
            subY += ly;
            if (playing_ && t.action == 2) subY += 0.5 * (1.0 - alpha_);  // it rose 0.5 px last tick: draw between the two
        }
        const double sc = t.scale;
        const double ex = sxf / sc, ey = syf / sc;
        const int ix = smooth ? static_cast<int>(std::floor(ex)) : static_cast<int>(std::lround(ex));
        const int iy = smooth ? static_cast<int>(std::floor(ey)) : static_cast<int>(std::lround(ey));
        // In pixel mode snap the origin BEFORE dividing by the text scale.
        // Otherwise a 2x label moves two pixels at once while its wall moves one.
        const double dx = smooth ? ex + subX / sc : std::round(sxf) / sc;
        const double dy = smooth ? ey + subY / sc : std::round(syf) / sc;
        BitmapFont::setSubpixel(dx - ix, dy - iy);
        // A shining text (ShinyColor) is drawn letter by letter on the font's 8 px grid; a plain one in one go.
        const auto drawText = [&] {
            if (!t.shiny) { warpTextFont_.draw(renderer_, *textures_, t.text, ix, iy, argb, BitmapFont::Align::Left, t.shadow); return; }
            const int lineH = std::max(1, warpTextFont_.textHeight("A"));
            int col = 0, row = 0;
            for (const char ch : t.text) {
                if (ch == '\n') { col = 0; ++row; continue; }
                if (ch != ' ')
                    warpTextFont_.draw(renderer_, *textures_, std::string(1, ch), ix + col * 8, iy + row * lineH,
                                       t.colorAt(t.x - 8.0f + col * 8.0f * t.scale) | 0xFF000000u, BitmapFont::Align::Left, t.shadow);
                ++col;
            }
        };
        if (std::fabs(t.scale - 1.0f) < 0.001f) {
            drawText();
        } else {
            float sx = 1, sy = 1;
            SDL_RenderGetScale(renderer_, &sx, &sy);
            SDL_RenderSetScale(renderer_, sx * t.scale, sy * t.scale);
            drawText();
            SDL_RenderSetScale(renderer_, sx, sy);
        }
        BitmapFont::setSubpixel(0.0, 0.0);
    }
}

// The flag and boundary warp are invisible in play (the flag only spawns its text). In the editor they get a
// small outline so they can still be found and moved; the original draws Design frame 0x37 for both.
void LevelViewer::drawWarpZoneMarkers(int cx, int cy) {
    if (playing_) return;
    SDL_SetRenderDrawColor(renderer_, 255, 210, 80, 255);
    for (const WarpZoneFlag& f : warpFlags_) {
        SDL_Rect r{static_cast<int>(f.x) - 8 - cx, static_cast<int>(f.y) - 16 - cy, 16, 16};
        SDL_RenderDrawRect(renderer_, &r);
    }
    SDL_SetRenderDrawColor(renderer_, 120, 220, 255, 255);
    const auto area = [&](const StageArea& a, int type) {
        const SDL_Rect r{static_cast<int>(a.left()) - cx, static_cast<int>(a.top()) - cy, a.widthTiles * T, a.heightTiles * T};
        SDL_SetRenderDrawColor(renderer_, 120, 220, 255, 255);
        SDL_RenderDrawRect(renderer_, &r);
        drawAreaIcon(renderer_, type, static_cast<int>(a.x) - T / 2 - cx, static_cast<int>(a.y) - T - cy);
    };
    for (const auto& z : zoomAreas_) {
        const SDL_Rect r{int(z.x-z.halfWidth)-cx,int(z.y-z.height)-cy,int(z.halfWidth*2),int(z.height)};
        SDL_SetRenderDrawColor(renderer_, 112, 241, 207, 255);
        SDL_RenderDrawRect(renderer_, &r);
        drawAreaIcon(renderer_, 6991, int(z.x)-8-cx, int(z.y)-16-cy);
    }
    for (const EnvironmentSwitch& s : environmentSwitches_) area(s, 6055);
    for (const Teleporter& t : teleporters_) area(t, 6058);
    SDL_SetRenderDrawColor(renderer_, 120, 220, 255, 255);
    for (const BoundaryWarp& b : boundaryWarps_) {
        const int w = b.widthTiles * T, h = b.heightTiles * T;
        SDL_Rect r{static_cast<int>(b.x) - w / 2 - cx, static_cast<int>(b.y) - cy, w, h};
        SDL_RenderDrawRect(renderer_, &r);
    }
}

// Pickups of the v7.8 items (ControllableObject::vfunction169). Heart / Heart Container scores and sounds: see
// HealthPoint.h. Boomerang Flower: like the Fire Flower, power state 0x12.
void LevelViewer::collectV78Item(const Item& it) {
    switch (it.kind()) {
        case Item::Kind::Heart:
            playSE("HPGet");
            if (hp_.enabled) {
                hp_.heart();
                score_ += 500;
            } else {
                score_ += 200;
            }
            break;
        case Item::Kind::HeartContainer:
            playSE("HPMaxGet");
            if (hp_.enabled) {
                const int before = hp_.hp;
                hp_.container();
                score_ += 1000;
                if (hp_.hp > before) { loseHpTicks_ = HealthPoint::kLoseHpTicks; loseHpBlink_ = false; }  // the "+" LoseHP
            } else {
                score_ += 200;
            }
            break;
        case Item::Kind::BoomerangFlower:
            playSE("PowerUp");
            score_ += 1000;
            player_.setBig(true);
            setForm(powerup::Form::Boomerang);
            break;
        case Item::Kind::BigCoin:  // 10 / 30 / 50 Coin: BigCoin::vf87 @ 0x0055cbb0 hands its value (0xa / 0x1e / 0x32) to the coin counter
            // v7.8 pick-up FUN_005a4710 spawns EffectCoin 0x13c4/5/6 at the coin: it plays "BigCoin" at age 0, spins and hops for 30
            // ticks, then its score sign adds 1000 / 2000 / 5000 (game/objects/Effects.h BigCoinFx / ScoreFx) [C]. It used to
            // just vanish with the small "Coin" sound and 200 points a coin (Anthony: "right now it's weird").
            playSE("BigCoin");
            flowerCoins_ += it.coinValue();
            cc_.coins += it.coinValue();  // clear conditions: a 10 / 30 / 50 coin counts its value
            for (int i = 0; i < it.coinValue(); ++i) {
                stats::bump(stats::Coins);
                if (++coins_ >= 100) { coins_ -= 100; ++lives_; playSE("1UP"); }
            }
            {
                BigCoinFx fx;
                fx.x = it.x();
                fx.y = it.y();
                fx.value = it.coinValue();
                bigCoinFx_.push_back(fx);
            }
            break;
        default: break;
    }
}

// Sheet picture for the open theme, the same lookup the other sheets use (themedTexture: per folder group, so a
// picture never comes from a data folder whose sheet layout differs).
SDL_Texture* LevelViewer::sheetTexture(const std::string& prefix, const SpriteSheet* sheet) {
    return sheet ? themedTexture(prefix, sheet) : nullptr;
}

// Known pack-art fixes (engine/assets/PackArtFixes.h, ours): the open style is a pack, the picture themedTexture picked
// for this sheet is listed for that pack and frame, and that picture really is the pack's own (its Sprite folder is
// searched first, so a file there is the one drawn). The table lookup comes first: only listed frames touch the disk.
bool LevelViewer::packArtFlipV(const std::string& sheet, int fi) const {
    const StyleCatalog::PackInfo* pack = StyleCatalog::packFor(catalog_.real(level_.gameTheme, level_.theme).style);
    if (!pack) return false;
    auto it = themedImages_.find(sheet);
    if (it == themedImages_.end() || it->second.image.empty()) return false;
    const PackArtFix* fix = findPackArtFix(pack->id, it->second.image, fi);
    return fix && fix->flipV && vfs::exists(fs::path(pack->folder) / "Sprite" / (it->second.image + ".png"));
}

// The 2019 package's shared sheets stop before the frames added in v7.x (Enemy 179, Item 67, Effect 136 frames, against
// 198 / 76 / 137 in v7.8 and 244 / 85 / 162 in Demo 2.1, with the same rects for the frames used here). Those levels
// were made with a 7.x editor, so the newer sheet (and its own folder's picture) stands in. Status: inferred.
bool LevelViewer::sheetWithFrame(const std::string& name, int fi, const SpriteSheet*& sheet, SDL_Texture*& tex, bool hdOnly) {
    static const char* const kHd[] = {"NSMBU", "NSMBWii", "NSMBR", "NSMB"};
    const std::string style = catalog_.real(level_.gameTheme, level_.theme).style;
    const bool hdFamily = std::find_if(std::begin(kHd), std::end(kHd), [&](const char* s) { return style == s; }) != std::end(kHd);
    // Packs may reserve empty frames or ship shorter images. Only accept a drawable frame and its own image.
    const auto usable = [&](const SpriteSheet& candidate) {
        if (fi < 0 || fi >= static_cast<int>(candidate.frames.size())) return false;
        const auto& f = candidate.frames[fi];
        return f.w > 0 && f.h > 0;
    };
    const auto fits = [&]() {
        if (!tex) return false;
        const auto& f = sheet->frames[fi];
        return spriteHasPixels(tex, f.x, f.y, f.w, f.h);
    };
    // One data folder's <name>.sprite with frame fi, and its picture (the sheets are kept in wideSheets_).
    auto wideFrame = [&](const fs::path& dir) -> bool {
        const std::string key = dir.string() + "|" + name;
        auto it = wideSheets_.find(key);
        if (it == wideSheets_.end()) {
            WideSheet w;
            if (vfs::exists(dir / (name + ".sprite"))) try { w.sheet = loadSprite(dir.string(), name); } catch (...) {}
            w.tex = std::make_unique<TextureCache>(renderer_);
            w.tex->setHd(hdTextures_);
            w.tex->setSearchPaths({dir.string()});
            it = wideSheets_.emplace(key, std::move(w)).first;
        }
        WideSheet& w = it->second;
        if (!usable(w.sheet)) return false;
        sheet = &w.sheet;
        // The theme's picture, then Overworld's, then the plain one (the original's order); looked up quietly so a
        // missing theme copy is not logged as a missing picture.
        for (const std::string& pic : {name + theme_.name, name + "Overworld", w.sheet.image})
            if (w.tex->exists(pic) && (tex = w.tex->get(pic)) && fits()) return true;
        return false;
    };
    // hdOnly in an HD style (the NSMB family, Wonder whose BaseTheme is NSMBU) without its own <name>.sprite: objectSheet
    // would find the shared 8-bit one (Demo 2.1 Resources/Sprite/NPC: the 8-bit red Toad in NSMBU / Wonder), so a
    // sibling HD style's sheet (NSMBWii first for NSMBU) comes first. Only when no sibling has the frame does the old way
    // below run (the shared sheet). Which folders hold the sheet is worked out once per style + name (hdSheetPicks_,
    // cleared with the style's sheets), not per NPC per frame. Ours, Beta 6.
    if (hdOnly && (hdFamily || style == "Wonder")) {
        const std::string pk = style + "|" + name;
        auto pit = hdSheetPicks_.find(pk);
        if (pit == hdSheetPicks_.end()) {
            HdSheetPick p;
            for (const std::string& d : styleSpriteDirs_)
                if (vfs::exists(fs::path(d) / (name + ".sprite"))) p.own = true;
            if (!p.own)
                for (const char* sibling : kHd)
                    if (style != sibling)
                        for (const std::string& root : dataDirs_) {
                            const fs::path dir = fs::path(root) / "Resources" / "GameThemes" / sibling / "Sprite";
                            if (vfs::exists(dir / (name + ".sprite"))) p.dirs.push_back(dir.string());
                        }
            pit = hdSheetPicks_.emplace(pk, std::move(p)).first;
        }
        if (!pit->second.own)
            for (const std::string& d : pit->second.dirs)
                if (wideFrame(fs::path(d))) return true;
    }
    sheet = objectSheet(name);
    if (sheet && usable(*sheet)) {
        tex = themedTexture(name, sheet);
        if (fits()) return true;
    }
    // Where the style's own sheet has no such frame: the sibling HD styles first (NSMBU, NSMBWii, NSMBR, NSMB, in that
    // order, Anthony: the NSMBWii Poison Mushroom was the 8-bit one; "do they have Wii? then just use them"), then the
    // shared Resources/Sprite of each data folder (the original's order for the rest). Ours for the siblings.
    std::vector<fs::path> dirs;
    {
        if (hdFamily)
            for (const char* sibling : kHd)
                if (style != sibling)
                    for (const std::string& root : dataDirs_) dirs.push_back(fs::path(root) / "Resources" / "GameThemes" / sibling / "Sprite");
        for (const std::string& root : dataDirs_) dirs.push_back(fs::path(root) / "Resources" / "Sprite");
    }
    for (const fs::path& dir : dirs) {
        if (!vfs::exists(dir)) continue;
        if (wideFrame(dir)) return true;
    }
    return false;
}

void LevelViewer::drawFrame(const SpriteSheet* sheet, SDL_Texture* tex, int fi, float x, float y, int cx, int cy,
                            bool flipX, double angle, float scale, float scaleY) {
    if (!sheet || !tex || fi < 0 || fi >= static_cast<int>(sheet->frames.size())) return;
    const SpriteFrame& f = sheet->frames[fi];
    const float sy = scaleY > 0 ? scaleY : scale;
    const float ox = (flipX ? f.w - f.ox : f.ox) * scale, oy = f.oy * sy;
    SDL_Rect src{f.x, f.y, f.w, f.h};
    const WorldDst w = worldDst(x - ox, y - oy, f.w * scale, f.h * sy, cx, cy);
    SDL_Rect dst{w.ix, w.iy, w.iw, w.ih};
    if (dst.x + dst.w < -32 || dst.x > screenLayout().worldW + 32 || dst.y + dst.h < -32 || dst.y > screenLayout().worldH + 32) return;
    if (worldFree()) drawTextureEx(renderer_, tex, &src, w, angle, flipX ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
    else {
        double lx = 0, ly = 0;  // draw interpolation (Interp.h), in whole game pixels on the pixel grid
        worldLerp(lx, ly);
        if (lx != 0 || ly != 0) {
            dst.x = static_cast<int>(std::lround(w.fx + lx));
            dst.y = static_cast<int>(std::lround(w.fy + ly));
        }
        // Through drawTextureEx so HD styles get the @2x partner (row 5: on the pixel grid every drawFrame picture was the 1x
        // one, e.g. NSMBWii's Poison Mushroom from NSMBU's sheet). dst already holds the offset: drawTextureEx must not add it.
        const WorldLerpScope placed(-lx, -ly);
        drawTextureEx(renderer_, tex, &src, &dst, angle, flipX ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
    }
}

void LevelViewer::drawV78Objects(int cx, int cy) {
    // The theme sample has a pipe, start and Goomba, rendered by the standard
    // structure and enemy passes. Don't load all the other bands' sheets just
    // to traverse empty lists. The facing test adds actors to those bands.
    if (preview_ && !std::getenv("MVR_SAMPLE_TEST")) return;
    // E_<Name> sheet animation frame (EnemySpriteVersion 2 styles), else the Enemy.sprite frame.
    auto enemyFrame = [&](int type, const char* anim, int legacy, float x, float y, bool flip, double angle = 0) {
        if (const ESheet* es = enemySheet(type))
            if (const SpriteAnimation* a = es->sheet.animation(anim); a && !a->frames.empty()) {
                const uint64_t delay = a->delay > 0 ? static_cast<uint64_t>(a->delay) : 6, n = a->frames.size();
                drawFrame(&es->sheet, es->tex, a->frames[static_cast<size_t>((tick_ % (n * delay)) / delay)], x, y, cx, cy, flip, angle);
                return;
            }
        const SpriteSheet* sheet = nullptr;
        SDL_Texture* tex = nullptr;
        if (sheetWithFrame("Enemy", legacy, sheet, tex)) drawFrame(sheet, tex, legacy, x, y, cx, cy, flip, angle);
    };

    // render() calls this once per Demo 2.1 band (objBand_, LevelViewer.h); every list draws in its own band only.
    for (const IceBrothers& b : band(iceBros_, ObjBand::Enemy)) { const auto lerpHere = lerpScope(iceBros_, b);
        if (b.gone()) continue;
        enemyFrame(3054, b.knockedAway() ? "Die" : b.holding() ? "AimWeapon" : "Idle", b.frame(tick_), b.x(), b.y(), b.facing() < 0);  // art faces right (see Enemy::flipX)
    }
    for (const BallNChain& b : band(ballNChains_, ObjBand::Low)) {  // BallNChain / RotoDisc 36 [C]
        const auto& pts = b.points();
        // Chain links (points 1 .. Length-2), then the ball at (p0.x, p0.y + 8). The pivot itself is not drawn.
        for (size_t i = pts.size() - 1; i-- > 1;) enemyFrame(3056, "Chain", 0xb6, pts[i].x, pts[i].y, false);
        enemyFrame(3056, "Ball", 0xb5, pts[0].x, pts[0].y + 8, false);
    }
    for (const RotoDisc& d : band(rotoDiscs_, ObjBand::Low)) enemyFrame(3064, "Idle", d.frame(tick_), d.x(), d.y(), false);
    // Grinder / Bumper: 0x4b = 75, over the pipes (FUN_00499520 [C]). The saw is mirrored across x, then turned (draw check:
    // all 52 Grinder frames in 2.1's first frames have flip x [I]).
    for (const Grinder& g : band(grinders_, ObjBand::Top)) { const auto lerpHere = lerpScope(grinders_, g); enemyFrame(3048, "Idle", Grinder::kFrame, g.x(), g.y(), true, std::fmod(g.angle(), 360.0f)); }

    if (const SpriteSheet* bullets = inBand(ObjBand::High) ? objectSheet("Bullet") : nullptr) {  // projectiles, 70
        SDL_Texture* btex = textures_->get(bullets->image);
        for (const IceBall& b : iceBalls_) { const auto lerpHere = lerpScope(iceBalls_, b); drawFrame(bullets, btex, IceBall::kFrame, b.x(), b.y(), cx, cy); }
        for (const Boomerang& b : boomerangs_) { const auto lerpHere = lerpScope(boomerangs_, b);
            const int fi = b.frame();
            if (fi >= static_cast<int>(bullets->frames.size())) continue;
            const SpriteFrame& f = bullets->frames[fi];
            drawFrame(bullets, btex, fi, b.x() - f.w / 2.0f + f.ox, b.y() - f.h / 2.0f + f.oy, cx, cy);
        }
    }
    if (const SpriteSheet* mo = inBand(ObjBand::Top) ? objectSheet("MapObject") : nullptr) {
        SDL_Texture* tex = sheetTexture("MapObject", mo);
        for (const Bumper& b : bumpers_) { const auto lerpHere = lerpScope(bumpers_, b);
            const float s = b.scale() * b.size() / 48.0f;  // V1 is drawn smaller (40 px box; scale inferred)
            // A style whose MapObject sheet ends before the Bumper (SMB3, SMW, SMAS) drew nothing: take a sheet that has it.
            const SpriteSheet* bs = mo;
            SDL_Texture* bt = tex;
            if (sheetWithFrame("MapObject", b.frame(), bs, bt)) drawFrame(bs, bt, b.frame(), b.x(), b.y(), cx, cy, false, 0, s);
        }
    }
    for (const PoisonSkull& s : band(skulls_, ObjBand::Low)) { const auto lerpHere = lerpScope(skulls_, s);
        const SpriteSheet* fx = nullptr;
        SDL_Texture* tex = nullptr;
        if (sheetWithFrame("Effect", 0x88, fx, tex)) drawFrame(fx, tex, 0x88, s.x, s.y, cx, cy);
    }
    { MVR_PROF(16, "b1"); drawBatch1(cx, cy); }
    { MVR_PROF(17, "b2"); drawBatch2(cx, cy); }
    { MVR_PROF(18, "b3"); drawBatch3(cx, cy); }
    if (!inBand(ObjBand::Low)) return;  // the rest are gizmos / events (33-46)
    { MVR_PROF(19, "final"); drawFinal(cx, cy); }  // (effects: drawn last, at 81, by render)
    drawBlockTiles(cx, cy);  // falling Donut blocks, spinning Flip blocks (LevelViewerBlockTiles.cpp)
    drawKeyFlights(cx, cy);
    drawDoors(cx, cy);  // EventObject 6023 / 6020 (our layer; the original draws them from the event list too)
    drawKeyTrail(cx, cy);  // held keys following Mario, in front of the doors they open
    // Level text without IsFront (WarpZoneText 6009, event default 46): drawn by render() after drawPlatforms, so platform
    // tops (33 in Demo 2.1, docs/layer_order.md) never cover it (#31).
    drawWarpZoneMarkers(cx, cy);
}

// The original's flake is a 32x32 white six-armed snowflake embedded in the exe (EffectSnow::vf8); it is not copied.
// This draws a stand-in of the same size and shape once (placed by eye).
void LevelViewer::drawSnow(int cx, int cy) {
    for (const auto& j : jets_) {
        if (std::fabs(j.x-cx) > screenLayout().worldW+j.length || std::fabs(j.y-cy) > screenLayout().worldH+j.length) continue;
        for (int i=0; i<10; ++i) {
            const float d = std::fmod(float(tick_ % 100000)*2 + i*j.length/10, j.length);
            const float side = float((i*7)%19 - 9);
            const int x = int(j.x+j.dx*d+j.dy*side)-cx, y = int(j.y+j.dy*d-j.dx*side)-cy;
            const int r = 1 + i%3;
            SDL_Rect bubble{x-r,y-r,2*r+1,2*r+1};
            SDL_SetRenderDrawColor(renderer_, 58,202,255,220);
            SDL_RenderDrawRect(renderer_, &bubble);
            SDL_SetRenderDrawColor(renderer_, 236,255,255,255);
            SDL_RenderDrawPoint(renderer_, x-r+1,y-r);
        }
    }
    bool any = false;
    for (const Snow& s : snows_) any = any || !s.flakes().empty();
    if (!any) return;
    noteFallback("STANDIN", "EventObject Snow: snowflake drawn by us (the original's is inside the exe, not copied)");
    if (!flakeTex_) {
        flakeTex_ = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, 32, 32);
        if (!flakeTex_) return;
        std::vector<uint32_t> px(32 * 32, 0);
        auto plot = [&](int x, int y) { if (x >= 0 && y >= 0 && x < 32 && y < 32) px[static_cast<size_t>(y) * 32 + x] = 0xFFFEFEFF; };
        for (int arm = 0; arm < 6; ++arm) {
            const float a = arm * 3.14159265f / 3.0f, c = std::cos(a), s = std::sin(a);
            for (int r = 0; r <= 14; ++r) {
                plot(static_cast<int>(std::lround(15.5f + c * r)), static_cast<int>(std::lround(15.5f + s * r)));
                plot(static_cast<int>(std::lround(16.0f + c * r)), static_cast<int>(std::lround(15.5f + s * r)));
            }
            for (int r = 1; r <= 4; ++r)  // little side twigs
                for (float side : {-1.0f, 1.0f}) {
                    const float b = a + side * 0.7f;
                    plot(static_cast<int>(std::lround(15.5f + c * 9 + std::cos(b) * r)), static_cast<int>(std::lround(15.5f + s * 9 + std::sin(b) * r)));
                }
        }
        SDL_UpdateTexture(flakeTex_, nullptr, px.data(), 32 * 4);
        SDL_SetTextureBlendMode(flakeTex_, SDL_BLENDMODE_BLEND);
    }
    const auto& view = screenLayout();
    int lastAlpha = -1;
    for (const Snow& s : snows_)
        for (const Snow::Flake& f : s.flakes()) {
            // Keep simulating offscreen flakes. Their largest rounded sprite is 6px,
            // so 8px covers rotation, fractional camera shift and pixel rounding.
            if (f.x < cx - 8 || f.x > cx + view.worldW + 8 || f.y < cy - 8 || f.y > cy + view.worldH + 8) continue;
            const int size = std::max(1, static_cast<int>(std::lround(32 * f.scale)));
            SDL_Rect dst{worldScreenX(f.x - size / 2.0, cx), worldScreenY(f.y - size / 2.0, cy), size, size};
            if (lastAlpha != f.alpha) {
                SDL_SetTextureAlphaMod(flakeTex_, static_cast<Uint8>(std::clamp(f.alpha, 0, 255)));
                lastAlpha = f.alpha;
            }
            if (worldFree()) drawTextureEx(renderer_, flakeTex_, nullptr, &dst, f.rot, SDL_FLIP_NONE);  // free: shared shift
            else SDL_RenderCopyEx(renderer_, flakeTex_, nullptr, &dst, f.rot, nullptr, SDL_FLIP_NONE);
        }
}

// Speech bubble: Etc.sprite 9-slice panel + tail, the world font in 0xFF2E2E4B, text wrapped at 200 px (v7.8 SpeechPoint
// draw FUN_00462350 / FUN_00575e60, confirmed). Bubble position: centred over the point's area (placed by eye).
// v7.8's Etc.sprite has the panel at 0x25..0x2d; the Demo 2.1 sheet has the same pieces further on, so the panel is
// found by its shape (equal square corners, a 1-2 px centre).
void LevelViewer::drawSpeech(int cx, int cy) {
    if (speechPoints_.empty()) return;
    const SpriteSheet* etc = objectSheet("Etc");
    SDL_Texture* tex = etc ? textures_->get(etc->image) : nullptr;
    if (!etc || !tex) return;
    int base = -1;
    for (int i = 0; i + 11 < static_cast<int>(etc->frames.size()); ++i) {
        const auto& f = etc->frames;
        const int c = f[i].w;
        if (c >= 3 && c <= 8 && f[i].h == c && f[i + 2].w == c && f[i + 2].h == c && f[i + 6].w == c && f[i + 6].h == c &&
            f[i + 8].w == c && f[i + 8].h == c && f[i + 4].w <= 2 && f[i + 4].h <= 2) { base = i; break; }
    }
    if (!speechFontTried_) {
        speechFontTried_ = true;
        try { speechFont_ = BitmapFont::load((fs::path(dataDir_) / "Resources" / "Sprite").string(), true); } catch (...) {}
    }
    for (const SpeechPoint& s : speechPoints_) {
        if (s.gone()) continue;
        if (!s.active()) {
            if (s.showHint() && base >= 0 && playing_)
                drawFrame(etc, tex, base + 11, s.x(), (s.top() + s.y()) * 0.5f + 4, cx, cy);  // hint icon (0x30)
            continue;
        }
        if (base < 0 || !speechFont_.loaded()) continue;
        // Word wrap at 200 px (measured; over-long words split: game/ui/LevelText.h).
        std::string wrapped;
        for (const std::string& l : wrapLevelText(speechFont_, s.visibleText(), 200)) wrapped += (wrapped.empty() ? "" : "\n") + l;
        const float scale = s.speechType() == 2 ? 2.0f : 1.0f;
        const int tw = std::max(8, speechFont_.textWidth(wrapped)), th = std::max(8, speechFont_.textHeight(wrapped));
        const int pw = static_cast<int>((tw + 10) * scale), phh = static_cast<int>((th + 10) * scale);
        // Centred over the speaker but kept inside the view, so the text never runs out of the window (Anthony); the tail
        // still points at the speaker as far as the bubble reaches.
        const int speakerX = static_cast<int>(s.x()) - cx;
        const int left = clampBubbleLeft(speakerX - pw / 2, pw, screenLayout().worldW);
        const int top = std::max(2, static_cast<int>(s.top()) - cy - phh - 8);
        // 9-slice: corners 5x5, edges stretched.
        auto piece = [&](int idx, int x, int y, int w, int h) {
            const SpriteFrame& f = etc->frames[static_cast<size_t>(base + idx)];
            SDL_Rect src{f.x, f.y, f.w, f.h}, dst{x, y, w, h};
            if (worldFree()) drawTexture(renderer_, tex, &src, &dst);  // free rendering: the shared sub-pixel shift
            else SDL_RenderCopy(renderer_, tex, &src, &dst);
        };
        const int c = static_cast<int>(etc->frames[static_cast<size_t>(base)].w * scale);  // corner size
        piece(0, left, top, c, c);
        piece(1, left + c, top, pw - 2 * c, c);
        piece(2, left + pw - c, top, c, c);
        piece(3, left, top + c, c, phh - 2 * c);
        piece(4, left + c, top + c, pw - 2 * c, phh - 2 * c);
        piece(5, left + pw - c, top + c, c, phh - 2 * c);
        piece(6, left, top + phh - c, c, c);
        piece(7, left + c, top + phh - c, pw - 2 * c, c);
        piece(8, left + pw - c, top + phh - c, c, c);
        {
            const SpriteFrame& f = etc->frames[static_cast<size_t>(base + (s.speechType() == 0 ? 10 : 9))];  // tail
            SDL_Rect src{f.x, f.y, f.w, f.h};
            const int tailX = std::clamp(speakerX, left + c + static_cast<int>(f.w * scale / 2), std::max(left + c + static_cast<int>(f.w * scale / 2), left + pw - c - static_cast<int>(f.w * scale / 2)));
            SDL_Rect dst{tailX - static_cast<int>(f.w * scale / 2), top + phh - 1,
                         static_cast<int>(f.w * scale), static_cast<int>(f.h * scale)};
            if (worldFree()) drawTexture(renderer_, tex, &src, &dst);
            else SDL_RenderCopy(renderer_, tex, &src, &dst);
        }
        // The bubble's pictures move with the camera's sub-pixel part; the text rides the same shift (Beta 6: smooth text).
        double bubSubX = 0.0, bubSubY = 0.0;
        if (worldFree()) {
            double lx = 0.0, ly = 0.0;
            worldSubpixel(bubSubX, bubSubY);
            worldLerp(lx, ly);
            bubSubX += lx;
            bubSubY += ly;
        }
        BitmapFont::setSubpixel(scale == 1.0f ? bubSubX : bubSubX / 2.0, scale == 1.0f ? bubSubY : bubSubY / 2.0);
        struct SubReset { ~SubReset() { BitmapFont::setSubpixel(0.0, 0.0); } } subReset;
        if (scale == 1.0f) speechFont_.draw(renderer_, *textures_, wrapped, left + 5, top + 5, 0xFF2E2E4B);
        else {
            // Type 2 is drawn at scale 2 (text too): render through the renderer scale.
            float sx = 1, sy = 1;
            SDL_RenderGetScale(renderer_, &sx, &sy);
            SDL_RenderSetScale(renderer_, sx * 2, sy * 2);
            speechFont_.draw(renderer_, *textures_, wrapped, (left + c) / 2, (top + c) / 2, 0xFF2E2E4B);
            SDL_RenderSetScale(renderer_, sx, sy);
        }
    }
}

// Options > Show inputs: Demo 2.1's "Controller Helper" input display, FUN_005e9840 [C]. A small pad picture from the Etc
// sheet (NES 0x21, SNES 0x24, SNES 2x 0x27) with one dot per button on top: lit (0x22 / 0x25 / 0x28) while the button is
// held, dark (0x23 / 0x26 / 0x29) when not, at alpha 200. Dot spots per type are the original's (FUN_005e9cd0 calls);
// its button ids 0-5 are Left, Right, Up, Down, Jump (A), Run (B); the SNES pads' 6 (Y) and 8 (X) are Spin and Item
// here [I: the 2.1 ids of those two buttons were not traced]. Positions (+0xf8): 0 under the feet (y + 16, 2x: + 32),
// 1 over the head (top - 8 / - 16), 2-4 the view's bottom (bottom - 8) left (+ 24 / + 48), centre, right (- 24 / - 48).
// Not copied: 2.1 also fades the screen-edge pads to 2 * x alpha while their world x is under 100 (a pad at the left
// edge of a level's start would be almost invisible); ours stays at 200 [I].
// The Etc sheets differ between the Demo and v7.8 data, so the three pads are found by their sizes: the pad, then its
// two dot frames (27x12 + 2x2 + 2x2, 32x16 + 2x2 + 2x2, 61x31 + 3x3 + 3x3 in the Demo sheet).
void LevelViewer::drawInputDisplay(int cx, int cy) {
    if (!showInputs_ || !playing_ || !textures_) return;
    const SpriteSheet* etc = objectSheet("Etc");
    SDL_Texture* tex = etc ? textures_->get(etc->image) : nullptr;
    if (!etc || !tex) return;
    static constexpr int kPadW[3] = {27, 32, 61}, kPadH[3] = {12, 16, 31}, kDot[3] = {2, 2, 3};
    const int type = showInputsType_;
    int base = -1;
    const auto& f = etc->frames;
    for (int i = 0; i + 2 < static_cast<int>(f.size()); ++i)
        if (f[i].w == kPadW[type] && f[i].h == kPadH[type] && f[i + 1].w == kDot[type] && f[i + 1].h == kDot[type] &&
            f[i + 2].w == kDot[type] && f[i + 2].h == kDot[type]) { base = i; break; }
    if (base < 0) return;
    const bool big = type == 2;
    const float side = big ? 48.0f : 24.0f, below = big ? 32.0f : 16.0f;
    const float viewL = static_cast<float>(cx), viewW = static_cast<float>(screenLayout().worldW);
    const float viewB = static_cast<float>(cy + screenLayout().worldH);
    float x = player_.x(), y = player_.y() + below;
    switch (showInputsPos_) {
        case 1: y = player_.y() - player_.height() - below * 0.5f; break;
        case 2: x = viewL + side; y = viewB - 8.0f; break;
        case 3: x = viewL + viewW * 0.5f; y = viewB - 8.0f; break;
        case 4: x = viewL + viewW - side; y = viewB - 8.0f; break;
        default: break;
    }
    struct Dot { int dx, dy; bool held; };
    const PlayerInput& in = input_;
    // FUN_005e9cd0(dx, dy, button) per type, in the original's order.
    const std::vector<Dot> dots =
        type == 0 ? std::vector<Dot>{{-9, -5, in.left}, {-3, -5, in.right}, {-6, -8, in.up}, {-6, -2, in.down}, {5, -4, in.run}, {9, -4, in.jump}}
        : type == 1 ? std::vector<Dot>{{-12, -6, in.left}, {-6, -6, in.right}, {-9, -9, in.up}, {-9, -3, in.down}, {9, -3, in.run},
                                       {12, -6, in.jump}, {6, -6, in.spin}, {9, -9, in.item}}
                    : std::vector<Dot>{{-23, -14, in.left}, {-13, -14, in.right}, {-18, -19, in.up}, {-18, -9, in.down}, {15, -8, in.run},
                                       {21, -14, in.jump}, {9, -14, in.spin}, {15, -20, in.item}};
    Uint8 oldA = 255;
    SDL_GetTextureAlphaMod(tex, &oldA);
    SDL_SetTextureAlphaMod(tex, 200);
    drawFrame(etc, tex, base, x, y, cx, cy);
    for (const Dot& d : dots) drawFrame(etc, tex, base + (d.held ? 1 : 2), x + d.dx, y + d.dy, cx, cy);
    SDL_SetTextureAlphaMod(tex, oldA);
}

}  // namespace mvr
