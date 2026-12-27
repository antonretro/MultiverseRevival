#include "game/render/Backdrop3DGL.h"

#if defined(__ANDROID__)
// Android: the SDL renderer is its OpenGL ES backend ("opengles2", Window.cpp); this path needs an ES 3.0+ context (UBOs, VAOs, MSAA
// renderbuffers, blit): checked at run time in b3glSupported, else the CPU path draws. Same shaders, only kHeader differs.
#define MVR_B3_GL 1
#define MVR_B3_GLES 1
#elif defined(_WIN32) || defined(__linux__)
#if !defined(__3DS__) && !defined(__WII__) && !defined(__WIIU__)
#define MVR_B3_GL 1
#endif
#endif

#ifdef MVR_B3_GL
#include <SDL.h>
#ifdef MVR_B3_GLES
#include <GLES3/gl3.h>
#else
#include <SDL_opengl.h>
#include <SDL_opengl_glext.h>
#endif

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

// GPU timer queries (the frame-time auto-fallback): desktop GL 3.3 only (ES would need EXT_disjoint_timer_query: the CPU time alone is used there)
#ifndef MVR_B3_GLES
#define B3_GL_QFUNCS(X)                                                                                                                 \
    X(PFNGLGENQUERIESPROC, glGenQueries) X(PFNGLBEGINQUERYPROC, glBeginQuery) X(PFNGLENDQUERYPROC, glEndQuery)                            \
    X(PFNGLGETQUERYOBJECTIVPROC, glGetQueryObjectiv) X(PFNGLGETQUERYOBJECTUI64VPROC, glGetQueryObjectui64v) X(PFNGLDELETEQUERIESPROC, glDeleteQueries)
#else
#define B3_GL_QFUNCS(X)
#endif

#ifdef MVR_B3_GLES
#define B3_DECL(T, N) decltype(&::N) N = nullptr;   // ES: the NDK header declares the functions; link libGLESv3
#else
#define B3_DECL(T, N) T N = nullptr;
#endif
struct Fn { B3_GL_FUNCS(B3_DECL) B3_GL_QFUNCS(B3_DECL) } gl;
#undef B3_DECL

#ifndef MVR_B3_GLES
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
typedef const GLubyte* (APIENTRY* PFN_glGetString)(GLenum);
typedef void (APIENTRY* PFN_glPixelStorei)(GLenum, GLint);
#define B3_G1(N) PFN_gl##N N;
#else
#define B3_G1(N) decltype(&::gl##N) N;
#endif
struct Fn1 {
    B3_G1(Clear) B3_G1(ClearColor) B3_G1(Viewport) B3_G1(Enable) B3_G1(Disable) B3_G1(IsEnabled) B3_G1(DepthFunc) B3_G1(DepthMask)
    B3_G1(ColorMask) B3_G1(GetIntegerv) B3_G1(GetFloatv) B3_G1(GetBooleanv) B3_G1(BindTexture) B3_G1(GenTextures) B3_G1(DeleteTextures)
    B3_G1(TexImage2D) B3_G1(TexParameteri) B3_G1(DrawElements) B3_G1(DrawArrays) B3_G1(Scissor) B3_G1(BlendFunc) B3_G1(GetString)
    B3_G1(PixelStorei)
} g1;
#undef B3_G1

// multisample enable is desktop-only (ES 3.0 has no GL_MULTISAMPLE cap: multisampled renderbuffers always resolve)
inline bool multisampleOn() {
#ifndef MVR_B3_GLES
    return g1.IsEnabled(GL_MULTISAMPLE);
#else
    return false;
#endif
}
inline void endTimer() {
#ifndef MVR_B3_GLES
    gl.glEndQuery(GL_TIME_ELAPSED);
#endif
}
inline void setMultisample(bool on) {
#ifndef MVR_B3_GLES
    if (on) g1.Enable(GL_MULTISAMPLE); else g1.Disable(GL_MULTISAMPLE);
#else
    (void)on;
#endif
}

