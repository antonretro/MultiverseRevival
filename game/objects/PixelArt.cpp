#include "game/objects/PixelArt.h"
#include <algorithm>
#include <cmath>
#include "engine/assets/Codec.h"

namespace mvr {

std::vector<PixelArtImage> loadPixelArtImages(const nlohmann::json& textures) {
    std::vector<PixelArtImage> out;
    if (!textures.is_array()) return out;
    for (const auto& t : textures) {
        if (!t.is_object() || !t.contains("Data") || !t["Data"].is_string()) continue;
        PixelArtImage img;
        img.id = t.value("ID", std::string());
        img.width = t.value("Width", 0);
        img.height = t.value("Height", 0);
        if (img.width <= 0 || img.height <= 0) continue;
        try {
            img.rgba = codec::zlibInflate(codec::base64Decode(t["Data"].get<std::string>()));
        } catch (...) {
            continue;
        }
        if (img.rgba.size() < static_cast<size_t>(img.width) * img.height * 4) continue;
        // SFMB stores ZippedBase64 textures bottom-up (OpenGL / DIB row order); flip to top-down for SDL (Beta 5.1, row 48).
        const size_t rowBytes = static_cast<size_t>(img.width) * 4;
        for (int y = 0; y < img.height / 2; ++y) {
            uint8_t* a = img.rgba.data() + static_cast<size_t>(y) * rowBytes;
            uint8_t* b = img.rgba.data() + static_cast<size_t>(img.height - 1 - y) * rowBytes;
            std::swap_ranges(a, a + rowBytes, b);
        }
        out.push_back(std::move(img));
    }
    return out;
}

void PixelArt::tick(float marioX, float marioY, int imageW, int imageH) {
    ++age_;
    blinkOff_ = false;
    if (behavior_ == 3 && age_ != 0) blinkOff_ = (age_ & 31) < 16;  // vf32 case 3: hidden while age & 31 < 16
    if (behavior_ == 2 && !gone_) {
        const float s = static_cast<float>(drawScale());
        const float cx = x_ + imageW * s * 0.5f, cy = y_ + imageH * s * 0.5f;
        if (std::hypot(marioX - cx, marioY - cy) < kBreakDistance) gone_ = true;
    }
}

}  // namespace mvr
