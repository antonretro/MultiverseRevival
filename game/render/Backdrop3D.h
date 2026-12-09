#pragma once
// Live 3D far background for the Wonder style (Beta 5.5, Anthony: Wonder backgrounds are real 3D, "rendered the same way
// they are in the game"; tiles, characters and objects stay 2D).
//
// BACKWARD COMPATIBILITY (Anthony's rule): the 3D data is an EXTRA file, <style folder>/Backdrop3D/<Theme>.mvb3, made by
// tools/wonder/export_bg_mesh.py. The theme's original-format files (FarBackground<Theme>.png, ThemeSettings.json, ...) are
// never changed or removed, so a shared theme or level still loads and plays in the original Mario Multiverse, which does
// not know the Backdrop3D folder. Revival draws this layer in place of the 2D far layers only when the file exists; with
// no file, Backdrop3D::enabled() false (Performance / 3DS / Wii) or a failed load, the 2D layers draw as before.
//
// Structure (step B, GPU-ready): the converted data (Scene3D: meshes, materials, instances, camera / environment
// parameters) is separate from the drawing. Backdrop3D::draw is the CPU path: per-vertex baked light (done by the
// converter), CPU perspective projection, per-vertex fog, painter's order, SDL_RenderGeometry. A GPU path with real
// fragment shaders (per-pixel light, ramp / normal / emission textures, rim, fog) replaces draw() and reads the same
// Scene3D and camera; the converter and the file format do not change.
#include <cstdint>
#include <string>
#include <vector>

struct SDL_Renderer;
struct SDL_Texture;

namespace mvr {

struct B3Gl;  // GPU path objects (Backdrop3DGL.h)

struct B3Vertex {
    float x, y, z;       // model space
    float nx, ny, nz;
    float tx, ty, tz, tw;  // tangent + handedness (normal maps)
    float u, v;
    uint8_t r, g, b, a;  // baked light (CPU path)
};
static_assert(sizeof(B3Vertex) == 52, "the .mvb3 vertex record is 52 bytes");

struct B3Mesh {          // one material of one model
    int tex = -1, texN = -1, texE = -1;  // albedo, normal map, emission map (texture indices; -1 none)
    float mp[8] = {};    // const_color0 rgb, emission intensity, alpha-test ref (GPU path)
    uint32_t flags = 0;  // 1 blend, 2 additive, 4 cloud (soft), 8 double sided
    float scrollU = 0, scrollV = 0;  // texture units per second (UV scroll; 0 = none)
    std::vector<B3Vertex> verts;
    std::vector<uint32_t> tris;      // 3 indices each
    float cx = 0, cy = 0, cz = 0, radius = 0;  // bounding sphere (model space)
};

struct B3Instance {
    uint32_t model = 0;
    float m[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};  // rotation * scale, row major
    float t[3] = {0, 0, 0};
    float biggestScale = 1;
    float drift = 0;  // world units per second along x (cloud drift, DVBasePosLocator TimeScrollRateX)
    int cluster = -1;       // its depth group (Scene3D::clusters), for the sideways repeat
    bool mirrored = false;  // a drawn copy mirrored in x (the repeat's odd copies): the winding flips
    float clip0 = -1e30f, clip1 = 1e30f;  // a drawn copy shows only world x in [clip0, clip1] (the original: everything)
    float skirt0 = 0, skirt1 = 0;         // how far [clip0, clip1] reaches into the world's span, behind it (GL depth only; the CPU
                                          // path, painting in order, clips to clip0 + skirt0 .. clip1 - skirt1)
    float x0 = 0, x1 = 0, z0 = 0;         // world x extent and farthest z at load (no drift): how many copies reach the screen
};

// Ours (Anthony's rule: no gaps, backgrounds reach every edge). The exported worlds are only as long as the course piece they
// came from (GhostHouse ~50 units, Autumn ~150), far shorter than a level, so past their end only sky showed. Instances are
// grouped by depth; each group repeats along x with its own width, every other copy mirrored (each seam meets its own edge, so
// no hard seam). top: the highest world y the group covers across most of its width (the tall-level camera cap, Backdrop3D::draw).
struct B3Cluster {
    float a = 0, b = 0;      // world x extent
    float ea = 0, eb = 0;    // repeat edges (mirror planes): outermost columns at least half as solid as the median column
    float zNear = 0, zFar = 0;
    float top = -1e30f;      // highest row covered over >= 60 % of [a, b]; -1e30 none
    bool mirror = true;      // false when a member drifts (clouds): plain repeat, 1 unit overlap, copies drift with the original
};

// Camera: the level camera's centre in Wonder world units (1 unit = one 16 px tile) and the lens.
struct B3Camera {
    double x = 0, y = 0;          // looked-at point on the play plane (z = 0)
    double viewHeightUnits = 15.5;  // world units the screen shows vertically on the play plane
    double dist = 110;            // camera distance to the play plane
    int screenW = 416, screenH = 240;  // drawing size in world-target pixels
};

struct B3RawTex {        // decoded picture kept for the GPU path's upload
    int w = 0, h = 0, kind = 0;  // kind: 0 albedo, 1 normal map, 2 emission
    std::vector<uint8_t> rgba;
};

struct Scene3D {
    float params[48] = {};
    std::string theme;                           // theme name (the .mvb3 file's stem): picks the colour grade in the GL path
    float env[64] = {};                          // the course palette's lights / rim / shadow (see tools/wonder/export_bg_mesh.py env_block)
    std::vector<B3RawTex> raw;
    std::vector<SDL_Texture*> tex, fogTex;       // fogTex: same picture, fog colour, same alpha
    std::vector<B3Mesh> meshes;
    std::vector<std::vector<uint32_t>> models;   // mesh indices per model
    std::vector<B3Instance> instances;           // sorted back to front
    std::vector<B3Cluster> clusters;             // depth groups (B3Cluster)
    float spanA = 0, spanB = 0;                  // the whole world's x extent: mirrored copies never draw inside it
};

class Backdrop3D {
public:
    Backdrop3D() = default;
    ~Backdrop3D();
    // Owns gl_ (raw) and SDL textures, freed in the destructor: never copied.
    Backdrop3D(const Backdrop3D&) = delete;
    Backdrop3D& operator=(const Backdrop3D&) = delete;
    // Master switch (Performance mode / settings hook). Env MVR_BACKDROP3D=0 also turns it off. Always off on 3DS / Wii.
    static void setEnabled(bool on);
    static bool enabled();

