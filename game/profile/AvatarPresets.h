#pragma once
// Avatars that are never blank (ours, 1.0 Beta 4). Made at run time from the loaded game sprites, never saved in git:
//   - characterFace: the player's character's small-form frame 0, cropped to its top 16 x 16 (the head). Shown wherever the
//     profile has no painted avatar (title profile box, save files, the profile screen); not stored unless picked.
//   - presets: the four character heads and a few power-up items, for the Profile screen's Avatar row (left / right).
#include <string>
#include <vector>
#include "game/editor/PixelArtEditor.h"

namespace mvr::profile {

struct AvatarPreset {
    std::string name;
    pixelart::Bitmap bitmap{16, 16};
};

// True when no pixel of `b` is visible.
bool blankAvatar(const pixelart::Bitmap& b);
// The head of `character`'s small sheet ("Mario", "Luigi", ...) from the first sprite folder that has it; blank if none.
pixelart::Bitmap characterFace(const std::vector<std::string>& spriteDirs, const std::string& character);
// Our profile icons: every 16 x 16 PNG in <sprite dir>/ProfileIcons (the built-in set, tools/make_profile_icons.py) and its
// subfolders (one per installed icons pack), named from the file ("03_tongue.png" -> "Tongue").
std::vector<AvatarPreset> profileIcons(const std::vector<std::string>& spriteDirs);
// Our profile icons, then character heads, then items (Mushroom, Fire Flower, Super Leaf, ...) that the sprite folders have.
std::vector<AvatarPreset> avatarPresets(const std::vector<std::string>& spriteDirs);
// `painted` unless blank, else `fallback`.
const pixelart::Bitmap& shownAvatar(const pixelart::Bitmap& painted, const pixelart::Bitmap& fallback);

}  // namespace mvr::profile
