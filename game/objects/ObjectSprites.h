#pragma once
#include <string>
#include <vector>

namespace mvr {

// Which sprite sheet + frames a placed object shows while idle/walking.
// Type ids -> classes come from the v5.22 object factories (recovery/tools/factory_map.py):
//   enemies FUN_0049fae0, events FUN_004a0e30, map objects FUN_00541af0, vehicles FUN_004a3910.
// Frame numbers below are "placed by eye" from the numbered contact sheet (recovery/tools/contact_sheet.ps1);
// each class picks its frames in code, which will replace these as the classes are rebuilt.
struct ObjectLook {
    const char* className = "";
    const char* sheet = "";        // .sprite file in Resources/Sprite ("Enemy", "MapObject", …)
    const char* imagePrefix = "";  // PNG = prefix + environment ("Enemy" + "Overworld"), "" = sheet name as-is
    std::vector<int> frames;       // animation loop; first = idle
    int ticksPerFrame = 8;
};

// nullptr if the type has no look yet (drawn as an outline).
const ObjectLook* objectLook(const std::string& group, int type);

}  // namespace mvr
