#pragma once
// Local player profile (R6, ours): a name, a country flag and a 16x16 avatar painted in the pixel art editor.
// It lives in the settings file (config.json, key "Profile", written by GameConfig::toJson) and is read with
// profile::current(). Level cards that want an author name can call profile::current() later; nothing else
// depends on this module yet.
//
// What the 2019 / 7.x builds do (decomp, docs/network_2019.md, docs/v78_findings.md):
//   - Avatar: GameStateAvatarPaint paints a NaCustomTexture "DrawingAvatar" that is 16 x 16 (confirmed: the
//     SetSize call passes 0x10, 0x10). The text form is a Texture entry "16,16,ZippedBase64,<data>", the same
//     form as the level pictures. Upload is server-side (updateUserAvatar, [C]). Here it is saved locally.
//   - Profile (2019): a local slot with Name, SpecialCodes, ClearedSingleStages and LikedStages (UserProfile
//     [C]). Only the name is kept here; the rest is not built.
//   - Country: GameStateRegisterUser "Select your country" picks a WorldFlag frame, and updateUserCountry sends
//     the country to the server [C]. The 2019 WorldFlag sheet has 45 frames (confirmed); the country NAMES are
//     only in the 7.8 sheet (197 named frames). So the flag is stored as a frame index [ours], without a name.
//   - Extended avatars (7.4, UserAvatarSpriteData / CustomTextureData) are server data: not built.
#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include "game/editor/PixelArtEditor.h"

namespace mvr::profile {

constexpr int kAvatarSide = 16;      // 2019 DrawingAvatar canvas (confirmed in the decomp)
constexpr size_t kMaxName = 16;      // longest name kept (ours)
constexpr int kFlagCount = 45;       // WorldFlag.sprite frames in v5.22 (confirmed count)
constexpr int kNoFlag = -1;          // no flag chosen (ours)
constexpr const char* kDefaultName = "Player";  // ours
constexpr int kMaxSlots = 10;        // saved avatars (C1b, ours): painted in the avatar painter, kept in the profile save

// The icon's background colours (ours, 1.0 Beta 4): 0xAARRGGBB, entry 0 = none (transparent).
inline constexpr std::array<uint32_t, 14> kAvatarBgs = {0x00000000, 0xFFE04040, 0xFFF08830, 0xFFF8D040, 0xFF58C838, 0xFF30B0A0,
                                                         0xFF68A8F8, 0xFF3050D0, 0xFF8848C8, 0xFFF080B0, 0xFF8A5830, 0xFF808890,
                                                         0xFF202028, 0xFFF0F0F0};
inline uint32_t avatarBgArgb(int index) { return index > 0 && index < static_cast<int>(kAvatarBgs.size()) ? kAvatarBgs[static_cast<size_t>(index)] : 0; }

struct Profile {
    std::string name = kDefaultName;
    int avatarBg = 0;  // "AvatarBg": index into kAvatarBgs
    int flag = kNoFlag;  // WorldFlag frame, 0 .. kFlagCount - 1, or kNoFlag
    pixelart::Bitmap avatar{kAvatarSide, kAvatarSide};  // transparent until painted: THE current avatar (title chip, profile, online)
    // C1b: up to kMaxSlots saved avatars (no gaps), and which one is the current avatar (-1 = a built-in icon or none).
    // Using a slot copies it into `avatar`; editing the active slot updates `avatar` too.
    std::vector<pixelart::Bitmap> slots;
    int activeSlot = -1;  // "ActiveSlot"
};

// Slot helpers (C1b). Every picture must be kAvatarSide square (else it is refused / blanked).
bool slotsFull(const Profile& p);
int addSlot(Profile& p, const pixelart::Bitmap& b);        // appends; the new index, or -1 when full / wrong size
bool setSlot(Profile& p, int i, const pixelart::Bitmap& b);  // replaces slot i (also the avatar when it is the active slot)
int duplicateSlot(Profile& p, int i);                       // appends a copy of slot i; the new index or -1
bool deleteSlot(Profile& p, int i);                         // removes slot i; later slots move down, the active index follows
bool useSlot(Profile& p, int i);                            // avatar := slot i, activeSlot := i

// Printable ASCII only (0x20..0x7E), trimmed, at most kMaxName characters; empty becomes kDefaultName.
std::string cleanName(const std::string& raw);
// kNoFlag below 0, the last frame above kFlagCount - 1.
int clampFlag(int flag);
// Makes a profile valid: name cleaned, flag clamped, avatar must be kAvatarSide square (else blank).
Profile sanitized(Profile p);

// JSON: {"Name": "...", "Flag": n, "Avatar": {"ID", "Width", "Height", "DataType": "ZippedBase64", "Data"}, "Slots": [<Texture entries>],
// "ActiveSlot": n}.
// The avatar is the same Texture entry the level pictures use (pixelart::makeEntry).
nlohmann::json toJson(const Profile& p);
// Bad or missing fields keep their defaults; the result is always sanitized.
Profile fromJson(const nlohmann::json& j);

// The profile in use. Starts as the default; GameConfig::fromJson sets it, GameConfig::toJson saves it.
const Profile& current();
void setCurrent(const Profile& p);  // sanitized first

// The name a level goes online under: the profile's name, or "" while it is still the default "Player".
inline std::string uploadName() {
    const std::string& n = current().name;
    return n == kDefaultName ? std::string() : n;
}

}  // namespace mvr::profile
