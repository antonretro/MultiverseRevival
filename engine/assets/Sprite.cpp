#include "engine/assets/Sprite.h"
#include <filesystem>
#include <sstream>
#include <stdexcept>
#include <nlohmann/json.hpp>
#include "engine/assets/Codec.h"
#include "engine/platform/Vfs.h"

namespace mvr {

using nlohmann::json;

namespace {
// Ours: a theme add-on may put single frames right without touching the maker's .sprite, which stays as it was for the original
// game. <style>/ThemeAddOns/Sprite/<name>.json: {"Frames": {"152": {"Rect": "x1 y1 x2 y2", "Offset": "x y"}}}. First use:
// Super Mario World's Dry Bowser pieces, drawn in Effect's picture but not where its frames 152-154 look (2.0).
void applyAddOnFrames(SpriteSheet& s, const std::string& dir, const std::string& name) {
    const auto file = std::filesystem::path(dir).parent_path() / "ThemeAddOns" / "Sprite" / (name + ".json");
    std::string text;
    if (!vfs::exists(file) || !vfs::readText(file, text)) return;
    const json add = json::parse(text, nullptr, false);
    const auto frames = add.is_object() ? add.find("Frames") : add.end();
    if (!add.is_object() || frames == add.end() || !frames->is_object()) return;
    for (auto it = frames->begin(); it != frames->end(); ++it) {
        if (!it->is_object() || it.key().empty() || it.key().size() > 5 || it.key().find_first_not_of("0123456789") != std::string::npos) continue;
        const size_t i = std::stoul(it.key());
        const auto rect = it->find("Rect"), offset = it->find("Offset");
        if (i >= s.frames.size() || rect == it->end() || !rect->is_string()) continue;
        int x1 = 0, y1 = 0, x2 = 0, y2 = 0;
        if (!(std::istringstream(rect->get<std::string>()) >> x1 >> y1 >> x2 >> y2) || x1 < 0 || y1 < 0 || x2 <= x1 || y2 <= y1) continue;
        SpriteFrame& fr = s.frames[i];
        fr.x = x1; fr.y = y1; fr.w = x2 - x1; fr.h = y2 - y1;
        if (offset != it->end() && offset->is_string()) std::istringstream(offset->get<std::string>()) >> fr.ox >> fr.oy;
    }
}
}  // namespace

SpriteSheet loadSprite(const std::string& dir, const std::string& name) {
    auto path = std::filesystem::path(dir) / (name + ".sprite");
    auto bytes = codec::readFile(path.string());
    std::string text = codec::isNeoarcEncrypted(bytes) ? codec::decryptNeoarcJson(bytes) : std::string(bytes.begin(), bytes.end());
    if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF) text.erase(0, 3);

    // Old plain-text sprites (84 files in 2019 game styles): one frame per line,
    // "x1 y1 x2 y2 offsetX offsetY flag". No named animations. Status: confirmed format (SMB3 MarioSmall/Enemy).
    if (text.find_first_not_of(" \t\r\n") != std::string::npos && text[text.find_first_not_of(" \t\r\n")] != '{') {
        SpriteSheet s;
        s.image = name;
        std::istringstream in(text);
        std::string line;
        while (std::getline(in, line)) {
            std::istringstream ls(line);
            int x1, y1, x2, y2;
            float ox, oy;
            if (!(ls >> x1 >> y1 >> x2 >> y2 >> ox >> oy)) continue;
            s.frames.push_back({x1, y1, x2 - x1, y2 - y1, ox, oy});
        }
        return s;
    }

    json j = json::parse(text);
    SpriteSheet s;
    s.image = j.value("Image", name);
    for (const json& f : j.value("Frames", json::array())) {
        SpriteFrame fr;
        if (f.is_string()) {  // 2019 variant: "x1 y1 x2 y2 ox oy" per frame, like the text format (e.g. WL2 Effect)
            int x1 = 0, y1 = 0, x2 = 0, y2 = 0;
            std::istringstream(f.get<std::string>()) >> x1 >> y1 >> x2 >> y2 >> fr.ox >> fr.oy;
            fr.x = x1; fr.y = y1; fr.w = x2 - x1; fr.h = y2 - y1;
            s.frames.push_back(fr);
            continue;
        }
        if (!f.is_object()) continue;
        int x1 = 0, y1 = 0, x2 = 0, y2 = 0;
        std::istringstream(f.value("Rect", "0 0 0 0")) >> x1 >> y1 >> x2 >> y2;
        fr.x = x1; fr.y = y1; fr.w = x2 - x1; fr.h = y2 - y1;
        std::istringstream(f.value("Offset", "0 0")) >> fr.ox >> fr.oy;
        if (auto sp = f.find("SubPositions"); sp != f.end() && sp->is_array())
            for (const json& p : *sp)
                if (p.is_object()) {
                    const auto key = p.value("Name", std::string());
                    if (key == "Helmet") {
                        std::istringstream(p.value("Position", "0 0")) >> fr.hx >> fr.hy;
                        fr.hasHelmet = true;
                    } else if (key == "Propeller" && p.contains("Position") && p["Position"].is_string()) {
                        std::istringstream pos(p["Position"].get<std::string>());
                        fr.hasRotor = bool(pos >> fr.rotorX >> fr.rotorY);
                    }
                }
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
    applyAddOnFrames(s, dir, name);
    return s;
}

}  // namespace mvr
