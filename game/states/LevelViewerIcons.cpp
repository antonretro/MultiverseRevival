// Palette icons from the open style's own sprites (ours, D7 follow-up; Anthony: NSMBU's palette icons looked low-res).
// The editor asks for the frame a type shows: an enemy's idle frame from the style's E_<Name> sheet (or Enemy.sprite),
// an item's frame from Item.sprite, else the object's look (ObjectSprites). Drawn through drawTexture, they use the
// sheets' @2x partners when the caller turns HD on (setWorldHdScale), so HD styles stay sharp at any icon size.
// Types with no sprite frame here keep the DesignPalette icon (Editor::drawEntryIcon). Whether a cell shows at all is
// decided by the style's DesignPalette art (Editor::iconMissing), never here.
#include <cstdint>
#include "engine/render/TextureCache.h"
#include "game/objects/CheckPointFlag.h"
#include "game/objects/Enemy.h"
#include "game/objects/Item.h"
#include "game/objects/ObjectSprites.h"
#include "game/player/Costume.h"
#include "game/player/PowerUp.h"
#include "game/states/LevelViewer.h"

namespace mvr {

bool enemyKind(int type, Enemy::Kind& kind);  // LevelViewer.cpp

namespace {
// The item kind a palette type shows as (LevelViewer's spawnItem without the player-dependent choices).
bool iconItemKind(int type, Item::Kind& kind) {
    if (type == 2800) { kind = Item::Kind::Mushroom; return true; }  // the Mystery shroom (set costumes 2801+: palette icon)
    if (costume::isCostumeItem(type)) return false;
    if (powerup::formForItem(type) != powerup::Form::None) return false;  // suits: each has its own palette icon
    switch (type) {
        case 2001: case 2023: case 2024: case 2036: kind = Item::Kind::Coin; return true;
        case 2002: case 2100: kind = Item::Kind::Mushroom; return true;
        case 2003: case 2051: kind = Item::Kind::OneUp; return true;
        case 2004: kind = Item::Kind::FireFlower; return true;
        case 2005: kind = Item::Kind::Star; return true;
        case 2025: kind = Item::Kind::Key; return true;
        case 2028: kind = Item::Kind::Clock; return true;
        case 2040: kind = Item::Kind::Heart; return true;
        case 2041: kind = Item::Kind::HeartContainer; return true;
        case 2042: kind = Item::Kind::BoomerangFlower; return true;
        case 2037: case 2038: case 2039: kind = Item::Kind::BigCoin; return true;
        case 2047: kind = Item::Kind::PoisonMushroom; return true;
        case 2048: case 2049: kind = Item::Kind::RottenMushroom; return true;
        default: return false;
    }
}
}  // namespace

bool LevelViewer::typeIconFrame(int type, SDL_Texture*& tex, SDL_Rect& src) {
    // Cached per style, theme and texture set: the palette asks for every variant each frame.
    if (texturesResets_ != renderResets()) reloadStyleTextures();  // device reset (the editor asks before render)
    if (level_.gameTheme != iconStyle_ || level_.theme != iconTheme_ || texturesGen_ != iconTexturesGen_) {
        iconCache_.clear();
        iconStyle_ = level_.gameTheme;
        iconTheme_ = level_.theme;
        iconTexturesGen_ = texturesGen_;
    }
    auto it = iconCache_.find(type);
    if (it == iconCache_.end()) {
        IconFrame f;
        f.ok = computeIconFrame(type, f.tex, f.src);
        it = iconCache_.emplace(type, f).first;
    }
    tex = it->second.tex;
    src = it->second.src;
    return it->second.ok;
}

bool LevelViewer::computeIconFrame(int type, SDL_Texture*& tex, SDL_Rect& src) {
    auto frameOf = [&](const SpriteSheet* sheet, SDL_Texture* t, int fi) {
        if (!sheet || !t || fi < 0 || fi >= static_cast<int>(sheet->frames.size())) return false;
        const SpriteFrame& f = sheet->frames[static_cast<size_t>(fi)];
        if (f.w <= 0 || f.h <= 0) return false;
        tex = t;
        src = {f.x, f.y, f.w, f.h};
        return true;
    };
    if (type == 6103 || type == 6104) {  // Falling Lift tile (ours, #106): the blue deck, MapObject frames 0x86 (left cap) / 0x88 (right cap)
        const int fi = type == 6103 ? 0x86 : 0x88;  // Demo FUN_004d73a0, Lift.h onceDeck()
        // Beta 6.5 row 159a: the same rule as play (drawPlatforms): the style's own MapObject sheet's 0x86 / 0x88 when it has
        // them, else that sheet's normal deck caps 8 / 10. The fan NSMBW sheet stops at frame 133, so the icon came from
        // another style's sheet (sheetWithFrame) while the placed lift drew the fan pack's own deck.
        if (const SpriteSheet* own = objectSheet("MapObject")) {
            SDL_Texture* ot = themedTexture("MapObject", own);
            const bool once = own->frames.size() > 0x88;
            if (frameOf(own, ot, once ? fi : (type == 6103 ? 8 : 10))) return true;
        }
        const SpriteSheet* sheet = nullptr;
        SDL_Texture* t = nullptr;
        return sheetWithFrame("MapObject", fi, sheet, t) && frameOf(sheet, t, fi);
    }
    if (type == 3061) {  // Angry Sun (AngrySun.h): Enemy.sprite frame 196 of the 2019 / v7.8 sheets [doc]
        const SpriteSheet* sheet = nullptr;
        SDL_Texture* t = nullptr;
        return sheetWithFrame("Enemy", 196, sheet, t) && frameOf(sheet, t, 196);
    }
    if (type >= 3000 && type < 4000) {
        Enemy::Kind kind;
        if (!enemyKind(type, kind)) return false;
        Enemy e(kind, 0, 0);
        e.setType(type);  // the type picks the variant's frames and animation (Galoomba, Muncher, red Koopas...)
        if (const ESheet* es = enemySheet(type)) {  // the style's own E_<Name> sheet: its idle animation's first frame
            bool animated = true;
            if (const SpriteAnimation* a = es->sheet.animation(e.animation(animated)); a && !a->frames.empty())
                if (frameOf(&es->sheet, es->tex, a->frames.front())) return true;
        }
        const SpriteSheet* sheet = nullptr;
        SDL_Texture* t = nullptr;
        const int fi = e.frame(0);
        return sheetWithFrame("Enemy", fi, sheet, t) && frameOf(sheet, t, fi);
    }
    if (type >= 2000 && type < 3000) {
        Item::Kind kind;
        if (!iconItemKind(type, kind)) return false;
        Item it(kind, 0, 0);
        it.setType(type);
        const int fi = type == 2800 ? costume::kMysteryItemFrame : it.frame(0);
        const SpriteSheet* sheet = objectSheet("Item");
        if (sheet && frameOf(sheet, themedTexture("Item", sheet), fi)) return true;
        // A frame the style's sheet lacks (NSMBWii's Poison Mushroom 74): the same sheet play draws it from (sheetWithFrame:
        // the sibling HD styles, then the shared sheets), so the palette icon matches the level.
        const SpriteSheet* wsh = nullptr;
        SDL_Texture* wtex = nullptr;
        return sheetWithFrame("Item", fi, wsh, wtex) && frameOf(wsh, wtex, fi);
    }
    if (type == 9500 || type == 9501) {  // Pumpkin Head (frame 8) / Santa (frame 12) helmet: Helmet.sprite frame 8 (HelmetPumpkin::vfunction238 @005b2120 [C]); most
        // styles' Helmet sheets stop at frame 7, so the shared sheet's frame is used (sheetWithFrame)
        const SpriteSheet* sheet = nullptr;
        SDL_Texture* t = nullptr;
        const int hf = type == 9501 ? 12 : 8;
        return sheetWithFrame("Helmet", hf, sheet, t) && frameOf(sheet, t, hf);
    }
    if (type == 6021 || type == 6022) {  // Start Point Sign / Sign: the MapObject.sprite frame the level draws (SignArrow,
        // CheckPointFlag.h), so HD styles show their @2x art instead of the 16 px DesignPalette cell (row 4)
        const int fi = type == 6021 ? SignArrow::kStartFrame : SignArrow::kFrame;
        const SpriteSheet* sheet = nullptr;
        SDL_Texture* t = nullptr;
        return sheetWithFrame("MapObject", fi, sheet, t) && frameOf(sheet, t, fi);
    }
    const char* group = type >= 6000 && type < 7000 ? "EventObject" : type >= 8000 && type < 9000 ? "Vehicle"
                      : type >= 9000 && type < 10000 ? "Helmet" : nullptr;
    if (!group) return false;  // map objects (pipes, platforms...) are drawn from tiles: the DesignPalette icon stays
    const ObjectLook* look = objectLook(group, type);
    if (!look || look->frames.empty()) return false;
    const SpriteSheet* sheet = objectSheet(look->sheet);
    if (!sheet) return false;
    SDL_Texture* t = look->imagePrefix[0] ? themedTexture(look->imagePrefix, sheet) : textures_->get(sheet->image);
    return frameOf(sheet, t, look->frames.front());
}

}  // namespace mvr
