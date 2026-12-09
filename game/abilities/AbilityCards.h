#pragma once
#include <SDL.h>
#include <functional>
#include <string>
#include <vector>
#include "engine/assets/Level.h"
#include "engine/assets/Sprite.h"

// Ability cards as small cartridges (the stage-start lives screen inserts them one by one into a holder).
// Interface agreed with the HUD session (per-style lives screen, 1.0 B2/B9): this file owns the card list, the per-stage data
// and the cartridge drawing; the HUD owns the holder, the insert timing, the spin and the sound.
// Look: docs/ui_design_system.md 8.2: 40 x 52 u portrait card, 8 u header band (blue + run glyph = movement, orange + "!" =
// rule), 1 u black outline, 2 u light bevel, art 36 x 36 u. `scale` = pixels per u. Draw only: no animation, no state.
namespace mvr::abilities {

enum class CardKind { Movement, Rule };

struct Card {
    int id = 0;  // the AbilityFlag bit (engine/assets/AbilityFlag.h)
    CardKind kind = CardKind::Movement;
    std::string name;  // the editor's short label (ours), to be localised by the caller
};

// Movement or rule? Ours [I]: the original has one flat list. Rules = cards that change what the stage allows or how it
// is scored (item box, items from shells, health points) or take a control away (no jump, no run); the rest are moves.
CardKind kindOf(int bit);

// The cards a stage turns on, in a stable order: movement cards first, then rules, each in the original's bit order [C order].
// A stage without the "AbilityFlag" key gets ability::defaultFlags(false).
std::vector<Card> stageCards(const Level& level);
std::vector<Card> cardsForFlags(int flags);

// The improved (hi-res cartridge) card sheet: the first data folder whose Resources/Sprite/AbilityFlag.sprite has the 14 named
// card animations (the Demo 2.1 sheet; the v7.8 / Classic 2019 one is 13 small static vignettes with no SuperJump and is NOT
// used). False when no folder has it. The art stays in the data folders, never in git.
bool loadImprovedSheet(const std::vector<std::string>& dataDirs, SpriteSheet& out);

struct Size { int w, h; };
Size cartridgeSize();  // 40 x 52 u

// The card art (the spinning card sprite of AbilityFlag.sprite lives with whoever loads sprites); when set, drawCartridge
// calls it for the 36 x 36 u art area. Without it a plain glyph is drawn.
using ArtDrawer = std::function<void(SDL_Renderer*, int bit, const SDL_Rect& dst)>;
void setArtDrawer(ArtDrawer fn);

// The improved card picture itself (one sprite frame of the improved sheet, drawn nearest-neighbour at `scale` px per sprite
// pixel, centred in the 40 x 52 u cartridge cell whose top-left is x, y at UI scale `uiScale`). `turn` 0..1 picks the spin frame
// (0 = face-on). Use this where the sheet is loaded; false when the sheet has no such card.
bool drawImprovedCard(SDL_Renderer* r, SDL_Texture* tex, const SpriteSheet& sheet, const Card& c, int x, int y, float uiScale,
                      float scale, float turn = 0.0f, SDL_Rect* drawn = nullptr);  // `drawn` (optional) gets the rect the art was drawn into

// One frame of the improved sheet in a texture of its own (no neighbour frame bleeding in when scaled). Cut from the sheet's PNG
// and uploaded as a STATIC texture (never a render target: Direct3D wipes those on a resize / device reset), cached per
// (renderer, PNG, rect). Null when the PNG can't be read or does not match `sheetTex`'s size; then draw from the sheet.
SDL_Texture* cardFrameTexture(SDL_Renderer* r, SDL_Texture* sheetTex, const SpriteSheet& sheet, const SDL_Rect& src);
// Drops every cached card picture (frames + Revival cards); they are rebuilt on the next draw. Call on SDL_RENDER_TARGETS_RESET
// and SDL_RENDER_DEVICE_RESET (Direct3D), where the driver may have lost the cached textures' pixels.
void forgetCardTextures();

// x, y = top-left of the 40 x 52 u card, in pixels.
void drawCartridge(SDL_Renderer* r, const Card& c, int x, int y, float scale);
void drawEmptySlot(SDL_Renderer* r, int x, int y, float scale);  // the holder's empty slot (dark inset with a dashed edge)

}  // namespace mvr::abilities
