#include "game/objects/BgmArea.h"
#include <algorithm>

namespace mvr {

BgmArea::BgmArea(float feetX, float feetY, int widthTiles, int heightTiles, std::string bgm, bool wholeStage)
    : whole_(wholeStage), bgm_(std::move(bgm)) {
    const int w = std::max(1, widthTiles), h = std::max(1, heightTiles);
    l_ = feetX - w * 8.0f;
    r_ = feetX + w * 8.0f;
    t_ = feetY - h * 16.0f + 1;
    b_ = feetY;
    const size_t a = bgm_.find(':');
    if (a == std::string::npos) {
        track_ = bgm_;
    } else {
        style_ = bgm_.substr(0, a);
        const size_t c = bgm_.find(':', a + 1);
        track_ = bgm_.substr(a + 1, c == std::string::npos ? std::string::npos : c - a - 1);
    }
}

}  // namespace mvr
