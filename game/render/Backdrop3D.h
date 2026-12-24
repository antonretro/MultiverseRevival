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

#include "game/render/B3Budget.h"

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
    uint32_t flags = 0;  // 1 blend, 2 additive, 4 cloud (soft), 8 double sided; 16 / 32 clamp u / v, 64 / 128 mirror u / v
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
    float rate[2] = {1, 1};  // layered worlds: how far the piece moves on screen per unit the camera moves (the course's DVLayerParamTable)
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
    // params[30] 1 = layered: the file ends with a "LAYR" block (flat layers, each sliding at its own stored speed, no perspective);
    // [31] / [32] course x of the screen centre / y of the screen bottom where every layer stands as placed
    bool layered() const { return params[30] > 0.5f; }
    float env[64] = {};                          // the course palette's lights / rim / shadow (see tools/wonder/export_bg_mesh.py env_block)
    std::vector<B3RawTex> raw;
    std::vector<SDL_Texture*> tex, fogTex;       // fogTex: same picture, fog colour, same alpha
    std::vector<B3Mesh> meshes;
    std::vector<std::vector<uint32_t>> models;   // mesh indices per model
    std::vector<B3Instance> instances;           // sorted back to front
};

// The level's own ground and blocks as solid shapes behind the play plane (N64 worlds only, see n64()): their front face is the 2D
// tile at z = 0, so nothing on the play plane moves; tops, undersides and sides go back from there.
struct B3Blocks {
    struct Run { int tex = -1; SDL_Texture* sheet = nullptr; uint32_t first = 0, count = 0; };  // tex: a scene texture, else sheet
    std::vector<B3Vertex> verts;  // triangles, world units
    std::vector<Run> runs;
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
    // Options > 3D backgrounds (set once at start, app/main.cpp): the built-in world (Stickman's Sketchbook Valley, on by default,
    // desktop only: never tried on phones) and the other styles' packs are switched apart.
    static bool builtIn(const std::string& style) { return style == "Stickman"; }
    static void allow(bool builtInWorld, bool packs);
    static bool allowed(const std::string& style);

    // Loads <root>/Resources/GameThemes/<style>/Backdrop3D/<theme>.mvb3 for the first root that has it. False: none (2D layers).
    bool load(SDL_Renderer* r, const std::vector<std::string>& roots, const std::string& style, const std::string& theme);
    bool loadFile(SDL_Renderer* r, const std::string& path);
    void clear();
    bool active() const { return loaded_; }
    // A Nintendo 64 world (tools/sm64/export_world3d.py, params[40]): texture x shade like the console, a 45 degree lens, the sky stays
    // the style's 2D layer (the picture is see-through where no piece is drawn), and the level's ground and blocks get real depth.
    bool n64() const { return loaded_ && scene_.params[40] > 0.5f; }
    // params[45]: an inked world (tools/world3d/sketchbook_valley.py): the level's own shapes get ink outlines too.
    bool inked() const { return n64() && scene_.params[45] > 0.5f; }
    int n64Tex(int which) const { return static_cast<int>(scene_.params[41 + which]) - 1; }  // 0 ground top, 1 ground side, 2 hard block, 3 brick
    // The same as SDL pictures, repeated 3 x 3: drawing from the middle one keeps smooth edges where the picture repeats.
    SDL_Texture* n64Picture(int which) const { return which >= 0 && which < 4 ? ground_[which] : nullptr; }
    void setBlocks(B3Blocks b) { blocks_ = std::move(b); }

    // camX / camY: the drawn camera's top-left in world pixels; levelHeightPx: the level's height (world y is up).
    // Draws the sky gradient and every visible piece. screenW / screenH in world-target pixels.
    void draw(SDL_Renderer* r, double camX, double camY, int screenW, int screenH, int levelHeightPx, double seconds);

    // The course's nearest layers (flowers in front of the ground; <theme>.front.png / .json, tools/wonder/make_wonder_front.py), over the
    // level: flat pictures, each sliding at its layer's own speed. Same camera as draw(). Nothing when the world has none.
    void drawFront(SDL_Renderer* r, double camX, double camY, int screenW, int screenH, int levelHeightPx) const;

    // A busy graphics card (B3Budget.h; budget 7 ms a frame, MVR_B3_BUDGET_MS): the 3D world is drawn at half size first, and
    // only then active() turns false and the 2D FarBackground layers take over, until it comes back. While they do, call rest()
    // once a frame.
    bool fellBack() const { return fellBack_; }
    void rest();
    bool usesGpu() const { return gl_ != nullptr; }
    double lastDrawMs() const { return lastMs_; }  // CPU time of the last draw()
    int lastTriangles() const { return lastTris_; }
    const Scene3D& scene() const { return scene_; }

private:
    struct FrontPiece { int src[4] = {}; float box[4] = {}, scale = 1, rot = 0, x = 0, y = 0, rate[2] = {1, 1}; };  // course units, y up
    std::vector<FrontPiece> front_;  // back to front
    SDL_Texture* frontTex_ = nullptr;
    void loadFront(SDL_Renderer* r, const std::string& stem);
    B3Blocks blocks_;
    SDL_Texture* ground_[4] = {};
    Scene3D scene_;
    B3Gl* gl_ = nullptr;  // the GL path (OpenGL backend only); null = the CPU path draws
    bool loaded_ = false;
    bool fellBack_ = false;
    B3Budget budget_;
    void budgetCheck(double ms);
    double lastMs_ = 0;
    int lastTris_ = 0;
    // Ground anchor (ours): units the 3D world is lowered so its nearest ground reaches the level's ground row at the
    // lowest camera. Cached per screen height / camera distance (groundShift()).
    double groundShift(int screenH, double dist);
    int shiftH_ = -1;
    double shiftD_ = -1, shift_ = 0;
};

}  // namespace mvr
