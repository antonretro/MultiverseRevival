#pragma once
#include <SDL.h>
#include <array>
#include <functional>
#include <map>
#include <string>
#include <vector>
#include "engine/assets/Sprite.h"
#include "engine/ui/Kit.h"
#include "engine/ui/UiKit.h"
#include "game/levels/Adventure.h"
#include "game/levels/MapShop.h"
#include "game/levels/WorldMap.h"
#include "game/states/MenuScreens.h"

namespace mvr {

// The Classic Adventure world map screen (ours, 1.0 Beta 4): Super Mario World's overworld rules in Super Mario Bros.
// Deluxe's look. Map logic: game/levels/WorldMap.h. Art: Ours/WorldMap/Art/worldmap_art.png (cut from the player's own
// SMB Deluxe files by tools/worldmap/make_worldmap_art.py, never in git); without it everything is drawn by code.
//   - A direction walks Mario along an open path to the next node (walk animation); he can't leave the paths.
//   - Jump / Enter on a level, castle or fortress plays it; on a pipe (or a start that leads back) warps to that area;
//     on a Toad house: +1 life, once.
//   - Paths an event reveals draw in one cell at a time (reveal()).
//   - Start / Esc opens the map menu: Save / Shop / Continue / Quit.
//   - Top bar: "WORLD 1-3" (the node under Mario), lives, coins, score; bottom: a preview of the level under Mario.
//   - A Shop pill under the top bar (ours, 1.0 Beta 5.1, game/levels/MapShop.h): banked coins buy extra lives and single-use
//     ability cards; a card bought can be picked for the next course. Up / Down pick an item, Left / Right Buy or Use.
// Mouse / touch: a click on the node at the end of an open path walks there; a click on Mario's node is Enter.
class WorldMapScreen : public MenuScreenBase {
public:
    enum class Action { None, Play, Warp, ToadHouse, Save, Quit, ShopChanged };
    struct Hud { std::string player; int lives = 0, coins = 0, score = 0; };
    // The slot the Shop spends from (bank, lives, cards); null = no Shop pill.
    void setShop(adventure::Slot* slot) { shop_ = slot; }
    bool shopOpen() const { return shopOpen_; }
    void openShop();
    // Tests: act on shop row `row` (catalog order), column 0 Buy / 1 Use, as Confirm would.
    Action shopAct(int row, int col);

    // Art sheet (png + json). False when missing (code-drawn fallback).
    bool loadArt(SDL_Renderer* r, const std::vector<std::string>& oursDirs);
    // The walking Mario on the map: the game's own small-player sheet (frame 0 stands, 1-3 walk).
    void loadMario(const std::string& spriteDir, const std::string& sheet = "MarioSmall");
    // The improved ability-card sheet (abilities::loadImprovedSheet): the Shop shows each card's picture (Anthony row 39).
    void setCards(SpriteSheet s) { cards_ = std::move(s); if (cardsTex_) { SDL_DestroyTexture(cardsTex_); cardsTex_ = nullptr; } }
    // The sea around the map on screens wider / taller than 416 x 240: the water tile over (0, 0, w, h) in UI units,
    // lined up with the map (menu area at (ox, oy)).
    void drawSea(SDL_Renderer* r, int w, int h, int ox, int oy) const;
    // The level preview line for a course stem ("Classic 1-3  by neoarc"), asked lazily.
    void setPreview(std::function<std::string(const std::string&)> fn) { preview_ = std::move(fn); }

    void open(const worldmap::Map& map, worldmap::Progress& progress, const Hud& hud);
    void setHud(const Hud& hud) { hud_ = hud; }
    // Animates paths that just opened (ids in the current area), one cell every few frames.
    void reveal(const std::vector<std::string>& pathIds);
    bool revealing() const { return !revealQueue_.empty(); }
    Action update(const UiInput& in);
    void pointer(int x, int y, bool click);
    void draw(SDL_Renderer* r, const UiSkin& skin) const;

