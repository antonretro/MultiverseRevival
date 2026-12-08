#include "game/render/Backdrop3DGL.h"

#if defined(_WIN32) || defined(__linux__)
#if !defined(__ANDROID__) && !defined(__3DS__) && !defined(__WII__) && !defined(__WIIU__)
#define MVR_B3_GL 1
#endif
#endif

#ifdef MVR_B3_GL
#include <SDL.h>
#include <SDL_opengl.h>
#include <SDL_opengl_glext.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace mvr {

namespace {

// ---- GL function loader (SDL_GL_GetProcAddress finds both the 1.1 and the extension functions) -------------------------------
#define B3_GL_FUNCS(X)                                                                                                                  \
    X(PFNGLCREATESHADERPROC, glCreateShader) X(PFNGLSHADERSOURCEPROC, glShaderSource) X(PFNGLCOMPILESHADERPROC, glCompileShader)           \
    X(PFNGLGETSHADERIVPROC, glGetShaderiv) X(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog) X(PFNGLCREATEPROGRAMPROC, glCreateProgram)   \
    X(PFNGLATTACHSHADERPROC, glAttachShader) X(PFNGLLINKPROGRAMPROC, glLinkProgram) X(PFNGLGETPROGRAMIVPROC, glGetProgramiv)             \
    X(PFNGLGETPROGRAMINFOLOGPROC, glGetProgramInfoLog) X(PFNGLUSEPROGRAMPROC, glUseProgram) X(PFNGLDELETESHADERPROC, glDeleteShader)     \
    X(PFNGLDELETEPROGRAMPROC, glDeleteProgram) X(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation) X(PFNGLUNIFORM1IPROC, glUniform1i)   \
    X(PFNGLUNIFORM1FPROC, glUniform1f) X(PFNGLUNIFORM2FPROC, glUniform2f) X(PFNGLUNIFORM3FPROC, glUniform3f)                             \
    X(PFNGLUNIFORM3FVPROC, glUniform3fv) X(PFNGLUNIFORM1FVPROC, glUniform1fv) X(PFNGLUNIFORMMATRIX3FVPROC, glUniformMatrix3fv)          \
    X(PFNGLUNIFORMMATRIX4FVPROC, glUniformMatrix4fv) X(PFNGLGENVERTEXARRAYSPROC, glGenVertexArrays)                                       \
    X(PFNGLBINDVERTEXARRAYPROC, glBindVertexArray) X(PFNGLDELETEVERTEXARRAYSPROC, glDeleteVertexArrays)                                  \
    X(PFNGLGENBUFFERSPROC, glGenBuffers) X(PFNGLBINDBUFFERPROC, glBindBuffer) X(PFNGLBUFFERDATAPROC, glBufferData)                        \
    X(PFNGLDELETEBUFFERSPROC, glDeleteBuffers) X(PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray)                            \
    X(PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer) X(PFNGLGENFRAMEBUFFERSPROC, glGenFramebuffers)                                \
    X(PFNGLBINDFRAMEBUFFERPROC, glBindFramebuffer) X(PFNGLDELETEFRAMEBUFFERSPROC, glDeleteFramebuffers)                                  \
    X(PFNGLFRAMEBUFFERTEXTURE2DPROC, glFramebufferTexture2D) X(PFNGLFRAMEBUFFERRENDERBUFFERPROC, glFramebufferRenderbuffer)             \
    X(PFNGLGENRENDERBUFFERSPROC, glGenRenderbuffers) X(PFNGLBINDRENDERBUFFERPROC, glBindRenderbuffer)                                    \
    X(PFNGLDELETERENDERBUFFERSPROC, glDeleteRenderbuffers) X(PFNGLRENDERBUFFERSTORAGEMULTISAMPLEPROC, glRenderbufferStorageMultisample) \
    X(PFNGLBLITFRAMEBUFFERPROC, glBlitFramebuffer) X(PFNGLCHECKFRAMEBUFFERSTATUSPROC, glCheckFramebufferStatus)                          \
    X(PFNGLGENERATEMIPMAPPROC, glGenerateMipmap) X(PFNGLACTIVETEXTUREPROC, glActiveTexture) X(PFNGLBLENDFUNCSEPARATEPROC, glBlendFuncSeparate) \
    X(PFNGLBLENDEQUATIONSEPARATEPROC, glBlendEquationSeparate) X(PFNGLGETUNIFORMBLOCKINDEXPROC, glGetUniformBlockIndex) \
    X(PFNGLUNIFORMBLOCKBINDINGPROC, glUniformBlockBinding) X(PFNGLBINDBUFFERBASEPROC, glBindBufferBase) X(PFNGLBUFFERSUBDATAPROC, glBufferSubData)

#define B3_DECL(T, N) T N = nullptr;
struct Fn { B3_GL_FUNCS(B3_DECL) } gl;
#undef B3_DECL

// plain 1.1 entry points, through the same loader
typedef void (APIENTRY* PFN_glClear)(GLbitfield);
typedef void (APIENTRY* PFN_glClearColor)(GLfloat, GLfloat, GLfloat, GLfloat);
typedef void (APIENTRY* PFN_glViewport)(GLint, GLint, GLsizei, GLsizei);
typedef void (APIENTRY* PFN_glEnable)(GLenum);
typedef void (APIENTRY* PFN_glDisable)(GLenum);
typedef GLboolean (APIENTRY* PFN_glIsEnabled)(GLenum);
typedef void (APIENTRY* PFN_glDepthFunc)(GLenum);
typedef void (APIENTRY* PFN_glDepthMask)(GLboolean);
typedef void (APIENTRY* PFN_glColorMask)(GLboolean, GLboolean, GLboolean, GLboolean);
typedef void (APIENTRY* PFN_glGetIntegerv)(GLenum, GLint*);
typedef void (APIENTRY* PFN_glGetFloatv)(GLenum, GLfloat*);
typedef void (APIENTRY* PFN_glGetBooleanv)(GLenum, GLboolean*);
typedef void (APIENTRY* PFN_glBindTexture)(GLenum, GLuint);
typedef void (APIENTRY* PFN_glGenTextures)(GLsizei, GLuint*);
typedef void (APIENTRY* PFN_glDeleteTextures)(GLsizei, const GLuint*);
typedef void (APIENTRY* PFN_glTexImage2D)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*);
typedef void (APIENTRY* PFN_glTexParameteri)(GLenum, GLenum, GLint);
typedef void (APIENTRY* PFN_glDrawElements)(GLenum, GLsizei, GLenum, const void*);
typedef void (APIENTRY* PFN_glDrawArrays)(GLenum, GLint, GLsizei);
typedef void (APIENTRY* PFN_glScissor)(GLint, GLint, GLsizei, GLsizei);
typedef void (APIENTRY* PFN_glBlendFunc)(GLenum, GLenum);
typedef void (APIENTRY* PFN_glCullFace)(GLenum);
struct Fn1 {
    PFN_glClear Clear; PFN_glClearColor ClearColor; PFN_glViewport Viewport; PFN_glEnable Enable; PFN_glDisable Disable;
    PFN_glIsEnabled IsEnabled; PFN_glDepthFunc DepthFunc; PFN_glDepthMask DepthMask; PFN_glColorMask ColorMask;
    PFN_glGetIntegerv GetIntegerv; PFN_glGetFloatv GetFloatv; PFN_glGetBooleanv GetBooleanv; PFN_glBindTexture BindTexture;
    PFN_glGenTextures GenTextures; PFN_glDeleteTextures DeleteTextures; PFN_glTexImage2D TexImage2D; PFN_glTexParameteri TexParameteri;
    PFN_glDrawElements DrawElements; PFN_glDrawArrays DrawArrays; PFN_glScissor Scissor; PFN_glBlendFunc BlendFunc;
} g1;

