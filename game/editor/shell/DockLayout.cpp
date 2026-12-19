#include "game/editor/shell/DockLayout.h"
#include <algorithm>
#include <cmath>

namespace mvr::dock {

using nlohmann::json;

namespace {
const char* const kNames[] = {"Palette", "Properties", "Layers", "Objects", "Minimap", "History"};
constexpr int kSnap = 4;          // floating windows snap to the window edges within this distance
constexpr int kEdgeTarget = 12;   // window-edge drop targets: this deep from each edge
}  // namespace

const char* panelName(Panel p) {
    const int i = static_cast<int>(p);
    return i >= 0 && i < static_cast<int>(Panel::kCount) ? kNames[i] : "?";
}

bool panelFromName(const std::string& s, Panel& out) {
    for (int i = 0; i < static_cast<int>(Panel::kCount); ++i)
        if (s == kNames[i]) { out = static_cast<Panel>(i); return true; }
    return false;
}

bool holdsCanvas(const Node* n) {
    if (!n) return false;
    if (n->kind == Node::Canvas) return true;
    if (n->kind == Node::Split) return holdsCanvas(n->a.get()) || holdsCanvas(n->b.get());
    return false;
}

Layout::Layout() { simple(); }

void Layout::clear() {
    floating_.clear();
    root_ = std::make_unique<Node>();
    root_->kind = Node::Canvas;
    root_->id = 0;
}

void Layout::simple() { clear(); }

void Layout::pro(int windowW) {
    // The original's Properties pane on the right (CPropertiesWnd), with our Objects / History / Minimap / Layers tabs
    // under it. 300 px at 1280 (units at Medium: px / 2); narrower windows get less.
    clear();
    const int insp = std::clamp(windowW * 26 / 100, 120, 170);
    auto right = makeSplit(true, makeGroup({Panel::Properties}),
                           makeGroup({Panel::Objects, Panel::History, Panel::Minimap, Panel::Layers}), 0.66f);
    root_ = makeSplit(false, std::move(root_), std::move(right), static_cast<float>(insp));
    // The tabs below start folded to their header: the Properties grid gets the whole column (a click opens them).
    if (Node* lower = groupOf(Panel::Objects)) lower->collapsed = true;
}

std::unique_ptr<Node> Layout::makeGroup(std::vector<Panel> tabs) {
    auto g = std::make_unique<Node>();
    g->kind = Node::Group;
    g->tabs = std::move(tabs);
    g->id = nextId_++;
    return g;
}

std::unique_ptr<Node> Layout::makeSplit(bool column, std::unique_ptr<Node> a, std::unique_ptr<Node> b, float size) {
    auto s = std::make_unique<Node>();
    s->kind = Node::Split;
    s->column = column;
    s->a = std::move(a);
    s->b = std::move(b);
    s->size = size;
    s->id = nextId_++;
    return s;
}

// ---------------------------------------------------------------- layout

void Layout::layout(Rect area) {
    area_ = area;
    canvas_ = area;
    if (root_) layoutNode(root_.get(), area);
    for (Floating& f : floating_) {  // keep floating windows inside the window
        f.rc.w = std::min(f.rc.w, area.w);
        f.rc.h = std::min(f.rc.h, area.h);
        f.rc.x = std::clamp(f.rc.x, area.x, area.r() - f.rc.w);
        f.rc.y = std::clamp(f.rc.y, area.y, area.b() - f.rc.h);
        f.group->rc = f.group->collapsed ? Rect{f.rc.x, f.rc.y, f.rc.w, kHeader} : f.rc;
    }
}

void Layout::layoutNode(Node* n, Rect rc) {
    n->rc = rc;
    if (n->kind == Node::Canvas) { canvas_ = rc; return; }
    if (n->kind == Node::Group) return;
    const bool ca = holdsCanvas(n->a.get()), cb = holdsCanvas(n->b.get());
    const int total = n->column ? rc.h : rc.w;
    auto foldedSize = [&](const Node* c) -> int {  // a collapsed group's size along this split
        if (!c || c->kind != Node::Group || !c->collapsed) return -1;
        return n->column ? kHeader : kStrip;
    };
    int first;  // size of `a`
    const int fa = foldedSize(n->a.get()), fb = foldedSize(n->b.get());
    if (fa >= 0) first = fa;
    else if (fb >= 0) first = total - fb;
    else if (ca == cb) first = static_cast<int>(std::lround(total * std::clamp(n->size, 0.1f, 0.9f)));
    else if (cb) first = static_cast<int>(n->size);      // a is the panel side
    else first = total - static_cast<int>(n->size);      // b is the panel side
    // Keep both sides usable: panels at least kMinPanel (unless folded), the canvas at least kMinCanvas.
    const int minA = fa >= 0 ? fa : ca ? kMinCanvas : std::min(kMinPanel, total / 2);
    const int minB = fb >= 0 ? fb : cb ? kMinCanvas : std::min(kMinPanel, total / 2);
    if (total >= minA + minB) first = std::clamp(first, minA, total - minB);
    else first = total * minA / std::max(1, minA + minB);
    if (n->column) {
        layoutNode(n->a.get(), {rc.x, rc.y, rc.w, first});
        layoutNode(n->b.get(), {rc.x, rc.y + first, rc.w, rc.h - first});
    } else {
        layoutNode(n->a.get(), {rc.x, rc.y, first, rc.h});
        layoutNode(n->b.get(), {rc.x + first, rc.y, rc.w - first, rc.h});
    }
}

void Layout::collect(Node* n, std::vector<Node*>& out) {
    if (!n) return;
    if (n->kind == Node::Group) out.push_back(n);
    if (n->kind == Node::Split) { collect(n->a.get(), out); collect(n->b.get(), out); }
}

std::vector<Node*> Layout::groups() {
    std::vector<Node*> out;
    collect(root_.get(), out);
    for (Floating& f : floating_) out.push_back(f.group.get());
    return out;
}

std::vector<const Node*> Layout::groups() const {
    std::vector<const Node*> out;
    for (Node* n : const_cast<Layout*>(this)->groups()) out.push_back(n);
    return out;
}

bool Layout::isFloating(const Node* group) const {
    for (const Floating& f : floating_)
        if (f.group.get() == group) return true;
    return false;
}

void Layout::collectSplitters(Node* n, std::vector<Splitter>& out) {
    if (!n || n->kind != Node::Split) return;
    const bool folded = (n->a->kind == Node::Group && n->a->collapsed) || (n->b->kind == Node::Group && n->b->collapsed);
    if (!folded) {
        const Rect a = n->a->rc;
        if (n->column) out.push_back({n, {n->rc.x, a.b() - kSplitter / 2 - 1, n->rc.w, kSplitter}});
        else out.push_back({n, {a.r() - kSplitter / 2 - 1, n->rc.y, kSplitter, n->rc.h}});
    }
    collectSplitters(n->a.get(), out);
    collectSplitters(n->b.get(), out);
}

std::vector<Splitter> Layout::splitters() {
    std::vector<Splitter> out;
    collectSplitters(root_.get(), out);
    return out;
}

Node* Layout::findGroup(Node* n, uint32_t id) {
    if (!n) return nullptr;
    if (n->kind == Node::Group) return n->id == id ? n : nullptr;
    if (n->kind == Node::Split) {
        if (Node* g = findGroup(n->a.get(), id)) return g;
        return findGroup(n->b.get(), id);
    }
    return nullptr;
}

Node* Layout::groupById(uint32_t id) {
    if (Node* g = findGroup(root_.get(), id)) return g;
    for (Floating& f : floating_)
        if (f.group->id == id) return f.group.get();
    return nullptr;
}

Node* Layout::splitById(uint32_t id) {
    if (id == 0) return nullptr;
    std::vector<Node*> stack{root_.get()};
    while (!stack.empty()) {
        Node* n = stack.back();
        stack.pop_back();
        if (!n || n->kind != Node::Split) continue;
        if (n->id == id) return n;
        stack.push_back(n->a.get());
        stack.push_back(n->b.get());
    }
    return nullptr;
}

Node* Layout::groupOf(Panel p) {
    for (Node* g : groups())
        if (std::find(g->tabs.begin(), g->tabs.end(), p) != g->tabs.end()) return g;
    return nullptr;
}

bool Layout::visible(Panel p) {
    Node* g = groupOf(p);
    return g && !g->collapsed && g->active >= 0 && g->active < static_cast<int>(g->tabs.size()) &&
           g->tabs[static_cast<size_t>(g->active)] == p;
}

// ---------------------------------------------------------------- operations

void Layout::tidy(std::unique_ptr<Node>& n) {
    if (!n || n->kind != Node::Split) return;
    tidy(n->a);
    tidy(n->b);
    auto empty = [](const std::unique_ptr<Node>& c) { return !c || (c->kind == Node::Group && c->tabs.empty()); };
    if (empty(n->a)) { auto keep = std::move(n->b); n = std::move(keep); }
    else if (empty(n->b)) { auto keep = std::move(n->a); n = std::move(keep); }
}

std::unique_ptr<Node> Layout::take(Panel p) {
    Node* g = groupOf(p);
    if (!g) return makeGroup({p});
    auto it = std::find(g->tabs.begin(), g->tabs.end(), p);
    const int idx = static_cast<int>(it - g->tabs.begin());
    g->tabs.erase(it);
    if (g->active > idx || g->active >= static_cast<int>(g->tabs.size())) g->active = std::max(0, g->active - 1);
    tidy(root_);
    floating_.erase(std::remove_if(floating_.begin(), floating_.end(), [](const Floating& f) { return f.group->tabs.empty(); }),
                    floating_.end());
    return makeGroup({p});
}

bool Layout::remove(Panel p) {
    if (!groupOf(p)) return false;
    take(p);
    return true;
}

bool Layout::replaceGroup(std::unique_ptr<Node>& n, uint32_t id, std::unique_ptr<Node>& with, Side side, int size) {
    if (!n) return false;
    if (n->kind == Node::Split)
        return replaceGroup(n->a, id, with, side, size) || replaceGroup(n->b, id, with, side, size);
    if (n->id != id) return false;
    if (n->kind == Node::Group && side == Side::Centre) {
        for (Panel t : with->tabs) n->tabs.push_back(t);
        n->active = static_cast<int>(n->tabs.size()) - 1;
        n->collapsed = false;
        return true;
    }
    const bool column = side == Side::Top || side == Side::Bottom;
    const bool first = side == Side::Left || side == Side::Top;
    const bool canvas = n->kind == Node::Canvas;
    // Beside the canvas: the new group gets a pixel size; between groups: half each.
    const float sz = canvas ? static_cast<float>(size) : 0.5f;
    std::unique_ptr<Node> old = std::move(n);
    n = first ? makeSplit(column, std::move(with), std::move(old), sz) : makeSplit(column, std::move(old), std::move(with), sz);
    return true;
}

bool Layout::dockTo(Panel p, uint32_t group, Side side) {
    // Dropping a panel onto its own (single-tab) group does nothing.
    if (Node* g = groupOf(p); g && g->id == group && g->tabs.size() == 1) return false;
    if (group != 0 && !findGroup(root_.get(), group)) {  // onto a floating group: only as a tab
        Node* fg = groupById(group);
        if (!fg) return false;
        if (std::find(fg->tabs.begin(), fg->tabs.end(), p) != fg->tabs.end()) return false;
        take(p);
        fg = groupById(group);
        if (!fg) return false;
        fg->tabs.push_back(p);
        fg->active = static_cast<int>(fg->tabs.size()) - 1;
        return true;
    }
    auto g = take(p);
    const int size = (side == Side::Left || side == Side::Right) ? std::max(kMinPanel, area_.w * 22 / 100)
                                                                  : std::max(kMinPanel, area_.h * 28 / 100);
    if (replaceGroup(root_, group, g, side, size)) return true;
    // The target vanished (it held only this panel): dock to the right edge instead.
    root_ = makeSplit(false, std::move(root_), std::move(g), static_cast<float>(size));
    return true;
}

bool Layout::dockEdge(Panel p, Side side, int size) {
    auto g = take(p);
    if (side == Side::Centre) side = Side::Right;
    const bool column = side == Side::Top || side == Side::Bottom;
    const bool first = side == Side::Left || side == Side::Top;
    std::unique_ptr<Node> old = std::move(root_);
    root_ = first ? makeSplit(column, std::move(g), std::move(old), static_cast<float>(size))
                  : makeSplit(column, std::move(old), std::move(g), static_cast<float>(size));
    return true;
}

bool Layout::floatAt(Panel p, Rect rc) {
    auto g = take(p);
    floating_.push_back({std::move(g), rc});
    return true;
}

bool Layout::toggleFloat(Panel p) {
    Node* g = groupOf(p);
    if (!g) return false;
    if (isFloating(g)) return dockEdge(p, Side::Right, std::max(kMinPanel, area_.w * 22 / 100));
    const Rect from = g->rc;
    const Rect rc{std::clamp(from.x - 20, area_.x, std::max(area_.x, area_.r() - from.w)), from.y + 20,
                  std::max(kMinPanel * 2, std::min(from.w, 150)), std::max(80, std::min(from.h, 180))};
    return floatAt(p, rc);
}

bool Layout::activate(Panel p) {
    Node* g = groupOf(p);
    if (!g) return false;
    const int i = static_cast<int>(std::find(g->tabs.begin(), g->tabs.end(), p) - g->tabs.begin());
    const bool changed = g->active != i || g->collapsed;
    g->active = i;
    g->collapsed = false;
    return changed;
}

bool Layout::setCollapsed(uint32_t group, bool on) {
    Node* g = groupById(group);
    if (!g || g->collapsed == on) return false;
    g->collapsed = on;
    return true;
}

void Layout::moveFloating(uint32_t group, int x, int y, bool snap) {
    for (Floating& f : floating_) {
        if (f.group->id != group) continue;
        if (snap) {
            if (std::abs(x - area_.x) < kSnap) x = area_.x;
            if (std::abs(x + f.rc.w - area_.r()) < kSnap) x = area_.r() - f.rc.w;
            if (std::abs(y - area_.y) < kSnap) y = area_.y;
            if (std::abs(y + f.rc.h - area_.b()) < kSnap) y = area_.b() - f.rc.h;
        }
        f.rc.x = std::clamp(x, area_.x, std::max(area_.x, area_.r() - f.rc.w));
        f.rc.y = std::clamp(y, area_.y, std::max(area_.y, area_.b() - f.rc.h));
        f.group->rc = f.group->collapsed ? Rect{f.rc.x, f.rc.y, f.rc.w, kHeader} : f.rc;
    }
}

void Layout::raise(uint32_t group) {
    for (size_t i = 0; i < floating_.size(); ++i)
        if (floating_[i].group->id == group) {
            Floating f = std::move(floating_[i]);
            floating_.erase(floating_.begin() + static_cast<long>(i));
            floating_.push_back(std::move(f));
            return;
        }
}

void Layout::dragSplitter(Node* split, int pos) {
    if (!split || split->kind != Node::Split) return;
    const Rect rc = split->rc;
    const int total = split->column ? rc.h : rc.w;
    const int first = (split->column ? pos - rc.y : pos - rc.x);
    const bool ca = holdsCanvas(split->a.get()), cb = holdsCanvas(split->b.get());
    if (ca == cb) split->size = std::clamp(first / static_cast<float>(std::max(1, total)), 0.1f, 0.9f);
    else if (cb) split->size = static_cast<float>(std::clamp(first, kMinPanel, std::max(kMinPanel, total - kMinCanvas)));
    else split->size = static_cast<float>(std::clamp(total - first, kMinPanel, std::max(kMinPanel, total - kMinCanvas)));
}

void Layout::defaultSize(Node* split) {
    const bool ca = holdsCanvas(split->a.get()), cb = holdsCanvas(split->b.get());
    if (ca == cb) { split->size = 0.5f; return; }
    split->size = static_cast<float>(split->column ? std::max(kMinPanel, area_.h * 28 / 100) : std::max(kMinPanel, area_.w * 22 / 100));
}

void Layout::resetSplitter(Node* split) {
    if (split && split->kind == Node::Split) defaultSize(split);
}

// ---------------------------------------------------------------- drop targets

std::vector<std::pair<Side, Rect>> Layout::compass(uint32_t group) const {
    const Node* g = group == 0 ? nullptr : const_cast<Layout*>(this)->groupById(group);
    const Rect rc = g ? g->rc : canvas_;
    const int s = 11, gap = 2;  // 22 px target squares
    const int cx = rc.x + rc.w / 2, cy = rc.y + rc.h / 2;
    std::vector<std::pair<Side, Rect>> out;
    out.push_back({Side::Left, {cx - s / 2 - s - gap, cy - s / 2, s, s}});
    out.push_back({Side::Right, {cx + s / 2 + gap, cy - s / 2, s, s}});
    out.push_back({Side::Top, {cx - s / 2, cy - s / 2 - s - gap, s, s}});
    out.push_back({Side::Bottom, {cx - s / 2, cy + s / 2 + gap, s, s}});
    if (g) out.push_back({Side::Centre, {cx - s / 2, cy - s / 2, s, s}});
    return out;
}

std::vector<std::pair<Side, Rect>> Layout::edgeTargets() const {
    const Rect a = area_;
    const int s = 11;
    return {{Side::Left, {a.x + 2, a.y + a.h / 2 - s / 2, s, s}},
            {Side::Right, {a.r() - 2 - s, a.y + a.h / 2 - s / 2, s, s}},
            {Side::Top, {a.x + a.w / 2 - s / 2, a.y + 2, s, s}},
            {Side::Bottom, {a.x + a.w / 2 - s / 2, a.b() - 2 - s, s, s}}};
}

DropTarget Layout::dropAt(int x, int y, Panel p, uint32_t ignore) const {
    DropTarget t;
    const Rect a = area_;
    const int sideW = std::max(kMinPanel, a.w * 22 / 100), sideH = std::max(kMinPanel, a.h * 28 / 100);
    // Window edges first (they sit on top of everything).
    for (const auto& [side, rc] : edgeTargets()) {
        const bool near = rc.contains(x, y) || (side == Side::Left && x < a.x + kEdgeTarget / 3) ||
                          (side == Side::Right && x >= a.r() - kEdgeTarget / 3);
        if (!near) continue;
        t.kind = DropTarget::Edge;
        t.side = side;
        t.preview = side == Side::Left ? Rect{a.x, a.y, sideW, a.h} : side == Side::Right ? Rect{a.r() - sideW, a.y, sideW, a.h}
                  : side == Side::Top  ? Rect{a.x, a.y, a.w, sideH} : Rect{a.x, a.b() - sideH, a.w, sideH};
        return t;
    }
    // The group (or canvas) under the pointer: its compass.
    const Node* under = nullptr;
    for (const Node* g : groups())
        if (g->id != ignore && g->rc.contains(x, y)) under = g;  // last = topmost (floating)
    const Layout* self = this;
    const Node* own = const_cast<Layout*>(self)->groupOf(p);
    const uint32_t gid = under ? under->id : 0;
    const Rect rc = under ? under->rc : canvas_;
    if (!under && !canvas_.contains(x, y)) { t.kind = DropTarget::Float; return t; }
    for (const auto& [side, box] : compass(gid)) {
        if (!box.contains(x, y)) continue;
        if (under == own && own && own->tabs.size() == 1) break;  // onto itself
        if (under && isFloating(under) && side != Side::Centre) break;  // floating groups take tabs only
        t.kind = DropTarget::OnGroup;
        t.group = gid;
        t.side = side;
        const int w = under ? rc.w / 2 : sideW, h = under ? rc.h / 2 : sideH;
        switch (side) {
            case Side::Left: t.preview = {rc.x, rc.y, w, rc.h}; break;
            case Side::Right: t.preview = {rc.r() - w, rc.y, w, rc.h}; break;
            case Side::Top: t.preview = {rc.x, rc.y, rc.w, h}; break;
            case Side::Bottom: t.preview = {rc.x, rc.b() - h, rc.w, h}; break;
            case Side::Centre: t.preview = rc; break;
        }
        return t;
    }
    t.kind = DropTarget::Float;
    return t;
}

bool Layout::apply(const DropTarget& t, Panel p, Rect floatRect) {
    switch (t.kind) {
        case DropTarget::OnGroup: return dockTo(p, t.group, t.side);
        case DropTarget::Edge: {
            const bool side = t.side == Side::Left || t.side == Side::Right;
            return dockEdge(p, t.side, side ? std::max(kMinPanel, area_.w * 22 / 100) : std::max(kMinPanel, area_.h * 28 / 100));
        }
        case DropTarget::Float: return floatAt(p, floatRect);
        default: return false;
    }
}

// ---------------------------------------------------------------- save / load

json Layout::saveNode(const Node* n) const {
    if (n->kind == Node::Canvas) return json{{"Canvas", true}};
    if (n->kind == Node::Group) {
        json tabs = json::array();
        for (Panel p : n->tabs) tabs.push_back(panelName(p));
        return json{{"Tabs", tabs}, {"Active", n->active}, {"Collapsed", n->collapsed}};
    }
    return json{{"Split", n->column ? "Column" : "Row"}, {"Size", n->size}, {"A", saveNode(n->a.get())}, {"B", saveNode(n->b.get())}};
}

json Layout::save() const {
    json fl = json::array();
    for (const Floating& f : floating_)
        fl.push_back(json{{"Group", saveNode(f.group.get())}, {"X", f.rc.x}, {"Y", f.rc.y}, {"W", f.rc.w}, {"H", f.rc.h}});
    return json{{"Root", saveNode(root_.get())}, {"Floating", fl}};
}

std::unique_ptr<Node> Layout::loadNode(const json& j, int& canvases) {
    if (!j.is_object()) return nullptr;
    if (j.value("Canvas", false)) {
        ++canvases;
        auto c = std::make_unique<Node>();
        c->kind = Node::Canvas;
        return c;
    }
    if (j.contains("Tabs") && j["Tabs"].is_array()) {
        std::vector<Panel> tabs;
        for (const auto& t : j["Tabs"]) {
            Panel p;
            if (t.is_string() && panelFromName(t.get<std::string>(), p) && std::find(tabs.begin(), tabs.end(), p) == tabs.end())
                tabs.push_back(p);
        }
        if (tabs.empty()) return nullptr;
        auto g = makeGroup(std::move(tabs));
        g->active = std::clamp(j.value("Active", 0), 0, static_cast<int>(g->tabs.size()) - 1);
        g->collapsed = j.value("Collapsed", false);
        return g;
    }
    if (j.contains("Split")) {
        auto a = loadNode(j.value("A", json()), canvases);
        auto b = loadNode(j.value("B", json()), canvases);
        if (!a && !b) return nullptr;
        if (!a) return b;
        if (!b) return a;
        return makeSplit(j.value("Split", std::string("Row")) == "Column", std::move(a), std::move(b), j.value("Size", 0.5f));
    }
    return nullptr;
}

bool Layout::load(const json& j) {
    if (!j.is_object() || !j.contains("Root")) return false;
    int canvases = 0;
    auto root = loadNode(j["Root"], canvases);
    if (!root || canvases != 1) return false;
    std::vector<Floating> fl;
    if (j.contains("Floating") && j["Floating"].is_array())
        for (const auto& f : j["Floating"]) {
            int c = 0;
            auto g = loadNode(f.value("Group", json()), c);
            if (!g || g->kind != Node::Group || c) continue;
            fl.push_back({std::move(g), {f.value("X", 40), f.value("Y", 40), std::max(kMinPanel, f.value("W", 150)),
                                         std::max(kHeader * 3, f.value("H", 160))}});
        }
    root_ = std::move(root);
    floating_ = std::move(fl);
    // A panel listed twice keeps its first place.
    std::vector<Panel> seen;
    for (Node* g : groups()) {
        std::vector<Panel> keep;
        for (Panel p : g->tabs)
            if (std::find(seen.begin(), seen.end(), p) == seen.end()) { keep.push_back(p); seen.push_back(p); }
        g->tabs = keep;
        g->active = std::clamp(g->active, 0, std::max(0, static_cast<int>(keep.size()) - 1));
    }
    tidy(root_);
    floating_.erase(std::remove_if(floating_.begin(), floating_.end(), [](const Floating& f) { return f.group->tabs.empty(); }),
                    floating_.end());
    return true;
}

}  // namespace mvr::dock