    // After Action::Play: the course stem and node; after Warp: the target area / node (already applied to progress).
    const std::string& course() const { return course_; }
    const std::string& node() const { return progress_->node; }
    bool walking() const { return walking_; }
    int area() const { return progress_ ? progress_->area : 0; }
    // Mario's pixel spot (tests).
    std::array<int, 2> marioPixel() const;
    // Walk / reveal speeds (frames): public for tests to step quickly.
    static constexpr int kStepFrames = 8;    // frames per cell walked
    static constexpr int kRevealFrames = 5;  // frames per path cell revealed

private:
    const worldmap::Area& areaRef() const { return map_->areas[static_cast<size_t>(progress_->area)]; }
    bool startWalk(int dir);
    void drawPictureArea(SDL_Renderer* r, const worldmap::Area& a) const;  // a data-driven picture map's area
    mutable std::map<std::string, SDL_Texture*> pictures_;  // its pictures by path (loaded on first draw)
    void drawPiece(SDL_Renderer* r, const std::string& name, int x, int y, bool flip = false) const;
    // Terrain + paths are drawn into one picture at the Super Mario Bros. Deluxe's own pixel size (8 px per cell: rounded
    // coasts with the scalloped black outline, striped cliffs with foam, sand paths with brown edges, bridges and
    // ladders), shown at 2x. Remade when the area, the open paths or the reveal step change.
    void buildTerrain(SDL_Renderer* r) const;
    void drawCanvas(SDL_Renderer* r, const UiSkin& skin) const;  // the map picture only, in 416 x 240 units
    // The kit pieces over the picture (D13): HUD strip, the card of the level under Mario, the Save / Continue / Quit menu.
    // (mx, my) = the picture's top-left on the output (pixels), k = its whole-number scale.
    void drawOverlay(SDL_Renderer* r, const UiSkin& skin, int mx, int my, int k) const;
    void drawEmpty(SDL_Renderer* r, const UiSkin& skin) const;  // no map data: a kit message
    std::vector<std::vector<std::array<int, 2>>> visibleRuns() const;
    void drawNode(SDL_Renderer* r, const UiSkin& skin, const worldmap::Node& n) const;
    std::string nodeLabel(const worldmap::Node& n) const;

    const worldmap::Map* map_ = nullptr;
    worldmap::Progress* progress_ = nullptr;
    Hud hud_;
    std::function<std::string(const std::string&)> preview_;
    mutable std::map<std::string, std::string> previewCache_;
    // Art.
    mutable SDL_Texture* tex_ = nullptr;
    std::string artPng_;
    std::vector<uint32_t> artPx_;  // the art sheet's pixels (ARGB) for the terrain picture
    int artW_ = 0, artH_ = 0;
    mutable SDL_Texture* terrainTex_ = nullptr;
    mutable SDL_Texture* canvas_ = nullptr;  // the 416 x 240 map picture (draw), shown at a whole-number scale
    mutable SDL_Texture* seaTex_ = nullptr;  // the 8 x 8 sea tile
    mutable std::string terrainKey_;
    SpriteSheet mario_;
    SpriteSheet cards_;                        // the ability-card sheet (setCards); empty = the Shop's star icon
    mutable SDL_Texture* cardsTex_ = nullptr;  // its texture, loaded on first draw
    std::map<std::string, SDL_Rect> pieces_;
    // Walking.
    bool walking_ = false;
    std::vector<std::array<int, 2>> route_;
    std::string target_;
    int walkFrame_ = 0, facing_ = 1;
    // Path reveal: path ids waiting, and how many cells of the front one show.
    std::vector<std::string> revealQueue_;
    int revealCells_ = 0, revealTick_ = 0;
    // Menu.
    bool menuOpen_ = false;
    UiMenu menu_;
    int frame_ = 0;
    std::string course_;
    int clickX_ = -1, clickY_ = -1;
    // Kit overlay state.
    static constexpr int kMenuItems = 4;  // Save / Shop / Continue / Quit
    static constexpr int kShopMaxRows = 12;
    struct Hits {
        bool valid = false;
        kit::FRect card, btn[kMenuItems];
        kit::FRect shopPill, shopWin, shopClose, shopBuy[kShopMaxRows], shopUse[kShopMaxRows];
        int shopRows = 0;
    };
    mutable Hits hits_;
    mutable kit::FocusRim rim_;
    mutable std::string cardNode_;  // the node whose card is showing (the card slides in when it changes)
    mutable float cardAt_ = 0;
    float ptrX_ = -1, ptrY_ = -1;  // the pointer in kit units
    bool menuClick_ = false, confirmClick_ = false;
    std::string hoverSound_;  // set by pointer(), played once by update()
    // Shop (game/levels/MapShop.h).
    adventure::Slot* shop_ = nullptr;
    bool shopOpen_ = false;
    int shopRow_ = 0, shopCol_ = 0;
    int shopClickRow_ = -1, shopClickCol_ = 0;  // a click on a Buy / Use button, acted on by update()
    bool shopPillClick_ = false, shopCloseClick_ = false;
    // The juice: coins flying from the bank to the item bought, the bank counting down, a short message.
    float spendAt_ = -10;
    int spendRow_ = 0, spendAmount_ = 0, bankBefore_ = 0;
    std::string shopMsg_;
    float shopMsgAt_ = -10;
    bool shopMsgBad_ = false;
    int world() const;
    void drawShop(SDL_Renderer* r, const kit::FRect& map) const;
};

}  // namespace mvr