bool loadGl() {
    static int state = 0;  // 0 not tried, 1 ok, -1 failed
    if (state) return state > 0;
    bool ok = true;
#define B3_LOAD(T, N) gl.N = reinterpret_cast<T>(SDL_GL_GetProcAddress(#N)); ok = ok && gl.N;
    B3_GL_FUNCS(B3_LOAD)
#undef B3_LOAD
#define B3_LOAD1(N) g1.N = reinterpret_cast<PFN_gl##N>(SDL_GL_GetProcAddress("gl" #N)); ok = ok && g1.N;
    B3_LOAD1(Clear) B3_LOAD1(ClearColor) B3_LOAD1(Viewport) B3_LOAD1(Enable) B3_LOAD1(Disable) B3_LOAD1(IsEnabled) B3_LOAD1(DepthFunc)
    B3_LOAD1(DepthMask) B3_LOAD1(ColorMask) B3_LOAD1(GetIntegerv) B3_LOAD1(GetFloatv) B3_LOAD1(GetBooleanv) B3_LOAD1(BindTexture)
    B3_LOAD1(GenTextures) B3_LOAD1(DeleteTextures) B3_LOAD1(TexImage2D) B3_LOAD1(TexParameteri) B3_LOAD1(DrawElements)
    B3_LOAD1(DrawArrays) B3_LOAD1(Scissor) B3_LOAD1(BlendFunc)
#undef B3_LOAD1
    state = ok ? 1 : -1;
    return ok;
}

// ---- shaders ------------------------------------------------------------------------------------------------------------------
// Portable source (Anthony: Vulkan after 1.0 through SDL3 SDL_GPU): the bodies below are GLSL 450-style (std140 uniform blocks, explicit
// in/out locations, no GL-only built-ins except through the B3_* macros), so they also compile to SPIR-V; only kHeader changes per
// target (GL 3.3 core now; GLES 3.0 would use "#version 300 es" + precision lines, SDL_GPU/Vulkan "#version 450" + set/binding
// qualifiers + gl_VertexIndex). Samplers get their unit by glUniform1i here (GL 3.3 has no layout(binding)).
// Wonder's DV material look reimplemented from the dump's parameters (palette DvLight / rim / shadow / fog, material maps). The
// formulas around those numbers are ours (the Switch shaders cannot be read): per-pixel normal-mapped light = hemisphere + 4
// directional lights, view-dependent rim, emission map, alpha-to-coverage cut-outs, ACES-style tone map, fog start / end / damp.
const char* kHeader = "#version 330 core\n#define B3_VERTEX_ID gl_VertexID\n#define B3_LOC(n)\n";  // GL 3.3: no location on stage varyings

