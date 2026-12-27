#pragma once
#include <algorithm>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
#include "game/objects/BillBlaster.h"
#include "game/objects/BossBridge.h"
#include "game/objects/Bowser.h"
#include "game/objects/ChainChomp.h"
#include "game/objects/GoalPost.h"
#include "game/objects/MapObjectTiles.h"
#include "game/objects/PixelArt.h"
#include "game/objects/Princess.h"
#include "game/objects/Spring.h"

struct SDL_Texture;

namespace mvr {

// The objects of "batch 2" (the next most-used ones): Boss Bridge 6005, Axe 6006, Bowser 3008 (+ his flames), Bill Blaster
// 1018 (+ Bullet Bills it fires), Chain Chomp 3021, Princess 6007, Goal Post 6029, Spring 6017, Trampoline 6008, Wall
// 1020, Water 1023, Pixel Art 6040. Their rules live in game/objects/*; game/states/LevelViewerBatch2.cpp places, runs and
// draws them.
struct Batch2State {
    Batch2State() = default;
    Batch2State(const Batch2State&) = delete;
    Batch2State& operator=(const Batch2State&) = delete;

    std::vector<BossBridge> bridges;
    std::vector<BossBridgeAxe> axes;
    std::vector<Bowser> bowsers;
    std::vector<BowserFire> flames;
    std::vector<BillBlaster> blasters;
    std::vector<ChainChomp> chomps;
    std::vector<Spring> springs;
    std::vector<GoalPost> goalPosts;
    std::vector<Princess> princesses;
    std::vector<PixelArt> arts;
    std::vector<PixelArtImage> images;
    std::vector<SDL_Texture*> artTextures;  // one per image, made when first drawn
    // Rebuild on level load and live editor refresh, never per draw pass. The caller
    // destroys any SDL textures before replacing the pictures, as for reset().
    std::unordered_map<std::string, size_t> imageIndices;
    int maxImageWidth = 0, maxImageHeight = 0;
    void setImages(std::vector<PixelArtImage> pictures) {
        images = std::move(pictures);
        artTextures.assign(images.size(), nullptr);
        imageIndices.clear();
        imageIndices.reserve(images.size());
        maxImageWidth = maxImageHeight = 0;
        for (size_t i = 0; i < images.size(); ++i) {
            imageIndices.try_emplace(images[i].id, i);  // first duplicate wins
            maxImageWidth = std::max(maxImageWidth, images[i].width);
            maxImageHeight = std::max(maxImageHeight, images[i].height);
        }
    }
    size_t imageIndex(const std::string& id) const {
        const auto it = imageIndices.find(id);
        return it == imageIndices.end() ? images.size() : it->second;
    }
    const PixelArtImage* imageFor(const std::string& id) const {
        const size_t index = imageIndex(id);
        return index < images.size() ? &images[index] : nullptr;
    }
    std::vector<WaterRect> water;  // swim zones: Water 1023, River 1014 with CanSwim, Poison / Lava (original registers both)
    std::vector<WaterRect> hurt;   // damage zones: Poison Water 1024, River 1014 with CanHurt
    std::vector<WaterRect> lava;   // instant death: Lava 1025 (ours: the original hurt zone likely kills; inferred)

    // The stage-ending sequences (GameStateCutBridge, GameStateHitGoalPost, GameStateRescuePrincess).
    enum class Seq { None, Cut, PostHit, Rescue } seq = Seq::None;
    int seqTicks = 0;
    int cutBridge = -1;       // index of the bridge being cut, -1 = none to cut
    bool emptyAnnounced = false;
    int emptyAt = 0;
    bool walk = false;        // Mario walks on after the castle jingle starts
    bool keepJingle = false;  // the sequence's own jingle plays; the stage-clear jingle must not replace it
    std::string thanks;       // the Princess's ThankWord
    double stopPush = -1;     // the castle's end moves the stage's camera stop on to here (its right edge), -1 = not yet
    float rescuePage = 0;     // the right edge of her 256 px page: the view runs on to it while she says thanks
    int ledgeX = -1, ledgeY = 0;  // where he pulls himself up when he took the axe from below its ledge, -1 = not needed
    bool rescueReal = false;  // her IsReal: the last castle's words and its "Ending" song
    int rescueAt = 0;         // the tick the words begin (the view is there, or 255 ticks have gone), 0 = not yet
    // Without a ThankWord the original writes its own words on the screen (rescuewords in Princess.h); -1 = none shown yet.
    int wordTicks() const { return seq == Seq::Rescue && thanks.empty() && rescueAt > 0 ? seqTicks - rescueAt : -1; }

    // Back to nothing placed (the textures are the caller's to destroy first).
    void reset() {
        bridges.clear(); axes.clear(); bowsers.clear(); flames.clear(); blasters.clear(); chomps.clear(); springs.clear();
        goalPosts.clear(); princesses.clear(); arts.clear(); images.clear(); artTextures.clear();
        imageIndices.clear();
        maxImageWidth = maxImageHeight = 0;
        water.clear(); hurt.clear(); lava.clear();
        seq = Seq::None; seqTicks = 0; cutBridge = -1; emptyAnnounced = false; emptyAt = 0; walk = false; keepJingle = false;
        thanks.clear();
        stopPush = -1; rescuePage = 0; ledgeX = -1; rescueReal = false; rescueAt = 0;
    }
};

}  // namespace mvr
