// Built-in stages -> the levels server (Beta 7, Anthony Dec 14: "I don't want all those levels in the game anymore").
// Reads level files (.map / .sfmb_map, any version the game reads) and prints one JSON line per file:
//   {"path": "...", "ok": true, "code": "MVR2-...", "title", "creator", "style", "theme", "pages_w", "pages_h", "sub_stages"}
//   {"path": "...", "ok": false, "error": "..."}
// through the game's own writer (game/levels/LevelCode.h levelFileToCode), so a code decodes to exactly what the game
// would have loaded. The creator stays the file's own (the original authors / neoarc). tools/make_level_upload.py runs it.
//   build/mvr_level_codes <file>...      or      build/mvr_level_codes @list.txt   (one path per line, UTF-8)
#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "engine/assets/Level.h"
#include "engine/platform/Vfs.h"
#include "game/levels/LevelCode.h"

int main(int argc, char** argv) {
    std::vector<std::string> paths;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (!a.empty() && a[0] == '@') {
            std::ifstream f(a.substr(1), std::ios::binary);
            std::string line;
            while (std::getline(f, line)) {
                while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
                if (!line.empty()) paths.push_back(line);
            }
        } else {
            paths.push_back(a);
        }
    }
    int bad = 0;
    for (const std::string& p : paths) {
        nlohmann::json out;
        out["path"] = p;
        std::string code, error;
        if (mvr::levelFileToCode(p, code, error)) {
            const mvr::DecodedLevelCode d = mvr::decodeLevelCode(code);
            out["ok"] = d.ok;
            out["code"] = code;
            out["title"] = d.info.title;
            out["creator"] = d.info.creator;
            out["style"] = d.info.style;
            out["theme"] = d.info.theme;
            out["pages_w"] = d.info.pagesW;
            out["pages_h"] = d.info.pagesH;
            out["sub_stages"] = d.info.subStages;
            // The stage after this one in its pack ("" = the pack ends here): the play order on the levels server.
            try {
                const mvr::Level lv = mvr::loadLevel(p);
                out["next"] = lv.raw.is_object() ? lv.raw.value("NextStageName", std::string()) : std::string();
            } catch (...) {
                out["next"] = "";
            }
            if (!d.ok) {
                out["error"] = "code does not decode back: " + d.error;
                ++bad;
            }
        } else {
            out["ok"] = false;
            out["error"] = error;
            ++bad;
        }
        std::cout << out.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace) << "\n";
    }
    std::fprintf(stderr, "%d level(s), %d failed\n", static_cast<int>(paths.size()), bad);
    return bad ? 1 : 0;
}