const char* kCommon = R"(
layout(std140) uniform Frame {            // once per frame: camera + the course palette
    mat4 uVP;
    vec4 uCam;                            // xyz
    vec4 uHemiSky;                        // rgb, intensity in w
    vec4 uHemiGnd;
    vec4 uLDir[4];                        // direction towards the light
    vec4 uLCol[4];                        // rgb, intensity in w
    vec4 uRim;                            // rgb, DV intensity in w
    vec4 uMisc;                           // x rim power, y exposure
    vec4 uAO;                             // shadow colour rgb
    vec4 uFogCol;                         // rgb
    vec4 uFog;                            // x start, y end, z damp, w max alpha
    vec4 uSkyTop; vec4 uSkyMid; vec4 uSkyLow;
};
layout(std140) uniform Draw {             // per mesh instance
    mat4 uM;                              // rotation * scale (3x3 in the corner)
    mat4 uNM;                             // normal matrix
    vec4 uT;                              // translation xyz
    vec4 uScroll;                         // uv scroll xy, emission intensity z
    ivec4 uFlags;                         // x has normal map, y has emission map, z cloud, w cut-out
};
)";

const char* kVert = R"(
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNrm;
layout(location=2) in vec4 aTan;
layout(location=3) in vec2 aUv;
layout(location=4) in vec4 aCol;
B3_LOC(0) out vec3 vW;
B3_LOC(1) out vec3 vN;
B3_LOC(2) out vec4 vT;
B3_LOC(3) out vec2 vUv;
B3_LOC(4) out vec4 vCol;
void main() {
    vec3 w = mat3(uM) * aPos + uT.xyz;
    vW = w;
    vN = normalize(mat3(uNM) * aNrm);
    vT = vec4(normalize(mat3(uM) * aTan.xyz), aTan.w);
    vUv = aUv + uScroll.xy;
    vCol = aCol;
    gl_Position = uVP * vec4(w, 1.0);
}
)";

const char* kFrag = R"(
B3_LOC(0) in vec3 vW;
B3_LOC(1) in vec3 vN;
B3_LOC(2) in vec4 vT;
B3_LOC(3) in vec2 vUv;
B3_LOC(4) in vec4 vCol;
uniform sampler2D uAlb; uniform sampler2D uNrm; uniform sampler2D uEmi;
layout(location=0) out vec4 oCol;
vec3 aces(vec3 x) { return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0); }
void main() {
    vec4 tex = texture(uAlb, vUv);
    float a = tex.a;
    if (uFlags.w == 1 && a < 0.02) discard;
    vec3 N = normalize(vN);
    vec3 V = normalize(uCam.xyz - vW);
    if (!gl_FrontFacing) N = -N;
    if (uFlags.x == 1) {
        vec3 tn = texture(uNrm, vUv).xyz * 2.0 - 1.0;
        vec3 T = normalize(vT.xyz - N * dot(vT.xyz, N));
        vec3 B = cross(N, T) * vT.w;
        N = normalize(mat3(T, B, N) * vec3(tn.xy, max(tn.z, 0.2)));
    }
    vec3 col;
    float dist = length(vW - uCam.xyz);
    if (uFlags.z == 1) {
        col = pow(vCol.rgb, vec3(2.2)) * tex.rgb;      // CloudLight look baked by the converter (white tops, blue-grey undersides)
        col = pow(col, vec3(1.0 / 2.2));
    } else {
        float h = 0.5 + 0.5 * N.y;
        vec3 irr = mix(uHemiGnd.rgb, uHemiSky.rgb, h) * uHemiSky.w;
        for (int i = 0; i < 4; ++i) irr += uLCol[i].rgb * uLCol[i].w * max(dot(N, uLDir[i].xyz), 0.0);
        float ex = uMisc.y;
        vec3 c = tex.rgb * irr * ex;
        float rim = pow(1.0 - clamp(dot(N, V), 0.0, 1.0), uMisc.x) * uRim.w;
        c += uRim.rgb * rim * ex * 0.5 * tex.rgb;
        if (uFlags.y == 1) c += tex.rgb * dot(texture(uEmi, vUv).rgb, vec3(0.333)) * uScroll.z * 3.0;   // the emission map brightens its own albedo (as a mask)
        c = mix(uAO.rgb * 0.25, c, clamp(length(c) * 4.0, 0.0, 1.0));   // shadow colour in the darkest parts
        col = pow(aces(c), vec3(1.0 / 2.2));
    }
    float f = pow(clamp((dist - uFog.x) / max(uFog.y - uFog.x, 1.0), 0.0, 1.0), uFog.z) * uFog.w;
    col = mix(col, uFogCol.rgb, f);
    oCol = vec4(col, a);
}
)";

