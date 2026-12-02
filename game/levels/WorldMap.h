#pragma once
// Classic Adventure world map (ours, 1.0 Beta 4): a Super Mario World style overworld in the look of Super Mario Bros.
// Deluxe (GBC). Logic only, no SDL: the screen is game/states/WorldMapScreen.h.
//
// Data: data/ours/WorldMap/classic.json (made once by tools/worldmap/make_classic_map.py, then edited by hand / later in
// the editor). One area (island) per world:
//   {"Version": 1, "Areas": [{"World": 1, "Name": "World 1",
//     "Terrain": ["~~~gg...", ...],            tile layer, one char per 16 px cell: ~ water, g grass, c cliff, s sand
//     "Decor": [{"Type": "HillBig", "X": 4, "Y": 2}],   hills, rocks (drawn, never walked on)
//     "Nodes": [{"Id": "1-1", "Type": "Level", "Course": "1-1", "X": 6, "Y": 7, "Secret": false}],
//     "Paths": [{"Id": "p2", "From": "1-1", "To": "1-2", "Cells": [[7, 7], [8, 7]],
//                "Unlock": {"Node": "1-1", "Exit": "Normal"}}]}]}
// Node types: Start, Level, Castle, Fortress, Pipe ("To": "<area index>:<node id>"), ToadHouse, Switch ("Color"),
// Junction. A path's Cells are the cells between its two nodes (in order from From to To). A path without "Unlock" is
// open from the start; the others are revealed by an event: clearing their Unlock node by that exit (SMW's events).
// Mario walks node to node on open paths only, so an uncleared level blocks the way on (its exits are still hidden).
// Level dots: yellow = normal, red = has a secret exit, blue = cleared. Castles / fortresses stay destroyed.
#include <array>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>
#include <nlohmann/json.hpp>

namespace mvr::worldmap {

constexpr int kCell = 16;  // px per map cell (the GBC art drawn at 2x)

enum class NodeType { Start, Level, Castle, Fortress, Pipe, ToadHouse, Switch, Junction };
NodeType nodeTypeFromName(const std::string& s);
const char* nodeTypeName(NodeType t);

struct Node {
    std::string id;
    NodeType type = NodeType::Level;
    int x = 0, y = 0;     // cell
    std::string course;   // Level / Castle / Fortress: the course stem ("1-4")
    bool secret = false;  // a second (secret) exit: drawn red
    std::string to;       // Pipe (or a Start that leads back): "<area>:<node>"
    std::string color;    // Switch: "Yellow", "Green", "Red", "Blue"
    bool hidden = false;  // drawn by nobody (a picture map's way on to the next area: walk off the edge)
    bool playable() const { return type == NodeType::Level || type == NodeType::Castle || type == NodeType::Fortress; }
};
struct Path {
    std::string id, from, to;
    std::vector<std::array<int, 2>> cells;
    std::string unlockNode, unlockExit = "Normal";  // unlockNode "" = open from the start
};
struct Decor {
    std::string type;  // "HillBig", "HillSmall", "Rock"
    int x = 0, y = 0;
};
struct Area {
    int world = 1;
    std::string name;
    std::vector<std::string> terrain;
    std::vector<Decor> decor;
    std::vector<Node> nodes;
    std::vector<Path> paths;
    // A picture map (data-driven, e.g. a map ripped from another game): the area is one picture instead of Terrain / Decor,
    // drawn at imageScale with its top-left at cell (imageX, imageY); doneImage (optional) is the same picture with every
    // level cleared, shown over a node's cell once it is done. Paths: <map dir>/<image>. cols x rows = the area in cells.
    std::string image, doneImage;
    int imageX = 0, imageY = 0, imageScale = 2, cols = 0, rows = 0;
    bool picture() const { return !image.empty(); }
    int width() const { return terrain.empty() ? cols : static_cast<int>(terrain.front().size()); }
    int height() const { return terrain.empty() ? rows : static_cast<int>(terrain.size()); }
    char cell(int x, int y) const;  // '~' outside
    int nodeIndex(const std::string& id) const;  // -1
    int nodeAt(int x, int y) const;              // -1
    int startNode() const;                       // first Start node (0 when none)
};
struct Map {
    std::string id, name;  // "MapId" / "Name" of a data-driven map ("smbdx")
    std::string dir;       // the folder its file was read from (pictures are relative to it)
    std::vector<Area> areas;
    // The area and node holding course `stem` (false when no node has it).
    bool findCourse(const std::string& stem, int& area, int& node) const;
};

Map parse(std::string_view text);
nlohmann::json toJson(const Map& m);
// Reads <dir>/WorldMap/<file> from the first of `dirs` that has it.
bool load(const std::vector<std::string>& dirs, const std::string& file, Map& out);
// A data-driven map by id: <dir>/WorldMaps/<mapId>/map.json from the first of `dirs` that has it (the game data folders:
// maps ripped from the player's own games live there, never in git). Sets out.dir. Later: stage packs pick one by id.
bool loadById(const std::vector<std::string>& dirs, const std::string& mapId, Map& out);

// A save slot's map state (stored in the slot, game/levels/Adventure.h).
struct Progress {
    int area = 0;
    std::string node;              // where Mario stands ("" = the area's start)
    std::set<std::string> revealed;  // path ids revealed by events
    std::set<std::string> done;      // node ids: cleared levels, destroyed castles, visited Toad houses, pressed switches
    std::set<std::string> switches;  // switch colours pressed
};
bool pathOpen(const Path& p, const Progress& pr);
// Clearing `nodeId` in `area` by `exit` ("Normal" / "Secret"): marks it done and returns the ids of paths this reveals
// (in data order; already open ones are left out). A Switch node also records its colour.
std::vector<std::string> clearNode(const Map& m, int area, const std::string& nodeId, const std::string& exit, Progress& pr);
// Rebuilds revealed paths from cleared courses (saves from before the map, or a damaged map state): every node whose
// course is in `clearedCourses` is done and its Normal exit paths are revealed.
void syncFromCleared(const Map& m, const std::vector<std::string>& clearedCourses, Progress& pr);

// Walking. dir: 0 up, 1 right, 2 down, 3 left. The open path leaving `nodeId` whose first step goes that way, or -1.
// `reversed` is true when the path is walked from To to From.
int pathFrom(const Area& a, const Progress& pr, const std::string& nodeId, int dir, bool& reversed);
// The cells Mario walks through, node to node inclusive (cell coordinates).
std::vector<std::array<int, 2>> route(const Area& a, const Path& p, bool reversed);
// The node at the far end of a walk.
std::string walkTarget(const Path& p, bool reversed);

// Pipe / Start link "<area>:<node>" -> (area, node id); false when malformed.
bool parseLink(const std::string& to, int& area, std::string& node);

// Progress <-> JSON (inside the slot): {"Area": 0, "Node": "1-2", "Revealed": [...], "Done": [...], "Switches": [...]}.
nlohmann::json progressToJson(const Progress& p);
Progress progressFromJson(const nlohmann::json& j);

}  // namespace mvr::worldmap
