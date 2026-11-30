// Palette icons from the open style's own sprites (ours, D7 follow-up; Anthony: NSMBU's palette icons looked low-res).
// The editor asks for the frame a type shows: an enemy's idle frame from the style's E_<Name> sheet (or Enemy.sprite),
// an item's frame from Item.sprite, else the object's look (ObjectSprites). Drawn through drawTexture, they use the
// sheets' @2x partners when the caller turns HD on (setWorldHdScale), so HD styles stay sharp at any icon size.
// Types with no sprite frame here keep the DesignPalette icon (Editor::drawEntryIcon).
#include "engine/render/TextureCache.h"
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
    if (costume::isCostumeItem(type)) { kind = Item::Kind::Mushroom; return true; }
    if (powerup::formForItem(type) != powerup::Form::None && !powerup::isProgressive(type)) { kind = Item::Kind::Suit; return true; }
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
    auto frameOf = [&](const SpriteSheet* sheet, SDL_Texture* t, int fi) {
        if (!sheet || !t || fi < 0 || fi >= static_cast<int>(sheet->frames.size())) return false;
        const SpriteFrame& f = sheet->frames[static_cast<size_t>(fi)];
        if (f.w <= 0 || f.h <= 0) return false;
        tex = t;
        src = {f.x, f.y, f.w, f.h};
        return true;
    };
    if (type >= 3000 && type < 4000) {
        Enemy::Kind kind;
        if (!enemyKind(type, kind)) return false;
        const Enemy e(kind, 0, 0);
        if (const ESheet* es = enemySheet(type)) {  // the style's own E_<Name> sheet: its idle animation's first frame
            bool animated = true;
            if (const SpriteAnimation* a = es->sheet.animation(e.animation(animated)); a && !a->frames.empty())
                if (frameOf(&es->sheet, es->tex, a->frames.front())) return true;
        }
        const SpriteSheet* sheet = objectSheet("Enemy");
        return sheet && frameOf(sheet, themedTexture("Enemy", sheet), e.frame(0));
    }
    if (type >= 2000 && type < 3000) {
        Item::Kind kind;
        if (!iconItemKind(type, kind)) return false;
        Item it(kind, 0, 0);
        it.setType(type);
        const int fi = costume::isCostumeItem(type) ? costume::kMysteryItemFrame : it.frame(0);
        const SpriteSheet* sheet = objectSheet("Item");
        return sheet && frameOf(sheet, themedTexture("Item", sheet), fi);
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