const char* kSkyVert = R"(
B3_LOC(0) out vec2 vP;
void main() {
    vec2 p = vec2((B3_VERTEX_ID << 1) & 2, B3_VERTEX_ID & 2);
    vP = p;
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)";
const char* kSkyFrag = R"(
B3_LOC(0) in vec2 vP;
layout(location=0) out vec4 oCol;
void main() {
    float y = 1.0 - vP.y;                         // 0 top .. 1 bottom
    vec3 c = y < 0.5 ? mix(uSkyTop.rgb, uSkyMid.rgb, y * 2.0) : mix(uSkyMid.rgb, uSkyLow.rgb, (y - 0.5) * 2.0);
    oCol = vec4(c, 1.0);
}
)";

GLuint compile(GLenum type, const char* body) {
    GLuint s = gl.glCreateShader(type);
    const char* srcs[3] = {kHeader, kCommon, body};
    gl.glShaderSource(s, 3, srcs, nullptr);
    gl.glCompileShader(s);
    GLint ok = 0;
    gl.glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[2048];
        gl.glGetShaderInfoLog(s, sizeof log, nullptr, log);
        SDL_Log("Backdrop3D GL shader error: %s", log);
        gl.glDeleteShader(s);
        return 0;
    }
    return s;
}

GLuint program(const char* vs, const char* fs) {
    const GLuint v = compile(GL_VERTEX_SHADER, vs), f = compile(GL_FRAGMENT_SHADER, fs);
    if (!v || !f) return 0;
    GLuint p = gl.glCreateProgram();
    gl.glAttachShader(p, v);
    gl.glAttachShader(p, f);
    gl.glLinkProgram(p);
    gl.glDeleteShader(v);
    gl.glDeleteShader(f);
    GLint ok = 0;
    gl.glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[2048];
        gl.glGetProgramInfoLog(p, sizeof log, nullptr, log);
        SDL_Log("Backdrop3D GL link error: %s", log);
        gl.glDeleteProgram(p);
        return 0;
    }
    return p;
}

// everything of SDL's GL state that drawing here touches
struct SavedState {
    GLint fbo = 0, readFbo = 0, vp[4] = {}, prog = 0, vao = 0, abuf = 0, ebuf = 0, active = 0, tex0 = 0;
    GLint srcRgb = 0, dstRgb = 0, srcA = 0, dstA = 0, eqRgb = 0, eqA = 0;
    GLboolean blend = 0, depth = 0, cull = 0, scissor = 0, msaa = 0, a2c = 0, cmask[4] = {1, 1, 1, 1}, dmask = 1;
    GLfloat clear[4] = {};
    void save() {
        g1.GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &fbo);
        g1.GetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &readFbo);
        g1.GetIntegerv(GL_VIEWPORT, vp);
        g1.GetIntegerv(GL_CURRENT_PROGRAM, &prog);
        g1.GetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
        g1.GetIntegerv(GL_ARRAY_BUFFER_BINDING, &abuf);
        g1.GetIntegerv(GL_ACTIVE_TEXTURE, &active);
        gl.glActiveTexture(GL_TEXTURE0);
        g1.GetIntegerv(GL_TEXTURE_BINDING_2D, &tex0);
        g1.GetIntegerv(GL_BLEND_SRC_RGB, &srcRgb);
        g1.GetIntegerv(GL_BLEND_DST_RGB, &dstRgb);
        g1.GetIntegerv(GL_BLEND_SRC_ALPHA, &srcA);
        g1.GetIntegerv(GL_BLEND_DST_ALPHA, &dstA);
        g1.GetIntegerv(GL_BLEND_EQUATION_RGB, &eqRgb);
        g1.GetIntegerv(GL_BLEND_EQUATION_ALPHA, &eqA);
        blend = g1.IsEnabled(GL_BLEND); depth = g1.IsEnabled(GL_DEPTH_TEST); cull = g1.IsEnabled(GL_CULL_FACE);
        scissor = g1.IsEnabled(GL_SCISSOR_TEST); msaa = g1.IsEnabled(GL_MULTISAMPLE); a2c = g1.IsEnabled(GL_SAMPLE_ALPHA_TO_COVERAGE);
        g1.GetBooleanv(GL_COLOR_WRITEMASK, cmask);
        g1.GetBooleanv(GL_DEPTH_WRITEMASK, &dmask);
        g1.GetFloatv(GL_COLOR_CLEAR_VALUE, clear);
    }
    void restore() {
        auto set = [](GLenum cap, GLboolean on) { if (on) g1.Enable(cap); else g1.Disable(cap); };
        gl.glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(fbo));
        gl.glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(readFbo));
        g1.Viewport(vp[0], vp[1], vp[2], vp[3]);
        gl.glUseProgram(static_cast<GLuint>(prog));
        gl.glBindVertexArray(static_cast<GLuint>(vao));
        gl.glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(abuf));
        gl.glActiveTexture(GL_TEXTURE0);
        g1.BindTexture(GL_TEXTURE_2D, static_cast<GLuint>(tex0));
        gl.glActiveTexture(static_cast<GLenum>(active));
        gl.glBlendFuncSeparate(static_cast<GLenum>(srcRgb), static_cast<GLenum>(dstRgb), static_cast<GLenum>(srcA), static_cast<GLenum>(dstA));
        gl.glBlendEquationSeparate(static_cast<GLenum>(eqRgb), static_cast<GLenum>(eqA));
        set(GL_BLEND, blend); set(GL_DEPTH_TEST, depth); set(GL_CULL_FACE, cull); set(GL_SCISSOR_TEST, scissor);
        set(GL_MULTISAMPLE, msaa); set(GL_SAMPLE_ALPHA_TO_COVERAGE, a2c);
        g1.ColorMask(cmask[0], cmask[1], cmask[2], cmask[3]);
        g1.DepthMask(dmask);
        g1.ClearColor(clear[0], clear[1], clear[2], clear[3]);
    }
};

