#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include <nlohmann/json.hpp>

// Tracks: lines, curves, circles and stops that Lifts and Grinders follow, like Super Mario World's line guides.
// Status: OURS (Anthony, 2.0). Object 6049 "Track" is only a name in the original's lists (no class, 0 uses in the 537 old
// levels), so the number is free: Demo 2.1 / 2019 skip a type their factory has no case for (FUN_0048bac0 checks the null
// [C]) and Revival 1.x ignores it, so a level with tracks still loads there and its lifts simply stand still.
//
// Saved as EventObjects (Type 6049):
//   X, Y      the anchor: X = tile centre, Y = tile bottom like every event object; the track runs through (X, Y - 8), the
//             tile's centre
//   Shape     0 line, 1 curve (a quarter turn), 2 circle, 3 stop (a lift turns back here)
//   DX, DY    line / curve: the far end, in tiles from the anchor
//   Bend      curve: 0 = leaves the anchor sideways, 1 = leaves it up / down (which side it bulges to)
//   Radius    circle: tiles
// Pieces whose ends meet are joined; an end lying on the middle of another piece merges into it. An end that meets nothing
// is open: the lift flies off it, falls, and lands on the next track it touches.
// Riders (no new object): a Lift (6003) of BridgeType 0 or a Grinder (3048 / 3027) placed on a track follows it, with
//   MVRTrackSpeed (px per tick, 1), MVRTrackBack (starts the other way), MVRTrackWait (lifts: starts once stood on).
// Real SMW numbers are not claimed: speed and fall are placed by eye.
namespace mvr::rail {

inline constexpr int kType = 6049;
inline constexpr int kCurveTile = 6105, kCircleTile = 6106, kStopTile = 6107;  // palette tiles only, saved as 6049 + Shape
enum Shape { Line = 0, Curve = 1, Circle = 2, Stop = 3 };
inline constexpr int kMaxSpan = 64, kMaxRadius = 24;
inline constexpr float kDefaultSpeed = 1.0f, kMinSpeed = 0.25f, kMaxSpeed = 4.0f;
inline constexpr float kFallAccel = 0.1875f, kFallMax = 4.0f;  // placed by eye
inline constexpr float kSnap = 12.0f;                          // how far from a track a rider can be placed and still take it

inline bool isTrackTile(int type) { return type == kType || type == kCurveTile || type == kCircleTile || type == kStopTile; }
inline int shapeOfTile(int type) { return type == kCurveTile ? Curve : type == kCircleTile ? Circle : type == kStopTile ? Stop : Line; }

struct P { float x = 0, y = 0; };

inline float dist(P a, P b) { return std::hypot(a.x - b.x, a.y - b.y); }

// A number stored as int, float or bool; anything else (hand-edited files) is the default.
inline double num(const nlohmann::json& o, const char* key, double def) {
    auto f = o.find(key);
    if (f == o.end()) return def;
    if (f->is_boolean()) return f->get<bool>() ? 1 : 0;
    if (!f->is_number()) return def;
    const double v = f->get<double>();
    return std::isfinite(v) ? v : def;
}

inline int shapeOf(const nlohmann::json& o) { return std::clamp(static_cast<int>(num(o, "Shape", Line)), 0, 3); }
// The palette tile an object in a level came from.
inline int tileOf(const nlohmann::json& o) {
    static constexpr int kTiles[4] = {kType, kCurveTile, kCircleTile, kStopTile};
    return kTiles[shapeOf(o)];
}
inline P anchorOf(const nlohmann::json& o) { return {static_cast<float>(num(o, "X", 0)), static_cast<float>(num(o, "Y", 0)) - 8.0f}; }
inline int spanOf(const nlohmann::json& o, const char* key, int def) { return std::clamp(static_cast<int>(num(o, key, def)), -kMaxSpan, kMaxSpan); }
inline int radiusOf(const nlohmann::json& o) { return std::clamp(static_cast<int>(num(o, "Radius", 3)), 1, kMaxRadius); }

// The points one object runs through, about one per pixel on bends. Empty: a stop, or a line of no length.
inline std::vector<P> pointsOf(const nlohmann::json& o) {
    const int shape = shapeOf(o);
    const P a = anchorOf(o);
    std::vector<P> out;
    constexpr float kPi = 3.14159265f;
    if (shape == Circle) {  // clockwise from the top
        const float r = radiusOf(o) * 16.0f;
        const int n = 8 * static_cast<int>(std::ceil(2 * kPi * r / 8));  // the same points in every eighth: its pixels mirror
        for (int i = 0; i < n; ++i) {
            const float t = 2 * kPi * i / n;
            out.push_back({a.x + r * std::sin(t), a.y - r * std::cos(t)});
        }
        out.push_back(out.front());
        return out;
    }
    if (shape == Stop) return out;
    const int dx = spanOf(o, "DX", 3), dy = spanOf(o, "DY", shape == Curve ? 3 : 0);
    if (dx == 0 && dy == 0) return out;
    const float ex = dx * 16.0f, ey = dy * 16.0f;
    if (shape == Curve && dx != 0 && dy != 0) {
        const bool upFirst = num(o, "Bend", 0) != 0;
        const int n = std::max(8, static_cast<int>(kPi / 2 * std::max(std::fabs(ex), std::fabs(ey))));
        for (int i = 0; i <= n; ++i) {
            const float t = kPi / 2 * i / n, s = std::sin(t), c = 1 - std::cos(t);
            out.push_back(upFirst ? P{a.x + ex * c, a.y + ey * s} : P{a.x + ex * s, a.y + ey * c});
        }
        out.back() = {a.x + ex, a.y + ey};
        return out;
    }
    return {a, {a.x + ex, a.y + ey}};
}

struct Piece {
    std::vector<P> pts;
    std::vector<float> at;      // length along the piece at each point
    bool closed = false;        // a circle
    std::vector<float> stops;   // lengths where a stop sits
    float length() const { return at.empty() ? 0.0f : at.back(); }

