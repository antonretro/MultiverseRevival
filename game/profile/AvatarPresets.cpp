#include "game/profile/AvatarPresets.h"
#include <SDL.h>
#include <algorithm>
#include <cctype>
#include <filesystem>
#include "engine/assets/Sprite.h"
#include "engine/platform/Vfs.h"
#include "game/player/Character.h"

namespace fs = std::filesystem;

namespace mvr::profile {

namespace {
// Frame `index` of `sheetName` as a 16 x 16 avatar: trimmed to its visible pixels, then the top 16 rows of a character (the
// head), a big frame shrunk to fit (nearest), a small one centred. The picture is "<image>.png", or the Overworld one.
bool cropFrame(const std::vector<std::string>& dirs, const std::string& sheetName, int index, bool head, pixelart::Bitmap& out) {
    for (const std::string& d : dirs) {
        SpriteSheet sh;
        try {
            sh = loadSprite(d, sheetName);
        } catch (...) {
            continue;
        }
        if (index < 0 || index >= static_cast<int>(sh.frames.size())) continue;
        SDL_Surface* raw = vfs::loadSurface(fs::path(d) / (sh.image + ".png"));
        if (!raw) raw = vfs::loadSurface(fs::path(d) / (sh.image + "Overworld.png"));
        if (!raw) continue;
        SDL_Surface* s = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_RGBA32, 0);
        SDL_FreeSurface(raw);
        if (!s) continue;
        const SpriteFrame& f = sh.frames[static_cast<size_t>(index)];
        auto px = [&](int x, int y) -> pixelart::Colour {
            if (x < 0 || y < 0 || x >= s->w || y >= s->h) return 0;
            const uint8_t* p = static_cast<const uint8_t*>(s->pixels) + y * s->pitch + x * 4;
            return pixelart::rgba(p[0], p[1], p[2], p[3]);
        };
        out = pixelart::Bitmap(16, 16);
        int x0 = f.w, y0 = f.h, x1 = -1, y1 = -1;
        for (int y = 0; y < f.h; ++y)
            for (int x = 0; x < f.w; ++x)
                if (pixelart::channel(px(f.x + x, f.y + y), 3)) {
                    x0 = std::min(x0, x); y0 = std::min(y0, y); x1 = std::max(x1, x); y1 = std::max(y1, y);
                }
        if (x1 < 0) { SDL_FreeSurface(s); continue; }
        const int w = x1 - x0 + 1;
        const int h = head ? std::min(y1 - y0 + 1, 16) : y1 - y0 + 1;
        const int scale = std::max({1, (w + 15) / 16, (h + 15) / 16});
        const int ow = (w + scale - 1) / scale, oh = (h + scale - 1) / scale;
        const int dx = (16 - ow) / 2, dy = head ? 16 - oh : (16 - oh) / 2;
        for (int y = 0; y < oh; ++y)
            for (int x = 0; x < ow; ++x) out.set(dx + x, dy + y, px(f.x + x0 + x * scale, f.y + y0 + y * scale));
        SDL_FreeSurface(s);
        return !blankAvatar(out);
    }
    return false;
}
}  // namespace

bool blankAvatar(const pixelart::Bitmap& b) {
    for (int i = 0; i < b.w * b.h; ++i)
        if (pixelart::channel(b.get(i % b.w, i / b.w), 3) != 0) return false;
    return true;
}

pixelart::Bitmap characterFace(const std::vector<std::string>& dirs, const std::string& character) {
    pixelart::Bitmap b(16, 16);
    if (!cropFrame(dirs, character::sheetFor(character::normalize(character), "MarioSmall"), 0, true, b) &&
        !cropFrame(dirs, "MarioSmall", 0, true, b)) {
        // The base game (no Mario sheets): our first built-in icon, never an empty circle.
        std::vector<AvatarPreset> icons = profileIcons(dirs);
        if (!icons.empty()) b = icons.front().bitmap;
    }
    return b;
}