struct Mat4 { float m[16]; };  // column major
Mat4 perspective(double fovY, double aspect, double zn, double zf) {
    const double f = 1.0 / std::tan(fovY / 2);
    Mat4 r{};
    r.m[0] = static_cast<float>(f / aspect);
    r.m[5] = static_cast<float>(f);
    r.m[10] = static_cast<float>((zf + zn) / (zn - zf));
    r.m[11] = -1.f;
    r.m[14] = static_cast<float>(2 * zf * zn / (zn - zf));
    return r;
}
Mat4 mul(const Mat4& a, const Mat4& b) {
    Mat4 r{};
    for (int c = 0; c < 4; ++c)
        for (int row = 0; row < 4; ++row) {
            float s = 0;
            for (int k = 0; k < 4; ++k) s += a.m[k * 4 + row] * b.m[c * 4 + k];
            r.m[c * 4 + row] = s;
        }
    return r;
}
Mat4 translation(double x, double y, double z) {
    Mat4 r{};
    r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1.f;
    r.m[12] = static_cast<float>(x); r.m[13] = static_cast<float>(y); r.m[14] = static_cast<float>(z);
    return r;
}

}  // namespace

struct B3GlMesh {
    GLuint vao = 0, vbo = 0, ibo = 0;
    GLsizei count = 0;
};

struct B3Gl {
    GLuint prog = 0, skyProg = 0, skyVao = 0;
    std::vector<B3GlMesh> meshes;
    std::vector<GLuint> tex;
    GLuint fboMs = 0, rboColor = 0, rboDepth = 0, fboRes = 0;
    int w = 0, h = 0, samples = 4;
    SDL_Texture* target = nullptr;
    GLuint targetId = 0;
    GLuint uboFrame = 0, uboDraw = 0;
    GLint uAlb = -1, uNrm = -1, uEmi = -1;
    float exposure = 0.2f;
};

bool b3glSupported(SDL_Renderer* r) {
    SDL_RendererInfo ri;
    if (!r || SDL_GetRendererInfo(r, &ri) != 0 || std::strcmp(ri.name, "opengl") != 0) return false;
    if (std::getenv("MVR_B3_CPU")) return false;
    return loadGl();
}

B3Gl* b3glCreate(SDL_Renderer* r, const Scene3D& scene) {
    if (!b3glSupported(r)) return nullptr;
    SDL_RenderFlush(r);
    SavedState st;
    st.save();
    auto* g = new B3Gl();
    g->prog = program(kVert, kFrag);
    g->skyProg = program(kSkyVert, kSkyFrag);
    if (!g->prog || !g->skyProg) { st.restore(); delete g; return nullptr; }
    gl.glGenVertexArrays(1, &g->skyVao);
    for (GLuint pr : {g->prog, g->skyProg}) {
        gl.glUniformBlockBinding(pr, gl.glGetUniformBlockIndex(pr, "Frame"), 0);
        if (pr == g->prog) gl.glUniformBlockBinding(pr, gl.glGetUniformBlockIndex(pr, "Draw"), 1);
    }
    g->uAlb = gl.glGetUniformLocation(g->prog, "uAlb");
    g->uNrm = gl.glGetUniformLocation(g->prog, "uNrm");
    g->uEmi = gl.glGetUniformLocation(g->prog, "uEmi");
    gl.glGenBuffers(1, &g->uboFrame);
    gl.glGenBuffers(1, &g->uboDraw);
    if (const char* e = std::getenv("MVR_B3_EXPOSURE")) g->exposure = static_cast<float>(std::atof(e));
    // textures: albedo / emission are sRGB, normal maps linear
    for (const B3RawTex& t : scene.raw) {
        GLuint id = 0;
        if (t.w > 0 && t.h > 0) {
            g1.GenTextures(1, &id);
            g1.BindTexture(GL_TEXTURE_2D, id);
            g1.TexImage2D(GL_TEXTURE_2D, 0, t.kind == 1 ? GL_RGBA8 : GL_SRGB8_ALPHA8, t.w, t.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, t.rgba.data());
            gl.glGenerateMipmap(GL_TEXTURE_2D);
            g1.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
            g1.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            g1.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
            g1.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        }
        g->tex.push_back(id);
    }
    for (const B3Mesh& m : scene.meshes) {
        B3GlMesh gm;
        gl.glGenVertexArrays(1, &gm.vao);
        gl.glGenBuffers(1, &gm.vbo);
        gl.glGenBuffers(1, &gm.ibo);
        gl.glBindVertexArray(gm.vao);
        gl.glBindBuffer(GL_ARRAY_BUFFER, gm.vbo);
        gl.glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(m.verts.size() * sizeof(B3Vertex)), m.verts.data(), GL_STATIC_DRAW);
        gl.glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gm.ibo);
        gl.glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(m.tris.size() * sizeof(uint32_t)), m.tris.data(), GL_STATIC_DRAW);
        const GLsizei S = sizeof(B3Vertex);
        gl.glEnableVertexAttribArray(0); gl.glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, S, reinterpret_cast<void*>(0));
        gl.glEnableVertexAttribArray(1); gl.glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, S, reinterpret_cast<void*>(12));
        gl.glEnableVertexAttribArray(2); gl.glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, S, reinterpret_cast<void*>(24));
        gl.glEnableVertexAttribArray(3); gl.glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, S, reinterpret_cast<void*>(40));
        gl.glEnableVertexAttribArray(4); gl.glVertexAttribPointer(4, 4, GL_UNSIGNED_BYTE, GL_TRUE, S, reinterpret_cast<void*>(48));
        gm.count = static_cast<GLsizei>(m.tris.size());
        g->meshes.push_back(gm);
    }
    GLint ms = 4;
    g1.GetIntegerv(GL_MAX_SAMPLES, &ms);
    g->samples = std::max(0, std::min(4, ms));
    if (const char* e = std::getenv("MVR_B3_MSAA")) g->samples = std::atoi(e);
    st.restore();
    return g;
}

