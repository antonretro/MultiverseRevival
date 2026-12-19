#pragma once
#include <memory>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

namespace mvr::dock {

// The editor's movable sections (docs/ui_design_system.md section 15): a tree of splits and tab groups around the
// canvas, plus floating windows. Pure layout logic (no drawing), so it is unit-tested on its own (tests/dock_test.cpp).
//
// - A Split has two children side by side (Row: left | right) or stacked (Column: top / bottom). Its size is the pixel
//   size of the child that does not hold the canvas (the canvas takes what is left when the window changes size);
//   between two panel groups it is the first child's share (0..1).
// - A Group is a set of panels shown as tabs (one active). Collapsed groups fold to their header (or to a thin icon
//   strip when they sit beside the canvas).
// - Floating groups have their own rect (window units) and stay on top.
// Sizes are in the caller's units (the editor uses its UI units).

enum class Panel { Palette, Properties, Layers, Objects, Minimap, History, kCount };
const char* panelName(Panel p);  // "Palette", "Properties", ...
bool panelFromName(const std::string& s, Panel& out);

struct Rect {
    int x = 0, y = 0, w = 0, h = 0;
    bool contains(int px, int py) const { return px >= x && py >= y && px < x + w && py < y + h; }
    int r() const { return x + w; }
    int b() const { return y + h; }
    bool operator==(const Rect& o) const { return x == o.x && y == o.y && w == o.w && h == o.h; }
};

enum class Side { Left, Right, Top, Bottom, Centre };

struct Node {
    enum Kind { Canvas, Group, Split } kind = Canvas;
    // Group
    std::vector<Panel> tabs;
    int active = 0;
    bool collapsed = false;
    // Split
    bool column = false;           // true: children stacked top / bottom; false: side by side
    std::unique_ptr<Node> a, b;    // first (left / top), second
    float size = 0;                // px of the non-canvas child, or a share (0..1) of `a` when neither holds the canvas
    // Laid out by layout():
    Rect rc;
    uint32_t id = 0;               // stable per node for animation
};

struct Floating {
    std::unique_ptr<Node> group;   // always a Group
    Rect rc;
};

// Where a dragged panel would land: a group (by id) and side, a window edge, or float.
struct DropTarget {
    enum Kind { None, OnGroup, Edge, Float } kind = None;
    uint32_t group = 0;
    Side side = Side::Centre;
    Rect preview;  // the accent rectangle showing where it lands
};

// One splitter (the 6 px bar between two children) for hit tests and dragging.
struct Splitter {
    Node* split = nullptr;
    Rect rc;
};

class Layout {
public:
    static constexpr int kHeader = 13;     // panel header height (26 px at Medium)
    static constexpr int kStrip = 18;      // collapsed side strip width (36 px)
    static constexpr int kSplitter = 3;    // splitter hit width (6 px)
    static constexpr int kMinPanel = 60;   // smallest panel size along a split
    static constexpr int kMinCanvas = 80;

    Layout();
    Layout(const Layout&) = delete;
    Layout& operator=(const Layout&) = delete;

    // Presets (section 15): Simple = the canvas alone (hotbar + inventory instead of docked panels); Pro = palette left,
    // Properties + Layers tabbed right, Minimap + Objects tabbed bottom-right.
    void simple();
    void pro(int windowW);
    void clear();

    // Computes every node's rect for the whole dock area (the window minus the title / status bars).
    void layout(Rect area);
    Rect canvas() const { return canvas_; }
    Rect area() const { return area_; }

    // Groups in drawing order (docked first, then floating, top last).
    std::vector<Node*> groups();
    std::vector<const Node*> groups() const;
    std::vector<Splitter> splitters();
    bool isFloating(const Node* group) const;
    Node* groupById(uint32_t id);
    Node* groupOf(Panel p);  // the group holding the panel (docked or floating), else nullptr
    Node* splitById(uint32_t id);  // a split node (splitters are dragged by id: the tree may change meanwhile)
    bool shown(Panel p) { return groupOf(p) != nullptr; }
    bool visible(Panel p);   // shown, active tab of its group and not collapsed

    // Operations. Each keeps the tree valid (the canvas is never removed) and returns false when nothing changed.
    bool remove(Panel p);                       // close the panel (its group goes away when it empties)
    bool dockTo(Panel p, uint32_t group, Side side);  // Centre = add as a tab
    bool dockEdge(Panel p, Side side, int size);      // dock along a whole window edge
    bool floatAt(Panel p, Rect rc);
    bool toggleFloat(Panel p);                  // header double-click: float <-> dock right
    bool activate(Panel p);
    bool setCollapsed(uint32_t group, bool on);
    void moveFloating(uint32_t group, int x, int y, bool snap = true);  // restore a cancelled drag without snapping
    void dragSplitter(Node* split, int pos);    // pos: the splitter's new x (rows) or y (columns), window units
    void resetSplitter(Node* split);            // double-click: back to the default size
    void raise(uint32_t group);                 // floating: bring to front

    // The drop target under the pointer while dragging panel p: the compass of the group under it, the 4 window
    // edges, else Float. The canvas counts as a group with no centre target.
    // `ignore`: a floating group that is being moved with the pointer (it is under it, but is not a target).
    DropTarget dropAt(int x, int y, Panel p, uint32_t ignore = 0) const;
    bool apply(const DropTarget& t, Panel p, Rect floatRect);
    // Compass target rects (for drawing) of the group / canvas with id `group` (0 = canvas).
    std::vector<std::pair<Side, Rect>> compass(uint32_t group) const;
    std::vector<std::pair<Side, Rect>> edgeTargets() const;

    nlohmann::json save() const;
    bool load(const nlohmann::json& j);  // false (and unchanged) when the json is not a valid layout

private:
    std::unique_ptr<Node> root_;
    std::vector<Floating> floating_;
    Rect area_, canvas_;
    uint32_t nextId_ = 1;

    std::unique_ptr<Node> makeGroup(std::vector<Panel> tabs);
    std::unique_ptr<Node> makeSplit(bool column, std::unique_ptr<Node> a, std::unique_ptr<Node> b, float size);
    std::unique_ptr<Node> take(Panel p);  // removes p (and tidies the tree); returns a fresh group holding it
    void layoutNode(Node* n, Rect rc);
    void tidy(std::unique_ptr<Node>& n);
    Node* findGroup(Node* n, uint32_t id);
    void collect(Node* n, std::vector<Node*>& out);
    void collectSplitters(Node* n, std::vector<Splitter>& out);
    nlohmann::json saveNode(const Node* n) const;
    std::unique_ptr<Node> loadNode(const nlohmann::json& j, int& canvases);
    void assignIds(Node* n);
    void defaultSize(Node* split);
    bool replaceGroup(std::unique_ptr<Node>& n, uint32_t id, std::unique_ptr<Node>& with, Side side, int size);
};

bool holdsCanvas(const Node* n);

}  // namespace mvr::dock
