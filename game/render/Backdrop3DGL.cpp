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

#include <SDL_image.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "engine/platform/Vfs.h"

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
    X(PFNGLUNIFORMBLOCKBINDINGPROC, glUniformBlockBinding) X(PFNGLBINDBUFFERBASEPROC, glBindBufferBase) X(PFNGLBUFFERSUBDATAPROC, glBufferSubData) \
    X(PFNGLTEXIMAGE3DPROC, glTexImage3D) X(PFNGLUNIFORM4FPROC, glUniform4f)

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
#define B3_G1(N) PFN_gl##N N;
#else
#define B3_G1(N) decltype(&::gl##N) N;
#endif
struct Fn1 {
    B3_G1(Clear) B3_G1(ClearColor) B3_G1(Viewport) B3_G1(Enable) B3_G1(Disable) B3_G1(IsEnabled) B3_G1(DepthFunc) B3_G1(DepthMask)
    B3_G1(ColorMask) B3_G1(GetIntegerv) B3_G1(GetFloatv) B3_G1(GetBooleanv) B3_G1(BindTexture) B3_G1(GenTextures) B3_G1(DeleteTextures)
    B3_G1(TexImage2D) B3_G1(TexParameteri) B3_G1(DrawElements) B3_G1(DrawArrays) B3_G1(Scissor) B3_G1(BlendFunc) B3_G1(GetString)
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
#ifdef MVR_B3_GLES
const char* kHeader = "#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\n#define B3_VERTEX_ID gl_VertexID\n#define B3_LOC(n)\n";  // GLES 3.0
#else
const char* kHeader = "#version 330 core\n#define B3_VERTEX_ID gl_VertexID\n#define B3_LOC(n)\n";  // GL 3.3: no location on stage varyings
#endif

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
    vec4 uGA;                             // colour grade: x saturation, y contrast, z lift, w sky saturation
    vec4 uGB;                             // rgb tint (multiplies the lit colour before the tone map), w sky gain
    vec4 uGC;                             // rgb fog tint target, w fog tint mix
    vec4 uGD;                             // post: x bloom intensity, y bloom threshold, z DOF blur starts at this distance, w DOF ramp length
    vec4 uGE;                             // post: x DOF max blur, y near plane, z far plane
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
        vec3 c = tex.rgb * irr * ex * uGB.rgb;
        float rim = pow(1.0 - clamp(dot(N, V), 0.0, 1.0), uMisc.x) * uRim.w;
        c += uRim.rgb * rim * ex * 0.5 * tex.rgb;
        if (uFlags.y == 1) c += tex.rgb * dot(texture(uEmi, vUv).rgb, vec3(0.333)) * uScroll.z * 3.0;   // the emission map brightens its own albedo (as a mask)
        c = mix(uAO.rgb * 0.25, c, clamp(length(c) * 4.0, 0.0, 1.0));   // shadow colour in the darkest parts
        col = pow(aces(c), vec3(1.0 / 2.2));
    }
    float luma = dot(col, vec3(0.299, 0.587, 0.114));
    col = mix(vec3(luma), col, uGA.x);                     // saturation
    col = (col - 0.5) * uGA.y + 0.5 + uGA.z;               // contrast around mid grey, black lift
    float f = pow(clamp((dist - uFog.x) / max(uFog.y - uFog.x, 1.0), 0.0, 1.0), uFog.z) * uFog.w;
    col = mix(col, mix(uFogCol.rgb, uGC.rgb, uGC.w), f);
#ifdef B3_HDR
    col = b3Unmap(col);   // into the scene-light target the Wonder programs share: the tone map pass gives this picture back
#endif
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
float b3Hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float b3Noise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(b3Hash(i), b3Hash(i + vec2(1.0, 0.0)), f.x), mix(b3Hash(i + vec2(0.0, 1.0)), b3Hash(i + vec2(1.0, 1.0)), f.x), f.y);
}
float b3Fbm(vec2 p) {
    float a = 0.5, s = 0.0;
    for (int k = 0; k < 5; ++k) { s += a * b3Noise(p); p = p * 2.03 + 7.1; a *= 0.5; }
    return s;
}
void main() {
    float y = 1.0 - vP.y;                         // 0 top .. 1 bottom
    vec3 c = y < 0.5 ? mix(uSkyTop.rgb, uSkyMid.rgb, y * 2.0) : mix(uSkyMid.rgb, uSkyLow.rgb, (y - 0.5) * 2.0);
    c = mix(vec3(dot(c, vec3(0.299, 0.587, 0.114))), c, uGA.w) * uGB.w * uGB.rgb;
    if (uGE.w > 0.0) {   // soft puffy clouds low on the horizon (ours: value-noise fbm; Wonder's sky texture is not in the dump). Drift with the camera x.
        vec2 q = vec2(vP.x * 1.8 + uCam.x * 0.004, y * 4.5);
        float d = b3Fbm(q);
        float band = smoothstep(0.02, 0.30, y) * (1.0 - smoothstep(0.42, 0.62, y));   // big puffs, low in the sky (the sea covers y > 0.5)
        float cov = smoothstep(0.50, 0.60, d + 0.2 * band) * band * uGE.w;
        float lit = clamp(0.55 + (d - b3Fbm(q + vec2(0.0, 0.2))) * 5.0, 0.0, 1.0);   // lit from above: bright tops, blue-grey undersides
        vec3 under = vec3(0.70, 0.80, 0.95), top = vec3(1.0, 0.99, 0.97);
        c = mix(c, mix(under, top, lit), clamp(cov, 0.0, 0.97));
    }
#ifdef B3_HDR
    c = b3Unmap(c);
#endif
    oCol = vec4(c, 1.0);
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
const char* kCompFrag = R"(
B3_LOC(0) in vec2 vP;
uniform sampler2D uScene; uniform sampler2D uDepth; uniform sampler2D uBlur;
layout(location=0) out vec4 oCol;
void main() {
    vec3 sc = texture(uScene, vP).rgb;
    float zn = texture(uDepth, vP).r * 2.0 - 1.0;
    float vz = 2.0 * uGE.y * uGE.z / (uGE.z + uGE.y - zn * (uGE.z - uGE.y));   // linear view depth
    vec3 bl = texture(uBlur, vP).rgb;
    float coc = clamp((vz - uGD.z) / max(uGD.w, 1.0), 0.0, 1.0) * uGE.x;
    vec3 c = mix(sc, bl, coc);
    c += max(bl - vec3(uGD.y), vec3(0.0)) * uGD.x;                           // bloom: the bright part of the blur, added back
    oCol = vec4(c, 1.0);
}
)";