void b3glDestroy(B3Gl* g) {
    if (!g) return;
    if (g->target) SDL_DestroyTexture(g->target);
    // GL objects die with the context at exit; a level change just frees them here
    if (gl.glDeleteBuffers) {
        for (B3GlMesh& m : g->meshes) { gl.glDeleteBuffers(1, &m.vbo); gl.glDeleteBuffers(1, &m.ibo); gl.glDeleteVertexArrays(1, &m.vao); }
        if (!g->tex.empty()) g1.DeleteTextures(static_cast<GLsizei>(g->tex.size()), g->tex.data());
        if (g->fboMs) gl.glDeleteFramebuffers(1, &g->fboMs);
        if (g->fboRes) gl.glDeleteFramebuffers(1, &g->fboRes);
        if (g->rboColor) gl.glDeleteRenderbuffers(1, &g->rboColor);
        if (g->rboDepth) gl.glDeleteRenderbuffers(1, &g->rboDepth);
        if (g->prog) gl.glDeleteProgram(g->prog);
        if (g->skyProg) gl.glDeleteProgram(g->skyProg);
        if (g->skyVao) gl.glDeleteVertexArrays(1, &g->skyVao);
    }
    delete g;
}

static bool ensureTarget(B3Gl* g, SDL_Renderer* r, int w, int h) {
    if (g->target && g->w == w && g->h == h) return true;
    if (g->target) { SDL_DestroyTexture(g->target); g->target = nullptr; }
    g->target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_TARGET, w, h);
    if (!g->target) return false;
    SDL_SetTextureBlendMode(g->target, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(g->target, SDL_ScaleModeLinear);
    float tw = 0, th = 0;
    SDL_GL_BindTexture(g->target, &tw, &th);
    GLint id = 0;
    g1.GetIntegerv(GL_TEXTURE_BINDING_2D, &id);
    SDL_GL_UnbindTexture(g->target);
    g->targetId = static_cast<GLuint>(id);
    if (!g->fboMs) { gl.glGenFramebuffers(1, &g->fboMs); gl.glGenFramebuffers(1, &g->fboRes); gl.glGenRenderbuffers(1, &g->rboColor); gl.glGenRenderbuffers(1, &g->rboDepth); }
    gl.glBindRenderbuffer(GL_RENDERBUFFER, g->rboColor);
    gl.glRenderbufferStorageMultisample(GL_RENDERBUFFER, g->samples, GL_RGBA8, w, h);
    gl.glBindRenderbuffer(GL_RENDERBUFFER, g->rboDepth);
    gl.glRenderbufferStorageMultisample(GL_RENDERBUFFER, g->samples, GL_DEPTH_COMPONENT24, w, h);
    gl.glBindFramebuffer(GL_FRAMEBUFFER, g->fboMs);
    gl.glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, g->rboColor);
    gl.glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, g->rboDepth);
    const bool a = gl.glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    gl.glBindFramebuffer(GL_FRAMEBUFFER, g->fboRes);
    gl.glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g->targetId, 0);
    const bool b = gl.glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    g->w = w; g->h = h;
    if (!a || !b) SDL_Log("Backdrop3D GL: framebuffer incomplete (ms %d, resolve %d)", a, b);
    return a && b;
}