bool loadGl() {
    static int state = 0;  // 0 not tried, 1 ok, -1 failed
    if (state) return state > 0;
    bool ok = true;
#ifdef MVR_B3_GLES
// ES 3.0 functions are fetched with SDL_GL_GetProcAddress too (no hard link to libGLESv3: devices below ES 3.0 still start, on the CPU path)
#define B3_LOAD(T, N) gl.N = reinterpret_cast<decltype(gl.N)>(SDL_GL_GetProcAddress(#N)); ok = ok && gl.N;
#define B3_LOAD1(N) g1.N = reinterpret_cast<decltype(g1.N)>(SDL_GL_GetProcAddress("gl" #N)); ok = ok && g1.N;
#else
#define B3_LOAD(T, N) gl.N = reinterpret_cast<T>(SDL_GL_GetProcAddress(#N)); ok = ok && gl.N;
#define B3_LOAD1(N) g1.N = reinterpret_cast<PFN_gl##N>(SDL_GL_GetProcAddress("gl" #N)); ok = ok && g1.N;
#endif
    B3_GL_FUNCS(B3_LOAD)
    B3_GL_QFUNCS(B3_LOAD)
#undef B3_LOAD
    B3_LOAD1(GetString)
    B3_LOAD1(Clear) B3_LOAD1(ClearColor) B3_LOAD1(Viewport) B3_LOAD1(Enable) B3_LOAD1(Disable) B3_LOAD1(IsEnabled) B3_LOAD1(DepthFunc)
    B3_LOAD1(DepthMask) B3_LOAD1(ColorMask) B3_LOAD1(GetIntegerv) B3_LOAD1(GetFloatv) B3_LOAD1(GetBooleanv) B3_LOAD1(BindTexture)
    B3_LOAD1(GenTextures) B3_LOAD1(DeleteTextures) B3_LOAD1(TexImage2D) B3_LOAD1(TexParameteri) B3_LOAD1(DrawElements)
    B3_LOAD1(DrawArrays) B3_LOAD1(Scissor) B3_LOAD1(BlendFunc) B3_LOAD1(PixelStorei)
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
#ifdef MVR_B3_GLES
const char* kHeader = "#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\n#define B3_VERTEX_ID gl_VertexID\n#define B3_LOC(n)\n";  // GLES 3.0
#else
const char* kHeader = "#version 330 core\n#define B3_VERTEX_ID gl_VertexID\n#define B3_LOC(n)\n";  // GL 3.3: no location on stage varyings
#endif

const char* kCommon = R"(
layout(std140) uniform Frame {            // once per frame: camera + the course palette
    mat4 uVP;
    vec4 uCam;                            // xyz, w strength of the shine
    vec4 uHemiSky;                        // rgb, intensity in w
    vec4 uHemiGnd;
    vec4 uLDir[4];                        // direction towards the light
    vec4 uLCol[4];                        // rgb, intensity in w
    vec4 uRim;                            // rgb, DV intensity in w
    vec4 uMisc;                           // x rim power, y exposure, z 1: N64 world, w 1: the haze is the sky behind the piece
    vec4 uAO;                             // shadow colour rgb
    vec4 uFogCol;                         // rgb
    vec4 uFog;                            // x start, y end, z damp, w max alpha
    vec4 uSkyTop; vec4 uSkyMid; vec4 uSkyLow;   // rgb; top.w / mid.w: how much of the gradient runs across / down the screen
    vec4 uGA;                             // colour grade: x saturation, y contrast, z lift, w sky saturation
    vec4 uGB;                             // rgb tint (multiplies the lit colour before the tone map), w sky gain
    vec4 uGC;                             // rgb fog tint target, w fog tint mix
    vec4 uGD;                             // post: x bloom intensity, y bloom threshold, z DOF blur starts at this distance, w DOF ramp length
    vec4 uGE;                             // post: x DOF max blur, y near plane, z far plane, w 1: flat layers (no perspective)
    vec4 uCloud[4];                       // the palette's CloudLight: sky fill, ground fill, lamp direction, lamp colour; w: haze colour r, g, b, exposure (0: none)
    vec4 uSkyGrid[288];                   // the course's own sky, 24 x 12 colours as seen on screen, top row first (used when uHemiGnd.w is above 0.5; w - 1 is then the brightness curve, see tone)
    vec4 uBake;                           // baking flat layers (B3Bake): x scale, y offset of the sky height behind a piece, z 1: no gap fill
};
vec3 skyColour(vec2 uv) {                 // the sky at a place on the screen (uv: 0, 0 = bottom left)
    if (uHemiGnd.w > 0.5) {
        vec2 g = clamp(vec2(uv.x, 1.0 - uv.y), 0.0, 1.0) * vec2(23.0, 11.0);
        ivec2 i = min(ivec2(g), ivec2(22, 10));
        vec2 f = g - vec2(i);
        int k = i.y * 24 + i.x;
        return mix(mix(uSkyGrid[k].rgb, uSkyGrid[k + 1].rgb, f.x), mix(uSkyGrid[k + 24].rgb, uSkyGrid[k + 25].rgb, f.x), f.y);
    }
    float y = clamp(uv.x * uSkyTop.w + (1.0 - uv.y) * uSkyMid.w, 0.0, 1.0);
    vec3 c = y < 0.5 ? mix(uSkyTop.rgb, uSkyMid.rgb, y * 2.0) : mix(uSkyMid.rgb, uSkyLow.rgb, (y - 0.5) * 2.0);
    return mix(vec3(dot(c, vec3(0.299, 0.587, 0.114))), c, uGA.w) * uGB.w * uGB.rgb;
}
layout(std140) uniform Draw {             // per mesh instance
    mat4 uM;                              // rotation * scale (3x3 in the corner)
    mat4 uNM;                             // normal matrix
    vec4 uT;                              // translation xyz
    vec4 uScroll;                         // uv scroll xy, emission intensity z, alpha-test level w
    ivec4 uFlags;                         // x has normal map, y has emission map, z 1 cloud / 2 - 4 light (lightKind + 1), w 1 cut-out + 2 the main lamp does not reach it
    vec4 uMat;                            // x self-lit picture's gain (0: lit), y wind strength, z has a roughness / metal / shade map, w seconds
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
    if (uMat.y != 0.0) {                  // wind: leaves and flowers sway by their material's own strength, a wave running through the field
        float ph = uMat.w * 1.7 + w.x * 0.45 + w.y * 0.6;
        w.xy += vec2(sin(ph) + 0.35 * sin(ph * 2.7 + w.x), 0.3 * cos(ph * 1.3)) * 0.05 * uMat.y;
    }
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
uniform sampler2D uAlb; uniform sampler2D uNrm; uniform sampler2D uEmi; uniform sampler2D uMix;
layout(location=0) out vec4 oCol;
vec3 skyBehind() {                                  // the sky pass's colour at this place (same as kSkyFrag)
    vec4 p = uVP * vec4(vW, 1.0);
    vec2 at = p.xy / p.w * 0.5 + 0.5;
    if (uBake.x > 0.0) at = vec2(0.5, at.y * uBake.x + uBake.y);
    return skyColour(clamp(at, 0.0, 1.0));
}
// light to screen: worlds with their own sky use the curve that sky was fitted with, 1 - exp(-k x); the two measured worlds keep theirs
vec3 aces(vec3 x) { if (uHemiGnd.w > 1.0) return 1.0 - exp(-max(x, vec3(0.0)) * (uHemiGnd.w - 1.0)); return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0); }
void main() {
    vec4 tex = texture(uAlb, vUv);
    float a = tex.a;
    if (uMisc.z > 0.5) {                            // N64 world: texture x shade, 1-bit cut-outs, no lights / grade / fog of ours
        if (uFlags.z == 1) { a *= vCol.a; oCol = vec4(tex.rgb * vCol.rgb * a, a); return; }
        if ((uFlags.w & 1) == 1 && a < 0.5) discard;
        oCol = vec4(tex.rgb * vCol.rgb, 1.0);
        return;
    }
    float dist = uGE.w > 0.5 ? uCam.z - vW.z : length(vW - uCam.xyz);
    float f = clamp((dist - uFog.x) / max(uFog.y - uFog.x, 1.0), 0.0, 1.0);
    f = (uGE.w > 0.5 && uFog.z > 0.0 ? 1.0 - pow(1.0 - f, uFog.z) : pow(f, abs(uFog.z))) * uFog.w;   // a high Damp = thick early (GUESS; fits the rock world's capture)
    if (uFlags.z >= 2) {                            // light (lightKind): black adds nothing; the haze thins it out instead of tinting it
        vec3 s = uFlags.z == 2 ? tex.rgb : uFlags.z == 4 ? tex.rgb * vCol.rgb : tex.rgb * texture(uEmi, vUv).rgb;
        s *= uSkyLow.w;
        if (uFlags.z == 4) s *= 3.14;               // stored brightness against lights whose diffuse part the game divides by pi (GUESS; fits the rock world's streaks)
        oCol = vec4(pow(aces(s * uScroll.z * uMisc.y), vec3(1.0 / 2.2)) * (1.0 - f), 0.0);
        return;
    }
    if ((uFlags.w & 1) == 1) {                            // cut-out: the edge sits at the material's own alpha-test level, one pixel wide
        if (uScroll.w > 0.0) a = clamp((a - uScroll.w) / max(fwidth(a), 0.0001) + 0.5, 0.0, 1.0);
        if (a < 0.02) discard;
    }
    vec3 N = normalize(vN);
    vec3 V = uGE.w > 0.5 ? vec3(0.0, 0.0, 1.0) : normalize(uCam.xyz - vW);
    if (!gl_FrontFacing) N = -N;
    vec3 N0 = N;                                    // the piece's own facing, before its relief map
    if (uFlags.x == 1) {
        vec3 tn = vec3(texture(uNrm, vUv).xy * 2.0 - 1.0, 0.0);
        tn.z = sqrt(max(1.0 - dot(tn.xy, tn.xy), 0.0));       // the maps hold x and y only (blue is always 255): z follows from them
        vec3 T = normalize(vT.xyz - N * dot(vT.xyz, N));
        vec3 B = cross(N, T) * vT.w;
        N = normalize(mat3(T, B, N) * vec3(tn.xy, max(tn.z, 0.05)));
    }
    vec3 col;
    if (uFlags.z == 1) a *= vCol.a;
    if (uFlags.z == 1 && uMisc.w > 0.5) {               // cloud in a sky-coloured haze: white where lit, the sky's blue in its folds, whiter with distance
        float t = uFlags.x == 1 ? clamp(0.8 + 0.75 * dot(N - N0, uLDir[0].xyz), 0.0, 1.0) : 1.0;
        vec3 cl = mix(skyBehind() * 1.08, vec3(0.96, 0.98, 1.0), t);
        if (uCloud[3].w > 0.0 && uFlags.x == 1) {       // the course's own cloud light: a blue fill, a lamp, a thin bright edge
            // every cloud here has the same material and samples the sky behind it: clear sky-cyan where the lamp does not reach, white where it
            // does (its direction from the palette, turned a little to the right; fitted on a real shot of 1-1: GUESS)
            float lamp = max(dot(N, normalize(uCloud[2].xyz + vec3(0.45, 0.0, -0.2))), 0.0);
            vec3 fill = normalize(mix(uCloud[1].rgb, uCloud[0].rgb, 0.5 + 0.5 * N.y));
            vec3 glass = mix(skyBehind(), pow(fill, vec3(0.25)) * vec3(1.05, 1.08, 0.98), 0.45);
            cl = mix(glass, vec3(1.0, 1.0, 0.98), clamp(lamp * lamp * lamp * uCloud[3].w * 5.0, 0.0, 1.0));
            cl = mix(cl, vec3(1.0), 0.45 * smoothstep(0.35, 0.75, 1.0 - dot(N, N0)));
        }
        oCol = vec4(mix(cl, vec3(1.0), 0.3 * f), a);
        return;
    }
    if (uFlags.z == 1) {
        vec3 lit = pow(vCol.rgb, vec3(2.2));            // CloudLight look baked by the converter (white tops, blue-grey undersides)
        if (uFlags.x == 1) {                           // a flat card with a relief map: the same look per pixel, lit from the main light's side
            float t = clamp(0.68 + 0.75 * dot(N - N0, uLDir[0].xyz), 0.0, 1.0);   // against the card's flat face: a light from the front does not burn it out
            lit = mix(pow(vec3(0.69, 0.77, 0.90), vec3(2.2)), vec3(1.1), t);
        }
        col = lit * tex.rgb;
        col = pow(col, vec3(1.0 / 2.2));
    } else if (uMat.x > 0.0) {                         // a self-lit picture (far castle, mountains): no light, edge light or shade of ours on it;
        col = pow(aces(tex.rgb * uMat.x * 3.14 * uMisc.y * uGB.rgb), vec3(1.0 / 2.2));   // 3.14: against lights whose diffuse part is divided by pi
    } else {
        float h = 0.5 + 0.5 * N.y;
        vec3 irr = mix(uHemiGnd.rgb, uHemiSky.rgb, h) * uHemiSky.w;
        float lamp = uFlags.w > 1 ? 0.0 : 1.0;                  // the material switches the main lamp off (Castle's gate)
        for (int i = 0; i < 4; ++i) irr += (i == 0 ? lamp : 1.0) * uLCol[i].rgb * uLCol[i].w * max(dot(N, uLDir[i].xyz), 0.0);
        float ex = uMisc.y;
        vec3 mx = uMat.z > 0.5 ? texture(uMix, vUv).rgb : vec3(1.0, 0.0, 1.0);   // roughness, metal, shade in the folds
        mx.z = mix(1.0, mx.z, 0.6);                            // the shade map darkens the fill light, less the sun
        vec3 c = tex.rgb * irr * ex * uGB.rgb * mx.z * (1.0 - mx.y);
        if (uMat.z > 0.5) {                                    // shine (standard GGX): the sun's highlight + the sky mirrored at grazing angles
            float r = clamp(mx.x, 0.08, 1.0), nv = clamp(dot(N, V), 0.02, 1.0);
            vec3 f0 = mix(vec3(0.04), tex.rgb, mx.y), L = uLDir[0].xyz, H = normalize(L + V);
            float nl = max(dot(N, L), 0.0), nh = max(dot(N, H), 0.0), lh = max(dot(L, H), 0.05), a2 = r * r * r * r;
            float d = nh * nh * (a2 - 1.0) + 1.0;
            vec3 fr = f0 + (1.0 - f0) * pow(1.0 - lh, 5.0);
            c += fr * (a2 / (d * d) * 0.25 / (lh * lh * (r + 0.5)) * nl) * uLCol[0].rgb * uLCol[0].w * ex * mx.z * uCam.w * lamp;
            vec3 fe = f0 + (max(vec3(1.0 - r), f0) - f0) * pow(1.0 - nv, 5.0);
            c += fe * pow(skyBehind(), vec3(2.2)) * mx.z * 0.5 * uCam.w;
        }
        float rim = pow(1.0 - clamp(dot(N, V), 0.0, 1.0), uMisc.x) * uRim.w;
        c += uRim.rgb * rim * ex;                              // edge light lies on top of the surface, in its own colour
        if (uFlags.y == 1) c += tex.rgb * texture(uEmi, vUv).rgb * uScroll.z * 3.0;   // the emission map brightens its own albedo, in the map's own colours
        c = mix(uAO.rgb * tex.rgb, c, clamp(length(c) * 4.0, 0.0, 1.0));   // the shadow colour tints the darkest parts (the picture stays: Sewer's bricks were flat green)
        col = pow(aces(c), vec3(1.0 / 2.2));
    }
    float luma = dot(col, vec3(0.299, 0.587, 0.114));
    col = mix(vec3(luma), col, uGA.x);                     // saturation
    col = (col - 0.5) * uGA.y + 0.5 + uGA.z;               // contrast around mid grey, black lift
    vec3 haze = mix(uFogCol.rgb, uGC.rgb, uGC.w);
    if (uMisc.w > 0.5) {                                   // the palette's SkyColorRatio 1: the sky's own colour at this place, times the haze colour;
        // (w of the first three: haze r, g, b as seen on screen; uAO.w, the palette's LightenRatio, of it never darkens)
        haze = min(skyBehind() * vec3(uCloud[0].w, uCloud[1].w, uCloud[2].w), vec3(1.0));
        if (uGC.w > 0.0) {                                 // the haze measured at two heights: the horizon's colour low, the sky's higher up
            vec4 p = uVP * vec4(vW, 1.0);
            float up = p.y / p.w * 0.5 + 0.5;
            if (uBake.x > 0.0) up = up * uBake.x + uBake.y;
            haze = mix(haze, mix(uFogCol.rgb, uGC.rgb, smoothstep(0.30, 0.72, up)), uGC.w);
        }
        haze = mix(haze, max(haze, col), uAO.w);
    }
    col = mix(col, haze, f);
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
    oCol = vec4(skyColour(vP), 1.0);
}
)";

