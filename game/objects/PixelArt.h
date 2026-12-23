#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

namespace mvr {

// 6040 Pixel Art: a picture drawn by the level's author (the editor's "Manage PixelArt"), placed as a decoration. The
// pictures live in the level file's "Texture" list: {ID, Width, Height, DataType "ZippedBase64", Data = base64(zlib(RGBA))}.
// Original: PixelArt (EventFactory case 0x1798 = 6040) ctor @ 0x005468d0, properties vf2 @ 0x00546a80, size vf232
// @ 0x005472a0, tick vf32 @ 0x005474a0, draw vf40 @ 0x00547660, editor draw vf42 @ 0x00547820. Status: confirmed unless marked.
//   properties   PixelArtID, IsFront, Opacity (percent, default 100), Scale (default 2), FlipH, FlipV, Behavior (0), Angle (0)
//                                                                                                                (confirmed names, defaults)
//   pixels       RGBA, 4 bytes a pixel, rows bottom to top on disk, top to bottom after loading
//   size         the picture's size times Scale; Scale is clamped to 1 .. 16 when it is drawn                      (confirmed:
//                Demo 2.1 property list default 2, _global.c l.13636; v7.8 PixelArtAttachable draw vf1 @ 0x006e1630
//                clamps 1 .. 0x10. The 2019 build clamped 2 .. 16, which drew the stored 1 of 2.x levels at 2x: the
//                Grassy Green Plains tree trunks, Scale 1, are 16 px)
//   PixelArtID   only the first ID of a comma list is shown (2.1 PixelArt ctor @ 0x004f65a0 sets the attachable's list
//                mode [0xf] = 0; v7.8 InitSprite vf4 stops after the first ID in mode 0)                       (confirmed)
//   position     (X, Y) is the picture's bottom centre in pixels
//   opacity      Opacity * 255 / 100 in the alpha channel                                                         (confirmed)
//   layer        IsFront draws on layer 0x30 (above the enemies and Mario), otherwise 0xe (with the tiles)          (confirmed numbers; relative order inferred)
//   behaviour    0 and 1: always shown; 2: it breaks into pieces when Mario comes within 32 px (here it just
//                disappears); 3: blinks, 16 ticks on and 16 off by its age; anything else (4 in the shipped levels):
//                plain                                                                                             (confirmed switch; effects inferred)
struct PixelArtImage {
    std::string id;
    int width = 0, height = 0;
    std::vector<uint8_t> rgba;
    // OURS, "MVR_HD": "<picture> <x> <y> <w> <h>": the same picture, sharper, in the style's own Sprite folder (Wonder's enemies). Drawn when
    // that picture is there and HD textures are on; the level's own pixels everywhere else (the original ignores the key).
    std::string hdSheet;
    int hdX = 0, hdY = 0, hdW = 0, hdH = 0;
};

// The level's pictures by ID (empty or broken entries are skipped).
std::vector<PixelArtImage> loadPixelArtImages(const nlohmann::json& textures);

class PixelArt {
public:
    PixelArt(float x, float y, std::string id, bool front, int opacity, int scale, bool flipH, bool flipV, float angle, int behavior, int brightness = 0)
        : x_(x), y_(y), id_(std::move(id)), front_(front), opacity_(opacity), scale_(scale), flipH_(flipH), flipV_(flipV), angle_(angle), behavior_(behavior), brightness_(brightness) {}

    // Mario's centre (for Behavior 2). The picture rotates about its centre.
    float centreY(int imageH) const { return y_ - imageH * static_cast<float>(drawScale()) * 0.5f; }
    void tick(float marioX, float marioY, int imageH);

    const std::string& id() const { return id_; }
    float x() const { return x_; }
    float y() const { return y_; }
    bool front() const { return front_; }
    // "Layer" (ours): 0 = by IsFront, 1 behind the ground, 2 in front of the ground, 3 over Mario.
    void setLayer(int l) { layer_ = l; }
    int layer() const { return layer_; }
    int opacity() const { return opacity_; }
    int alpha() const { return opacity_ * 255 / 100; }
    int drawScale() const { return scale_ < 1 ? 1 : scale_ > 16 ? 16 : scale_; }
    // The ID drawn from a PixelArtID value: the first of a comma list, spaces trimmed ("a, b" -> "a").
    static std::string firstId(const std::string& list) {
        const std::string first = list.substr(0, list.find(','));
        const size_t a = first.find_first_not_of(" \t"), b = first.find_last_not_of(" \t");
        return a == std::string::npos ? std::string() : first.substr(a, b - a + 1);
    }
    bool flipH() const { return flipH_; }
    bool flipV() const { return flipV_; }
    float angle() const { return angle_; }
    int behavior() const { return behavior_; }
    int brightness() const { return brightness_; }
    bool visible() const { return !gone_ && !blinkOff_; }
    bool gone() const { return gone_; }
    static constexpr float kBreakDistance = 32.0f;  // DAT_00790e98

private:
    float x_, y_;
    std::string id_;
    bool front_;
    int layer_ = 0;
    int opacity_, scale_;
    bool flipH_, flipV_;
    float angle_;
    int behavior_;
    int brightness_ = 0;
    int age_ = 0;
    bool gone_ = false, blinkOff_ = false;
};

}  // namespace mvr