// ---- Wonder exact path: tone map --------------------------------------------------------------------------------------------
// Super Mario Bros. Wonder composites its R11G11B10F scene light with a per-channel rational curve y = (a x + b) / (c x + d)
// (two pieces, white at x ~ 1.5) and writes the result through an sRGB view. The curve and its constants are from SuperWonders
// (MIT, BelmanteGu: docs/HDR.md, tools/renodx_wonder.py); credited in docs/CREDITS.md. b3Unmap is its inverse, used to put our
// own (display-referred) sky and generic-shader meshes into the same scene-light target.
const char* kHdrFns = R"(
#define B3_HDR 1
float b3Curve1(float x) { x = max(x, 0.0); return x < 0.3 ? 0.356 * x / (0.3 - 0.2 * x) : min((0.889 * x - 0.133) / (0.75 * x + 0.075), 1.0); }
vec3 b3Curve(vec3 x) { return vec3(b3Curve1(x.r), b3Curve1(x.g), b3Curve1(x.b)); }
float b3Unmap1(float y) { y = clamp(y, 0.0, 0.999); return y < 0.445 ? 0.3 * y / (0.356 + 0.2 * y) : (0.133 + 0.075 * y) / (0.889 - 0.75 * y); }
vec3 b3ToLinear(vec3 c) { return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), c)); }
vec3 b3ToSrgb(vec3 c) { c = clamp(c, 0.0, 1.0); return mix(c * 12.92, 1.055 * pow(c, vec3(1.0 / 2.4)) - 0.055, step(vec3(0.0031308), c)); }
vec3 b3Unmap(vec3 c) { vec3 l = b3ToLinear(clamp(c, 0.0, 1.0)); return vec3(b3Unmap1(l.r), b3Unmap1(l.g), b3Unmap1(l.b)); }
)";
const char* kToneFrag = R"(
B3_LOC(0) in vec2 vP;
uniform sampler2D uHdr;
layout(location=0) out vec4 oCol;
void main() { oCol = vec4(b3ToSrgb(b3Curve(texture(uHdr, vP).rgb)), 1.0); }
)";

GLuint compile(GLenum type, const char* body, const char* extra = "") {
    GLuint s = gl.glCreateShader(type);
    const char* srcs[4] = {kHeader, extra, kCommon, body};
    gl.glShaderSource(s, 4, srcs, nullptr);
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

GLuint linkShaders(GLuint v, GLuint f);

GLuint program(const char* vs, const char* fs, const char* extra = "") {
    return linkShaders(compile(GL_VERTEX_SHADER, vs, extra), compile(GL_FRAGMENT_SHADER, fs, extra));
}

// a whole shader source as it is (the adapted Wonder programs carry their own #version line)
GLuint compileRaw(GLenum type, const std::string& src, const char* what) {
    GLuint s = gl.glCreateShader(type);
    const char* p = src.c_str();
    gl.glShaderSource(s, 1, &p, nullptr);
    gl.glCompileShader(s);
    GLint ok = 0;
    gl.glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[2048];
        gl.glGetShaderInfoLog(s, sizeof log, nullptr, log);
        SDL_Log("Backdrop3D Wonder shader %s: compile error: %s", what, log);
        gl.glDeleteShader(s);
        return 0;
    }
    return s;
}

