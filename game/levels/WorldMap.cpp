#include "game/levels/WorldMap.h"
#include <algorithm>
#include <array>
#include <filesystem>
#include "engine/platform/Vfs.h"

namespace fs = std::filesystem;
using nlohmann::json;

namespace mvr::worldmap {

namespace {
const std::pair<NodeType, const char*> kTypes[] = {
    {NodeType::Start, "Start"}, {NodeType::Level, "Level"}, {NodeType::Castle, "Castle"}, {NodeType::Fortress, "Fortress"},
    {NodeType::Pipe, "Pipe"}, {NodeType::ToadHouse, "ToadHouse"}, {NodeType::Switch, "Switch"}, {NodeType::Junction, "Junction"}};
constexpr int kDx[4] = {0, 1, 0, -1}, kDy[4] = {-1, 0, 1, 0};

template <class T>
T val(const json& j, const char* k, T def) {
    if (!j.is_object()) return def;
    auto it = j.find(k);
    if (it == j.end()) return def;
    try { return it->get<T>(); } catch (...) { return def; }
}
std::set<std::string> strSet(const json& j, const char* k) {
    std::set<std::string> s;
    if (j.is_object() && j.contains(k) && j[k].is_array())
        for (const auto& v : j[k])
            if (v.is_string()) s.insert(v.get<std::string>());
    return s;
}
}  // namespace

NodeType nodeTypeFromName(const std::string& s) {
    for (const auto& [t, n] : kTypes)
        if (s == n) return t;
    return NodeType::Junction;
}
const char* nodeTypeName(NodeType t) {
    for (const auto& [k, n] : kTypes)
        if (k == t) return n;
    return "Junction";
}

char Area::cell(int x, int y) const {
    if (y < 0 || y >= height() || x < 0 || x >= static_cast<int>(terrain[static_cast<size_t>(y)].size())) return '~';
    return terrain[static_cast<size_t>(y)][static_cast<size_t>(x)];
}
int Area::nodeIndex(const std::string& id) const {
    for (size_t i = 0; i < nodes.size(); ++i)
        if (nodes[i].id == id) return static_cast<int>(i);
    return -1;
}
int Area::nodeAt(int x, int y) const {
    for (size_t i = 0; i < nodes.size(); ++i)
        if (nodes[i].x == x && nodes[i].y == y) return static_cast<int>(i);
    return -1;
}
int Area::startNode() const {
    for (size_t i = 0; i < nodes.size(); ++i)
        if (nodes[i].type == NodeType::Start) return static_cast<int>(i);
    return 0;
}

bool Map::findCourse(const std::string& stem, int& area, int& node) const {
    for (size_t a = 0; a < areas.size(); ++a)
        for (size_t n = 0; n < areas[a].nodes.size(); ++n)
            if (!stem.empty() && areas[a].nodes[n].course == stem) {
                area = static_cast<int>(a);
                node = static_cast<int>(n);
                return true;
            }
    return false;
}

Map parse(std::string_view text) {
    Map m;
    const json j = json::parse(text, nullptr, false);
    if (!j.is_object() || !j.contains("Areas") || !j["Areas"].is_array()) return m;
    m.id = val<std::string>(j, "MapId", "");
    m.name = val<std::string>(j, "Name", "");
    for (const json& aj : j["Areas"]) {
        if (!aj.is_object()) continue;
        Area a;
        a.world = val<int>(aj, "World", 1);
        a.name = val<std::string>(aj, "Name", "World " + std::to_string(a.world));
        if (aj.contains("Terrain") && aj["Terrain"].is_array())
            for (const auto& r : aj["Terrain"])
                if (r.is_string()) a.terrain.push_back(r.get<std::string>());
        a.image = val<std::string>(aj, "Image", "");
        a.doneImage = val<std::string>(aj, "DoneImage", "");
        a.imageX = val<int>(aj, "ImageX", 0);
        a.imageY = val<int>(aj, "ImageY", 0);
        a.imageScale = std::max(1, val<int>(aj, "ImageScale", 2));
        a.cols = val<int>(aj, "Cols", 0);
        a.rows = val<int>(aj, "Rows", 0);
        if (aj.contains("Decor") && aj["Decor"].is_array())
            for (const auto& d : aj["Decor"]) a.decor.push_back({val<std::string>(d, "Type", ""), val<int>(d, "X", 0), val<int>(d, "Y", 0)});
        if (aj.contains("Nodes") && aj["Nodes"].is_array())
            for (const auto& nj : aj["Nodes"]) {
                Node n;
                n.id = val<std::string>(nj, "Id", "");
                n.type = nodeTypeFromName(val<std::string>(nj, "Type", "Junction"));
                n.x = val<int>(nj, "X", 0);
                n.y = val<int>(nj, "Y", 0);
                n.course = val<std::string>(nj, "Course", "");
                n.secret = val<bool>(nj, "Secret", false);
                n.to = val<std::string>(nj, "To", "");
                n.color = val<std::string>(nj, "Color", "");
                n.hidden = val<bool>(nj, "Hidden", false);
                if (!n.id.empty()) a.nodes.push_back(n);
            }
        if (aj.contains("Paths") && aj["Paths"].is_array())
            for (const auto& pj : aj["Paths"]) {
                Path p;
                p.id = val<std::string>(pj, "Id", "");
                p.from = val<std::string>(pj, "From", "");
                p.to = val<std::string>(pj, "To", "");
                if (pj.contains("Cells") && pj["Cells"].is_array())
                    for (const auto& c : pj["Cells"])
                        if (c.is_array() && c.size() == 2 && c[0].is_number_integer() && c[1].is_number_integer())
                            p.cells.push_back({c[0].get<int>(), c[1].get<int>()});
                if (pj.contains("Unlock") && pj["Unlock"].is_object()) {
                    p.unlockNode = val<std::string>(pj["Unlock"], "Node", "");
                    p.unlockExit = val<std::string>(pj["Unlock"], "Exit", "Normal");
                }
                if (!p.id.empty() && a.nodeIndex(p.from) >= 0 && a.nodeIndex(p.to) >= 0) a.paths.push_back(p);
            }
        m.areas.push_back(std::move(a));
    }
    return m;
}

json toJson(const Map& m) {
    json areas = json::array();
    for (const Area& a : m.areas) {
        json aj = {{"World", a.world}, {"Name", a.name}, {"Terrain", a.terrain}};
        if (a.picture()) {
            aj["Image"] = a.image;
            if (!a.doneImage.empty()) aj["DoneImage"] = a.doneImage;
            aj["ImageX"] = a.imageX;
            aj["ImageY"] = a.imageY;
            aj["ImageScale"] = a.imageScale;
            aj["Cols"] = a.cols;
            aj["Rows"] = a.rows;
        }
        json decor = json::array(), nodes = json::array(), paths = json::array();
        for (const Decor& d : a.decor) decor.push_back({{"Type", d.type}, {"X", d.x}, {"Y", d.y}});
        for (const Node& n : a.nodes) {
            json nj = {{"Id", n.id}, {"Type", nodeTypeName(n.type)}, {"X", n.x}, {"Y", n.y}};
            if (!n.course.empty()) nj["Course"] = n.course;
            if (n.secret) nj["Secret"] = true;
            if (!n.to.empty()) nj["To"] = n.to;
            if (!n.color.empty()) nj["Color"] = n.color;
            if (n.hidden) nj["Hidden"] = true;
            nodes.push_back(nj);
        }
        for (const Path& p : a.paths) {
            json pj = {{"Id", p.id}, {"From", p.from}, {"To", p.to}, {"Cells", p.cells}};
            if (!p.unlockNode.empty()) pj["Unlock"] = {{"Node", p.unlockNode}, {"Exit", p.unlockExit}};
            paths.push_back(pj);
        }
        aj["Decor"] = decor;
        aj["Nodes"] = nodes;
        aj["Paths"] = paths;
        areas.push_back(aj);
    }
    json out = {{"Version", 1}, {"Areas", areas}};
    if (!m.id.empty()) out["MapId"] = m.id;
    if (!m.name.empty()) out["Name"] = m.name;
    return out;
}

bool load(const std::vector<std::string>& dirs, const std::string& file, Map& out) {
    for (const std::string& d : dirs) {
        std::string text;
        if (!vfs::readText(fs::path(d) / "WorldMap" / file, text)) continue;
        out = parse(text);
        if (!out.areas.empty()) return true;
    }
    return false;
}

bool loadById(const std::vector<std::string>& dirs, const std::string& mapId, Map& out) {
    if (mapId.empty()) return false;
    for (const std::string& d : dirs) {
        const fs::path dir = fs::path(d) / "WorldMaps" / mapId;
        std::string text;
        if (!vfs::readText(dir / "map.json", text)) continue;
        out = parse(text);
        if (out.areas.empty()) continue;
        out.dir = dir.string();
        if (out.id.empty()) out.id = mapId;
        return true;
    }
    return false;
}

bool pathOpen(const Path& p, const Progress& pr) { return p.unlockNode.empty() || pr.revealed.count(p.id) > 0; }

std::vector<std::string> clearNode(const Map& m, int area, const std::string& nodeId, const std::string& exit, Progress& pr) {
    std::vector<std::string> out;
    if (area < 0 || area >= static_cast<int>(m.areas.size())) return out;
    const Area& a = m.areas[static_cast<size_t>(area)];
    const int ni = a.nodeIndex(nodeId);
    if (ni < 0) return out;
    pr.done.insert(nodeId);
    if (a.nodes[static_cast<size_t>(ni)].type == NodeType::Switch && !a.nodes[static_cast<size_t>(ni)].color.empty())
        pr.switches.insert(a.nodes[static_cast<size_t>(ni)].color);
    for (const Path& p : a.paths)
        if (p.unlockNode == nodeId && p.unlockExit == exit && !pr.revealed.count(p.id)) {
            pr.revealed.insert(p.id);
            out.push_back(p.id);
        }
    return out;
}

void syncFromCleared(const Map& m, const std::vector<std::string>& clearedCourses, Progress& pr) {
    for (size_t ai = 0; ai < m.areas.size(); ++ai)
        for (const Node& n : m.areas[ai].nodes)
            if (!n.course.empty() && std::find(clearedCourses.begin(), clearedCourses.end(), n.course) != clearedCourses.end())
                clearNode(m, static_cast<int>(ai), n.id, "Normal", pr);
}

std::vector<std::array<int, 2>> route(const Area& a, const Path& p, bool reversed) {
    std::vector<std::array<int, 2>> r;
    const int fi = a.nodeIndex(p.from), ti = a.nodeIndex(p.to);
    if (fi < 0 || ti < 0) return r;
    r.push_back({a.nodes[static_cast<size_t>(fi)].x, a.nodes[static_cast<size_t>(fi)].y});
    for (const auto& c : p.cells) r.push_back(c);
    r.push_back({a.nodes[static_cast<size_t>(ti)].x, a.nodes[static_cast<size_t>(ti)].y});
    if (reversed) std::reverse(r.begin(), r.end());
    return r;
}

std::string walkTarget(const Path& p, bool reversed) { return reversed ? p.from : p.to; }

int pathFrom(const Area& a, const Progress& pr, const std::string& nodeId, int dir, bool& reversed) {
    if (dir < 0 || dir > 3) return -1;
    for (size_t i = 0; i < a.paths.size(); ++i) {
        const Path& p = a.paths[i];
        if (!pathOpen(p, pr)) continue;
        for (const bool rev : {false, true}) {
            if ((rev ? p.to : p.from) != nodeId) continue;
            const auto r = route(a, p, rev);
            if (r.size() < 2) continue;
            const int dx = r[1][0] - r[0][0], dy = r[1][1] - r[0][1];
            if (dx == kDx[dir] && dy == kDy[dir]) {
                reversed = rev;
                return static_cast<int>(i);
            }
        }
    }
    return -1;
}

bool parseLink(const std::string& to, int& area, std::string& node) {
    const size_t c = to.find(':');
    if (c == std::string::npos || c == 0) return false;
    try {
        area = std::stoi(to.substr(0, c));
    } catch (...) {
        return false;
    }
    node = to.substr(c + 1);
    return area >= 0 && !node.empty();
}

json progressToJson(const Progress& p) {
    return {{"Area", p.area}, {"Node", p.node}, {"Revealed", std::vector<std::string>(p.revealed.begin(), p.revealed.end())},
            {"Done", std::vector<std::string>(p.done.begin(), p.done.end())},
            {"Switches", std::vector<std::string>(p.switches.begin(), p.switches.end())}};
}

Progress progressFromJson(const json& j) {
    Progress p;
    p.area = std::max(0, val<int>(j, "Area", 0));
    p.node = val<std::string>(j, "Node", "");
    p.revealed = strSet(j, "Revealed");
    p.done = strSet(j, "Done");
    p.switches = strSet(j, "Switches");
    return p;
}

}  // namespace mvr::worldmap