std::vector<AvatarPreset> profileIcons(const std::vector<std::string>& spriteDirs) {
    std::vector<AvatarPreset> out;
    std::vector<std::string> seen;  // "<set>/<file>": the first folder's copy wins
    for (const std::string& d : spriteDirs) {
        const fs::path root = fs::path(d) / "ProfileIcons";
        if (!vfs::isDir(root)) continue;
        std::vector<fs::path> files;
        for (const vfs::Entry& e : vfs::listRecursive(root)) {
            std::string ext = e.full.extension().string();
            std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            if (e.is_regular_file() && ext == ".png") files.push_back(e.full);
        }
        // Built-in set (top level) first, then each pack's set folder, each in file order (NN_name.png).
        std::sort(files.begin(), files.end(), [&](const fs::path& a, const fs::path& b) {
            const bool ta = a.parent_path() == root, tb = b.parent_path() == root;
            if (ta != tb) return ta;
            return a.generic_string() < b.generic_string();
        });
        for (const fs::path& f : files) {
            const std::string key = f.lexically_relative(root).generic_string();
            if (std::find(seen.begin(), seen.end(), key) != seen.end()) continue;
            SDL_Surface* raw = vfs::loadSurface(f);
            if (!raw) continue;
            SDL_Surface* s = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_RGBA32, 0);
            SDL_FreeSurface(raw);
            if (!s) continue;
            if (s->w == 16 && s->h == 16) {
                // "07_shocked.png" -> "Shocked"
                std::string name = f.stem().string();
                if (const size_t u = name.find('_'); u != std::string::npos && u <= 3 &&
                                                      std::all_of(name.begin(), name.begin() + static_cast<long>(u), ::isdigit))
                    name.erase(0, u + 1);
                std::replace(name.begin(), name.end(), '_', ' ');
                if (!name.empty()) name[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(name[0])));
                AvatarPreset p{name, pixelart::Bitmap(16, 16)};
                for (int y = 0; y < 16; ++y)
                    for (int x = 0; x < 16; ++x) {
                        const uint8_t* q = static_cast<const uint8_t*>(s->pixels) + y * s->pitch + x * 4;
                        p.bitmap.set(x, y, pixelart::rgba(q[0], q[1], q[2], q[3]));
                    }
                if (!blankAvatar(p.bitmap)) {
                    out.push_back(std::move(p));
                    seen.push_back(key);
                }
            }
            SDL_FreeSurface(s);
        }
    }
    return out;
}

std::vector<AvatarPreset> avatarPresets(const std::vector<std::string>& spriteDirs) {
    // Our own icons first (base game: no Mario data), then heads and items cropped from the game sprites, which only
    // appear when their data (Mario Core / a style pack) is there: a missing sheet adds nothing, never an empty tile.
    std::vector<AvatarPreset> out = profileIcons(spriteDirs);
    auto add = [&](const std::string& name, const std::vector<std::string>& dirs, const std::string& sheet, int frame, bool head) {
        AvatarPreset p{name, {}};
        if (cropFrame(dirs, sheet, frame, head, p.bitmap)) out.push_back(std::move(p));
    };
    // The data folders' own GameThemes/<style>/Sprite folders, for heads across styles.
    auto styleDirs = [&](const char* style) {
        std::vector<std::string> v;
        for (const std::string& d : spriteDirs) {
            const fs::path s = fs::path(d).parent_path() / "GameThemes" / style / "Sprite";
            if (vfs::isDir(s)) v.push_back(s.string());
        }
        return v;
    };
    for (const char* c : character::kNames) add(c, spriteDirs, character::sheetFor(c, "MarioSmall"), 0, true);
    for (const char* style : {"SMB3", "SMW", "NSMBU"})
        for (const char* c : {"Mario", "Luigi"}) add(std::string(c) + " (" + style + ")", styleDirs(style), std::string(c) + "Small", 0, true);
    // Enemies and items: frame numbers of the 2019 / v7.8 Enemy.sprite (198 frames) and Item.sprite (76 frames); folders whose
    // sheets have another layout are tried last.
    std::vector<std::string> v78;
    for (const std::string& d : spriteDirs)
        if (d.find("v7.8") != std::string::npos || d.find("v5.22") != std::string::npos) v78.push_back(d);
    for (const std::string& d : spriteDirs)
        if (std::find(v78.begin(), v78.end(), d) == v78.end()) v78.push_back(d);
    const std::pair<const char*, int> enemies[] = {
        {"Goomba", 0}, {"Koopa", 5}, {"Green Shell", 7}, {"Red Koopa", 13}, {"Red Shell", 15}, {"Spiny", 21},
        {"Buzzy Beetle", 34}, {"Piranha Plant", 45}, {"Blooper", 59}, {"Cheep Cheep", 64}, {"Chain Chomp", 65},
        {"Lakitu", 69}, {"Bob-omb", 86}, {"Thwomp", 92}, {"Hammer Bro", 96}, {"Boo", 122}, {"Dry Bones", 124},
        {"Galoomba", 168}, {"Angry Sun", 196}};
    // The 16x24 plant and squid have their faces in the top 16 rows. Keep those pixels
    // at native size instead of halving both axes. Fish frame 64 has the fin extended.
    for (const auto& [name, f] : enemies) add(name, v78, "Enemy", f, f == 45 || f == 59);
    const std::pair<const char*, int> items[] = {
        {"Mushroom", 2}, {"1UP", 3}, {"Fire Flower", 4}, {"Super Star", 8}, {"Coin", 1}, {"Yoshi Egg", 16}, {"Key", 22},
        {"Super Leaf", 28}, {"Frog Suit", 41}, {"Tanooki Suit", 43}, {"Penguin Suit", 44}, {"Ice Flower", 45},
        {"Heart", 67}, {"Mini Mushroom", 74}, {"Poison Mushroom", 75}};
    for (const auto& [name, f] : items) add(name, v78, "Item", f, false);
    return out;
}

const pixelart::Bitmap& shownAvatar(const pixelart::Bitmap& painted, const pixelart::Bitmap& fallback) {
    return blankAvatar(painted) ? fallback : painted;
}

}  // namespace mvr::profile