GLuint linkShaders(GLuint v, GLuint f) {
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
// Wonder's tone map + post grade (GUESS values, tuned against reference frames at our framing). Neutral = {0.2, 1, 1, 0, 0.65, ...}.
struct Grade {
    float clouds = 0.f, camY = 0.f;   // procedural horizon clouds (0 = off: the converted Cloud cards draw), camera height shift in world units
    float bloom = 1.f, dofMax = 0.75f, dofStart = 170.f, dofRange = 200.f;  // post pass: bloom strength (x the palette's), far-layer blur
    float exposure = 0.2f, sat = 1.f, contrast = 1.f, lift = 0.f, fogScale = 0.65f, skySat = 1.f, skyGain = 1.f, fogMix = 0.f;
    float tint[3] = {1, 1, 1}, fogTint[3] = {1, 1, 1};
};

Grade gradeFor(const std::string& theme) {
    Grade g;
    // all worlds: a touch brighter / more saturated than the raw palette light (Wonder's post grade), softer haze; then per world
    g.exposure = 0.22f; g.sat = 1.08f; g.lift = 0.02f; g.fogScale = 0.7f;
    if (theme == "Mushroom") {  // reference: Course046 thumbnail. Pale pink cream: pinker + paler fog, lower contrast, lighter sky
        g.exposure = 0.24f; g.sat = 0.85f; g.contrast = 0.92f; g.lift = 0.05f; g.fogScale = 0.6f; g.skyGain = 1.04f; g.fogMix = 0.7f;
        g.tint[0] = 1.f; g.tint[1] = 0.93f; g.tint[2] = 1.02f; g.fogTint[0] = 0.95f; g.fogTint[1] = 0.82f; g.fogTint[2] = 0.86f;
    } else if (theme == "Autumn") {  // reference: the Pipe-Rock Plateau footage (E:\01 Footage Library): pink-lavender rocks in haze, deep blue sky
        g.exposure = 0.25f; g.sat = 1.05f; g.contrast = 0.95f; g.lift = 0.03f; g.fogScale = 0.72f; g.skySat = 1.35f; g.fogMix = 0.5f;
        g.tint[0] = 1.1f; g.tint[1] = 0.9f; g.tint[2] = 1.04f; g.fogTint[0] = 0.93f; g.fogTint[1] = 0.82f; g.fogTint[2] = 0.95f;
    } else if (theme == "Forest") {  // palette alone gives lime green: calmer greens (by eye, no reference frame)
        g.sat = 0.8f; g.tint[1] = 0.95f; g.fogMix = 0.25f; g.fogTint[0] = 0.9f; g.fogTint[1] = 0.97f; g.fogTint[2] = 0.85f;
    } else if (theme == "Overworld") {  // reference: Course001 thumbnail. Brighter sea / sky, softer white-blue haze
        g.exposure = 0.24f; g.sat = 1.12f; g.fogScale = 0.75f; g.skySat = 1.1f; g.skyGain = 0.92f; g.fogMix = 0.45f;
        g.tint[0] = 0.96f; g.tint[1] = 1.04f; g.tint[2] = 1.f; g.fogTint[0] = 0.88f; g.fogTint[1] = 0.97f; g.fogTint[2] = 1.f;
        g.camY = -2.5f;  // lower camera (horizon higher in the picture); procedural clouds off (real Cloud cards are exported again)
    }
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
                else if (k == "fogs") g.fogScale = v; else if (k == "ssat") g.skySat = v; else if (k == "sgain") g.skyGain = v; else if (k == "fm") g.fogMix = v;
                else if (k == "tr") g.tint[0] = v; else if (k == "tg") g.tint[1] = v; else if (k == "tb") g.tint[2] = v;
                else if (k == "clouds") g.clouds = v; else if (k == "camy") g.camY = v;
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

}  // namespace

struct B3GlMesh {
    GLuint vao = 0, vbo = 0, ibo = 0;
    GLsizei count = 0;
};

// ---- Wonder exact path (bring-your-own shaders: <mvb3 dir>/<Theme>.wshader/, made by export_bg_mesh.py --shaders) -------------
// Uniform blocks of the adapted programs, bound by kind (which Maxwell slot holds which block differs per program; the manifest
// names the kind of each block): scene, model, layer (system: DV layer table + time), material, env, the vs / fs literal pools.
enum WKind { WScene, WModel, WLayer, WMaterial, WEnv, WConstVs, WConstFs, WKinds };
constexpr GLuint kWBind0 = 8;           // UBO binding points 8.. (the generic shader uses 0 and 1)
constexpr GLsizeiptr kWBlock = 16384;   // every block is declared vec4 data[1024]
struct WSampler { GLint loc = -1; int handle = 0; bool cube = false, vol = false; };
struct WProg {
    GLuint prog = 0, cvs = 0, cfs = 0;   // program, vs / fs literal-pool UBOs
    std::vector<WSampler> samplers;
    GLint uVpInv = -1, uVpSize = -1;
    bool blend = false, depthWrite = true;
    GLenum src = GL_SRC_ALPHA, dst = GL_ONE_MINUS_SRC_ALPHA;
};
struct WMesh {
    int prog = -1;                       // index into B3Gl::wprogs; -1 = generic shader
    int cls = 0;                         // light class: 0 DV, 1 cloud (env block + cubes)
    GLuint ubo = 0, vao = 0, vbo = 0;   // material block, VAO with the extra streams (uv1, uv2, vertex colour)
    std::vector<std::pair<int, GLuint>> tex;   // handle -> texture
};

struct B3Gl {
    GLuint prog = 0, skyProg = 0, skyVao = 0;
    GLuint blurProg = 0, compProg = 0, texScene = 0, texDepth = 0, fboScene = 0, texA = 0, texB = 0, fboA = 0, fboB = 0;
    GLint uSrc = -1, uDir = -1, uScene = -1, uDepth = -1, uBlur = -1;
    bool post = true;
    GLuint query[2] = {0, 0};      // GPU time of the whole 3D pass (GL_TIME_ELAPSED), read one frame late so it never stalls
    bool queryBusy[2] = {false, false};
    int queryIdx = 0;
    double gpuMs = 0;              // smoothed
    float bloomThr = 0.6f, bloomI = 0.f;
    std::vector<B3GlMesh> meshes;
    std::vector<GLuint> tex;
    GLuint fboMs = 0, rboColor = 0, rboDepth = 0, fboRes = 0;
    int w = 0, h = 0, samples = 4;
    SDL_Texture* target = nullptr;
    GLuint targetId = 0;
    GLuint uboFrame = 0, uboDraw = 0;
    GLint uAlb = -1, uNrm = -1, uEmi = -1;
    Grade grade;
    // Wonder exact path (empty = off: the generic shader draws everything into the RGBA8 target, as before)
    std::vector<WProg> wprogs;
    std::vector<WMesh> wmeshes;          // one per scene mesh when on
    std::vector<GLuint> wtex;            // every texture the path owns (freed together)
    GLuint wUbo[WKinds] = {};            // scene, model, layer; env per class below
    GLuint wEnv[2] = {}, wIrr[2] = {}, wRefl[2] = {};
    GLuint wBlack = 0, wWhite = 0, wVol = 0;
    GLuint progHdr = 0, skyHdr = 0, toneProg = 0;
    GLint uHdr = -1, uAlbH = -1, uNrmH = -1, uEmiH = -1;
    GLuint fboHdrMs = 0, rboHdr = 0, rboHdrDepth = 0, fboHdr = 0, texHdr = 0, fboBehind = 0, texBehind = 0;
    int hw = 0, hh = 0;
    bool wOff = false;                   // set when the HDR targets cannot be made: the generic path draws
    bool wonder() const { return !wprogs.empty() && !wOff; }
};

double b3glGpuMs(const B3Gl* g) { return g ? g->gpuMs : 0.0; }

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

namespace {

GLuint wUboFrom(const std::vector<uint8_t>& data) {   // a 16 KB uniform buffer, `data` at the start, zero after it
    std::vector<uint8_t> b(static_cast<size_t>(kWBlock), 0);
    std::memcpy(b.data(), data.data(), std::min(data.size(), b.size()));
    GLuint u = 0;
    gl.glGenBuffers(1, &u);
    gl.glBindBuffer(GL_UNIFORM_BUFFER, u);
    gl.glBufferData(GL_UNIFORM_BUFFER, kWBlock, b.data(), GL_STATIC_DRAW);
    return u;
}

void wTexParams(GLenum target, bool mip) {
    g1.TexParameteri(target, GL_TEXTURE_MIN_FILTER, mip ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
    g1.TexParameteri(target, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    const GLint wrap = target == GL_TEXTURE_2D ? GL_REPEAT : GL_CLAMP_TO_EDGE;
    g1.TexParameteri(target, GL_TEXTURE_WRAP_S, wrap);
    g1.TexParameteri(target, GL_TEXTURE_WRAP_T, wrap);
    if (target != GL_TEXTURE_2D) g1.TexParameteri(target, GL_TEXTURE_WRAP_R, wrap);
}

GLuint wTex1(B3Gl* g, uint8_t r, uint8_t gg, uint8_t b, uint8_t a) {   // 1x1 RGBA8
    const uint8_t px[4] = {r, gg, b, a};
    GLuint id = 0;
    g1.GenTextures(1, &id);
    g1.BindTexture(GL_TEXTURE_2D, id);
    g1.TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    wTexParams(GL_TEXTURE_2D, false);
    g->wtex.push_back(id);
    return id;
}

// kind: 0 sRGB colour, 1 linear (unorm), 2 signed (snorm, stored re-centred +128 in the PNG; uploaded as float so mipmaps build)
GLuint wTexPng(B3Gl* g, const std::filesystem::path& p, int kind) {
    std::vector<uint8_t> buf;
    if (!vfs::read(p, buf) || buf.empty()) return 0;
    SDL_Surface* s = IMG_Load_RW(SDL_RWFromConstMem(buf.data(), static_cast<int>(buf.size())), 1);
    if (!s) return 0;
    SDL_Surface* rgba = SDL_ConvertSurfaceFormat(s, SDL_PIXELFORMAT_RGBA32, 0);
    SDL_FreeSurface(s);
    if (!rgba) return 0;
    const int w = rgba->w, h = rgba->h;
    std::vector<uint8_t> px(static_cast<size_t>(w) * h * 4);
    for (int y = 0; y < h; ++y) std::memcpy(px.data() + static_cast<size_t>(y) * w * 4, static_cast<uint8_t*>(rgba->pixels) + static_cast<size_t>(y) * rgba->pitch, static_cast<size_t>(w) * 4);
    SDL_FreeSurface(rgba);
    GLuint id = 0;
    g1.GenTextures(1, &id);
    g1.BindTexture(GL_TEXTURE_2D, id);
    if (kind == 2) {
        std::vector<float> f(px.size());
        for (size_t i = 0; i < px.size(); ++i) f[i] = std::max(-1.f, (static_cast<int>(px[i]) - 128) / 127.f);
        g1.TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_FLOAT, f.data());
    } else {
        g1.TexImage2D(GL_TEXTURE_2D, 0, kind == 0 ? GL_SRGB8_ALPHA8 : GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    }
    gl.glGenerateMipmap(GL_TEXTURE_2D);
    wTexParams(GL_TEXTURE_2D, true);
    g->wtex.push_back(id);
    return id;
}

GLuint wCube(B3Gl* g, const std::filesystem::path& p) {   // u32 size, then 6 faces x size x size x RGB f32 (+X -X +Y -Y +Z -Z)
    std::vector<uint8_t> buf;
    if (!vfs::read(p, buf) || buf.size() < 4) return 0;
    uint32_t n = 0;
    std::memcpy(&n, buf.data(), 4);
    if (n == 0 || n > 512 || buf.size() < 4 + static_cast<size_t>(n) * n * 3 * 4 * 6) return 0;
    GLuint id = 0;
    g1.GenTextures(1, &id);
    g1.BindTexture(GL_TEXTURE_CUBE_MAP, id);
    for (int f = 0; f < 6; ++f)
        g1.TexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + static_cast<GLenum>(f), 0, GL_RGB16F, static_cast<GLsizei>(n), static_cast<GLsizei>(n), 0, GL_RGB, GL_FLOAT,
                      buf.data() + 4 + static_cast<size_t>(f) * n * n * 3 * 4);
    gl.glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
    wTexParams(GL_TEXTURE_CUBE_MAP, true);
    g->wtex.push_back(id);
    return id;
}

GLenum wBlendFactor(const std::string& s) {
    static const std::map<std::string, GLenum> m = {{"Zero", GL_ZERO}, {"One", GL_ONE}, {"SrcAlpha", GL_SRC_ALPHA}, {"OneMinusSrcAlpha", GL_ONE_MINUS_SRC_ALPHA},
                                                    {"DstAlpha", GL_DST_ALPHA}, {"OneMinusDstAlpha", GL_ONE_MINUS_DST_ALPHA}, {"SrcColor", GL_SRC_COLOR},
                                                    {"OneMinusSrcColor", GL_ONE_MINUS_SRC_COLOR}, {"DstColor", GL_DST_COLOR}, {"OneMinusDstColor", GL_ONE_MINUS_DST_COLOR}};
    const auto it = m.find(s);
    return it == m.end() ? GL_ONE : it->second;
}

// Reads <dir>/<theme>.wshader/wshader.txt; on any failure the affected meshes (or all) stay on the generic shader.
void wLoad(B3Gl* g, const Scene3D& scene) {
    if (scene.dir.empty() || std::getenv("MVR_B3_GENERIC")) return;   // MVR_B3_GENERIC=1: the generic shader (compare)
    namespace fs = std::filesystem;
    const fs::path dir = fs::path(scene.dir) / (scene.theme + ".wshader");
    std::string man;
    if (!vfs::readText(dir / "wshader.txt", man) || man.rfind("wshader 1", 0) != 0) return;
    auto readBin = [&](const std::string& f) { std::vector<uint8_t> b; vfs::read(dir / f, b); return b; };
    struct PInfo { std::map<std::string, int> blocks; std::vector<std::pair<std::string, int>> samplers; std::vector<std::string> types;
                   std::vector<uint8_t> cvs, cfs; std::string blend = "off"; bool depthWrite = true; };
    std::map<int, PInfo> pinfo;
    std::map<std::string, GLuint> texCache;
    std::vector<std::tuple<int, int, int, std::string, std::string>> meshLines;   // mesh, program, class, material file, stream file
    std::vector<std::tuple<int, int, std::string, int>> texLines;                  // mesh, handle, file, kind
    std::istringstream in(man);
    std::string line;
    static const std::map<std::string, int> kindOf = {{"scene", WScene}, {"model", WModel}, {"layer", WLayer}, {"material", WMaterial},
                                                      {"env", WEnv}, {"const_vs", WConstVs}, {"const_fs", WConstFs}};
    while (std::getline(in, line)) {
        std::istringstream ls(line);
        std::string tag;
        ls >> tag;
        if (tag == "block") { int p; std::string n, k; ls >> p >> n >> k; pinfo[p].blocks[n] = kindOf.count(k) ? kindOf.at(k) : WMaterial; }
        else if (tag == "sampler") { int p, h; std::string n, t, b; ls >> p >> n >> t >> h >> b; pinfo[p].samplers.push_back({n, b == "cb7" ? -h : h}); pinfo[p].types.push_back(t); }
        else if (tag == "const") { int p; std::string st, f; ls >> p >> st >> f; (st == "vs" ? pinfo[p].cvs : pinfo[p].cfs) = readBin(f); }
        else if (tag == "state") { int p; std::string b, dw; ls >> p >> b >> dw; pinfo[p].blend = b; pinfo[p].depthWrite = dw == "True"; }
        else if (tag == "program") { int p; ls >> p; pinfo[p]; }
        else if (tag == "mesh") { int m, p; std::string c, mf, vf; ls >> m >> p >> c >> mf >> vf; meshLines.emplace_back(m, p, c == "cloud" ? 1 : 0, mf, vf); }
        else if (tag == "mtex") { int m, h, k; std::string f; ls >> m >> h >> f >> k; texLines.emplace_back(m, h, f, k); }
        else if (tag == "env") {
            std::string c, e, irr, refl; ls >> c >> e >> irr >> refl;
            const int k = c == "cloud" ? 1 : 0;
            g->wEnv[k] = wUboFrom(readBin(e));
            g->wIrr[k] = wCube(g, dir / irr);
            g->wRefl[k] = wCube(g, dir / refl);
        }
    }
    std::map<int, int> progIndex;
    for (auto& [pid, pi] : pinfo) {
        char nm[32];
#ifdef MVR_B3_GLES
        std::snprintf(nm, sizeof nm, "p%04d.es", pid);
#else
        std::snprintf(nm, sizeof nm, "p%04d", pid);
#endif
        std::string vs, fs;
        if (!vfs::readText(dir / (std::string(nm) + ".vert"), vs) || !vfs::readText(dir / (std::string(nm) + ".frag"), fs)) continue;
        WProg wp;
        wp.prog = linkShaders(compileRaw(GL_VERTEX_SHADER, vs, nm), compileRaw(GL_FRAGMENT_SHADER, fs, nm));
        if (!wp.prog) { SDL_Log("Backdrop3D Wonder: program %d failed, its meshes use the generic shader", pid); continue; }
        for (const auto& [bn, kind] : pi.blocks) {
            const GLuint bi = gl.glGetUniformBlockIndex(wp.prog, bn.c_str());
            if (bi != GL_INVALID_INDEX) gl.glUniformBlockBinding(wp.prog, bi, kWBind0 + static_cast<GLuint>(kind));
        }
        gl.glUseProgram(wp.prog);
        for (size_t k = 0; k < pi.samplers.size(); ++k) {
            WSampler s;
            s.loc = gl.glGetUniformLocation(wp.prog, pi.samplers[k].first.c_str());
            s.handle = std::abs(pi.samplers[k].second);
            s.vol = pi.samplers[k].second < 0 || pi.types[k] == "sampler3D";
            s.cube = pi.types[k] == "samplerCube";
            if (s.loc >= 0) gl.glUniform1i(s.loc, static_cast<GLint>(3 + wp.samplers.size()));
            if (s.loc >= 0) wp.samplers.push_back(s);
        }
        wp.uVpInv = gl.glGetUniformLocation(wp.prog, "mvr_viewport_inverse");
        wp.uVpSize = gl.glGetUniformLocation(wp.prog, "mvr_viewport_size");
        wp.cvs = wUboFrom(pi.cvs);
        wp.cfs = wUboFrom(pi.cfs);
        if (pi.blend != "off") {
            const size_t sl = pi.blend.find('/');
            wp.blend = true;
            wp.src = wBlendFactor(pi.blend.substr(0, sl));
            wp.dst = sl == std::string::npos ? GL_ZERO : wBlendFactor(pi.blend.substr(sl + 1));
        }
        wp.depthWrite = pi.depthWrite || !wp.blend;   // opaque programs write depth here (Wonder fills depth in a pre-pass we do not have)
        progIndex[pid] = static_cast<int>(g->wprogs.size());
        g->wprogs.push_back(wp);
    }
    if (g->wprogs.empty()) return;
    g->wmeshes.assign(scene.meshes.size(), WMesh{});
    for (const auto& [mi, pid, cls, mf, vf] : meshLines) {
        if (mi < 0 || mi >= static_cast<int>(scene.meshes.size()) || !progIndex.count(pid)) continue;
        WMesh& wm = g->wmeshes[static_cast<size_t>(mi)];
        const std::vector<uint8_t> ext = readBin(vf);
        const B3Mesh& m = scene.meshes[static_cast<size_t>(mi)];
        if (ext.size() != m.verts.size() * 8 * sizeof(float)) { SDL_Log("Backdrop3D Wonder: mesh %d stream size mismatch, generic shader", mi); continue; }
        wm.prog = progIndex[pid];
        wm.cls = cls;
        wm.ubo = wUboFrom(readBin(mf));
        const B3GlMesh& gm = g->meshes[static_cast<size_t>(mi)];
        gl.glGenVertexArrays(1, &wm.vao);
        gl.glGenBuffers(1, &wm.vbo);
        gl.glBindVertexArray(wm.vao);
        gl.glBindBuffer(GL_ARRAY_BUFFER, gm.vbo);
        gl.glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gm.ibo);
        const GLsizei S = sizeof(B3Vertex);
        gl.glEnableVertexAttribArray(0); gl.glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, S, reinterpret_cast<void*>(0));
        gl.glEnableVertexAttribArray(1); gl.glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, S, reinterpret_cast<void*>(12));
        gl.glEnableVertexAttribArray(2); gl.glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, S, reinterpret_cast<void*>(24));
        gl.glEnableVertexAttribArray(3); gl.glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, S, reinterpret_cast<void*>(40));
        gl.glBindBuffer(GL_ARRAY_BUFFER, wm.vbo);
        gl.glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(ext.size()), ext.data(), GL_STATIC_DRAW);
        const GLsizei E = 8 * sizeof(float);   // uv1 xy, uv2 xy, vertex colour rgba
        gl.glEnableVertexAttribArray(5); gl.glVertexAttribPointer(5, 2, GL_FLOAT, GL_FALSE, E, reinterpret_cast<void*>(0));
        gl.glEnableVertexAttribArray(6); gl.glVertexAttribPointer(6, 2, GL_FLOAT, GL_FALSE, E, reinterpret_cast<void*>(8));
        gl.glEnableVertexAttribArray(4); gl.glVertexAttribPointer(4, 4, GL_FLOAT, GL_FALSE, E, reinterpret_cast<void*>(16));
        gl.glBindVertexArray(0);
    }
    for (const auto& [mi, h, f, k] : texLines) {
        if (mi < 0 || mi >= static_cast<int>(g->wmeshes.size()) || g->wmeshes[static_cast<size_t>(mi)].prog < 0) continue;
        auto it = texCache.find(f);
        if (it == texCache.end()) it = texCache.emplace(f, wTexPng(g, dir / f, k)).first;
        if (it->second) g->wmeshes[static_cast<size_t>(mi)].tex.push_back({h, it->second});
    }
    g->wBlack = wTex1(g, 0, 0, 0, 255);
    g->wWhite = wTex1(g, 255, 255, 255, 255);
    {   // the run-time fog volume (R8 3D): one texel, 0 (volume fog strength is 0 in the env block anyway)
        const uint8_t z[4] = {0, 0, 0, 0};
        g1.GenTextures(1, &g->wVol);
        g1.BindTexture(GL_TEXTURE_3D, g->wVol);
        gl.glTexImage3D(GL_TEXTURE_3D, 0, GL_RGBA8, 1, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, z);
        wTexParams(GL_TEXTURE_3D, false);
        g->wtex.push_back(g->wVol);
    }
    std::vector<uint8_t> layer(static_cast<size_t>(kWBlock), 0);   // DV layer table: scale 1 (rows 72..103), offset 0 (rows 104..135)
    for (int i = 0; i < 32; ++i) { float one[4] = {1, 1, 1, 0}; std::memcpy(layer.data() + (72 + i) * 16, one, 16); }
    g->wUbo[WLayer] = wUboFrom(layer);
    g->wUbo[WScene] = wUboFrom({});
    g->wUbo[WModel] = wUboFrom({});
    g->progHdr = program(kVert, kFrag, kHdrFns);
    g->skyHdr = program(kSkyVert, kSkyFrag, kHdrFns);
    g->toneProg = program(kSkyVert, kToneFrag, kHdrFns);
    if (!g->progHdr || !g->skyHdr || !g->toneProg) { SDL_Log("Backdrop3D Wonder: HDR helpers failed, generic path"); g->wOff = true; return; }
    for (GLuint pr : {g->progHdr, g->skyHdr}) {
        gl.glUniformBlockBinding(pr, gl.glGetUniformBlockIndex(pr, "Frame"), 0);
        if (pr == g->progHdr) gl.glUniformBlockBinding(pr, gl.glGetUniformBlockIndex(pr, "Draw"), 1);
    }
    g->uAlbH = gl.glGetUniformLocation(g->progHdr, "uAlb");
    g->uNrmH = gl.glGetUniformLocation(g->progHdr, "uNrm");
    g->uEmiH = gl.glGetUniformLocation(g->progHdr, "uEmi");
    g->uHdr = gl.glGetUniformLocation(g->toneProg, "uHdr");
    int n = 0;
    for (const WMesh& wm : g->wmeshes) n += wm.prog >= 0;
    SDL_Log("Backdrop3D Wonder: %d programs, %d of %d meshes on the game's own shaders (%s)", static_cast<int>(g->wprogs.size()), n,
            static_cast<int>(scene.meshes.size()), dir.string().c_str());
}

}  // namespace