// Post pass (half-res, cheap): 4 separable 9-tap gaussian passes on a half-size copy; the composite mixes the blurred picture over the
// sharp one by linear depth (soft DOF: only the far layers soften, like Wonder's backgrounds) and adds the bright part of the blur as bloom.
const char* kBlurFrag = R"(
B3_LOC(0) in vec2 vP;
uniform sampler2D uSrc;
uniform vec2 uDir;                                    // one tap step in uv units
layout(location=0) out vec4 oCol;
void main() {
    vec3 c = texture(uSrc, vP).rgb * 0.2270270270;
    c += (texture(uSrc, vP + uDir * 1.3846153846).rgb + texture(uSrc, vP - uDir * 1.3846153846).rgb) * 0.3162162162;
    c += (texture(uSrc, vP + uDir * 3.2307692308).rgb + texture(uSrc, vP - uDir * 3.2307692308).rgb) * 0.0702702703;
    oCol = vec4(c, 1.0);
}
)";
// Ours (Anthony, b6: "no gap ... make sure that they touch the bottom"). A world whose nearest ground ends above the screen bottom
// (Autumn: the sand floor starts at z -171; GhostHouse) left a flat strip of bare sky between it and the level's ground tiles.
// kQFrag (one row, one texel per screen column) finds, from the screen bottom up, the first drawn piece within kGap of the bottom
// and how much drawn picture is above that edge. kCompFrag fills a column only when the gap is a strip (kStripTaps columns across
// the screen all end at nearly the same height, kFlat): the floor's own picture just above its soft (blurred) edge is mirrored back
// and forth down to the bottom, so the floor reaches behind the tiles at every camera height and window size. Columns drawn down to
// the bottom, ragged silhouettes (Castle battlements) and pieces floating higher than kGap (AirShip) keep exactly their pixels.
const char* kGapLib = R"(
uniform sampler2D uScene; uniform sampler2D uDepth;
const float kGap = 0.25, kEdge = 0.025, kBand = 0.04;  // in screen heights: search range, soft-edge margin (past the DOF blur), mirrored band
const float kFlat = 0.03;                              // strip test: the edge heights across the screen differ by less than this
const float kBandTop = 0.10;                           // the top fill's mirrored band (kQFrag row 1, kCompFrag)
vec3 skyAt(vec2 uv) {                                 // the sky pass's colour at uv (same formula as kSkyFrag)
    return clamp(skyColour(uv), 0.0, 1.0);
}
bool covered(vec2 uv) {                               // a piece is drawn here (opaque: depth; clouds: the colour is not the sky's)
    if (texture(uDepth, uv).r < 0.99999) return true;
    vec3 d = abs(texture(uScene, uv).rgb - skyAt(uv));
    return max(d.r, max(d.g, d.b)) > 0.02;
}
)";
// Ours (Anthony, b6: GhostHouse "a light blue-grey sky strip across the top", rule: no gaps, backgrounds reach the edges). The same
// test from the screen TOP down (kQFrag's second row): a back wall that ends below the screen top (GhostHouse at the lowest camera:
// the top ~17 %) leaves bare sky above it. kCompFrag fills those columns with the wall's own picture just below its soft top edge,
// mirrored up to the screen top (kBandTop, wider than the floor's band: a wall reads better than a thin repeated strip). Columns
// drawn up to the top (GhostHouse's pillar) keep their pixels and do not break the strip test; a sky with no edge within kGap of
// the top (every outdoor world) or a ragged skyline leaves the sky as it is.
const char* kQFrag = R"(
B3_LOC(0) in vec2 vP;
layout(location=0) out vec4 oCol;
void main() {                                         // r: edge height / kGap, g: 1 = a gap with an edge, b: band / kBand
    float x = vP.x;
    oCol = vec4(0.0);
    if (gl_FragCoord.y >= 1.0) {                      // row 1: the screen top (a: 1 = drawn up to the top, no gap)
        float top = 1.0 - 0.5 / float(textureSize(uScene, 0).y);
        if (covered(vec2(x, top))) { oCol = vec4(0.0, 0.0, 0.0, 1.0); return; }
        float qt = -1.0;
        for (int i = 1; i <= 64; ++i) {
            float d = kGap * float(i) / 64.0;
            if (covered(vec2(x, 1.0 - d))) { qt = d; break; }
        }
        if (qt < 0.0) return;
        float et = qt + kEdge, bandT = 0.0;
        for (int i = 1; i <= 16; ++i) {
            float d = et + kBandTop * float(i) / 16.0;
            if (!covered(vec2(x, 1.0 - d))) break;
            bandT = d - et;
        }
        oCol = vec4(qt / kGap, 1.0, bandT / kBandTop, 0.0);
        return;
    }
    if (covered(vec2(x, 0.5 / float(textureSize(uScene, 0).y)))) return;
    float q = -1.0;
    for (int i = 1; i <= 64; ++i) {
        float y = kGap * float(i) / 64.0;
        if (covered(vec2(x, y))) { q = y; break; }
    }
    if (q < 0.0) return;
    float e = q + kEdge, band = 0.0;
    for (int i = 1; i <= 8; ++i) {
        float y = e + kBand * float(i) / 8.0;
        if (!covered(vec2(x, y))) break;
        band = y - e;
    }
    oCol = vec4(q / kGap, 1.0, band / kBand, 1.0);
}
)";
const char* kCompFrag = R"(
B3_LOC(0) in vec2 vP;
uniform sampler2D uBlur; uniform sampler2D uQ;
layout(location=0) out vec4 oCol;
vec3 shade(vec2 uv) {
    vec3 sc = texture(uScene, uv).rgb;
    float zn = texture(uDepth, uv).r * 2.0 - 1.0;
    float vz = 2.0 * uGE.y * uGE.z / (uGE.z + uGE.y - zn * (uGE.z - uGE.y));   // linear view depth
    vec3 bl = texture(uBlur, uv).rgb;
    float coc = clamp((vz - uGD.z) / max(uGD.w, 1.0), 0.0, 1.0) * uGE.x;
    vec3 c = mix(sc, bl, coc);
    c += max(bl - vec3(uGD.y), vec3(0.0)) * uGD.x;                           // bloom: the bright part of the blur, added back
    return c;
}
vec4 colQ(float x, int row) {                         // kQFrag's result for the column at uv.x x (row 0 bottom, 1 top)
    int n = textureSize(uQ, 0).x;
    return texelFetch(uQ, ivec2(clamp(int(x * float(n)), 0, n - 1), row), 0);
}
vec4 colQ(float x) { return colQ(x, 0); }
void main() {
    vec2 uv = vP;                                     // vP.y 0 = screen bottom
    if (uBake.x > 0.0) { oCol = vec4(shade(uv), 1.0); return; }
    if (uv.y > 1.0 - (kGap + kEdge)) {                // the top: a wall ending below the screen top, mirrored up (kQFrag row 1)
        vec4 T = colQ(uv.x, 1);
        float q = T.r * kGap, e = q + kEdge, d0 = 1.0 - uv.y;
        if (T.g > 0.5 && d0 < e) {
            bool strip = true;                        // every tap either reaches the top or has its edge at nearly this height,
            int edges = 0;                            // and at least 3 of the 9 taps really show that edge (a wall, not one hole)
            for (int i = 0; i <= 8; ++i) {
                vec4 o = colQ((float(i) + 0.5) / 9.0, 1);
                if (o.a > 0.5) continue;
                if (o.g < 0.5 || abs(o.r * kGap - q) > kFlat) { strip = false; break; }
                ++edges;
            }
            if (strip && edges >= 3) {
                float band = T.b * kBandTop;
                float d = e - d0;
                float t = band > 0.0 ? mod(d, 2.0 * band) : 0.0;
                uv.y = 1.0 - (e + (t < band ? t : 2.0 * band - t));
            }
        }
    }
    if (uv.y < kGap + kEdge) {
        vec4 Q = colQ(uv.x);
        float q = Q.r * kGap, e = q + kEdge;
        if (Q.g > 0.5 && uv.y < e) {
            bool strip = true;                        // a strip, not a ragged silhouette: every tap across the screen has a gap
            for (int i = 0; i <= 8; ++i) {           // whose edge sits at nearly the same height
                vec4 o = colQ((float(i) + 0.5) / 9.0);
                if (o.g < 0.5 || abs(o.r * kGap - q) > kFlat) { strip = false; break; }
            }
            if (strip) {                              // the floor's own picture above the edge, mirrored back and forth (no seams,
                float band = Q.b * kBand;             // no streaks); a floor thinner than that: its edge row, stretched
                float d = e - uv.y;
                float t = band > 0.0 ? mod(d, 2.0 * band) : 0.0;
                uv.y = e + (t < band ? t : 2.0 * band - t);
            }
        }
    }
    oCol = vec4(shade(uv), 1.0);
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
    if (!v || !f) {
        if (v) gl.glDeleteShader(v);
        if (f) gl.glDeleteShader(f);
        return 0;
    }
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
        scissor = g1.IsEnabled(GL_SCISSOR_TEST); msaa = multisampleOn(); a2c = g1.IsEnabled(GL_SAMPLE_ALPHA_TO_COVERAGE);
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
        setMultisample(msaa); set(GL_SAMPLE_ALPHA_TO_COVERAGE, a2c);
        g1.ColorMask(cmask[0], cmask[1], cmask[2], cmask[3]);
        g1.DepthMask(dmask);
        g1.ClearColor(clear[0], clear[1], clear[2], clear[3]);
    }
};

