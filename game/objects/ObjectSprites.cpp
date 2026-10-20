#include "game/objects/ObjectSprites.h"
#include <map>
#include <utility>

namespace mvr {

const ObjectLook* objectLook(const std::string& group, int type) {
    // Status: class names confirmed (factory switch); frames placed by eye from Enemy.sprite (244 frames).
    static const std::map<std::pair<std::string, int>, ObjectLook> kLooks = {
        {{"Enemy", 3001}, {"Goomba", "Enemy", "Enemy", {0, 1}, 8}},
        {{"Enemy", 3002}, {"Turtle (green Koopa)", "Enemy", "Enemy", {5, 6}, 8}},
        {{"Enemy", 3009}, {"Turtle (green Koopa)", "Enemy", "Enemy", {5, 6}, 8}},
        {{"Enemy", 3004}, {"RedTurtle (red Koopa)", "Enemy", "Enemy", {13, 14}, 8}},
        {{"Enemy", 3005}, {"RedTurtle (red Koopa)", "Enemy", "Enemy", {13, 14}, 8}},
        {{"Enemy", 3043}, {"Galoomba", "Enemy", "Enemy", {0, 1}, 8}},
    };
    auto it = kLooks.find({group, type});
    return it == kLooks.end() ? nullptr : &it->second;
}

}  // namespace mvr