    size_t segment(float s) const {
        const auto it = std::upper_bound(at.begin(), at.end(), s);
        const size_t i = static_cast<size_t>(it - at.begin());
        return std::clamp<size_t>(i, 1, at.size() - 1) - 1;
    }
    P point(float s) const {
        const size_t i = segment(s);
        const float len = at[i + 1] - at[i], t = len > 0 ? std::clamp((s - at[i]) / len, 0.0f, 1.0f) : 0.0f;
        return {pts[i].x + (pts[i + 1].x - pts[i].x) * t, pts[i].y + (pts[i + 1].y - pts[i].y) * t};
    }
    P tangent(float s) const {  // towards larger s
        const size_t i = segment(s);
        const float len = std::max(1e-6f, at[i + 1] - at[i]);
        return {(pts[i + 1].x - pts[i].x) / len, (pts[i + 1].y - pts[i].y) / len};
    }
    // The nearest spot to `p`: its length along the piece; `d` gets the distance.
    float nearest(P p, float& d) const {
        float best = 0;
        d = 1e9f;
        for (size_t i = 0; i + 1 < pts.size(); ++i) {
            const P a = pts[i], b = pts[i + 1];
            const float vx = b.x - a.x, vy = b.y - a.y, len2 = vx * vx + vy * vy;
            const float t = len2 > 0 ? std::clamp(((p.x - a.x) * vx + (p.y - a.y) * vy) / len2, 0.0f, 1.0f) : 0.0f;
            const float e = dist(p, {a.x + vx * t, a.y + vy * t});
            if (e < d) { d = e; best = at[i] + (at[i + 1] - at[i]) * t; }
        }
        return best;
    }
};

struct Spot { int piece = -1; float s = 0, d = 0; };

class Network {
public:
    void clear() { pieces_.clear(); stops_.clear(); }
    bool empty() const { return pieces_.empty() && stops_.empty(); }
    const std::vector<Piece>& pieces() const { return pieces_; }
    const std::vector<P>& stops() const { return stops_; }

