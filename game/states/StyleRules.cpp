#include "game/states/StyleRules.h"
#include <sstream>

namespace mvr {

namespace {
std::string trim(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}
}  // namespace

StyleRules StyleRules::from(const nlohmann::json& j) {
    StyleRules r;
    if (auto it = j.find("SupportedPowerUps"); it != j.end() && it->is_string()) {
        r.allPowerUps = false;
        std::stringstream list(it->get<std::string>());
        for (std::string name; std::getline(list, name, ',');)
            if (!(name = trim(name)).empty()) r.powerUps.insert(name);
    }
    if (auto it = j.find("SupportedCharacters"); it != j.end() && it->is_string()) {
        r.allCharacters = false;
        std::stringstream list(it->get<std::string>());
        for (std::string name; std::getline(list, name, ',');)
            if (!(name = trim(name)).empty()) r.characters.insert(name);
    }
    if (auto it = j.find("UnsupportedTypes"); it != j.end() && it->is_string()) {
        std::stringstream list(it->get<std::string>());
        for (std::string id; std::getline(list, id, ',');)
            if (!(id = trim(id)).empty()) try { r.unsupportedTypes.insert(std::stoi(id)); } catch (...) {}
    }
    return r;
}

const char* StyleRules::powerUpOf(int type) {
    switch (type) {
        case 2021: case 2102: return "Shell";      // Blue Shell
        case 2022: case 2101: return "Raccoon";    // Super Leaf
        case 2026: case 2103: return "Weird";      // Weird shroom
        case 2027: case 2104: return "Propeller";  // Propeller shroom
        case 2029: case 2105: return "Frog";       // Frog Suit
        case 2030: case 2106: return "Hammer";     // Hammer Suit
        case 2031: case 2107: return "Tanooki";    // Tanooki Suit
        case 2032: case 2108: return "Penguin";    // Penguin Suit
        case 2033: case 2109: return "Ice";        // Ice Flower
        case 2034: case 2110: return "Cloud";      // Cloud Flower
        case 2042: case 2111: return "Boomerang";  // Boomerang Flower
        case 2052: case 2112: return "Bubble";     // Bubble Flower
        default: return nullptr;
    }
}

bool StyleRules::supportsPowerUp(const std::string& name, const std::string& character) const {
    // Yellow Toad plays by Toad's list, unless the engine listed his own suits (listedSuitsOnly).
    const std::string base = character == "YellowToad" && !listedSuitsOnly.count(character) ? std::string("Toad") : character;
    if (allPowerUps && !listedSuitsOnly.count(base)) return true;
    return powerUps.count(base == "Mario" ? name : base + ":" + name) > 0;
}

bool StyleRules::characterAllowed(const std::string& character) const {
    if (character == "YellowToad" && noYellowToad) return false;
    if ((character == "Toad" || character == "YellowToad") && noToad) return false;
    return allCharacters || characters.count(character == "YellowToad" ? std::string("Toad") : character) > 0;  // Yellow Toad: Toad's permission
}

bool StyleRules::allows(int type, const std::string& character) const {
    if (unsupportedTypes.count(type)) return false;
    const char* p = powerUpOf(type);
    return !p || supportsPowerUp(p, character);
}

}  // namespace mvr
