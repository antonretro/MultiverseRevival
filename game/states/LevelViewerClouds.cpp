// Cloud Flower (power state 0x11): up to three FollowingClouds (0x7f3) trail Mario; a mid-air spin turns one into a platform,
// CraftedCloud (0x1795). The rules and their addresses are in game/objects/CloudFlower.h; this file wires them into play.
#include "game/states/LevelViewer.h"
#include <algorithm>
#include <SDL.h>
#include "engine/platform/Screen.h"

namespace mvr {

void LevelViewer::setClouds(int n) {
    std::vector<FollowingCloud>& v = cloud_.trail;
    n = std::clamp(n, 0, cloudflower::kMax);
    while (static_cast<int>(v.size()) > n) v.pop_back();
    while (static_cast<int>(v.size()) < n)
        v.emplace_back(player_.x(), player_.y() - player_.height() * 0.5f, static_cast<float>(v.size()) * 40.0f);
}

bool LevelViewer::cloudSpinReady() const { return form_ == powerup::Form::Cloud && !cloud_.trail.empty() && cloud_.wait <= 0; }

// Air spin state 0x11, tick 0: the platform under him, a little ahead when he moves, and one cloud less.
void LevelViewer::makeCloud() {
    if (form_ != powerup::Form::Cloud || cloud_.trail.empty()) return;
    cloud_.made.push_back(cloudflower::platformAt(player_.x(), player_.y(), player_.vx()));
    setClouds(static_cast<int>(cloud_.trail.size()) - 1);
    cloud_.wait = cloudflower::kSpinWait;
}

// After Mario's tick and the lifts: the platforms age and catch him from above, the little clouds follow, one comes back.
void LevelViewer::updateClouds() {
    if (cloud_.wait > 0) --cloud_.wait;
    std::vector<CloudPlatform>& made = cloud_.made;
    for (CloudPlatform& c : made) ++c.t;
    made.erase(std::remove_if(made.begin(), made.end(), [](const CloudPlatform& c) { return c.done(); }), made.end());
    if (player_.vy() >= 0 && !player_.onGround() && !player_.swimming() && b1_.vine < 0 && !flying_)
        for (const CloudPlatform& c : made)
            if (c.catches(player_.x(), player_.halfWidth(), cloud_.prevFeet, player_.y())) { player_.standOn(c.top()); break; }
    cloud_.prevFeet = player_.y();

    if (form_ != powerup::Form::Cloud) { cloud_.trail.clear(); cloud_.refill = 0; return; }
    std::vector<FollowingCloud>& v = cloud_.trail;
    if (static_cast<int>(v.size()) >= cloudflower::kMax) cloud_.refill = 0;
    else if (++cloud_.refill >= cloudflower::kRefillTicks) { setClouds(static_cast<int>(v.size()) + 1); cloud_.refill = 0; }
    float tx, ty;
    FollowingCloud::playerTarget(player_.x(), player_.y() - player_.height() * 0.5f, player_.facing() > 0, tx, ty);
    for (FollowingCloud& c : v) { c.tick(tx, ty); tx = c.x(); ty = c.y(); }  // each one follows the one before it
}

// MapObject.sprite 0x81 (the platform, 48 x 16, it grows in and blinks before it goes) and Item.sprite 0x32..0x35 (the little ones).
void LevelViewer::drawClouds(int cx, int cy) {
    const auto draw = [&](const char* name, int fi, float x, float y, float scale) {
        const SpriteSheet* sheet = nullptr;
        SDL_Texture* tex = nullptr;
        if (scale <= 0 || !sheetWithFrame(name, fi, sheet, tex)) return;
        const SpriteFrame& f = sheet->frames[fi];
        SDL_Rect src{f.x, f.y, f.w, f.h};
        drawTexture(renderer_, tex, &src, worldDst(x - f.ox * scale, y - f.oy * scale, f.w * scale, f.h * scale, cx, cy));
    };
    for (const CloudPlatform& c : cloud_.made)
        if (c.shown()) draw("MapObject", cloudflower::kFrame, c.x, c.y, c.scale());
    for (const FollowingCloud& c : cloud_.trail) {
        const auto lerpHere = lerpScope(cloud_.trail, c);
        draw("Item", c.frame(), c.x(), c.drawY(), c.scale());
    }
}

}  // namespace mvr