    // `events` = the level's EventObject list.
    void build(const nlohmann::json& events) {
        clear();
        if (!events.is_array()) return;
        for (const auto& o : events) {
            if (!o.is_object() || static_cast<int>(num(o, "Type", 0)) != kType) continue;
            if (shapeOf(o) == Stop) { stops_.push_back(anchorOf(o)); continue; }
            Piece p;
            p.pts = pointsOf(o);
            if (p.pts.size() < 2) continue;
            p.closed = shapeOf(o) == Circle;
            p.at.push_back(0);
            for (size_t i = 1; i < p.pts.size(); ++i) p.at.push_back(p.at.back() + dist(p.pts[i - 1], p.pts[i]));
            pieces_.push_back(std::move(p));
        }
        for (Piece& p : pieces_)
            for (const P& s : stops_) {
                float d = 0;
                const float at = p.nearest(s, d);
                if (d <= 2.0f) p.stops.push_back(at);
            }
    }

    // The nearest track within `reach`, leaving out piece `skip`.
    Spot nearest(P p, float reach, int skip = -1) const {
        Spot best;
        best.d = reach;
        for (size_t i = 0; i < pieces_.size(); ++i) {
            if (static_cast<int>(i) == skip) continue;
            float d = 0;
            const float s = pieces_[i].nearest(p, d);
            if (d <= best.d && (best.piece < 0 || d < best.d - 0.01f)) best = {static_cast<int>(i), s, d};
        }
        return best;
    }

    // Leaving `from` at its end going `dir` (a unit vector): the joined piece that turns the least. A straight-back turn is
    // no way on. False: an open end.
    bool next(int from, P end, P dir, int& piece, float& s, int& way) const {
        float best = -0.98f;
        bool found = false;
        for (size_t i = 0; i < pieces_.size(); ++i) {
            if (static_cast<int>(i) == from) continue;
            const Piece& q = pieces_[i];
            float d = 0;
            const float at = q.nearest(end, d);
            if (d > 1.5f) continue;
            for (int w : {1, -1}) {
                if (!q.closed && ((w > 0 && at > q.length() - 1.5f) || (w < 0 && at < 1.5f))) continue;  // that way it ends here
                const P t = q.tangent(std::clamp(at + w * 0.5f, 0.0f, q.length()));
                const float dot = (t.x * dir.x + t.y * dir.y) * w;
                if (dot > best + 0.001f) { best = dot; piece = static_cast<int>(i); s = at; way = w; found = true; }
            }
        }
        return found;
    }

private:
    std::vector<Piece> pieces_;
    std::vector<P> stops_;
};

// Something that follows a track. The owner copies x, y back to its object.
struct Rider {
    bool on = false;       // was placed on a track (false: nothing to do with tracks)
    bool started = false;
    bool wait = false;     // starts once stood on
    int piece = -1;        // -1: in the air
    float s = 0;
    int way = 1;
    float speed = kDefaultSpeed;
    P pos, vel;
    int left = -1;         // the piece it flew off (not caught again until it is clear of it)

    bool airborne() const { return on && piece < 0; }

    // Placed at `at`: takes the nearest track. Keys from the object.
    bool attach(const Network& n, P at, const nlohmann::json& o) {
        const Spot spot = n.nearest(at, kSnap);
        if (spot.piece < 0) return false;
        *this = Rider{};
        on = true;
        piece = spot.piece;
        s = spot.s;
        way = num(o, "MVRTrackBack", 0) != 0 ? -1 : 1;
        speed = std::clamp(static_cast<float>(num(o, "MVRTrackSpeed", kDefaultSpeed)), kMinSpeed, kMaxSpeed);
        wait = num(o, "MVRTrackWait", 0) != 0;
        started = !wait;
        pos = n.pieces()[static_cast<size_t>(piece)].point(s);
        return true;
    }

