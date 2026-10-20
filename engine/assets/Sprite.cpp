#include "engine/assets/Sprite.h"
#include <filesystem>
#include <sstream>
#include <stdexcept>
#include <nlohmann/json.hpp>
#include "engine/assets/Codec.h"

namespace mvr {

using nlohmann::json;

SpriteSheet loadSprite(const std::string& dir, const std::string& name) {
    auto path = std::filesystem::path(dir) / (name + ".sprite");
    auto bytes = codec::readFile(path.string());
    std::string text = codec::isNeoarcEncrypted(bytes) ? codec::decryptNeoarcJson(bytes) : std::string(bytes.begin(), bytes.end());
    if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF) text.erase(0, 3);
    json j = json::parse(text);

    SpriteSheet s;
    s.image = j.value("Image", name);
    for (const json& f : j.value("Frames", json::array())) {
        SpriteFrame fr;
        int x1 = 0, y1 = 0, x2 = 0, y2 = 0;
        std::istringstream(f.value("Rect", "0 0 0 0")) >> x1 >> y1 >> x2 >> y2;
        fr.x = x1; fr.y = y1; fr.w = x2 - x1; fr.h = y2 - y1;
        std::istringstream(f.value("Offset", "0 0")) >> fr.ox >> fr.oy;
        s.frames.push_back(fr);
    }
    for (const json& a : j.value("NamedAnimations", json::array())) {
        SpriteAnimation anim;
        std::stringstream ss(a.value("Frames", ""));
        std::string part;
        while (std::getline(ss, part, ','))
            if (!part.empty()) anim.frames.push_back(std::stoi(part));
        anim.delay = a.value("Delay", 0);
        s.animations[a.value("Name", "")] = anim;
    }
    return s;
}

}  // namespace mvr