B3Gl* b3glCreate(SDL_Renderer* r, const Scene3D& scene) {
    if (!b3glSupported(r)) return nullptr;
    SDL_RenderFlush(r);
    SavedState st;
    st.save();
    auto* g = new B3Gl();
    g->prog = program(kVert, kFrag);
    g->skyProg = program(kSkyVert, kSkyFrag);
    g->blurProg = program(kSkyVert, kBlurFrag);
    g->compProg = program(kSkyVert, kCompFrag);
    g->post = g->blurProg && g->compProg && !std::getenv("MVR_B3_POST0");   // MVR_B3_POST0=1: no bloom / DOF (compare / fallback)
    if (!g->prog || !g->skyProg) {  // partial failure: free whatever did compile
        for (GLuint pr : {g->prog, g->skyProg, g->blurProg, g->compProg}) if (pr) gl.glDeleteProgram(pr);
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
        gl.glUniformBlockBinding(g->compProg, gl.glGetUniformBlockIndex(g->compProg, "Frame"), 0);
    }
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
    g->grade = gradeFor(scene.theme);
    if (const char* e = std::getenv("MVR_B3_EXPOSURE")) g->grade.exposure = static_cast<float>(std::atof(e));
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
    wLoad(g, scene);   // bring-your-own Wonder shaders next to the .mvb3 (none = the generic shader, as before)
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
        if (g->uboFrame) gl.glDeleteBuffers(1, &g->uboFrame);
        if (g->uboDraw) gl.glDeleteBuffers(1, &g->uboDraw);
#ifndef MVR_B3_GLES
        if (g->query[0]) gl.glDeleteQueries(2, g->query);   // (every query is ended inside b3glDraw before it returns)
#endif
        if (g->blurProg) gl.glDeleteProgram(g->blurProg);
        if (g->compProg) gl.glDeleteProgram(g->compProg);
        for (GLuint* f : {&g->fboScene, &g->fboA, &g->fboB}) if (*f) gl.glDeleteFramebuffers(1, f);
        for (GLuint* t : {&g->texScene, &g->texDepth, &g->texA, &g->texB}) if (*t) g1.DeleteTextures(1, t);
        for (WProg& p : g->wprogs) { gl.glDeleteProgram(p.prog); gl.glDeleteBuffers(1, &p.cvs); gl.glDeleteBuffers(1, &p.cfs); }
        for (WMesh& m : g->wmeshes) if (m.prog >= 0) { gl.glDeleteBuffers(1, &m.ubo); gl.glDeleteBuffers(1, &m.vbo); gl.glDeleteVertexArrays(1, &m.vao); }
        if (!g->wtex.empty()) g1.DeleteTextures(static_cast<GLsizei>(g->wtex.size()), g->wtex.data());
        for (GLuint u : g->wUbo) if (u) gl.glDeleteBuffers(1, &u);
        for (GLuint u : g->wEnv) if (u) gl.glDeleteBuffers(1, &u);
        for (GLuint pr : {g->progHdr, g->skyHdr, g->toneProg}) if (pr) gl.glDeleteProgram(pr);
        for (GLuint* f : {&g->fboHdrMs, &g->fboHdr, &g->fboBehind}) if (*f) gl.glDeleteFramebuffers(1, f);
        for (GLuint* rb : {&g->rboHdr, &g->rboHdrDepth}) if (*rb) gl.glDeleteRenderbuffers(1, rb);
        for (GLuint* t : {&g->texHdr, &g->texBehind}) if (*t) g1.DeleteTextures(1, t);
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
        if (!c || !d || !e) { SDL_Log("Backdrop3D GL: post framebuffers incomplete (%d %d %d): bloom / DOF off", c, d, e); g->post = false; }
    }
    return true;
}