SDL_Texture* b3glDraw(B3Gl* g, SDL_Renderer* r, const Scene3D& scene, const B3Camera& cam, double seconds) {
    if (!g) return nullptr;
    float sx = 1, sy = 1;
    SDL_RenderGetScale(r, &sx, &sy);
    const int w = std::clamp(static_cast<int>(std::lround(cam.screenW * sx)), 64, 4096);
    const int h = std::clamp(static_cast<int>(std::lround(cam.screenH * sy)), 64, 4096);
    SDL_RenderFlush(r);
    SavedState st;
    st.save();
    if (!ensureTarget(g, r, w, h)) { st.restore(); return nullptr; }
    const float* P = scene.params;
    const float* E = scene.env;

    gl.glBindFramebuffer(GL_FRAMEBUFFER, g->fboMs);
    g1.Viewport(0, 0, w, h);
    g1.Disable(GL_SCISSOR_TEST); g1.Disable(GL_CULL_FACE); g1.Disable(GL_BLEND);
    g1.ColorMask(1, 1, 1, 1); g1.DepthMask(1);
    g1.Enable(GL_MULTISAMPLE);
    // sky
    g1.Disable(GL_DEPTH_TEST);
    g1.ClearColor(P[9], P[10], P[11], 1);
    g1.Clear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    // camera: looks down -Z from (x, y, dist); the play plane (z = 0) shows screenH / 16 units, like the CPU path (16 px per unit)
    const double D = cam.dist;
    const double visH = cam.screenH / 16.0;
    const double fovY = 2.0 * std::atan(visH / 2.0 / D);
    const Mat4 vp = mul(perspective(fovY, static_cast<double>(cam.screenW) / cam.screenH, 1.0, 3000.0), translation(-cam.x, -cam.y, -D));
    struct FrameUbo {
        float vp[16], cam[4], hemiSky[4], hemiGnd[4], ldir[4][4], lcol[4][4], rim[4], misc[4], ao[4], fogCol[4], fog[4], skyTop[4], skyMid[4], skyLow[4];
    } fu{};
    std::memcpy(fu.vp, vp.m, sizeof fu.vp);
    fu.cam[0] = static_cast<float>(cam.x); fu.cam[1] = static_cast<float>(cam.y); fu.cam[2] = static_cast<float>(D);
    for (int c = 0; c < 3; ++c) { fu.hemiSky[c] = E[c]; fu.hemiGnd[c] = E[3 + c]; fu.rim[c] = E[40 + c]; fu.ao[c] = E[45 + c]; fu.fogCol[c] = P[12 + c];
                                  fu.skyTop[c] = P[6 + c]; fu.skyLow[c] = P[9 + c]; fu.skyMid[c] = P[24 + c]; }
    fu.hemiSky[3] = E[6];
    for (int k = 0; k < 4; ++k) {
        for (int c = 0; c < 3; ++c) { fu.ldir[k][c] = E[8 + 8 * k + c]; fu.lcol[k][c] = E[11 + 8 * k + c]; }
        fu.lcol[k][3] = E[14 + 8 * k];
    }
    fu.rim[3] = E[43];
    fu.misc[0] = E[44]; fu.misc[1] = g->exposure;
    static const float fogScale = std::getenv("MVR_B3_FOG_SCALE") ? static_cast<float>(std::atof(std::getenv("MVR_B3_FOG_SCALE"))) : 0.65f;  // dev tuning (MVR_B3_FOG_SCALE); 0.65: the real fog start/end look too clear at our fixed 110-unit camera, tuned against the Mushroom thumbnail (guess)
    fu.fog[0] = P[15] * fogScale; fu.fog[1] = P[16] * fogScale; fu.fog[2] = P[27] > 0.01f ? P[27] : 1.f; fu.fog[3] = P[17];
    gl.glBindBuffer(GL_UNIFORM_BUFFER, g->uboFrame);
    gl.glBufferData(GL_UNIFORM_BUFFER, sizeof fu, &fu, GL_DYNAMIC_DRAW);
    gl.glBindBufferBase(GL_UNIFORM_BUFFER, 0, g->uboFrame);

    gl.glUseProgram(g->skyProg);
    gl.glBindVertexArray(g->skyVao);
    g1.DrawArrays(GL_TRIANGLES, 0, 3);

    gl.glUseProgram(g->prog);
    gl.glUniform1i(g->uAlb, 0);
    gl.glUniform1i(g->uNrm, 1);
    gl.glUniform1i(g->uEmi, 2);
    gl.glBindBuffer(GL_UNIFORM_BUFFER, g->uboDraw);
    gl.glBindBufferBase(GL_UNIFORM_BUFFER, 1, g->uboDraw);
    g1.Enable(GL_DEPTH_TEST);
    g1.DepthFunc(GL_LEQUAL);

    auto bindTex = [&](int unit, int index) {
        gl.glActiveTexture(GL_TEXTURE0 + static_cast<GLenum>(unit));
        g1.BindTexture(GL_TEXTURE_2D, index >= 0 && index < static_cast<int>(g->tex.size()) ? g->tex[static_cast<size_t>(index)] : 0);
    };
    for (int pass = 0; pass < 2; ++pass) {  // 0: opaque + cut-outs (depth buffer), 1: clouds (blended, back to front, no depth write)
        if (pass == 1) { g1.Enable(GL_BLEND); gl.glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA); g1.DepthMask(0); g1.Disable(GL_SAMPLE_ALPHA_TO_COVERAGE); }
        for (const B3Instance& inst : scene.instances) {
            const double dzc = D - inst.t[2];
            if (dzc < 2.0) continue;
            float M[9];
            std::memcpy(M, inst.m, sizeof M);
            // normal matrix = cofactor matrix / sign(det)
            const float* a = M;
            float C[9] = {a[4] * a[8] - a[5] * a[7], a[5] * a[6] - a[3] * a[8], a[3] * a[7] - a[4] * a[6],
                          a[2] * a[7] - a[1] * a[8], a[0] * a[8] - a[2] * a[6], a[1] * a[6] - a[0] * a[7],
                          a[1] * a[5] - a[2] * a[4], a[2] * a[3] - a[0] * a[5], a[0] * a[4] - a[1] * a[3]};
            const float det = a[0] * C[0] + a[1] * C[1] + a[2] * C[2];
            if (det < 0) for (float& c : C) c = -c;
            struct DrawUbo { float m[16], nm[16], t[4], scroll[4]; int flags[4]; } du{};
            for (int c = 0; c < 3; ++c)
                for (int rr = 0; rr < 3; ++rr) { du.m[c * 4 + rr] = M[rr * 3 + c]; du.nm[c * 4 + rr] = C[rr * 3 + c]; }
            du.m[15] = du.nm[15] = 1.f;
            du.t[0] = inst.t[0] + inst.drift * static_cast<float>(seconds); du.t[1] = inst.t[1]; du.t[2] = inst.t[2];
            for (uint32_t mi : scene.models[inst.model]) {
                const B3Mesh& m = scene.meshes[mi];
                const bool cloud = (m.flags & 4) != 0;
                if ((pass == 1) != cloud) continue;
                // cheap CPU cull: the mesh's bounding sphere against the view
                {
                    const double wx = inst.m[0] * m.cx + inst.m[1] * m.cy + inst.m[2] * m.cz + inst.t[0] + inst.drift * seconds;
                    const double wy = inst.m[3] * m.cx + inst.m[4] * m.cy + inst.m[5] * m.cz + inst.t[1];
                    const double wz = inst.m[6] * m.cx + inst.m[7] * m.cy + inst.m[8] * m.cz + inst.t[2];
                    const double dz = D - wz;
                    if (dz < 2.0) continue;
                    const double k = 16.0 * D / dz;
                    const double px = cam.screenW / 2.0 + (wx - cam.x) * k, py = cam.screenH / 2.0 - (wy - cam.y) * k;
                    const double rad = m.radius * inst.biggestScale * k;
                    if (px + rad < 0 || px - rad > cam.screenW || py + rad < 0 || py - rad > cam.screenH) continue;
                }
                bindTex(0, m.tex);
                bindTex(1, m.texN);
                bindTex(2, m.texE);
                du.flags[0] = m.texN >= 0;
                du.flags[1] = m.texE >= 0;
                du.flags[2] = cloud;
                du.flags[3] = (m.flags & 1) != 0;
                du.scroll[0] = m.scrollU * static_cast<float>(seconds); du.scroll[1] = m.scrollV * static_cast<float>(seconds); du.scroll[2] = m.mp[3];
                gl.glBufferData(GL_UNIFORM_BUFFER, sizeof du, &du, GL_STREAM_DRAW);
                if (pass == 0) { if (m.flags & 1) g1.Enable(GL_SAMPLE_ALPHA_TO_COVERAGE); else g1.Disable(GL_SAMPLE_ALPHA_TO_COVERAGE); }
                const B3GlMesh& gm = g->meshes[mi];
                gl.glBindVertexArray(gm.vao);
                g1.DrawElements(GL_TRIANGLES, gm.count, GL_UNSIGNED_INT, nullptr);
            }
        }
    }
    gl.glActiveTexture(GL_TEXTURE1); g1.BindTexture(GL_TEXTURE_2D, 0);
    gl.glActiveTexture(GL_TEXTURE2); g1.BindTexture(GL_TEXTURE_2D, 0);
    gl.glActiveTexture(GL_TEXTURE0);
    g1.Disable(GL_SAMPLE_ALPHA_TO_COVERAGE);

    // resolve the multisampled picture into the SDL texture
    gl.glBindFramebuffer(GL_READ_FRAMEBUFFER, g->fboMs);
    gl.glBindFramebuffer(GL_DRAW_FRAMEBUFFER, g->fboRes);
    gl.glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    st.restore();
    return g->target;
}

}  // namespace mvr

#else  // no GL path on this platform

namespace mvr {
bool b3glSupported(SDL_Renderer*) { return false; }
B3Gl* b3glCreate(SDL_Renderer*, const Scene3D&) { return nullptr; }
void b3glDestroy(B3Gl*) {}
SDL_Texture* b3glDraw(B3Gl*, SDL_Renderer*, const Scene3D&, const B3Camera&, double) { return nullptr; }
}  // namespace mvr

#endif