// Per-world colour grade (step 1 of the colour pass): the palette gives the lights / fog / sky, this table is the by-eye match to
// Wonder's tone map + post grade (GUESS values, tuned against reference frames at our framing). The scene file's own fog distances and
// colours are used as stored; only worlds that were matched to a real frame have a tint here.
struct Grade {
    float bloom = 1.f, dofMax = 0.f, dofStart = 170.f, dofRange = 200.f;  // post pass: bloom strength (x the palette's), far-layer blur (off: in real footage the far layers are sharp)
    float exposure = 0.2f, sat = 1.f, contrast = 1.f, lift = 0.f, fogScale = 1.f, skySat = 1.f, skyGain = 1.f, fogMix = 0.f;
    float tint[3] = {1, 1, 1}, fogTint[3] = {1, 1, 1};
    float light = 1.f;                                                  // strength of the light pieces (sun streaks)
    float hazeLow[3] = {0.f, 0.f, 0.f};                                 // hazeSky with fogMix: the haze at the horizon (fogTint: higher up)
    float cloud = 0.27f;                                                // exposure of the course's own cloud light (0.85 albedo / pi)
    bool hazeSky = false;                                               // the haze takes the sky's colour behind each piece
    float fogPow = 0.f;                                                 // haze curve (0: the file's Damp; below 0: thin early, the game's own way)
    float fogCam = 0.f;                                                 // the haze is measured from a camera this far in front of the level (0: the file's)
    float tone = 1.8f;                                                  // brightness curve 1 - exp(-tone x) of worlds with their own sky (0: the old one)
    float lampPow = 1.f;                                                // the lamps' colours to this power
    float shine = 1.f;                                                  // strength of the highlights and the sky mirror
    float sky[9] = {}, skyAcross = 0.f, skyDown = 1.f;                  // measured sky stops, top / mid / low rgb (all 0: the file's), gradient direction
};

Grade gradeFor(const std::string& theme) {
    Grade g;
    g.exposure = 0.22f;  // all worlds: palette light -> our tone map
    if (theme == "Mushroom") {  // reference: Course046 thumbnail. Pale pink cream: pinker + paler fog, lower contrast, lighter sky
        g.exposure = 0.24f; g.sat = 0.85f; g.contrast = 0.92f; g.lift = 0.05f; g.skyGain = 1.04f; g.fogMix = 0.7f;
        g.tint[0] = 1.f; g.tint[1] = 0.93f; g.tint[2] = 1.02f; g.fogTint[0] = 0.95f; g.fogTint[1] = 0.82f; g.fogTint[2] = 0.86f;
    } else if (theme == "Autumn") {
        // measured on Anthony's own capture of a course in this scenery (16 frames, sky sampled between the streaks): the sky runs from
        // deep blue at the top left to white towards the sun at the right; rocks and sand stand in about 0.35 - 0.4 haze
        // (least-squares fits: sky to 9 / 255 on average, rock colours to 1 / 255)
        g.exposure = 0.2f; g.tint[0] = 1.193f; g.tint[1] = 0.858f; g.tint[2] = 1.899f; g.contrast = 1.06f; g.lift = 0.03f;
        g.skyAcross = 0.987f; g.skyDown = 0.642f;
        const float k[9] = {0.019f, 0.536f, 0.926f, 0.644f, 0.855f, 0.963f, 0.928f, 0.958f, 0.982f};
        std::copy(std::begin(k), std::end(k), std::begin(g.sky));
    } else if (theme == "Overworld") {
        // measured on a real screenshot of 1-1's start against ours at the same place: sky to 6 / 255, then light (the flower statue) and haze
        g.exposure = 0.21f; g.tint[0] = 1.11f; g.tint[1] = 1.087f; g.tint[2] = 1.19f; g.sat = 1.12f; g.contrast = 0.745f; g.lift = 0.12f;
        g.skyAcross = 1.f; g.skyDown = 0.f; g.hazeSky = true; g.fogPow = 1.84f; g.fogScale = 1.02f; g.light = 1.68f;
        // haze solved per area from that shot: cyan at the horizon (the palette's own Horizon colour is 0.41, 0.84, 1), lavender higher up
        g.fogMix = 1.f; g.hazeLow[0] = 0.3f; g.hazeLow[1] = 0.83f; g.hazeLow[2] = 0.95f; g.fogTint[0] = 0.88f; g.fogTint[1] = 0.86f; g.fogTint[2] = 1.f;
        const float k[9] = {0.326f, 0.582f, 0.959f, 0.454f, 0.717f, 0.951f, 0.945f, 0.94f, 0.975f};
        std::copy(std::begin(k), std::end(k), std::begin(g.sky));
    }
    else if (theme == "Snow" || theme == "IceCave" || theme == "Desert") g.fogCam = 80.f;  // by eye against these courses' own pictures (GUESS)
    // dev tuning: MVR_B3_GRADE="exp=0.2,sat=1,con=1,lift=0,fogs=0.65,ssat=1,sgain=1,fm=0,tr=1,tg=1,tb=1,fr=1,fg=1,fb=1"
    if (const char* e = std::getenv("MVR_B3_GRADE")) {
        std::string s = e;
        size_t i = 0;
        while (i < s.size()) {
            size_t j = s.find(',', i);
            if (j == std::string::npos) j = s.size();
            const std::string kv = s.substr(i, j - i);
            const size_t q = kv.find('=');
            if (q != std::string::npos) {
                const std::string k = kv.substr(0, q);
                const float v = static_cast<float>(std::atof(kv.c_str() + q + 1));
                if (k == "exp") g.exposure = v; else if (k == "sat") g.sat = v; else if (k == "con") g.contrast = v; else if (k == "lift") g.lift = v;
                else if (k == "fogs") g.fogScale = v; else if (k == "ssat") g.skySat = v; else if (k == "sgain") g.skyGain = v; else if (k == "fm") g.fogMix = v; else if (k == "fp") g.fogPow = v; else if (k == "li") g.light = v; else if (k == "cl") g.cloud = v;
                else if (k == "lr") g.hazeLow[0] = v; else if (k == "lg") g.hazeLow[1] = v; else if (k == "lb") g.hazeLow[2] = v;
                else if (k == "hs") g.hazeSky = v > 0; else if (k == "fd") g.fogCam = v; else if (k == "tc") g.tone = v; else if (k == "lp") g.lampPow = v; else if (k == "sh") g.shine = v;
                else if (k == "tr") g.tint[0] = v; else if (k == "tg") g.tint[1] = v; else if (k == "tb") g.tint[2] = v;
                else if (k == "bloom") g.bloom = v; else if (k == "dof") g.dofMax = v; else if (k == "dofs") g.dofStart = v; else if (k == "dofr") g.dofRange = v;
                else if (k == "fr") g.fogTint[0] = v; else if (k == "fg") g.fogTint[1] = v; else if (k == "fb") g.fogTint[2] = v;
            }
            i = j + 1;
        }
    }
    return g;
}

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