// Wonder exact path: the scene-light target (RGBA16F, MSAA; Wonder's own is R11G11B10F), its resolve and the "scene behind" copy
// the cloud / fog programs sample. Any failure: the Wonder path is switched off for this level (generic shader, RGBA8).
static bool ensureHdr(B3Gl* g, int w, int h) {
    if (g->fboHdrMs && g->hw == w && g->hh == h) return true;
    if (!g->fboHdrMs) {
        gl.glGenFramebuffers(1, &g->fboHdrMs); gl.glGenFramebuffers(1, &g->fboHdr); gl.glGenFramebuffers(1, &g->fboBehind);
        gl.glGenRenderbuffers(1, &g->rboHdr); gl.glGenRenderbuffers(1, &g->rboHdrDepth);
        g1.GenTextures(1, &g->texHdr); g1.GenTextures(1, &g->texBehind);
    }
    gl.glBindRenderbuffer(GL_RENDERBUFFER, g->rboHdr);
    gl.glRenderbufferStorageMultisample(GL_RENDERBUFFER, g->samples, GL_RGBA16F, w, h);
    gl.glBindRenderbuffer(GL_RENDERBUFFER, g->rboHdrDepth);
    gl.glRenderbufferStorageMultisample(GL_RENDERBUFFER, g->samples, GL_DEPTH_COMPONENT24, w, h);
    gl.glBindFramebuffer(GL_FRAMEBUFFER, g->fboHdrMs);
    gl.glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, g->rboHdr);
    gl.glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, g->rboHdrDepth);
    bool ok = gl.glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    for (auto [fbo, tex] : {std::pair<GLuint, GLuint>{g->fboHdr, g->texHdr}, {g->fboBehind, g->texBehind}}) {
        g1.BindTexture(GL_TEXTURE_2D, tex);
        g1.TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_FLOAT, nullptr);
        g1.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        g1.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        g1.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        g1.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        gl.glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        gl.glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
        ok = ok && gl.glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    }
    if (!ok) {
        SDL_Log("Backdrop3D Wonder: HDR framebuffers incomplete, generic path");
        g->wOff = true;   // objects stay until b3glDestroy
        return false;
    }
    g->hw = w; g->hh = h;
    return true;
}