    void step(const Network& n, bool stoodOn) {
        if (!on) return;
        if (stoodOn) started = true;
        if (!started) { vel = {}; return; }
        const P before = pos;
        if (piece >= 0) follow(n);
        else fall(n);
        if (piece >= 0) vel = {pos.x - before.x, pos.y - before.y};
    }

private:
    void follow(const Network& n) {
        float rest = speed;
        for (int guard = 0; guard < 16 && rest > 1e-4f; ++guard) {
            const Piece& p = n.pieces()[static_cast<size_t>(piece)];
            const float len = p.length(), end = way > 0 ? len : 0.0f;
            // The first stop ahead (one it is standing on is behind it: it has just turned there).
            float stop = -1, best = rest;
            for (const float at : p.stops) {
                float ahead = (at - s) * way;
                if (p.closed && ahead <= 0.01f) ahead += len;
                if (ahead > 0.01f && ahead <= best) { best = ahead; stop = at; }
            }
            if (stop >= 0) { s = stop; rest -= best; way = -way; continue; }
            const float toEnd = (end - s) * way;
            if (rest < toEnd) { s += rest * way; rest = 0; break; }
            rest -= std::max(0.0f, toEnd);
            if (p.closed) { s = way > 0 ? 0.0f : len; continue; }
            const P t = p.tangent(end), dir{t.x * way, t.y * way};
            // A stop on the end itself turns it back (it is within 2 px, not always exactly on it).
            const bool stopped = std::any_of(p.stops.begin(), p.stops.end(), [&](float at) { return std::fabs(at - end) < 2.0f; });
            s = end;
            if (stopped) { way = -way; continue; }
            int q = -1, w = 1;
            float at = 0;
            if (n.next(piece, p.point(end), dir, q, at, w)) { piece = q; s = at; way = w; continue; }
            // An open end: off it goes, with the speed it had.
            left = piece;
            piece = -1;
            const P e = p.point(end);
            pos = {e.x + dir.x * rest, e.y + dir.y * rest};
            vel = {dir.x * speed, dir.y * speed};
            return;
        }
        pos = n.pieces()[static_cast<size_t>(piece)].point(s);
    }

    void fall(const Network& n) {
        vel.y = std::min(vel.y + kFallAccel, kFallMax);
        const int steps = std::max(1, static_cast<int>(std::ceil(std::hypot(vel.x, vel.y))));
        for (int i = 0; i < steps; ++i) {
            pos.x += vel.x / steps;
            pos.y += vel.y / steps;
            if (left >= 0) {
                float d = 0;
                n.pieces()[static_cast<size_t>(left)].nearest(pos, d);
                if (d > 6.0f) left = -1;
            }
            const Spot spot = n.nearest(pos, 1.0f, left);
            if (spot.piece < 0) continue;
            const Piece& p = n.pieces()[static_cast<size_t>(spot.piece)];
            const P t = p.tangent(spot.s);
            const float along = t.x * vel.x + t.y * vel.y;
            piece = spot.piece;
            s = spot.s;
            left = -1;
            way = std::fabs(along) > 0.05f ? (along > 0 ? 1 : -1) : (t.x >= 0 ? 1 : -1);
            pos = p.point(s);
            return;
        }
    }
};

// ---- drawing: a track as pixels -------------------------------------------------------------------------------------
// One run of pixels (world px). `core` 0 = the dark edge, 1 = the light middle.
struct Run { int x, y, w; int core; };

// The pixels a list of points covers. thin: a 1 px line (Super Mario World's line guides are 1 px black lines: GFX file 16
// of the ROM, drawn by the same rule here: no picture is copied). Otherwise a 2 px line with a 1 px edge.
inline std::vector<Run> rasterize(const std::vector<P>& pts, bool thin) {
    std::vector<Run> out;
    if (pts.size() < 2) return out;
    float x0 = pts[0].x, x1 = x0, y0 = pts[0].y, y1 = y0;
    for (const P& p : pts) { x0 = std::min(x0, p.x); x1 = std::max(x1, p.x); y0 = std::min(y0, p.y); y1 = std::max(y1, p.y); }
    const int ox = static_cast<int>(std::floor(x0)) - 3, oy = static_cast<int>(std::floor(y0)) - 3;
    const int w = static_cast<int>(std::ceil(x1)) + 4 - ox, h = static_cast<int>(std::ceil(y1)) + 4 - oy;
    std::vector<uint8_t> px(static_cast<size_t>(w) * h, 0);
    auto put = [&](int x, int y, uint8_t v) {
        if (x < 0 || y < 0 || x >= w || y >= h) return;
        uint8_t& c = px[static_cast<size_t>(y) * w + x];
        c = std::max(c, v);
    };
    int lastX = 1 << 30, lastY = 0;
    for (size_t i = 0; i + 1 < pts.size(); ++i) {
        const float dx = pts[i + 1].x - pts[i].x, dy = pts[i + 1].y - pts[i].y;
        const int n = std::max(1, static_cast<int>(std::ceil(std::max(std::fabs(dx), std::fabs(dy)))));
        for (int k = 0; k <= n; ++k) {
            // (rounded, so a circle is the same on all four sides)
            const int x = static_cast<int>(std::floor(pts[i].x + dx * k / n + 0.5f)) - ox, y = static_cast<int>(std::floor(pts[i].y + dy * k / n + 0.5f)) - oy;
            if (x == lastX && y == lastY) continue;
            lastX = x;
            lastY = y;
            if (thin) { put(x, y, 2); continue; }
            for (int a = -2; a <= 1; ++a)
                for (int b = -2; b <= 1; ++b) {
                    const bool inner = a >= -1 && a <= 0 && b >= -1 && b <= 0;
                    const bool corner = (a == -2 || a == 1) && (b == -2 || b == 1);
                    if (!corner) put(x + a, y + b, inner ? 2 : 1);
                }
        }
    }
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w;) {
            const uint8_t v = px[static_cast<size_t>(y) * w + x];
            int e = x + 1;
            while (e < w && px[static_cast<size_t>(y) * w + e] == v) ++e;
            if (v) out.push_back({ox + x, oy + y, e - x, v == 2 ? 1 : 0});
            x = e;
        }
    return out;
}

