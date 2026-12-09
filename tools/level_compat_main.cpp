// Level compatibility tool (original Mario Multiverse Demo 2.1). Not wired into the editor yet.
//   mvr_level_compat <level>                          prints "Works in the original" or "Revival only: <reasons>"
//   mvr_level_compat <level> --export <out.sfmb_map>  writes the original-format file ONLY if the level works in the original
//   mvr_level_compat <level> --original-copy <out>    opt-in: slopes become stairs in a COPY, then the same check and save
// Exit code: 0 = works in the original (and was written when asked), 1 = Revival only, 2 = usage / read / write error.
#include <cstdio>
#include <cstring>
#include <string>
#include "engine/assets/Level.h"
#include "engine/assets/OriginalCompat.h"

using namespace mvr;

int main(int argc, char** argv) {
    if (argc < 2) {
        std::printf("usage: mvr_level_compat <level> [--export out.sfmb_map | --original-copy out.sfmb_map]\n");
        return 2;
    }
    try {
        const Level lv = loadLevel(argv[1]);
        std::string exportPath, copyPath;
        for (int i = 2; i + 1 < argc; i += 2) {
            if (!std::strcmp(argv[i], "--export")) exportPath = argv[i + 1];
            else if (!std::strcmp(argv[i], "--original-copy")) copyPath = argv[i + 1];
        }
        const Level* target = &lv;
        compat::OriginalCopy copy;
        if (!copyPath.empty()) {
            copy = compat::makeOriginalCopy(lv);
            for (const auto& c : copy.converted) std::printf("converted: %s\n", c.c_str());
            target = &copy.level;
            exportPath = copyPath;
        }
        const auto features = compat::revivalOnlyFeatures(*target);
        std::printf("%s\n", compat::compatLabel(features).c_str());
        for (const auto& n : compat::compatNotes(*target)) std::printf("note: %s\n", n.c_str());
        if (!exportPath.empty()) {
            std::vector<std::string> why;
            if (compat::saveForOriginal(*target, exportPath, &why)) std::printf("written: %s\n", exportPath.c_str());
            else std::printf("not written (Revival only)\n");
        }
        return features.empty() ? 0 : 1;
    } catch (const std::exception& e) {
        std::printf("error: %s\n", e.what());
        return 2;
    }
}