SDL_Texture* b3glDraw(B3Gl* g, SDL_Renderer* r, const Scene3D& scene, const B3Camera& camIn, double seconds) {
    if (!g) return nullptr;
    B3Camera cam = camIn;
    cam.y += g->grade.camY;   // per-world camera height shift (a lower camera puts the horizon higher in the picture)
    float sx = 1, sy = 1;
    SDL_RenderGetScale(r, &sx, &sy);
    const int w = std::clamp(static_cast<int>(std::lround(cam.screenW * sx)), 64, 4096);
    const int h = std::clamp(static_cast<int>(std::lround(cam.screenH * sy)), 64, 4096);
    SDL_RenderFlush(r);
    SavedState st;
    st.save();
    if (!ensureTarget(g, r, w, h)) { st.restore(); return nullptr; }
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
    const bool W = g->wonder() && ensureHdr(g, w, h);   // Wonder exact path: scene light in RGBA16F, the game's programs, its tone map

    gl.glBindFramebuffer(GL_FRAMEBUFFER, W ? g->fboHdrMs : g->fboMs);
    g1.Viewport(0, 0, w, h);
    g1.Disable(GL_SCISSOR_TEST); g1.Disable(GL_CULL_FACE); g1.Disable(GL_BLEND);
    g1.ColorMask(1, 1, 1, 1); g1.DepthMask(1);
    setMultisample(true);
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
        float vp[16], cam[4], hemiSky[4], hemiGnd[4], ldir[4][4], lcol[4][4], rim[4], misc[4], ao[4], fogCol[4], fog[4], skyTop[4], skyMid[4], skyLow[4], gA[4], gB[4], gC[4], gD[4], gE[4];
    } fu{};
    const Grade& G = g->grade;
    fu.gA[0] = G.sat; fu.gA[1] = G.contrast; fu.gA[2] = G.lift; fu.gA[3] = G.skySat;
    for (int c = 0; c < 3; ++c) { fu.gB[c] = G.tint[c]; fu.gC[c] = G.fogTint[c]; }
    fu.gB[3] = G.skyGain; fu.gC[3] = G.fogMix;
    fu.gD[0] = std::clamp(E[49], 0.f, 2.f) * 0.5f * G.bloom;   // the palette's Bloom.Intensity, scaled to our tone map (GUESS)
    fu.gD[1] = std::clamp(E[48], 0.35f, 0.9f);                 // threshold on the blurred picture (palette value, clamped)
    fu.gD[2] = G.dofStart; fu.gD[3] = G.dofRange;
    fu.gE[0] = G.dofMax; fu.gE[1] = 1.f; fu.gE[2] = 3000.f; fu.gE[3] = G.clouds;    // near / far as in perspective() below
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
    fu.misc[0] = E[44]; fu.misc[1] = G.exposure;
    static const float fogEnv = std::getenv("MVR_B3_FOG_SCALE") ? static_cast<float>(std::atof(std::getenv("MVR_B3_FOG_SCALE"))) : -1.f;  // dev tuning (MVR_B3_FOG_SCALE); the real fog start/end look too clear at our fixed 110-unit camera (guess, per-world in the grade table)
    const float fogScale = fogEnv > 0 ? fogEnv : G.fogScale;
    fu.fog[0] = P[15] * fogScale; fu.fog[1] = P[16] * fogScale; fu.fog[2] = P[27] > 0.01f ? P[27] : 1.f; fu.fog[3] = P[17];
    gl.glBindBuffer(GL_UNIFORM_BUFFER, g->uboFrame);
    gl.glBufferData(GL_UNIFORM_BUFFER, sizeof fu, &fu, GL_DYNAMIC_DRAW);
    gl.glBindBufferBase(GL_UNIFORM_BUFFER, 0, g->uboFrame);

    gl.glUseProgram(W ? g->skyHdr : g->skyProg);
    gl.glBindVertexArray(g->skyVao);
    g1.DrawArrays(GL_TRIANGLES, 0, 3);

    // Wonder exact path: the per-frame scene block (rows read off the programs: 0-2 view 3x4, 7-10 projection, 11-13.w camera
    // position, 14.x / 15.x linear-depth output, 18.zw 1 / viewport) and the time row of the system block; "scene behind" = sky
    auto resolveBehind = [&]() {
        gl.glBindFramebuffer(GL_READ_FRAMEBUFFER, g->fboHdrMs);
        gl.glBindFramebuffer(GL_DRAW_FRAMEBUFFER, g->fboBehind);
        gl.glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        gl.glBindFramebuffer(GL_FRAMEBUFFER, g->fboHdrMs);
    };
    if (W) {
        const Mat4 proj = perspective(fovY, static_cast<double>(cam.screenW) / cam.screenH, 1.0, 3000.0);
        float sc[19 * 4] = {};
        const float cx = static_cast<float>(cam.x), cy = static_cast<float>(cam.y), cz = static_cast<float>(D);
        const float view[12] = {1, 0, 0, -cx, 0, 1, 0, -cy, 0, 0, 1, -cz};
        std::memcpy(sc, view, sizeof view);
        for (int rr = 0; rr < 4; ++rr)
            for (int c = 0; c < 4; ++c) sc[(7 + rr) * 4 + c] = proj.m[c * 4 + rr];
        sc[11 * 4 + 3] = cx; sc[12 * 4 + 3] = cy; sc[13 * 4 + 3] = cz;
        sc[14 * 4] = 0.f; sc[15 * 4] = 1.f / 3000.f;
        sc[18 * 4 + 2] = 1.f / static_cast<float>(w); sc[18 * 4 + 3] = 1.f / static_cast<float>(h);
        gl.glBindBuffer(GL_UNIFORM_BUFFER, g->wUbo[WScene]);
        gl.glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof sc, sc);
        const float t[4] = {static_cast<float>(seconds), 0, 0, 0};
        gl.glBindBuffer(GL_UNIFORM_BUFFER, g->wUbo[WLayer]);
        gl.glBufferSubData(GL_UNIFORM_BUFFER, 140 * 16, sizeof t, t);
        gl.glBindBufferBase(GL_UNIFORM_BUFFER, kWBind0 + WScene, g->wUbo[WScene]);
        gl.glBindBufferBase(GL_UNIFORM_BUFFER, kWBind0 + WModel, g->wUbo[WModel]);
        gl.glBindBufferBase(GL_UNIFORM_BUFFER, kWBind0 + WLayer, g->wUbo[WLayer]);
        resolveBehind();
    }
    const GLuint genProg = W ? g->progHdr : g->prog;
    auto useGeneric = [&]() {
        gl.glUseProgram(genProg);
        gl.glUniform1i(W ? g->uAlbH : g->uAlb, 0);
        gl.glUniform1i(W ? g->uNrmH : g->uNrm, 1);
        gl.glUniform1i(W ? g->uEmiH : g->uEmi, 2);
    };
    useGeneric();
    GLuint curProg = genProg;
    int maxUnit = 3;
    gl.glBindBuffer(GL_UNIFORM_BUFFER, g->uboDraw);
    gl.glBindBufferBase(GL_UNIFORM_BUFFER, 1, g->uboDraw);
    g1.Enable(GL_DEPTH_TEST);
    g1.DepthFunc(GL_LEQUAL);

    auto bindTex = [&](int unit, int index) {
        gl.glActiveTexture(GL_TEXTURE0 + static_cast<GLenum>(unit));
        g1.BindTexture(GL_TEXTURE_2D, index >= 0 && index < static_cast<int>(g->tex.size()) ? g->tex[static_cast<size_t>(index)] : 0);
    };
    for (int pass = 0; pass < 2; ++pass) {  // 0: opaque + cut-outs (depth buffer), 1: clouds (blended, back to front, no depth write)
        if (pass == 1 && W) resolveBehind();   // the clouds' "scene behind" texture: sky + every opaque piece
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
                const WMesh* wm = W && mi < g->wmeshes.size() && g->wmeshes[mi].prog >= 0 ? &g->wmeshes[mi] : nullptr;
                const bool cloud = wm ? g->wprogs[static_cast<size_t>(wm->prog)].blend : (m.flags & 4) != 0;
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
                if (wm) {   // the game's own program for this material
                    const WProg& wp = g->wprogs[static_cast<size_t>(wm->prog)];
                    if (curProg != wp.prog) {
                        gl.glUseProgram(wp.prog);
                        curProg = wp.prog;
                        if (wp.uVpInv >= 0) gl.glUniform4f(wp.uVpInv, 1.f / static_cast<float>(w), 1.f / static_cast<float>(h), 0.f, 0.f);
                        if (wp.uVpSize >= 0) gl.glUniform4f(wp.uVpSize, static_cast<float>(w), static_cast<float>(h), 0.f, 0.f);
                        gl.glBindBufferBase(GL_UNIFORM_BUFFER, kWBind0 + WConstVs, wp.cvs);
                        gl.glBindBufferBase(GL_UNIFORM_BUFFER, kWBind0 + WConstFs, wp.cfs);
                    }
                    float mr[9 * 4] = {};   // model block: rows 0-2 = model matrix 3x4 (rotation * scale | translation), 8 = depth push 0, layer 0
                    for (int rr = 0; rr < 3; ++rr) {
                        for (int c = 0; c < 3; ++c) mr[rr * 4 + c] = M[rr * 3 + c];
                        mr[rr * 4 + 3] = du.t[rr];
                    }
                    gl.glBindBuffer(GL_UNIFORM_BUFFER, g->wUbo[WModel]);
                    gl.glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof mr, mr);
                    gl.glBindBufferBase(GL_UNIFORM_BUFFER, kWBind0 + WMaterial, wm->ubo);
                    gl.glBindBufferBase(GL_UNIFORM_BUFFER, kWBind0 + WEnv, g->wEnv[wm->cls]);
                    for (size_t k = 0; k < wp.samplers.size(); ++k) {
                        const WSampler& s = wp.samplers[k];
                        const int unit = 3 + static_cast<int>(k);
                        maxUnit = std::max(maxUnit, unit + 1);
                        gl.glActiveTexture(GL_TEXTURE0 + static_cast<GLenum>(unit));
                        if (s.vol) { g1.BindTexture(GL_TEXTURE_3D, g->wVol); continue; }
                        if (s.cube) { g1.BindTexture(GL_TEXTURE_CUBE_MAP, s.handle == 0x14 ? g->wRefl[wm->cls] : g->wIrr[wm->cls]); continue; }
                        GLuint t = s.handle == 0x20 ? g->texBehind : s.handle == 0x1E ? g->wWhite : g->wBlack;
                        for (const auto& ht : wm->tex) if (ht.first == s.handle) t = ht.second;
                        g1.BindTexture(GL_TEXTURE_2D, t);
                    }
                    if (wp.blend) { g1.Enable(GL_BLEND); gl.glBlendFuncSeparate(wp.src, wp.dst, GL_ONE, GL_ONE_MINUS_SRC_ALPHA); } else g1.Disable(GL_BLEND);
                    g1.DepthMask(wp.depthWrite ? 1 : 0);
                    g1.Disable(GL_SAMPLE_ALPHA_TO_COVERAGE);
                    gl.glBindVertexArray(wm->vao);
                    g1.DrawElements(GL_TRIANGLES, g->meshes[mi].count, GL_UNSIGNED_INT, nullptr);
                    continue;
                }
                if (curProg != genProg) {   // back from a Wonder program: the generic pass state
                    useGeneric();
                    curProg = genProg;
                    if (pass == 1) { g1.Enable(GL_BLEND); gl.glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA); g1.DepthMask(0); }
                    else { g1.Disable(GL_BLEND); g1.DepthMask(1); }
                }
                gl.glBindBuffer(GL_UNIFORM_BUFFER, g->uboDraw);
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
    for (int u = maxUnit - 1; u >= 1; --u) {
        gl.glActiveTexture(GL_TEXTURE0 + static_cast<GLenum>(u));
        g1.BindTexture(GL_TEXTURE_2D, 0);
        if (u >= 3) { g1.BindTexture(GL_TEXTURE_CUBE_MAP, 0); g1.BindTexture(GL_TEXTURE_3D, 0); }
    }
    gl.glActiveTexture(GL_TEXTURE0);
    g1.Disable(GL_SAMPLE_ALPHA_TO_COVERAGE);

    if (W) {   // resolve the scene light (+ depth for the post pass), then the game's tone map writes the 8-bit picture
        gl.glBindFramebuffer(GL_READ_FRAMEBUFFER, g->fboHdrMs);
        gl.glBindFramebuffer(GL_DRAW_FRAMEBUFFER, g->fboHdr);
        gl.glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        if (g->post) {
            gl.glBindFramebuffer(GL_DRAW_FRAMEBUFFER, g->fboScene);
            gl.glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_DEPTH_BUFFER_BIT, GL_NEAREST);
        }
        gl.glBindFramebuffer(GL_FRAMEBUFFER, g->post ? g->fboScene : g->fboRes);
        g1.Disable(GL_DEPTH_TEST); setMultisample(false); g1.Disable(GL_BLEND); g1.DepthMask(1);
        gl.glUseProgram(g->toneProg);
        gl.glUniform1i(g->uHdr, 0);
        g1.BindTexture(GL_TEXTURE_2D, g->texHdr);
        gl.glBindVertexArray(g->skyVao);
        g1.DrawArrays(GL_TRIANGLES, 0, 3);
        g1.BindTexture(GL_TEXTURE_2D, 0);
        if (!g->post) {
            if (timing) endTimer();
            st.restore();
            return g->target;
        }
    }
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
    if (!W) {   // (the Wonder path's tone map already wrote texScene and its depth)
        gl.glBindFramebuffer(GL_READ_FRAMEBUFFER, g->fboMs);
        gl.glBindFramebuffer(GL_DRAW_FRAMEBUFFER, g->fboScene);
        gl.glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT, GL_NEAREST);
    }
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
    gl.glBindFramebuffer(GL_FRAMEBUFFER, g->fboRes);
    g1.Viewport(0, 0, w, h);
    gl.glUseProgram(g->compProg);
    gl.glUniform1i(g->uScene, 0); gl.glUniform1i(g->uDepth, 1); gl.glUniform1i(g->uBlur, 2);
    bindTo(0, g->texScene); bindTo(1, g->texDepth); bindTo(2, g->texB);
    g1.DrawArrays(GL_TRIANGLES, 0, 3);
    bindTo(1, 0); bindTo(2, 0); bindTo(0, 0);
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
SDL_Texture* b3glDraw(B3Gl*, SDL_Renderer*, const Scene3D&, const B3Camera&, double) { return nullptr; }
}  // namespace mvr

#endif