    // Loads <root>/Resources/GameThemes/<style>/Backdrop3D/<theme>.mvb3 for the first root that has it. False: none (2D layers).
    bool load(SDL_Renderer* r, const std::vector<std::string>& roots, const std::string& style, const std::string& theme);
    bool loadFile(SDL_Renderer* r, const std::string& path);
    void clear();
    bool active() const { return loaded_; }

    // camX / camY: the drawn camera's top-left in world pixels; levelHeightPx: the level's height (world y is up).
    // Draws the sky gradient and every visible piece. screenW / screenH in world-target pixels.
    void draw(SDL_Renderer* r, double camX, double camY, int screenW, int screenH, int levelHeightPx, double seconds);

    // Frame-time auto-fallback: if the 3D pass (CPU submit + GPU time) averages over the budget (default 7 ms, MVR_B3_BUDGET_MS) for 2 s
    // after a 1 s warm-up, active() turns false and the 2D FarBackground layers take over for this level.
    bool fellBack() const { return fellBack_; }
    bool usesGpu() const { return gl_ != nullptr; }
    double lastDrawMs() const { return lastMs_; }  // CPU time of the last draw()
    int lastTriangles() const { return lastTris_; }
    const Scene3D& scene() const { return scene_; }

private:
    Scene3D scene_;
    B3Gl* gl_ = nullptr;  // the GL path (OpenGL backend only); null = the CPU path draws
    bool loaded_ = false;
    bool fellBack_ = false;
    int frames_ = 0, slow_ = 0;
    double ema_ = 0;
    void budgetCheck(double ms);
    double lastMs_ = 0;
    int lastTris_ = 0;
    // Ground anchor (ours): units the 3D world is lowered so its nearest ground reaches the level's ground row at the
    // lowest camera. Cached per screen height / camera distance (groundShift()).
    double groundShift(int screenH, double dist);
    int shiftH_ = -1;
    double shiftD_ = -1, shift_ = 0;
    // Sideways repeat (B3Cluster): groups made once at load; the copies to draw this frame (both paths read drawn_).
    void buildClusters();
    void layoutCopies(const B3Camera& cam, double seconds);
    std::vector<B3Instance> drawn_;
    // Tall levels: how far (units) the 3D camera may rise above the lowest camera before no group reaches the screen top.
    double riseCap(const B3Camera& bottomCam) const;
};

}  // namespace mvr