// A piece that is light, not a surface: the scene file has no flag for it, but its pictures say so. Drawn as a surface its black
// parts are solid (Forest / Underwater beams as grey slabs, SkyLand's stars as squares).
//   1: the picture is a pure black-to-white mask without relief or glow map (beams, light through water)
//   2: a flat card of one plain colour whose glow map fades to black at its border (stars, aurora)
//   3: newer files say it themselves (flag 256): the vertex colour is the piece's own fade towards its ends
int lightKind(const Scene3D& s, const B3Mesh& m) {
    if (m.flags & 256) return 3;
    auto pic = [&](int i) { return i >= 0 && i < static_cast<int>(s.raw.size()) && !s.raw[static_cast<size_t>(i)].rgba.empty() ? &s.raw[static_cast<size_t>(i)] : nullptr; };
    const B3RawTex* t = pic(m.tex);
    if (!t || (m.flags & 5) || m.texN >= 0) return 0;  // cut-outs, clouds and pieces with relief are surfaces
    int lo[3] = {255, 255, 255}, hi[3] = {0, 0, 0}, chroma = 0;
    for (size_t p = 0; p + 3 < t->rgba.size(); p += 4) {
        const int c[3] = {t->rgba[p], t->rgba[p + 1], t->rgba[p + 2]};
        for (int k = 0; k < 3; ++k) { lo[k] = std::min(lo[k], c[k]); hi[k] = std::max(hi[k], c[k]); }
        chroma = std::max(chroma, std::max({c[0], c[1], c[2]}) - std::min({c[0], c[1], c[2]}));
    }
    if (m.texE < 0) return chroma <= 2 && lo[0] <= 8 && hi[0] >= 240 ? 1 : 0;
    const B3RawTex* e = pic(m.texE);
    if (!e || hi[0] - lo[0] > 2 || hi[1] - lo[1] > 2 || hi[2] - lo[2] > 2) return 0;
    long sum = 0, n = 0;
    for (int y = 0; y < e->h; ++y)
        for (int x = 0; x < e->w; ++x) {
            if (x && y && x != e->w - 1 && y != e->h - 1) continue;
            const uint8_t* q = &e->rgba[(static_cast<size_t>(y) * static_cast<size_t>(e->w) + static_cast<size_t>(x)) * 4];
            sum += q[0] + q[1] + q[2];
            n += 3;
        }
    return n && sum / n <= 16 ? 2 : 0;
}

}  // namespace

struct B3GlMesh {
    GLuint vao = 0, vbo = 0, ibo = 0;
    GLsizei count = 0;
    int light = 0;  // lightKind
};

struct B3Gl {
    GLuint prog = 0, skyProg = 0, skyVao = 0;
    GLuint blurProg = 0, compProg = 0, texScene = 0, texDepth = 0, fboScene = 0, texA = 0, texB = 0, fboA = 0, fboB = 0;
    GLint uSrc = -1, uDir = -1, uScene = -1, uDepth = -1, uBlur = -1;
    GLuint qProg = 0, texQ = 0, fboQ = 0;        // gap pass (kQFrag): one texel per screen column, row 0 floor, row 1 top
    GLint uQScene = -1, uQDepth = -1, uQ = -1;
    bool post = true;
    GLuint query[2] = {0, 0};      // GPU time of the whole 3D pass (GL_TIME_ELAPSED), read one frame late so it never stalls
    bool queryBusy[2] = {false, false};
    int queryIdx = 0;
    double gpuMs = 0;              // smoothed
    bool half = false;             // b3glSetHalf
    float bloomThr = 0.6f, bloomI = 0.f;
    std::vector<B3GlMesh> meshes;
    std::vector<GLuint> tex;
    GLuint blockVao = 0, blockVbo = 0;           // the level's ground and blocks (N64 worlds), refilled every frame
    GLuint fboMs = 0, rboColor = 0, rboDepth = 0, fboRes = 0;
    int w = 0, h = 0, samples = 4;
    SDL_Texture* target = nullptr;
    GLuint targetId = 0;
    GLuint uboFrame = 0, uboDraw = 0;
    GLint uAlb = -1, uNrm = -1, uEmi = -1, uMix = -1;
    Grade grade;
    std::vector<float> sky;                                             // the course's own sky (24 x 12 rgb; empty: a file without one)
};

double b3glGpuMs(const B3Gl* g) { return g ? g->gpuMs : 0.0; }
void b3glSetHalf(B3Gl* g, bool on) {
    if (!g) return;
    g->half = on;
    g->gpuMs = 0;
}

bool b3glSupported(SDL_Renderer* r) {
    SDL_RendererInfo ri;
#ifdef MVR_B3_GLES
    const char* want = "opengles2";
#else
    const char* want = "opengl";
#endif
    if (!r || SDL_GetRendererInfo(r, &ri) != 0 || std::strcmp(ri.name, want) != 0) return false;
    if (std::getenv("MVR_B3_CPU")) return false;
    if (!loadGl()) return false;
#ifdef MVR_B3_GLES
    // SDL's ES renderer asks for a 2.0 context; most Android drivers hand back 3.x for that. Anything below 3.0: CPU path.
    const char* ver = reinterpret_cast<const char*>(g1.GetString(GL_VERSION));
    int major = 0, minor = 0;
    if (!ver || std::sscanf(ver, "OpenGL ES %d.%d", &major, &minor) < 1 || major < 3) {
        SDL_Log("Backdrop3D GL: ES context '%s' is below 3.0, CPU path", ver ? ver : "?");
        return false;
    }
#endif
    return true;
}