// A stop: a small round knob on the line's end.
inline std::vector<Run> rasterStop(P at, bool thin) {
    std::vector<Run> out;
    const int cx = static_cast<int>(std::floor(at.x)), cy = static_cast<int>(std::floor(at.y));
    const float edge = thin ? 3.4f : 4.6f, core = thin ? 2.3f : 3.3f;
    auto kind = [&](int x, int y) {
        const float d = std::hypot(x + (thin ? 0.0f : 0.5f), y + (thin ? 0.0f : 0.5f));
        return d <= core ? 1 : d <= edge ? 0 : -1;
    };
    for (int y = -5; y <= 5; ++y)
        for (int x = -5; x <= 5;) {
            const int v = kind(x, y);
            int e = x + 1;
            while (e <= 5 && kind(e, y) == v) ++e;
            if (v >= 0) out.push_back({cx + x, cy + y, e - x, v});
            x = e;
        }
    return out;
}

// ---- drawing one in the editor --------------------------------------------------------------------------------------
// Drag to draw: the pointer's tiles become straight and diagonal lines. A turn starts a new line at the last tile that was
// still on the old one, so one stroke can go right, then up, then diagonally.
struct Pen {
    struct Seg { int x, y, dx, dy; };
    std::vector<Seg> done;  // finished lines
    int ax = 0, ay = 0;     // where the line being drawn starts
    int px = 0, py = 0;     // its end now

    void begin(int tx, int ty) { done.clear(); ax = px = tx; ay = py = ty; }
    static bool straight(int dx, int dy) { return dx == 0 || dy == 0 || std::abs(dx) == std::abs(dy); }
    void move(int tx, int ty) {
        const int sx = (px > ax) - (px < ax), sy = (py > ay) - (py < ay);
        const int len = std::max(std::abs(px - ax), std::abs(py - ay));
        // One tile off the line is a wobble of the hand; two in a straight line from its end is a turn.
        const int ox = tx - px, oy = ty - py;
        const bool turned = straight(ox, oy) && std::max(std::abs(ox), std::abs(oy)) >= 2 && sx * oy != sy * ox;
        if (len < 2 || !turned)
            if (straight(tx - ax, ty - ay)) { px = tx; py = ty; return; }
        if (len >= 2 && turned) {
            done.push_back({ax, ay, px - ax, py - ay});
            ax = px;
            ay = py;
            px = tx;
            py = ty;
            return;
        }
        // Still the same line: its end follows the pointer along it.
        if (len >= 1) {
            const int along = sx && sy ? std::max(sx * (tx - ax), sy * (ty - ay)) : sx ? sx * (tx - ax) : sy * (ty - ay);
            if (along >= len) { px = ax + sx * along; py = ay + sy * along; }
        }
    }
    std::vector<Seg> lines() const {
        std::vector<Seg> v = done;
        if (px != ax || py != ay) v.push_back({ax, ay, px - ax, py - ay});
        return v;
    }
};

}  // namespace mvr::rail
