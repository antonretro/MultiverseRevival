#include "game/render/Backdrop3D.h"
#include "game/render/Backdrop3DGL.h"

#include <SDL.h>
#include <SDL_image.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>

#include "engine/platform/Vfs.h"

namespace mvr {

namespace {
bool gEnabled = true;
bool envOff() {
    static const bool off = [] {
        const char* e = std::getenv("MVR_BACKDROP3D");
        return e && e[0] == '0';
    }();
    return off;
}

struct Reader {
    const uint8_t* p;
    size_t n, at = 0;
    bool ok = true;
    template <class T> T get() {
        T v{};
        if (at + sizeof(T) > n) { ok = false; return v; }
        std::memcpy(&v, p + at, sizeof(T));
        at += sizeof(T);
        return v;
    }
    const uint8_t* bytes(size_t k) {
        if (at + k > n) { ok = false; return nullptr; }
        const uint8_t* r = p + at;
        at += k;
        return r;
    }
};
}  // namespace

static bool cpuPathAllowed() {
    static const bool on = std::getenv("MVR_B3_CPU") != nullptr;
    return on;
}

void Backdrop3D::setEnabled(bool on) { gEnabled = on; }
bool Backdrop3D::enabled() {
#if defined(__3DS__) || defined(__WII__) || defined(__WIIU__)
    return false;  // the 2D layers stay on the handhelds / Wii / Wii U
#else
    return gEnabled && !envOff();
#endif
}

Backdrop3D::~Backdrop3D() { clear(); }

void Backdrop3D::clear() {
    if (gl_) { b3glDestroy(gl_); gl_ = nullptr; }
    for (SDL_Texture* t : scene_.tex) if (t) SDL_DestroyTexture(t);
    for (SDL_Texture* t : scene_.fogTex) if (t) SDL_DestroyTexture(t);
    scene_ = Scene3D{};
    loaded_ = false;
    fellBack_ = false;
    frames_ = slow_ = 0;
    ema_ = 0;
    shiftH_ = -1;
    shiftD_ = -1;
    shift_ = 0;
    drawn_.clear();
}

// Sideways repeat, step 1 (once per load; B3Cluster in Backdrop3D.h). Instances are grouped by depth: sorted by their centre z,
// a new group starts where the next one is more than kDepthGap units further forward. Each group's x extent is its repeat width.
// top: a coarse raster (kCell units) of the group's solid triangles (no clouds, no additive glow) seen straight on; the highest
// row covered across >= 60 % of the width. A lone pillar or tower does not count; a wall or a ridge line does.
void Backdrop3D::buildClusters() {
    constexpr double kDepthGap = 10.0, kCell = 0.5, kTopCover = 0.6;
    scene_.clusters.clear();
    const size_t n = scene_.instances.size();
    struct Box { double x0 = 1e30, x1 = -1e30, y0 = 1e30, y1 = -1e30, z0 = 1e30, z1 = -1e30; };
    std::vector<Box> box(n);
    auto world = [](const B3Instance& in, const B3Vertex& v, int k) {
        return static_cast<double>(in.m[k * 3] * v.x + in.m[k * 3 + 1] * v.y + in.m[k * 3 + 2] * v.z + in.t[k]);
    };
    for (size_t i = 0; i < n; ++i) {
        const B3Instance& in = scene_.instances[i];
        for (uint32_t mi : scene_.models[in.model])
            for (const B3Vertex& v : scene_.meshes[mi].verts) {
                const double x = world(in, v, 0), y = world(in, v, 1), z = world(in, v, 2);
                Box& b = box[i];
                b.x0 = std::min(b.x0, x); b.x1 = std::max(b.x1, x);
                b.y0 = std::min(b.y0, y); b.y1 = std::max(b.y1, y);
                b.z0 = std::min(b.z0, z); b.z1 = std::max(b.z1, z);
            }
    }
    std::vector<size_t> order;
    double spanA = 1e30, spanB = -1e30;
    for (size_t i = 0; i < n; ++i) {
        if (box[i].x0 > box[i].x1) continue;
        order.push_back(i);
        B3Instance& in = scene_.instances[i];
        in.x0 = static_cast<float>(box[i].x0); in.x1 = static_cast<float>(box[i].x1); in.z0 = static_cast<float>(box[i].z0);
        spanA = std::min(spanA, box[i].x0); spanB = std::max(spanB, box[i].x1);
    }
    scene_.spanA = order.empty() ? 0.f : static_cast<float>(spanA);
    scene_.spanB = order.empty() ? 0.f : static_cast<float>(spanB);
    std::stable_sort(order.begin(), order.end(), [&](size_t p, size_t q) { return box[p].z0 + box[p].z1 < box[q].z0 + box[q].z1; });
    double lastZ = -1e30;
    std::vector<std::vector<size_t>> groups;
    for (size_t i : order) {
        const double zc = (box[i].z0 + box[i].z1) / 2;
        if (groups.empty() || zc - lastZ > kDepthGap) groups.emplace_back();
        groups.back().push_back(i);
        lastZ = zc;
    }
    for (const std::vector<size_t>& g : groups) {
        B3Cluster c;
        double x0 = 1e30, x1 = -1e30, y0 = 1e30, y1 = -1e30, z0 = 1e30, z1 = -1e30;
        for (size_t i : g) {
            x0 = std::min(x0, box[i].x0); x1 = std::max(x1, box[i].x1);
            y0 = std::min(y0, box[i].y0); y1 = std::max(y1, box[i].y1);
            z0 = std::min(z0, box[i].z0); z1 = std::max(z1, box[i].z1);
            if (scene_.instances[i].drift != 0.f) c.mirror = false;
        }
        c.a = static_cast<float>(x0); c.b = static_cast<float>(x1);
        c.zFar = static_cast<float>(z0); c.zNear = static_cast<float>(z1);
        // coverage raster for the top (capped size: very wide or tall groups use bigger cells)
        const double cell = std::max(kCell, std::max((x1 - x0) / 1024.0, (y1 - y0) / 512.0));
        const int cw = std::max(1, static_cast<int>(std::ceil((x1 - x0) / cell))), ch = std::max(1, static_cast<int>(std::ceil((y1 - y0) / cell)));
        std::vector<uint8_t> grid(static_cast<size_t>(cw) * ch, 0);
        for (size_t i : g) {
            const B3Instance& in = scene_.instances[i];
            for (uint32_t mi : scene_.models[in.model]) {
                const B3Mesh& m = scene_.meshes[mi];
                if (m.flags & (2 | 4)) continue;
                for (size_t t = 0; t + 2 < m.tris.size(); t += 3) {
                    double px[3], py[3];
                    for (int k = 0; k < 3; ++k) {
                        const B3Vertex& v = m.verts[m.tris[t + k]];
                        px[k] = (world(in, v, 0) - x0) / cell;
                        py[k] = (world(in, v, 1) - y0) / cell;
                    }
                    const double area = (px[1] - px[0]) * (py[2] - py[0]) - (px[2] - px[0]) * (py[1] - py[0]);
                    if (std::fabs(area) < 1e-9) continue;
                    const int gx0 = std::max(0, static_cast<int>(std::floor(std::min({px[0], px[1], px[2]})))),
                              gx1 = std::min(cw - 1, static_cast<int>(std::ceil(std::max({px[0], px[1], px[2]})))),
                              gy0 = std::max(0, static_cast<int>(std::floor(std::min({py[0], py[1], py[2]})))),
                              gy1 = std::min(ch - 1, static_cast<int>(std::ceil(std::max({py[0], py[1], py[2]}))));
                    for (int gy = gy0; gy <= gy1; ++gy)
                        for (int gx = gx0; gx <= gx1; ++gx) {
                            const double qx = gx + 0.5, qy = gy + 0.5;
                            const double w0 = (px[1] - qx) * (py[2] - qy) - (px[2] - qx) * (py[1] - qy);
                            const double w1 = (px[2] - qx) * (py[0] - qy) - (px[0] - qx) * (py[2] - qy);
                            const double w2 = (px[0] - qx) * (py[1] - qy) - (px[1] - qx) * (py[0] - qy);
                            if ((w0 >= 0 && w1 >= 0 && w2 >= 0) || (w0 <= 0 && w1 <= 0 && w2 <= 0)) grid[static_cast<size_t>(gy) * cw + gx] = 1;
                        }
                }
            }
        }
        for (int gy = ch - 1; gy >= 0; --gy) {
            int on = 0;
            for (int gx = 0; gx < cw; ++gx) on += grid[static_cast<size_t>(gy) * cw + gx];
            if (on >= kTopCover * cw) { c.top = static_cast<float>(y0 + (gy + 1) * cell); break; }
        }
        // Repeat edges (the mirror planes): the outermost raster columns that are at least half as solid (covered cells) as the
        // group's median column. A thin post, a low step or a slanted tail at an end (Castle's notch, Autumn's post) then lies past
        // the plane and is cut off in the copies, which mirror about the scenery's real end, not the bounding box.
        c.ea = c.a; c.eb = c.b;
        {
            std::vector<int> h(static_cast<size_t>(cw), 0);  // covered cells per column
            for (int gy = 0; gy < ch; ++gy)
                for (int gx = 0; gx < cw; ++gx) h[static_cast<size_t>(gx)] += grid[static_cast<size_t>(gy) * cw + gx];
            std::vector<int> sorted;
            for (int v : h) if (v > 0) sorted.push_back(v);
            int first = -1, last = -1;
            if (!sorted.empty()) {
                std::nth_element(sorted.begin(), sorted.begin() + static_cast<long>(sorted.size() / 2), sorted.end());
                const int med = sorted[sorted.size() / 2];
                for (int gx = 0; gx < cw; ++gx)
                    if (2 * h[static_cast<size_t>(gx)] >= med) { if (first < 0) first = gx; last = gx; }
            }
            // one more cell inward on each side: the plane then cuts through solid scenery, never through a piece's soft (alpha /
            // anti-aliased) end, which mirrored against itself showed as a light line
            if (first >= 0 && (last - 1 - first) * cell >= 4.0) {
                c.ea = static_cast<float>(x0 + (first + 1) * cell);
                c.eb = static_cast<float>(x0 + last * cell);
            }
        }
        for (size_t i : g) scene_.instances[i].cluster = static_cast<int>(scene_.clusters.size());
        scene_.clusters.push_back(c);
    }
}

// Sideways repeat, step 2 (per frame). Every instance is drawn exactly as before (copy 0, unclipped, its own drift). Copies k != 0
// only fill what lies outside the whole world's span [spanA, spanB], so the original scenery never changes:
// - a group without drift: period P = eb - ea (its repeat edges); even copies x + k P, odd copies mirrored, x -> ea + eb - x + k P,
//   so copy 1 starts with copy 0's own edge column and copy -1 ends with it. Each copy is clipped to its own slot
//   [ea + k P, eb + k P] (anything past the mirror plane would double up) and to outside the span (clip0 / clip1, world x).
//   A group that stops short of the span's end has its copies on that side moved out to start right at the span's end.
// - a drifting group (clouds): plain copies x + k (span width - 1), unclipped, drifting along with the original (as they always
//   did), so they never start inside the span; the 1 unit overlap keeps a hairline out of the seam.
// Only copies whose own x extent (this instance, at its farthest depth) reaches the screen are made, at most kMaxCopies each.
void Backdrop3D::layoutCopies(const B3Camera& cam, double seconds) {
    constexpr int kMaxCopies = 64;
    constexpr double kOverlap = 1.0;
    drawn_.clear();
    const double D = cam.dist;
    const double spanA = scene_.spanA, spanB = scene_.spanB;
    for (const B3Instance& inst : scene_.instances) {
        drawn_.push_back(inst);
        const B3Cluster* c = inst.cluster >= 0 && inst.cluster < static_cast<int>(scene_.clusters.size()) ? &scene_.clusters[static_cast<size_t>(inst.cluster)] : nullptr;
        if (!c) continue;
        const double halfW = cam.screenW / 32.0 * std::max(2.0, D - inst.z0) / D + 1.0;  // the view's half width at its farthest piece
        const double L = cam.x - halfW, R = cam.x + halfW;
        if (!c->mirror) {
            const double S = spanB - spanA - kOverlap;  // the whole world's width: at the start no copy reaches into the span
            if (S < 4.0) continue;
            const double off = static_cast<double>(inst.drift) * seconds;
            const double lo = inst.x0 + off, hi = inst.x1 + off;  // the original's extent now
            const int k0 = static_cast<int>(std::floor((L - hi) / S)), k1 = std::min(k0 + kMaxCopies, static_cast<int>(std::ceil((R - lo) / S)));
            for (int k = k0; k <= k1; ++k) {
                if (k == 0 || lo + k * S > R || hi + k * S < L) continue;
                B3Instance cp = inst;
                cp.t[0] = static_cast<float>(inst.t[0] + k * S);
                drawn_.push_back(cp);
            }
            continue;
        }
        const double ea = c->ea, eb = c->eb, P = eb - ea;
        if (P < 4.0) continue;
        // A group that ends short of the span (Autumn's floor ends 5 units before the world does) has its copies moved out by the
        // difference (shR / shL), so copy 1 starts with its own edge right at the span's end instead of being cut off there.
        const bool reachR = c->b >= spanB - 0.01, reachL = c->a <= spanA + 0.01;
        const double shR = reachR ? 0.0 : spanB - eb, shL = reachL ? 0.0 : spanA - ea;
        const double m0 = ea + eb - inst.x1, m1 = ea + eb - inst.x0;  // the mirrored extent (before + k P)
        const int k0 = static_cast<int>(std::floor(std::min(L - shR - inst.x1, L - shR - m1) / P));
        const int k1 = std::min(k0 + 2 * kMaxCopies, static_cast<int>(std::ceil(std::max(R - shL - inst.x0, R - shL - m0) / P)));
        int made = 0;
        for (int k = k0; k <= k1 && made < kMaxCopies; ++k) {
            if (k == 0) continue;
            const bool odd = (k & 1) != 0;
            const double sh = k > 0 ? shR : shL;
            const double lo = (odd ? m0 : inst.x0) + k * P + sh, hi = (odd ? m1 : inst.x1) + k * P + sh;
            double c0 = ea + k * P + sh, c1 = eb + k * P + sh;  // its slot
            if (k > 0) c0 = std::max(c0, spanB); else c1 = std::min(c1, spanA);
            const double v0 = std::max({c0, lo, L}), v1 = std::min({c1, hi, R});
            if (v0 >= v1) continue;  // nothing of it inside its slot, outside the span and on screen
            B3Instance cp = inst;
            if (odd) {
                for (int j = 0; j < 3; ++j) cp.m[j] = -inst.m[j];
                cp.t[0] = static_cast<float>(ea + eb - inst.t[0] + k * P + sh);
                cp.mirrored = true;
            } else {
                cp.t[0] = static_cast<float>(inst.t[0] + k * P + sh);
            }
            cp.clip0 = static_cast<float>(c0);
            cp.clip1 = static_cast<float>(c1);
            // Where this group itself reaches the span's edge, the copy reaches kSkirt units in, a hair behind (kBehind): the
            // original still covers it wherever it is drawn, and its soft end shows the copy through instead of sky (Beach's wave
            // wall showed a light line otherwise).
            constexpr double kSkirt = 1.0, kBehind = 0.05;
            if (k > 0 && reachR && ea + k * P < spanB) {
                const double s0 = std::max(ea + k * P, spanB - kSkirt);
                cp.clip0 = static_cast<float>(s0); cp.skirt0 = static_cast<float>(spanB - s0);
            }
            if (k < 0 && reachL && eb + k * P > spanA) {
                const double s1 = std::min(eb + k * P, spanA + kSkirt);
                cp.clip1 = static_cast<float>(s1); cp.skirt1 = static_cast<float>(s1 - spanA);
            }
            if (cp.skirt0 > 0 || cp.skirt1 > 0) cp.t[2] = static_cast<float>(inst.t[2] - kBehind);
            drawn_.push_back(cp);
            ++made;
        }
    }
}

// Tall levels (ours, like the 2D TopAndBottom layers): at the lowest camera bottomCam, how far (units) the 3D camera can rise while
// some group's top (B3Cluster::top, at its middle depth) still reaches the screen top. 0 when none reaches it even there.
double Backdrop3D::riseCap(const B3Camera& bottomCam) const {
    const double D = bottomCam.dist;
    double best = 0.0;
    for (const B3Cluster& c : scene_.clusters) {
        if (c.top < -1e29f) continue;
        const double dz = D - (static_cast<double>(c.zNear) + c.zFar) / 2.0;
        if (dz < 2.0) continue;
        // the screen top shows world y cam.y + (screenH / 2) * dz / (16 D) at that depth
        const double camYTop = c.top - bottomCam.screenH / 2.0 * dz / (16.0 * D);
        best = std::max(best, camYTop - bottomCam.y);
    }
    return best;
}

// Ours (Anthony's b6 report: a lavender band between the Wonder 3D floor and the level's tiles). A world whose nearest
// ground piece is far back (Autumn: the sand floor starts at z -171, nothing nearer; the course's own near terrain is
// not in the scene) ends above the level's ground on screen, and the sky's horizon colour shows between them. Like the
// 2D layers, which reach the level bottom at the lowest camera, the 3D world is lowered (never raised) just enough that
// its lowest projected point sits at level y 3 tiles (the ground row levelH-3, where the original puts ground
// decorations) with the camera at the level bottom. Worlds whose ground already reaches that row (every other Wonder world)
// get 0: unchanged. What is left of the strip (the blurred edge, other cameras / window sizes) the GL composite fills with the
// floor's own picture (kGapLib / kQFrag in Backdrop3DGL.cpp).
// Level units: y up, 0 = level bottom; cam.y = level centre + P[5] + shift. A vertex (wy, wz), f = D / (D - wz), lands at
// c0 + (wy - c0 - P[5] - s) * f; that is <= 3 for s >= wy - P[5] - c0 + (c0 - 3) / f.
double Backdrop3D::groundShift(int screenH, double dist) {
    if (screenH == shiftH_ && dist == shiftD_) return shift_;
    shiftH_ = screenH;
    shiftD_ = dist;
    constexpr double kGroundRow = 3.0;
    const double c0 = screenH / 32.0;  // camera centre with the screen bottom on the level bottom
    double need = 1e30;
    for (const B3Instance& inst : scene_.instances) {
        for (uint32_t mi : scene_.models[inst.model]) {
            for (const B3Vertex& v : scene_.meshes[mi].verts) {
                const double wy = inst.m[3] * v.x + inst.m[4] * v.y + inst.m[5] * v.z + inst.t[1];
                const double wz = inst.m[6] * v.x + inst.m[7] * v.y + inst.m[8] * v.z + inst.t[2];
                const double dz = dist - wz;
                if (dz < 1.0) continue;  // behind the camera: not drawn
                need = std::min(need, wy - scene_.params[5] - c0 + (c0 - kGroundRow) * dz / dist);
            }
        }
    }
    shift_ = need < 1e29 ? std::max(0.0, need) : 0.0;
    if (shift_ > 0) SDL_Log("Backdrop3D: %s ground lowered %.2f units to reach the level's ground row", scene_.theme.c_str(), shift_);
    return shift_;
}

void Backdrop3D::budgetCheck(double ms) {
    static const double budget = std::getenv("MVR_B3_BUDGET_MS") ? std::atof(std::getenv("MVR_B3_BUDGET_MS")) : 7.0;
    if (budget <= 0) return;
    ema_ = ema_ == 0 ? ms : ema_ * 0.9 + ms * 0.1;
    if (++frames_ < 60) return;  // warm-up: first uploads / shader warm-up are not representative
    slow_ = ema_ > budget ? slow_ + 1 : 0;
    if (slow_ >= 120) {
        SDL_Log("Backdrop3D: %.1f ms/frame over the %.1f ms budget for 2 s: falling back to the 2D background layers", ema_, budget);
        loaded_ = false;
        fellBack_ = true;
    }
}

bool Backdrop3D::load(SDL_Renderer* r, const std::vector<std::string>& roots, const std::string& style, const std::string& theme) {
    clear();
    if (!enabled()) return false;
    if (!b3glSupported(r) && !cpuPathAllowed()) return false;  // not an OpenGL renderer: the 2D layers draw (no need to read the file)
    namespace fs = std::filesystem;
    for (const std::string& root : roots) {
#ifdef __3DS__
        const char* ext = ".3ds.mvb3";  // tools/wonder/export_bg_mesh.py --lowpoly: <= 4k triangles in view, <= 128 px power-of-two textures
#else
        const char* ext = ".mvb3";
#endif
        const fs::path p = fs::path(root) / "Resources" / "GameThemes" / style / "Backdrop3D" / (theme + ext);
        if (vfs::isFile(p) && loadFile(r, p.string())) return true;
    }
    return false;
}

bool Backdrop3D::loadFile(SDL_Renderer* r, const std::string& path) {
    clear();
    std::vector<uint8_t> buf;
    if (!vfs::read(path, buf) || buf.size() < 8 + 112 * 4) return false;
    Reader in{buf.data(), buf.size()};
    scene_.theme = std::filesystem::path(path).stem().string();
    const uint8_t* magic = in.bytes(4);
    if (!magic || std::memcmp(magic, "MVB3", 4) != 0 || in.get<uint32_t>() != 2) return false;
    for (float& f : scene_.params) f = in.get<float>();
    for (float& f : scene_.env) f = in.get<float>();
    const uint32_t ntex = in.get<uint32_t>();
    for (uint32_t i = 0; i < ntex && in.ok; ++i) {
        in.get<uint32_t>(); in.get<uint32_t>();
        const uint32_t kind = in.get<uint32_t>();
        const uint32_t size = in.get<uint32_t>();
        const uint8_t* png = in.bytes(size);
        B3RawTex rt;
        rt.kind = static_cast<int>(kind);
        if (png) {
            SDL_Surface* s = IMG_Load_RW(SDL_RWFromConstMem(png, static_cast<int>(size)), 1);
            if (s) {
                SDL_Surface* rgba = SDL_ConvertSurfaceFormat(s, SDL_PIXELFORMAT_RGBA32, 0);
                SDL_FreeSurface(s);
                if (rgba) {
                    rt.w = rgba->w; rt.h = rgba->h;
                    rt.rgba.resize(static_cast<size_t>(rgba->w) * rgba->h * 4);
                    for (int y = 0; y < rgba->h; ++y)
                        std::memcpy(rt.rgba.data() + static_cast<size_t>(y) * rgba->w * 4, static_cast<uint8_t*>(rgba->pixels) + static_cast<size_t>(y) * rgba->pitch, static_cast<size_t>(rgba->w) * 4);
                    SDL_FreeSurface(rgba);
                }
            }
        }
        scene_.tex.push_back(nullptr);     // the CPU path's SDL pictures: made below, only when the GL path is not used
        scene_.fogTex.push_back(nullptr);
        scene_.raw.push_back(std::move(rt));
    }
    const uint32_t nmesh = in.get<uint32_t>();
    for (uint32_t i = 0; i < nmesh && in.ok; ++i) {
        B3Mesh m;
        m.tex = in.get<int32_t>();
        m.texN = in.get<int32_t>();
        m.texE = in.get<int32_t>();
        m.flags = in.get<uint32_t>();
        m.scrollU = in.get<float>();
        m.scrollV = in.get<float>();
        for (float& f : m.mp) f = in.get<float>();
        const uint32_t nv = in.get<uint32_t>(), nt = in.get<uint32_t>();
        if (nv > 4000000 || nt > 4000000) { in.ok = false; break; }
        const uint8_t* vb = in.bytes(static_cast<size_t>(nv) * sizeof(B3Vertex));
        const uint8_t* tb = in.bytes(static_cast<size_t>(nt) * 12);
        if (!vb || !tb) break;
        m.verts.resize(nv);
        std::memcpy(m.verts.data(), vb, static_cast<size_t>(nv) * sizeof(B3Vertex));
        m.tris.resize(static_cast<size_t>(nt) * 3);
        std::memcpy(m.tris.data(), tb, static_cast<size_t>(nt) * 12);
        if (nv == 0) m.tris.clear();  // triangles without vertices: nothing to draw (the remap below would point them at a missing vertex 0)
        for (uint32_t& ix : m.tris) if (ix >= nv) ix = 0;
        float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
        for (const B3Vertex& v : m.verts) {
            const float p[3] = {v.x, v.y, v.z};
            for (int k = 0; k < 3; ++k) { lo[k] = std::min(lo[k], p[k]); hi[k] = std::max(hi[k], p[k]); }
        }
        if (nv) {
            m.cx = (lo[0] + hi[0]) / 2; m.cy = (lo[1] + hi[1]) / 2; m.cz = (lo[2] + hi[2]) / 2;
            m.radius = 0.5f * std::sqrt((hi[0] - lo[0]) * (hi[0] - lo[0]) + (hi[1] - lo[1]) * (hi[1] - lo[1]) + (hi[2] - lo[2]) * (hi[2] - lo[2]));
        }
        scene_.meshes.push_back(std::move(m));
    }
    const uint32_t nmodel = in.get<uint32_t>();
    for (uint32_t i = 0; i < nmodel && in.ok; ++i) {
        const uint32_t k = in.get<uint32_t>();
        if (k > 4096) { in.ok = false; break; }
        std::vector<uint32_t> pieces(k);
        for (uint32_t& p : pieces) { p = in.get<uint32_t>(); if (p >= scene_.meshes.size()) p = 0; }
        scene_.models.push_back(std::move(pieces));
    }
    const uint32_t ninst = in.get<uint32_t>();
    for (uint32_t i = 0; i < ninst && in.ok; ++i) {
        B3Instance b;
        b.model = in.get<uint32_t>();
        for (float& f : b.m) f = in.get<float>();
        for (float& f : b.t) f = in.get<float>();
        b.drift = in.get<float>();
        if (b.model >= scene_.models.size()) continue;
        float s0 = std::sqrt(b.m[0] * b.m[0] + b.m[3] * b.m[3] + b.m[6] * b.m[6]);
        float s1 = std::sqrt(b.m[1] * b.m[1] + b.m[4] * b.m[4] + b.m[7] * b.m[7]);
        float s2 = std::sqrt(b.m[2] * b.m[2] + b.m[5] * b.m[5] + b.m[8] * b.m[8]);
        b.biggestScale = std::max(s0, std::max(s1, s2));
        scene_.instances.push_back(b);
    }
    if (!in.ok) { clear(); return false; }
    std::stable_sort(scene_.instances.begin(), scene_.instances.end(), [](const B3Instance& a, const B3Instance& b) { return a.t[2] < b.t[2]; });
    buildClusters();
    if (b3glSupported(r)) gl_ = b3glCreate(r, scene_);  // GPU path when the renderer is OpenGL; else the CPU path below
    if (gl_) SDL_Log("Backdrop3D: GPU path (OpenGL, own shaders, depth buffer, MSAA)");
    else if (!cpuPathAllowed()) {  // no OpenGL renderer: the plain CPU projection looks worse than the 2D layers, so those draw (MVR_B3_CPU=1 forces it, dev)
        clear();
        return false;
    }
    if (!gl_) {
        // CPU path only (the GL path has its own GL textures: building these too would double the VRAM and slow the level load).
        // Albedo pictures plus a fog copy each: same alpha, fog colour (SDL colour modulation can only darken).
        const uint8_t fogR = static_cast<uint8_t>(std::clamp(scene_.params[12], 0.f, 1.f) * 255.f + 0.5f);
        const uint8_t fogG = static_cast<uint8_t>(std::clamp(scene_.params[13], 0.f, 1.f) * 255.f + 0.5f);
        const uint8_t fogB = static_cast<uint8_t>(std::clamp(scene_.params[14], 0.f, 1.f) * 255.f + 0.5f);
        for (size_t i = 0; i < scene_.raw.size(); ++i) {
            B3RawTex& rt = scene_.raw[i];
            if (rt.kind != 0 || rt.rgba.empty()) continue;
            SDL_Surface* s = SDL_CreateRGBSurfaceWithFormatFrom(rt.rgba.data(), rt.w, rt.h, 32, rt.w * 4, SDL_PIXELFORMAT_RGBA32);
            if (!s) continue;
            SDL_Texture* t = SDL_CreateTextureFromSurface(r, s);
            for (size_t p = 0; p + 3 < rt.rgba.size(); p += 4) { rt.rgba[p] = fogR; rt.rgba[p + 1] = fogG; rt.rgba[p + 2] = fogB; }
            SDL_Texture* f = SDL_CreateTextureFromSurface(r, s);
            SDL_FreeSurface(s);
            for (SDL_Texture* x : {t, f}) if (x) { SDL_SetTextureScaleMode(x, SDL_ScaleModeLinear); SDL_SetTextureBlendMode(x, SDL_BLENDMODE_BLEND); }
            scene_.tex[i] = t;
            scene_.fogTex[i] = f;
        }
    }
    for (B3RawTex& t : scene_.raw) { t.rgba.clear(); t.rgba.shrink_to_fit(); }
    loaded_ = true;
    return true;
}

void Backdrop3D::draw(SDL_Renderer* r, double camX, double camY, int screenW, int screenH, int levelHeightPx, double seconds) {
    if (!loaded_) return;
    const Uint64 t0 = SDL_GetPerformanceCounter();
    const float* P = scene_.params;
    B3Camera cam;
    cam.viewHeightUnits = P[2];
    cam.dist = P[3];
    if (const char* e = std::getenv("MVR_B3_DIST")) cam.dist = std::atof(e);  // dev tuning: camera distance (units)
    cam.screenW = screenW;
    cam.screenH = screenH;
    cam.x = (camX + screenW / 2.0) / 16.0 + P[19];  // P[19]: the course's start x offset
    // Tall levels (ours, Anthony's no-gap rule; the 2D TopAndBottom layers squeeze their travel the same way): camMax is the lowest
    // camera (Backdrop.cpp). The 3D camera follows the level camera's rise 1:1 only while some group still reaches the screen top
    // (riseCap); a level taller than that squeezes the whole climb into it, so the world stays in view at the very top. What is left
    // (a wall that never reaches the top, GhostHouse) the GL top / bottom gap fills cover.
    const double camMax = levelHeightPx - (screenH + 16.0);
    double camYUse = camY;
    if (camMax > 0) {
        B3Camera bottom = cam;
        bottom.y = (levelHeightPx - (camMax + screenH / 2.0)) / 16.0 + P[5] + groundShift(screenH, cam.dist);
        const double riseMax = camMax / 16.0, cap = riseCap(bottom);
        if (riseMax > cap) {
            // only the top end is clamped: below camMax (the level's last 32 px of camera travel) the camera keeps moving
            const double rise = std::min((camMax - camY) / 16.0, riseMax);
            camYUse = camMax - rise * (cap / riseMax) * 16.0;
        }
    }
    cam.y = (levelHeightPx - (camYUse + screenH / 2.0)) / 16.0 + P[5] + groundShift(screenH, cam.dist);
    layoutCopies(cam, seconds);
    if (gl_) {
        if (SDL_Texture* t = b3glDraw(gl_, r, scene_, drawn_, cam, seconds)) {
            const SDL_Rect dst{0, 0, screenW, screenH};
            SDL_RenderCopyEx(r, t, nullptr, &dst, 0, nullptr, SDL_FLIP_VERTICAL);
            lastTris_ = 0;
            lastMs_ = (SDL_GetPerformanceCounter() - t0) * 1000.0 / static_cast<double>(SDL_GetPerformanceFrequency());
            budgetCheck(lastMs_ + b3glGpuMs(gl_));
            static const bool logGpu = std::getenv("MVR_B3_TIMING") != nullptr;
            static double sumGpu = 0;
            static int framesGpu = 0;
            if (logGpu) {
                sumGpu += lastMs_;
                if (++framesGpu == 20) { SDL_Log("Backdrop3D GPU path: %.3f ms/frame CPU submit (avg of 20)", sumGpu / 20.0); framesGpu = 0; sumGpu = 0; }
            }
            return;
        }
        // the GL pass failed (incomplete framebuffer ...): no GL for the rest of this level, the CPU path draws from here on
        SDL_Log("Backdrop3D: GL path failed, using the CPU path for this level");
        b3glDestroy(gl_);
        gl_ = nullptr;
        if (!cpuPathAllowed()) { loaded_ = false; fellBack_ = true; return; }  // the 2D layers draw instead
    }

    // Sky: the palette's gradient, top to horizon, in three stops (colours from the dump; the mix is a guess).
    {
        auto col = [](float rr, float gg, float bb) {
            return SDL_Color{static_cast<Uint8>(std::clamp(rr, 0.f, 1.f) * 255.f + 0.5f), static_cast<Uint8>(std::clamp(gg, 0.f, 1.f) * 255.f + 0.5f),
                             static_cast<Uint8>(std::clamp(bb, 0.f, 1.f) * 255.f + 0.5f), 255};
        };
        const SDL_Color top = col(P[6], P[7], P[8]), low = col(P[9], P[10], P[11]), mid = col(P[24], P[25], P[26]);
        const float h = static_cast<float>(screenH), w = static_cast<float>(screenW);
        const SDL_Vertex v[6] = {
            {{0, 0}, top, {0, 0}}, {{w, 0}, top, {0, 0}},
            {{0, h * 0.5f}, mid, {0, 0}}, {{w, h * 0.5f}, mid, {0, 0}},
            {{0, h}, low, {0, 0}}, {{w, h}, low, {0, 0}}};
        const int idx[12] = {0, 1, 2, 1, 3, 2, 2, 3, 4, 3, 5, 4};
        SDL_RenderGeometry(r, nullptr, v, 6, idx, 12);
    }

    const double D = cam.dist;
    const double ppu = 16.0;  // px per unit on the play plane (one tile = 16 px)
    const double fogStart = P[15], fogEnd = P[16], fogMax = P[17];
    const double fogDamp = P[27] > 0.01f ? P[27] : 1.0;  // Fog.Main.Damp (curve exponent; meaning inferred)
    const double fogSpan = std::max(1.0, fogEnd - fogStart);
    int tris = 0;

    std::vector<SDL_Vertex> vb, fb;
    std::vector<int> ib, fib;
    SDL_Texture* curTex = nullptr;
    SDL_Texture* curFog = nullptr;
    uint32_t curFlags = 0;
    auto flush = [&]() {
        if (!ib.empty()) SDL_RenderGeometry(r, curTex, vb.data(), static_cast<int>(vb.size()), ib.data(), static_cast<int>(ib.size()));
        if (!fib.empty()) SDL_RenderGeometry(r, curFog, fb.data(), static_cast<int>(fb.size()), fib.data(), static_cast<int>(fib.size()));
        vb.clear(); ib.clear(); fb.clear(); fib.clear();
    };
    std::vector<float> sx, sy, sf, swx;
    std::vector<char> okv;

    for (const B3Instance& inst : drawn_) {
        const double dzc = D - inst.t[2];
        if (dzc < 2.0) continue;
        for (uint32_t mi : scene_.models[inst.model]) {
            const B3Mesh& m = scene_.meshes[mi];
            // frustum cull: the bounding sphere's screen circle against the screen
            {
                const double wx = inst.m[0] * m.cx + inst.m[1] * m.cy + inst.m[2] * m.cz + inst.t[0] + inst.drift * seconds;
                const double wy = inst.m[3] * m.cx + inst.m[4] * m.cy + inst.m[5] * m.cz + inst.t[1];
                const double wz = inst.m[6] * m.cx + inst.m[7] * m.cy + inst.m[8] * m.cz + inst.t[2];
                const double dz = D - wz;
                if (dz < 2.0) continue;
                const double k = ppu * D / dz;
                const double px = screenW / 2.0 + (wx - cam.x) * k, py = screenH / 2.0 - (wy - cam.y) * k;
                const double rad = m.radius * inst.biggestScale * k;
                if (px + rad < 0 || px - rad > screenW || py + rad < 0 || py - rad > screenH) continue;
            }
            SDL_Texture* tx = m.tex >= 0 && m.tex < static_cast<int>(scene_.tex.size()) ? scene_.tex[static_cast<size_t>(m.tex)] : nullptr;
            SDL_Texture* fx = m.tex >= 0 && m.tex < static_cast<int>(scene_.fogTex.size()) ? scene_.fogTex[static_cast<size_t>(m.tex)] : nullptr;
            if (tx != curTex || m.flags != curFlags) {
                flush();
                curTex = tx; curFog = fx; curFlags = m.flags;
                const SDL_BlendMode bm = (m.flags & 2) ? SDL_BLENDMODE_ADD : SDL_BLENDMODE_BLEND;
                if (tx) SDL_SetTextureBlendMode(tx, bm);
            }
            const size_t nv = m.verts.size();
            if (nv == 0 || m.tris.empty()) continue;  // a piece with triangles but no vertices would index okv[0] out of bounds
            sx.assign(nv, 0); sy.assign(nv, 0); sf.assign(nv, 0); swx.assign(nv, 0); okv.assign(nv, 0);
            const bool clipped = inst.clip0 > -1e29f || inst.clip1 < 1e29f;  // a repeat copy: only its slot (layoutCopies)
            float fogHi = 0.f;
            for (size_t i = 0; i < nv; ++i) {
                const B3Vertex& v = m.verts[i];
                const double wx = inst.m[0] * v.x + inst.m[1] * v.y + inst.m[2] * v.z + inst.t[0] + inst.drift * seconds;
                const double wy = inst.m[3] * v.x + inst.m[4] * v.y + inst.m[5] * v.z + inst.t[1];
                const double wz = inst.m[6] * v.x + inst.m[7] * v.y + inst.m[8] * v.z + inst.t[2];
                const double dz = D - wz;
                if (dz < 1.0) continue;  // behind / on the near plane: triangles using it are dropped (no clipping needed for far scenery)
                const double k = ppu * D / dz;
                sx[i] = static_cast<float>(screenW / 2.0 + (wx - cam.x) * k);
                sy[i] = static_cast<float>(screenH / 2.0 - (wy - cam.y) * k);
                swx[i] = static_cast<float>(wx);
                const double f = std::pow(std::clamp((dz - fogStart) / fogSpan, 0.0, 1.0), fogDamp) * fogMax;
                sf[i] = static_cast<float>(f);
                fogHi = std::max(fogHi, sf[i]);
                okv[i] = 1;
            }
            const bool cull = !(m.flags & 8) && !(m.flags & 1);
            const float du = m.scrollU * static_cast<float>(seconds), dv = m.scrollV * static_cast<float>(seconds);
            const bool wantFog = fogHi > 0.01f && fx;
            const int base = static_cast<int>(vb.size());
            // emit the whole piece's vertices once, then indices (front-facing triangles inside the screen)
            bool any = false;
            std::vector<int>& dst = ib;
            const size_t before = dst.size();
            for (size_t t = 0; t + 2 < m.tris.size(); t += 3) {
                const uint32_t a = m.tris[t], b = m.tris[t + 1], c = m.tris[t + 2];
                if (!okv[a] || !okv[b] || !okv[c]) continue;
                if (clipped) {  // no per-pixel clip here: a triangle belongs to the slot its centroid is in
                    const float wc = (swx[a] + swx[b] + swx[c]) / 3.f;
                    if (wc < inst.clip0 + inst.skirt0 || wc > inst.clip1 - inst.skirt1) continue;  // painted in order: no skirt
                }
                const float minx = std::min(sx[a], std::min(sx[b], sx[c])), maxx = std::max(sx[a], std::max(sx[b], sx[c]));
                const float miny = std::min(sy[a], std::min(sy[b], sy[c])), maxy = std::max(sy[a], std::max(sy[b], sy[c]));
                if (maxx < 0 || minx > screenW || maxy < 0 || miny > screenH) continue;
                if (cull) {
                    const float area = (sx[b] - sx[a]) * (sy[c] - sy[a]) - (sx[c] - sx[a]) * (sy[b] - sy[a]);
                    if (inst.mirrored ? area < 0 : area > 0) continue;  // y-down screen: counter-clockwise front faces come out negative (a mirrored copy: flipped)
                }
                dst.push_back(base + static_cast<int>(a));
                dst.push_back(base + static_cast<int>(b));
                dst.push_back(base + static_cast<int>(c));
                any = true;
                ++tris;
            }
            if (!any) { (void)before; continue; }
            vb.reserve(vb.size() + nv);
            for (size_t i = 0; i < nv; ++i) {
                const B3Vertex& v = m.verts[i];
                SDL_Vertex o;
                o.position = {sx[i], sy[i]};
                o.color = {v.r, v.g, v.b, v.a};
                o.tex_coord = {v.u + du, v.v + dv};
                vb.push_back(o);
            }
            if (wantFog) {
                const int fbase = static_cast<int>(fb.size());
                for (size_t i = 0; i < nv; ++i) {
                    SDL_Vertex o = vb[static_cast<size_t>(base) + i];
                    o.color = {255, 255, 255, static_cast<Uint8>(std::clamp(sf[i], 0.f, 1.f) * m.verts[i].a)};
                    fb.push_back(o);
                }
                for (size_t k = before; k < ib.size(); ++k) fib.push_back(ib[k] - base + fbase);
            }
            if (wantFog) flush();  // fog goes over its own piece before the next (nearer) piece
        }
    }
    flush();
    lastTris_ = tris;
    static const bool logTiming = std::getenv("MVR_B3_TIMING") != nullptr;
    static double sumMs = 0;
    static int frames = 0;
    if (logTiming) {
        sumMs += (SDL_GetPerformanceCounter() - t0) * 1000.0 / static_cast<double>(SDL_GetPerformanceFrequency());
        if (++frames == 20) { SDL_Log("Backdrop3D: %.3f ms/frame CPU (avg of 20), %d triangles", sumMs / 20.0, tris); frames = 0; sumMs = 0; }
    }
    lastMs_ = (SDL_GetPerformanceCounter() - t0) * 1000.0 / static_cast<double>(SDL_GetPerformanceFrequency());
    budgetCheck(lastMs_);
}

}  // namespace mvr