B3Gl* b3glCreate(SDL_Renderer* r, const Scene3D& scene) {
    if (!b3glSupported(r)) return nullptr;
    SDL_RenderFlush(r);
    SavedState st;
    st.save();
    auto* g = new B3Gl();
    g->prog = program(kVert, kFrag);
    g->skyProg = program(kSkyVert, kSkyFrag);
    g->blurProg = program(kSkyVert, kBlurFrag);
    g->compProg = program(kSkyVert, (std::string(kGapLib) + kCompFrag).c_str());
    g->qProg = program(kSkyVert, (std::string(kGapLib) + kQFrag).c_str());
    g->post = g->blurProg && g->compProg && g->qProg && !std::getenv("MVR_B3_POST0") && scene.params[40] < 0.5f;   // MVR_B3_POST0=1: no bloom / DOF (compare / fallback)
    if (!g->prog || !g->skyProg) {  // partial failure: free whatever did compile
        for (GLuint pr : {g->prog, g->skyProg, g->blurProg, g->compProg, g->qProg}) if (pr) gl.glDeleteProgram(pr);
        st.restore();
        delete g;
        return nullptr;
    }
    if (g->post) {
        g->uSrc = gl.glGetUniformLocation(g->blurProg, "uSrc");
        g->uDir = gl.glGetUniformLocation(g->blurProg, "uDir");
        g->uScene = gl.glGetUniformLocation(g->compProg, "uScene");
        g->uDepth = gl.glGetUniformLocation(g->compProg, "uDepth");
        g->uBlur = gl.glGetUniformLocation(g->compProg, "uBlur");
        g->uQ = gl.glGetUniformLocation(g->compProg, "uQ");
        gl.glUniformBlockBinding(g->compProg, gl.glGetUniformBlockIndex(g->compProg, "Frame"), 0);
        g->uQScene = gl.glGetUniformLocation(g->qProg, "uScene");
        g->uQDepth = gl.glGetUniformLocation(g->qProg, "uDepth");
        gl.glUniformBlockBinding(g->qProg, gl.glGetUniformBlockIndex(g->qProg, "Frame"), 0);
    }
    gl.glGenVertexArrays(1, &g->skyVao);
    for (GLuint pr : {g->prog, g->skyProg}) {
        gl.glUniformBlockBinding(pr, gl.glGetUniformBlockIndex(pr, "Frame"), 0);
        if (pr == g->prog) gl.glUniformBlockBinding(pr, gl.glGetUniformBlockIndex(pr, "Draw"), 1);
    }
    g->uAlb = gl.glGetUniformLocation(g->prog, "uAlb");
    g->uNrm = gl.glGetUniformLocation(g->prog, "uNrm");
    g->uEmi = gl.glGetUniformLocation(g->prog, "uEmi");
    g->uMix = gl.glGetUniformLocation(g->prog, "uMix");
    gl.glGenBuffers(1, &g->uboFrame);
    gl.glGenBuffers(1, &g->uboDraw);
    g->grade = gradeFor(scene.theme);
    if (const char* e = std::getenv("MVR_B3_EXPOSURE")) g->grade.exposure = static_cast<float>(std::atof(e));
    // textures: albedo / emission are sRGB, normal maps linear.
    // SDL's GL renderer leaves GL_UNPACK_ROW_LENGTH (the last picture it uploaded's width) and GL_UNPACK_ALIGNMENT 1 set: with a
    // stale row length every picture of another width uploads sheared (striped, see-through). Tight rows here; SDL sets its own
    // values again on each of its uploads.
    g1.PixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    g1.PixelStorei(GL_UNPACK_SKIP_ROWS, 0);
    g1.PixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
    g1.PixelStorei(GL_UNPACK_ALIGNMENT, 4);
    const bool aniso = scene.params[40] < 0.5f && SDL_GL_ExtensionSupported("GL_EXT_texture_filter_anisotropic");  // ground seen at a flat angle stays sharp
    for (const B3RawTex& t : scene.raw) {
        if (t.kind == 9) {                                              // not a picture for a piece: the course's own sky
            if (t.rgba.size() == 24 * 12 * 4) for (size_t i = 0; i < t.rgba.size(); ++i) if (i % 4 != 3) g->sky.push_back(static_cast<float>(t.rgba[i]) / 255.f);
            continue;
        }
        GLuint id = 0;
        if (t.w > 0 && t.h > 0) {
            g1.GenTextures(1, &id);
            g1.BindTexture(GL_TEXTURE_2D, id);
            g1.TexImage2D(GL_TEXTURE_2D, 0, t.kind == 1 || scene.params[40] > 0.5f ? GL_RGBA8 : GL_SRGB8_ALPHA8, t.w, t.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, t.rgba.data());
            gl.glGenerateMipmap(GL_TEXTURE_2D);
            g1.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
            g1.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            if (aniso) g1.TexParameteri(GL_TEXTURE_2D, 0x84FE /* GL_TEXTURE_MAX_ANISOTROPY_EXT */, 8);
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
        if (scene.params[40] < 0.5f) gm.light = lightKind(scene, m);  // N64 worlds: their own see-through flags
        g->meshes.push_back(gm);
    }
    GLint ms = 4;
    g1.GetIntegerv(GL_MAX_SAMPLES, &ms);
#ifdef MVR_B3_GLES
    g->samples = std::max(0, std::min(2, ms));  // phones: 2x (fill rate / battery)
#else
    g->samples = std::max(0, std::min(4, ms));
#endif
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
        if (g->blockVao) gl.glDeleteVertexArrays(1, &g->blockVao);
        if (g->blockVbo) gl.glDeleteBuffers(1, &g->blockVbo);
        if (g->uboFrame) gl.glDeleteBuffers(1, &g->uboFrame);
        if (g->uboDraw) gl.glDeleteBuffers(1, &g->uboDraw);
#ifndef MVR_B3_GLES
        if (g->query[0]) gl.glDeleteQueries(2, g->query);   // (every query is ended inside b3glDraw before it returns)
#endif
        if (g->blurProg) gl.glDeleteProgram(g->blurProg);
        if (g->compProg) gl.glDeleteProgram(g->compProg);
        if (g->qProg) gl.glDeleteProgram(g->qProg);
        for (GLuint* f : {&g->fboScene, &g->fboA, &g->fboB, &g->fboQ}) if (*f) gl.glDeleteFramebuffers(1, f);
        for (GLuint* t : {&g->texScene, &g->texDepth, &g->texA, &g->texB, &g->texQ}) if (*t) g1.DeleteTextures(1, t);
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
    if (!a || !b) {
        SDL_Log("Backdrop3D GL: framebuffer incomplete (ms %d, resolve %d): GL path off for this level", a, b);
        g->w = g->h = 0;  // never marked ready; the caller drops the GL path
        return false;
    }
    g->w = w; g->h = h;
    if (g->post) {
        auto mk = [&](GLuint& tex, int tw, int th, bool depth) {
            if (!tex) g1.GenTextures(1, &tex);
            g1.BindTexture(GL_TEXTURE_2D, tex);
            if (depth) g1.TexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, tw, th, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
            else g1.TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, tw, th, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            g1.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, depth ? GL_NEAREST : GL_LINEAR);
            g1.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, depth ? GL_NEAREST : GL_LINEAR);
            g1.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            g1.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        };
        const int hw = std::max(1, w / 2), hh = std::max(1, h / 2);
        mk(g->texScene, w, h, false); mk(g->texDepth, w, h, true); mk(g->texA, hw, hh, false); mk(g->texB, hw, hh, false);
        if (!g->fboScene) { gl.glGenFramebuffers(1, &g->fboScene); gl.glGenFramebuffers(1, &g->fboA); gl.glGenFramebuffers(1, &g->fboB); }
        gl.glBindFramebuffer(GL_FRAMEBUFFER, g->fboScene);
        gl.glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g->texScene, 0);
        gl.glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, g->texDepth, 0);
        const bool c = gl.glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
        gl.glBindFramebuffer(GL_FRAMEBUFFER, g->fboA);
        gl.glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g->texA, 0);
        const bool d = gl.glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
        gl.glBindFramebuffer(GL_FRAMEBUFFER, g->fboB);
        gl.glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g->texB, 0);
        const bool e = gl.glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
        mk(g->texQ, w, 2, false);  // row 0: the floor gap, row 1: the top gap (kQFrag)
        g1.BindTexture(GL_TEXTURE_2D, g->texQ);
        g1.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        g1.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        if (!g->fboQ) gl.glGenFramebuffers(1, &g->fboQ);
        gl.glBindFramebuffer(GL_FRAMEBUFFER, g->fboQ);
        gl.glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g->texQ, 0);
        const bool f = gl.glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
        if (!c || !d || !e || !f) { SDL_Log("Backdrop3D GL: post framebuffers incomplete (%d %d %d %d): bloom / DOF off", c, d, e, f); g->post = false; }
    }
    return true;
}

// The level's ground and blocks (B3Blocks): one buffer a frame, one draw per run.
template <class Bind>
static void drawBlocks(B3Gl* g, const B3Blocks& b, const Bind& bindTex) {
    const GLsizei S = sizeof(B3Vertex);
    if (!g->blockVao) { gl.glGenVertexArrays(1, &g->blockVao); gl.glGenBuffers(1, &g->blockVbo); }
    gl.glBindVertexArray(g->blockVao);
    gl.glBindBuffer(GL_ARRAY_BUFFER, g->blockVbo);
    gl.glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(b.verts.size() * sizeof(B3Vertex)), b.verts.data(), GL_STREAM_DRAW);
    gl.glEnableVertexAttribArray(0); gl.glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, S, reinterpret_cast<void*>(0));
    gl.glEnableVertexAttribArray(1); gl.glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, S, reinterpret_cast<void*>(12));
    gl.glEnableVertexAttribArray(2); gl.glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, S, reinterpret_cast<void*>(24));
    gl.glEnableVertexAttribArray(3); gl.glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, S, reinterpret_cast<void*>(40));
    gl.glEnableVertexAttribArray(4); gl.glVertexAttribPointer(4, 4, GL_UNSIGNED_BYTE, GL_TRUE, S, reinterpret_cast<void*>(48));
    struct DrawUbo { float m[16], nm[16], t[4], scroll[4]; int flags[4]; float mat[4]; } du{};
    for (int c = 0; c < 4; ++c) du.m[c * 5] = du.nm[c * 5] = 1.f;
    du.flags[3] = 1;  // cut-out: a tile's see-through pixels stay open
    gl.glBindBuffer(GL_UNIFORM_BUFFER, g->uboDraw);
    gl.glBufferData(GL_UNIFORM_BUFFER, sizeof du, &du, GL_STREAM_DRAW);
    bindTex(1, -1);
    bindTex(2, -1);
    for (const B3Blocks::Run& run : b.runs) {
        bindTex(0, run.tex);
        if (run.tex >= 0) {
            g1.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
            g1.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        } else if (run.sheet) SDL_GL_BindTexture(run.sheet, nullptr, nullptr);
        g1.DrawArrays(GL_TRIANGLES, static_cast<GLint>(run.first), static_cast<GLsizei>(run.count));
    }
}

SDL_Texture* b3glDraw(B3Gl* g, SDL_Renderer* r, const Scene3D& scene, const B3Camera& cam, double seconds, const B3Blocks* blocks) {
    if (!g) return nullptr;
    const bool n64 = scene.params[40] > 0.5f;
    float sx = 1, sy = 1;
    SDL_RenderGetScale(r, &sx, &sy);
    if (g->half) { sx *= 0.5f; sy *= 0.5f; }
    const int w = std::clamp(static_cast<int>(std::lround(cam.screenW * sx)), 64, 4096);
    const int h = std::clamp(static_cast<int>(std::lround(cam.screenH * sy)), 64, 4096);
    SDL_RenderFlush(r);
    SavedState st;
    st.save();
    if (!ensureTarget(g, r, w, h)) { st.restore(); return nullptr; }
    if (n64)  // see-through where nothing is drawn (the 2D sky shows): colours are already multiplied by alpha
        SDL_SetTextureBlendMode(g->target, SDL_ComposeCustomBlendMode(SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_BLENDOPERATION_ADD,
                                                                      SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_BLENDOPERATION_ADD));
    bool timing = false;
#ifndef MVR_B3_GLES
    if (!g->query[0]) gl.glGenQueries(2, g->query);
    {   // two slots alternate: read the result of the pass issued two frames ago (ready by now, never stalls), then time this one
        const int slot = g->queryIdx;
        g->queryIdx = 1 - slot;
        if (g->queryBusy[slot]) {
            GLint avail = 0;
            gl.glGetQueryObjectiv(g->query[slot], GL_QUERY_RESULT_AVAILABLE, &avail);
            if (avail) {
                GLuint64 ns = 0;
                gl.glGetQueryObjectui64v(g->query[slot], GL_QUERY_RESULT, &ns);
                const double ms = static_cast<double>(ns) / 1e6;
                g->gpuMs = g->gpuMs == 0 ? ms : g->gpuMs * 0.95 + ms * 0.05;
                g->queryBusy[slot] = false;
            }
        }
        if (!g->queryBusy[slot]) { gl.glBeginQuery(GL_TIME_ELAPSED, g->query[slot]); g->queryBusy[slot] = true; timing = true; }
    }
#endif
    const float* P = scene.params;
    const float* E = scene.env;

    gl.glBindFramebuffer(GL_FRAMEBUFFER, g->fboMs);
    g1.Viewport(0, 0, w, h);
    g1.Disable(GL_SCISSOR_TEST); g1.Disable(GL_CULL_FACE); g1.Disable(GL_BLEND);
    g1.ColorMask(1, 1, 1, 1); g1.DepthMask(1);
    setMultisample(true);
    // sky
    g1.Disable(GL_DEPTH_TEST);
    if (n64) g1.ClearColor(0, 0, 0, 0);
    else if (gB3Bake.on && gB3Bake.plain) g1.ClearColor(gB3Bake.grey, gB3Bake.grey, gB3Bake.grey, 1);
    else g1.ClearColor(P[9], P[10], P[11], 1);
    g1.Clear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    // camera: looks down -Z from (x, y, dist); the play plane (z = 0) shows screenH / 16 units, like the CPU path (16 px per unit)
    const double D = cam.dist;
    const double visH = cam.screenH / 16.0;
    const double fovY = 2.0 * std::atan(visH / 2.0 / D);
    Mat4 vp = mul(perspective(fovY, static_cast<double>(cam.screenW) / cam.screenH, 1.0, 3000.0), translation(-cam.x, -cam.y, -D));
    if (scene.layered()) {  // flat layers: sizes as stored, the z only decides what is in front (and the haze)
        vp = Mat4{};
        const double sy = 2.0 / cam.viewHeightUnits, sx = sy * cam.screenH / cam.screenW;
        vp.m[0] = static_cast<float>(sx); vp.m[5] = static_cast<float>(sy); vp.m[10] = -1.f / 1000.f; vp.m[15] = 1.f;
        vp.m[12] = static_cast<float>(-cam.x * sx); vp.m[13] = static_cast<float>(-cam.y * sy);
    }
    struct FrameUbo {
        float vp[16], cam[4], hemiSky[4], hemiGnd[4], ldir[4][4], lcol[4][4], rim[4], misc[4], ao[4], fogCol[4], fog[4], skyTop[4], skyMid[4], skyLow[4], gA[4], gB[4], gC[4], gD[4], gE[4], cloud[4][4], skyGrid[288][4], bake[4];
    } fu{};
    Grade G = g->grade;
    if (!g->sky.empty() && G.sky[8] <= 0.f) {  // the course's own sky, where none was measured on a real picture; the haze is that sky when
        fu.hemiGnd[3] = 1.f + G.tone;                                   // the palette says so (E[51]: SkyColorRatio 1). It replaces the haze matched by eye
        for (size_t i = 0; i < 288; ++i) for (size_t c = 0; c < 3; ++c) fu.skyGrid[i][c] = g->sky[i * 3 + c];
        if (E[51] > 0.f) { G.hazeSky = true; G.fogMix = 0.f; }
        // 200 in front with the file's Damp as a plain power: gives the haze seen on the rock world (0.33 against 0.35 - 0.4 measured) and on
        // both rows of Castle's towers in the course's own picture (0.4 and 0.84); one value for all worlds (GUESS)
        if (G.fogCam <= 0.f) G.fogCam = 200.f;
        if (G.fogPow == 0.f) G.fogPow = -std::max(P[27], 1.f);  // a Damp below 1 counts as 1: less hid the whole scenery (GUESS)
    }
    if (gB3Bake.on) { G.bloom = 0.f; fu.bake[0] = gB3Bake.skyScale; fu.bake[1] = gB3Bake.skyOffset; }  // bloom depends on what is behind: not in a layer
    fu.gA[0] = G.sat; fu.gA[1] = G.contrast; fu.gA[2] = G.lift; fu.gA[3] = G.skySat;
    for (int c = 0; c < 3; ++c) { fu.gB[c] = G.tint[c]; fu.gC[c] = G.fogTint[c]; }
    fu.gB[3] = G.skyGain; fu.gC[3] = G.fogMix;
    fu.gD[0] = std::clamp(E[49], 0.f, 2.f) * 0.5f * G.bloom;   // the palette's Bloom.Intensity, scaled to our tone map (GUESS)
    fu.gD[1] = std::clamp(E[48], 0.35f, 0.9f);                 // threshold on the blurred picture (palette value, clamped)
    fu.gD[2] = G.dofStart; fu.gD[3] = G.dofRange;
    fu.gE[0] = G.dofMax; fu.gE[1] = 1.f; fu.gE[2] = 3000.f;    // near / far as in perspective() below
    fu.gE[3] = scene.layered() ? 1.f : 0.f;
    std::memcpy(fu.vp, vp.m, sizeof fu.vp);
    fu.cam[0] = static_cast<float>(cam.x); fu.cam[1] = static_cast<float>(cam.y); fu.cam[2] = static_cast<float>(D);
    for (int c = 0; c < 3; ++c) { fu.hemiSky[c] = E[c]; fu.hemiGnd[c] = E[3 + c]; fu.rim[c] = E[40 + c]; fu.ao[c] = E[45 + c]; fu.fogCol[c] = P[12 + c];
                                  // the file holds the sky's top colour already mixed half and half with the horizon: undo that, so
                                  // the gradient runs between the palette's own two colours (deep at the top, pale at the horizon)
                                  fu.skyLow[c] = P[9 + c]; fu.skyTop[c] = std::clamp(2.f * P[6 + c] - P[9 + c], 0.f, 1.f);
                                  fu.skyMid[c] = 0.5f * (fu.skyTop[c] + fu.skyLow[c]);
                                  if (G.sky[8] > 0.f) {  // measured as seen on screen: the sky pass's own tint comes off again
                                      const float k = 1.f / (G.tint[c] * G.skyGain);
                                      fu.skyTop[c] = G.sky[c] * k; fu.skyMid[c] = G.sky[3 + c] * k; fu.skyLow[c] = G.sky[6 + c] * k;
                                  } }
    fu.skyTop[3] = G.skyAcross; fu.skyMid[3] = G.skyDown; fu.skyLow[3] = G.light;
    fu.hemiSky[3] = E[6];
    for (int k = 0; k < 4; ++k) {
        for (int c = 0; c < 3; ++c) { fu.ldir[k][c] = E[8 + 8 * k + c]; fu.lcol[k][c] = G.lampPow == 1.f ? E[11 + 8 * k + c] : std::pow(std::max(E[11 + 8 * k + c], 0.f), G.lampPow); }
        fu.lcol[k][3] = E[14 + 8 * k];
    }
    fu.rim[3] = E[43];
    // the course's cloud light and haze colour (files made before they were exported hold zeros: the old look)
    const bool cloudLit = E[63] != 0.f || P[46] != 0.f;
    for (int c = 0; c < 3; ++c) {
        fu.cloud[0][c] = E[55 + c]; fu.cloud[1][c] = E[58 + c]; fu.cloud[2][c] = E[61 + c]; fu.cloud[3][c] = P[44 + c];
        fu.cloud[c][3] = E[51] > 0.f ? std::pow(E[51 + c], 1.f / 2.2f) : 1.f;
    }
    fu.cloud[3][3] = cloudLit && !n64 ? G.cloud : 0.f;
    fu.ao[3] = E[54];
    if (G.hazeSky) for (int c = 0; c < 3; ++c) fu.fogCol[c] = G.hazeLow[c];
    fu.misc[0] = E[44]; fu.misc[1] = G.exposure; fu.misc[2] = n64 ? 1.f : 0.f; fu.misc[3] = G.hazeSky ? 1.f : 0.f;
    static const float fogEnv = std::getenv("MVR_B3_FOG_SCALE") ? static_cast<float>(std::atof(std::getenv("MVR_B3_FOG_SCALE"))) : -1.f;  // dev tuning (MVR_B3_FOG_SCALE)
    const float fogScale = fogEnv > 0 ? fogEnv : G.fogScale;
    fu.fog[0] = P[15] * fogScale; fu.fog[1] = P[16] * fogScale; fu.fog[2] = G.fogPow != 0.f ? G.fogPow : P[27] > 0.01f ? P[27] : 1.f; fu.fog[3] = P[17];
    if (scene.layered() && G.fogCam > 0.f) for (int c = 0; c < 2; ++c) fu.fog[c] -= G.fogCam - static_cast<float>(D);
    fu.cam[3] = G.shine;
    gl.glBindBuffer(GL_UNIFORM_BUFFER, g->uboFrame);
    gl.glBufferData(GL_UNIFORM_BUFFER, sizeof fu, &fu, GL_DYNAMIC_DRAW);
    gl.glBindBufferBase(GL_UNIFORM_BUFFER, 0, g->uboFrame);

    gl.glUseProgram(g->skyProg);
    gl.glBindVertexArray(g->skyVao);
    if (!n64 && !(gB3Bake.on && gB3Bake.plain)) g1.DrawArrays(GL_TRIANGLES, 0, 3);

    gl.glUseProgram(g->prog);
    gl.glUniform1i(g->uAlb, 0);
    gl.glUniform1i(g->uNrm, 1);
    gl.glUniform1i(g->uEmi, 2);
    gl.glUniform1i(g->uMix, 3);
    gl.glBindBuffer(GL_UNIFORM_BUFFER, g->uboDraw);
    gl.glBindBufferBase(GL_UNIFORM_BUFFER, 1, g->uboDraw);
    g1.Enable(GL_DEPTH_TEST);
    g1.DepthFunc(GL_LEQUAL);

    auto bindTex = [&](int unit, int index) {
        gl.glActiveTexture(GL_TEXTURE0 + static_cast<GLenum>(unit));
        g1.BindTexture(GL_TEXTURE_2D, index >= 0 && index < static_cast<int>(g->tex.size()) ? g->tex[static_cast<size_t>(index)] : 0);
    };
    for (int pass = 0; pass < 2; ++pass) {  // 0: opaque + cut-outs (depth buffer), 1: clouds and light (blended, back to front, no depth write)
        if (pass == 1) { g1.Enable(GL_BLEND); gl.glBlendFuncSeparate(n64 ? GL_ONE : GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA); g1.DepthMask(0); g1.Disable(GL_SAMPLE_ALPHA_TO_COVERAGE); }
        if (n64 && pass == 0 && blocks && !blocks->verts.empty()) drawBlocks(g, *blocks, bindTex);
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
            struct DrawUbo { float m[16], nm[16], t[4], scroll[4]; int flags[4]; float mat[4]; } du{};
            for (int c = 0; c < 3; ++c)
                for (int rr = 0; rr < 3; ++rr) { du.m[c * 4 + rr] = M[rr * 3 + c]; du.nm[c * 4 + rr] = C[rr * 3 + c]; }
            du.m[15] = du.nm[15] = 1.f;
            du.t[0] = inst.t[0] + inst.drift * static_cast<float>(seconds); du.t[1] = inst.t[1]; du.t[2] = inst.t[2];
            if (scene.layered()) {
                du.t[0] += static_cast<float>((1.0 - inst.rate[0]) * (cam.x - P[31]));
                du.t[1] += static_cast<float>((1.0 - inst.rate[1]) * (cam.y - cam.viewHeightUnits / 2.0 - P[32]));
            }
            for (uint32_t mi : scene.models[inst.model]) {
                const B3Mesh& m = scene.meshes[mi];
                const bool cloud = (m.flags & 4) != 0;
                const int light = g->meshes[mi].light;
                if ((pass == 1) != (cloud || light)) continue;
                // cheap CPU cull: the mesh's bounding sphere against the view
                if (scene.layered()) {
                    const double px = du.t[0] + inst.m[0] * m.cx + inst.m[1] * m.cy + inst.m[2] * m.cz - cam.x;
                    const double py = du.t[1] + inst.m[3] * m.cx + inst.m[4] * m.cy + inst.m[5] * m.cz - cam.y;
                    const double rad = m.radius * inst.biggestScale, hh = cam.viewHeightUnits / 2.0, hw = hh * cam.screenW / cam.screenH;
                    if (std::abs(px) - rad > hw || std::abs(py) - rad > hh) continue;
                } else {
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
                const int mixTex = n64 ? 0 : static_cast<int>(m.mp[7]);  // 1 + picture (0 in older files: none)
                bindTex(3, mixTex - 1);
                du.mat[0] = n64 ? 0.f : m.mp[5]; du.mat[1] = n64 ? 0.f : m.mp[6]; du.mat[2] = mixTex > 0 ? 1.f : 0.f;
                du.mat[3] = static_cast<float>(std::fmod(seconds, 3600.0));
                du.flags[0] = m.texN >= 0;
                du.flags[1] = m.texE >= 0;
                du.flags[2] = light ? light + 1 : cloud;
                du.flags[3] = ((m.flags & 1) ? 1 : 0) + ((m.flags & 512) ? 2 : 0);
                du.scroll[3] = m.mp[4];
                if (pass == 1 && !n64) {  // light adds up towards white (1 - (1 - a)(1 - b)), a cloud covers
                    if (light) gl.glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_COLOR, GL_ZERO, GL_ONE);
                    else gl.glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
                }
                du.scroll[0] = m.scrollU * static_cast<float>(seconds); du.scroll[1] = m.scrollV * static_cast<float>(seconds); du.scroll[2] = m.mp[3];
                gl.glBufferData(GL_UNIFORM_BUFFER, sizeof du, &du, GL_STREAM_DRAW);
                if ((n64 || (m.flags & 4)) && m.tex >= 0) {  // the N64 tile's own wrap modes; a whole cloud is shown once (Backdrop3D::loadFile)
                    gl.glActiveTexture(GL_TEXTURE0);
                    g1.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, (m.flags & 16) ? GL_CLAMP_TO_EDGE : (m.flags & 64) ? GL_MIRRORED_REPEAT : GL_REPEAT);
                    g1.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, (m.flags & 32) ? GL_CLAMP_TO_EDGE : (m.flags & 128) ? GL_MIRRORED_REPEAT : GL_REPEAT);
                }
                if (pass == 0 && !n64) { if (m.flags & 1) g1.Enable(GL_SAMPLE_ALPHA_TO_COVERAGE); else g1.Disable(GL_SAMPLE_ALPHA_TO_COVERAGE); }
                const B3GlMesh& gm = g->meshes[mi];
                gl.glBindVertexArray(gm.vao);
                g1.DrawElements(GL_TRIANGLES, gm.count, GL_UNSIGNED_INT, nullptr);
            }
        }
    }
    gl.glActiveTexture(GL_TEXTURE1); g1.BindTexture(GL_TEXTURE_2D, 0);
    gl.glActiveTexture(GL_TEXTURE2); g1.BindTexture(GL_TEXTURE_2D, 0);
    gl.glActiveTexture(GL_TEXTURE3); g1.BindTexture(GL_TEXTURE_2D, 0);
    gl.glActiveTexture(GL_TEXTURE0);
    g1.Disable(GL_SAMPLE_ALPHA_TO_COVERAGE);

    if (!g->post) {
        // resolve the multisampled picture straight into the SDL texture
        gl.glBindFramebuffer(GL_READ_FRAMEBUFFER, g->fboMs);
        gl.glBindFramebuffer(GL_DRAW_FRAMEBUFFER, g->fboRes);
        gl.glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        if (timing) endTimer();
        st.restore();
        return g->target;
    }
    // resolve colour + depth into plain textures, then the post pass (bloom + soft DOF, half-res blur) writes the SDL texture
    gl.glBindFramebuffer(GL_READ_FRAMEBUFFER, g->fboMs);
    gl.glBindFramebuffer(GL_DRAW_FRAMEBUFFER, g->fboScene);
    gl.glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT, GL_NEAREST);
    g1.Disable(GL_DEPTH_TEST); setMultisample(false); g1.Disable(GL_BLEND);
    gl.glBindVertexArray(g->skyVao);
    const int hw = std::max(1, w / 2), hh = std::max(1, h / 2);
    auto bindTo = [&](int unit, GLuint tex) { gl.glActiveTexture(GL_TEXTURE0 + static_cast<GLenum>(unit)); g1.BindTexture(GL_TEXTURE_2D, tex); };
    gl.glUseProgram(g->blurProg);
    gl.glUniform1i(g->uSrc, 0);
    auto blurPass = [&](GLuint srcTex, GLuint dstFbo, int dw, int dh, float dx, float dy) {
        gl.glBindFramebuffer(GL_FRAMEBUFFER, dstFbo);
        g1.Viewport(0, 0, dw, dh);
        bindTo(0, srcTex);
        gl.glUniform2f(g->uDir, dx, dy);
        g1.DrawArrays(GL_TRIANGLES, 0, 3);
    };
    blurPass(g->texScene, g->fboA, hw, hh, 2.0f / static_cast<float>(w), 0.f);       // horizontal + downsample
    blurPass(g->texA, g->fboB, hw, hh, 0.f, 1.5f / static_cast<float>(hh));            // vertical
    blurPass(g->texB, g->fboA, hw, hh, 2.5f / static_cast<float>(hw), 0.f);            // wider second round
    blurPass(g->texA, g->fboB, hw, hh, 0.f, 2.5f / static_cast<float>(hh));
    // floor-gap and top-gap rows (kQFrag): one texel per column each
    gl.glBindFramebuffer(GL_FRAMEBUFFER, g->fboQ);
    g1.Viewport(0, 0, w, 2);
    gl.glUseProgram(g->qProg);
    gl.glUniform1i(g->uQScene, 0); gl.glUniform1i(g->uQDepth, 1);
    bindTo(0, g->texScene); bindTo(1, g->texDepth);
    g1.DrawArrays(GL_TRIANGLES, 0, 3);
    gl.glBindFramebuffer(GL_FRAMEBUFFER, g->fboRes);
    g1.Viewport(0, 0, w, h);
    gl.glUseProgram(g->compProg);
    gl.glUniform1i(g->uScene, 0); gl.glUniform1i(g->uDepth, 1); gl.glUniform1i(g->uBlur, 2); gl.glUniform1i(g->uQ, 3);
    bindTo(0, g->texScene); bindTo(1, g->texDepth); bindTo(2, g->texB); bindTo(3, g->texQ);
    g1.DrawArrays(GL_TRIANGLES, 0, 3);
    bindTo(3, 0); bindTo(1, 0); bindTo(2, 0); bindTo(0, 0);
    if (timing) endTimer();
    st.restore();
    return g->target;
}

}  // namespace mvr

#else  // no GL path on this platform

namespace mvr {
bool b3glSupported(SDL_Renderer*) { return false; }
B3Gl* b3glCreate(SDL_Renderer*, const Scene3D&) { return nullptr; }
void b3glDestroy(B3Gl*) {}
double b3glGpuMs(const B3Gl*) { return 0.0; }
void b3glSetHalf(B3Gl*, bool) {}
SDL_Texture* b3glDraw(B3Gl*, SDL_Renderer*, const Scene3D&, const B3Camera&, double, const B3Blocks*) { return nullptr; }
}  // namespace mvr

#endif
