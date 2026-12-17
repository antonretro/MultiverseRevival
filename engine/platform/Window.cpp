#include "engine/platform/Window.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "engine/platform/GamePad.h"
#include "engine/render/RenderTarget.h"
#include "engine/render/TextureCache.h"
#include <SDL.h>
#ifdef __3DS__
#include "platform/3ds/N3dsRender.h"
#endif
#ifdef __ANDROID__
#include <jni.h>
#include <string>
#include <sys/system_properties.h>
#endif

namespace mvr {

#ifdef __ANDROID__
namespace {
// N-8 leftovers (TV box test, APK 2665): SDL_IsAndroidTV() is false on the MXQ Pro (normal UI mode), so its remote's arrow
// keys switched every hint back to keyboard words. MultiverseActivity.isTvDevice(activity) also counts leanback / television
// boxes and devices with no touch screen; through the activity's class loader, as engine/platform/Relaunch.cpp.
bool androidTvDevice() {
    if (SDL_IsAndroidTV() == SDL_TRUE) return true;
    {  // Amlogic / Rockchip set-top boxes tag the build: ro.build.characteristics "mbx,nosdcard" on the MXQ Pro, "tv" on others
        char ch[PROP_VALUE_MAX] = {};
        if (__system_property_get("ro.build.characteristics", ch) > 0) {
            const std::string c = std::string(",") + ch + ",";
            if (c.find(",tv,") != std::string::npos || c.find(",mbx,") != std::string::npos) {
                SDL_Log("TV box: yes (ro.build.characteristics %s)", ch);
                return true;
            }
        }
    }
    JNIEnv* env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
    jobject activity = env ? static_cast<jobject>(SDL_AndroidGetActivity()) : nullptr;
    if (!activity) return false;
    bool out = false;
    jclass actCls = env->GetObjectClass(activity);
    jmethodID getLoader = env->GetMethodID(actCls, "getClassLoader", "()Ljava/lang/ClassLoader;");
    jobject loader = getLoader ? env->CallObjectMethod(activity, getLoader) : nullptr;
    jclass loaderCls = env->FindClass("java/lang/ClassLoader");
    jmethodID loadClass = env->GetMethodID(loaderCls, "loadClass", "(Ljava/lang/String;)Ljava/lang/Class;");
    jstring cname = env->NewStringUTF("com.antonretro.multiverse.MultiverseActivity");
    jclass cls = loader && loadClass ? static_cast<jclass>(env->CallObjectMethod(loader, loadClass, cname)) : nullptr;
    if (env->ExceptionCheck()) { env->ExceptionClear(); cls = nullptr; }
    if (cls) {
        jmethodID m = env->GetStaticMethodID(cls, "isTvDevice", "(Landroid/app/Activity;)Z");
        if (m) out = env->CallStaticBooleanMethod(cls, m, activity);
        if (env->ExceptionCheck()) { env->ExceptionClear(); out = false; }
        env->DeleteLocalRef(cls);
    }
    env->DeleteLocalRef(cname);
    env->DeleteLocalRef(loaderCls);
    if (loader) env->DeleteLocalRef(loader);
    env->DeleteLocalRef(actCls);
    env->DeleteLocalRef(activity);
    SDL_Log("TV box: %s", out ? "yes (remote hints)" : "no");
    return out;
}
}  // namespace
#endif

#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
namespace {
#ifdef _WIN32
#define MVR_GLAPI __stdcall
#else
#define MVR_GLAPI
#endif
// SDL's OpenGL renderer has just made its context current: the Wonder 3D path needs GL 3.3 and a real driver. Windows' generic
// GDI OpenGL 1.1 (remote desktop, no GPU driver) or Mesa's llvmpipe / softpipe would draw the whole game slowly in software.
bool glUsable() {
    using GetStringFn = const unsigned char*(MVR_GLAPI*)(unsigned int);
    auto getString = reinterpret_cast<GetStringFn>(SDL_GL_GetProcAddress("glGetString"));
    if (!getString) return false;
    const char* ver = reinterpret_cast<const char*>(getString(0x1F02));       // GL_VERSION
    const char* renderer = reinterpret_cast<const char*>(getString(0x1F01));  // GL_RENDERER
    SDL_Log("OpenGL: %s / %s", ver ? ver : "?", renderer ? renderer : "?");
    int major = 0, minor = 0;
    if (!ver || std::sscanf(ver, "%d.%d", &major, &minor) != 2 || major < 3 || (major == 3 && minor < 3)) return false;
    if (renderer && (std::strstr(renderer, "GDI Generic") || std::strstr(renderer, "llvmpipe") || std::strstr(renderer, "softpipe") ||
                     std::strstr(renderer, "Software Rasterizer")))
        return false;
    return true;
}
#undef MVR_GLAPI
}  // namespace
#endif

bool Window::open(const std::string& title, int scale, bool vsync) {
#ifdef __WII__
    // Wii: no SDL joystick driver; platform/wii/WiiInput.cpp reads the Wii Remotes and GameCube pads itself (one reader).
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) != 0) {
#else
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_AUDIO) != 0) {
#endif
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return false;
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");  // sharp pixels
#if defined(_WIN32) || defined(__linux__) || defined(__ANDROID__)
    // Render backend (Beta 5.5): OpenGL on desktop and OpenGL ES on Android, so the Wonder 3D background (game/render/Backdrop3D) can draw
    // with its own GL shaders into a texture the 2D renderer then copies. Anything already chosen (the test modes' "software", or the
    // SDL_RENDER_DRIVER env var) wins; MVR_RENDER_DRIVER=<name> (direct3d11, opengl, ...) switches it without a rebuild.
    // On desktop OpenGL is only picked when preferOpenGl is set (main.cpp: a Wonder Backdrop3D pack is installed); everyone else keeps
    // SDL's own default (Direct3D 11 on Windows).
    if (const char* want = std::getenv("MVR_RENDER_DRIVER")) SDL_SetHint(SDL_HINT_RENDER_DRIVER, want);
    else if (!SDL_GetHint(SDL_HINT_RENDER_DRIVER)) {
#ifdef __ANDROID__
        SDL_SetHint(SDL_HINT_RENDER_DRIVER, "opengles2");
#else
        if (preferOpenGl) SDL_SetHint(SDL_HINT_RENDER_DRIVER, "opengl");
#endif
    }
#endif
#if defined(__WIIU__) || defined(__ANDROID__) || defined(__3DS__) || defined(__WII__)
    SDL_DisplayMode dm;  // Wii: the TV mode libogc picked (640x480 NTSC / 480p, 640x528 PAL)
    int ww = 1280, wh = 720;
    if (SDL_GetCurrentDisplayMode(0, &dm) == 0 && dm.w > 0) { ww = dm.w; wh = dm.h; }
    window_ = SDL_CreateWindow(title.c_str(), SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,
                               ww, wh,
#ifdef __ANDROID__
                               SDL_WINDOW_FULLSCREEN | SDL_WINDOW_ALLOW_HIGHDPI);  // TV box: landscape, whole screen
#else
                               0);
#endif
#else
    window_ = SDL_CreateWindow(title.c_str(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                               kVirtualWidth * scale, kVirtualHeight * scale,
                               (startHidden ? SDL_WINDOW_HIDDEN : SDL_WINDOW_SHOWN) | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
#endif
    if (!window_) {
        SDL_Log("SDL_CreateWindow failed: %s", SDL_GetError());
        return false;
    }
    if (!startHidden) {  // tests (--pad-script) never show or raise a window
        SDL_ShowWindow(window_);
        SDL_RaiseWindow(window_);
    }
    Uint32 flags = SDL_RENDERER_ACCELERATED | SDL_RENDERER_TARGETTEXTURE | (vsync ? SDL_RENDERER_PRESENTVSYNC : 0);
#if defined(__WIIU__) || defined(__WII__)
    mvr::screenLayout().tvSafe = true;  // the TV picture: keep the HUD inside the overscan margin
#elif defined(__ANDROID__)
    mvr::screenLayout().tvSafe = androidTvDevice();  // TV boxes (leanback, or no touch screen); phones and handhelds keep 2%
    if (mvr::screenLayout().tvSafe) mvr::PadPrompts::setTvBox();  // the remote's D-pad: pad words in every hint
#endif
    vsync_ = vsync;
    worldW_ = kVirtualWidth;
    worldH_ = kVirtualHeight;
#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
    // Desktop only. The forced backend (OpenGL above) may not exist or be useless (remote desktop, no driver: Windows' generic GDI
    // OpenGL 1.1): when the renderer, its GL version or the world target fails, destroy it, clear the hint so SDL picks its own
    // (Direct3D 11 on Windows) and retry once. Consoles and Android create the renderer and world target once, as before.
    for (int attempt = 0; attempt < 2; ++attempt) {
        renderer_ = SDL_CreateRenderer(window_, -1, flags);
        bool good = false;
        if (renderer_) {
            SDL_RendererInfo ri;
            const bool info = SDL_GetRendererInfo(renderer_, &ri) == 0;
            if (info) SDL_Log("render backend: %s", ri.name);
            if (info && std::strcmp(ri.name, "opengl") == 0 && !glUsable()) {
                SDL_Log("OpenGL context is below 3.3 or a software one");
            } else if (info && (ri.flags & SDL_RENDERER_TARGETTEXTURE)) {
                world_ = SDL_CreateTexture(renderer_, kRenderTargetFormat, SDL_TEXTUREACCESS_TARGET, kVirtualWidth, kVirtualHeight);
                good = world_ != nullptr;
                if (!good) SDL_Log("SDL_CreateTexture (world) failed: %s", SDL_GetError());
            } else {
                SDL_Log("render backend has no target textures");
            }
        } else {
            SDL_Log("SDL_CreateRenderer failed: %s", SDL_GetError());
        }
        if (good) break;
        if (renderer_) { SDL_DestroyRenderer(renderer_); renderer_ = nullptr; }
        const char* hint = SDL_GetHint(SDL_HINT_RENDER_DRIVER);
        if (attempt == 0 && hint && *hint && std::strcmp(hint, "software") != 0) {
            SDL_Log("render driver '%s' did not work, letting SDL choose", hint);
            SDL_SetHint(SDL_HINT_RENDER_DRIVER, "");
            // a window that already has a GL context cannot get a Direct3D renderer: make a fresh one
            SDL_DestroyWindow(window_);
            window_ = SDL_CreateWindow(title.c_str(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, kVirtualWidth * scale, kVirtualHeight * scale,
                                       (startHidden ? SDL_WINDOW_HIDDEN : SDL_WINDOW_SHOWN) | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
            if (!window_) return false;
            continue;
        }
        return false;
    }
#else
    renderer_ = SDL_CreateRenderer(window_, -1, flags);
    if (!renderer_) {
        SDL_Log("SDL_CreateRenderer failed: %s", SDL_GetError());
        return false;
    }
    world_ = SDL_CreateTexture(renderer_, kRenderTargetFormat, SDL_TEXTUREACCESS_TARGET, kVirtualWidth, kVirtualHeight);
    if (!world_) {
        SDL_Log("SDL_CreateTexture (world) failed: %s", SDL_GetError());
        return false;
    }
#endif
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
    return true;
}

void Window::close() {
    releaseShadowLayer();
    if (world_) SDL_DestroyTexture(world_);
    if (renderer_) SDL_DestroyRenderer(renderer_);
    if (window_) SDL_DestroyWindow(window_);
    world_ = nullptr;
    renderer_ = nullptr;
    window_ = nullptr;
    SDL_Quit();
}

void Window::beginWorld() {
    // Lay out the frame first: the world target's size depends on the window, the View option and the editor zoom.
    SDL_SetRenderTarget(renderer_, nullptr);
    int ow = 0, oh = 0;
    SDL_GetRendererOutputSize(renderer_, &ow, &oh);
    ScreenLayout& s = screenLayout();
    s.update(ow, oh);
    if (!s.pixelPerfect) {
        // Free rendering: the target is the view's real on-screen size; the world is drawn into it at a float scale
        // with nearest-neighbour pictures (TextureCache.h free transform). @2x partners once a world pixel is at
        // least 1.5 real pixels (drawn at half size by the same rects).
        // Never a target the GPU cannot make (row 41, ours): over the limit, the same shape at the largest size that fits,
        // stretched (smoothly) to the screen by endWorld.
        int tw = s.screenW, th = s.screenH;
        if (const int limit = maxTextureSize(renderer_); limit > 0 && (tw > limit || th > limit)) {
            const double k = std::min(static_cast<double>(limit) / tw, static_cast<double>(limit) / th);
            tw = std::clamp(static_cast<int>(tw * k), 1, limit);
            th = std::clamp(static_cast<int>(th * k), 1, limit);
        }
        if (tw != worldW_ || th != worldH_) {
            releaseShadowLayer();  // Object shadow layer: made again at the new size only if shadows are on
            if (world_) SDL_DestroyTexture(world_);
            world_ = SDL_CreateTexture(renderer_, kRenderTargetFormat, SDL_TEXTUREACCESS_TARGET, tw, th);
            worldW_ = tw;
            worldH_ = th;
        }
        if (world_) SDL_SetTextureScaleMode(world_, tw == s.screenW && th == s.screenH ? SDL_ScaleModeNearest : SDL_ScaleModeLinear);
        SDL_SetRenderTarget(renderer_, world_);
        SDL_RenderSetViewport(renderer_, nullptr);
        SDL_RenderSetScale(renderer_, static_cast<float>(static_cast<double>(tw) / s.worldW),
                           static_cast<float>(static_cast<double>(th) / s.worldH));
        setWorldHdScale(hdWorld_ && s.worldPx >= 1.5 ? 2 : 1);
        setWorldFree(true, world_);
        setWorldTarget(world_);
        SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255);
        SDL_RenderClear(renderer_);
        return;
    }
    setWorldFree(false, nullptr);
    // HD textures: the target gets as many real pixels per game pixel as the window shows (2 to 4; ours: the original
    // stops at 2), so @2x partners keep their detail - a partner drawn from a bigger picture (the SM64 style's 4x
    // renders) keeps all of it, since partners scale by their real size (TextureCache pick). Everything else is drawn
    // with sharp pixels (SDL_RenderSetScale below).
    const int hd = hdWorld_ && s.worldPx >= 2.0 ? std::clamp(static_cast<int>(s.worldPx), 2, 4) : 1;
    // Sharp-bilinear (Anthony: "the engine is kinda blurry"): the target holds the world at the largest WHOLE number of
    // real pixels per game pixel that fits (k, drawn nearest-neighbour), and only the last step to the window
    // (worldPx / k, under 2x, usually ~1.1x) is linear, so only the seams between game pixels blend. It used to draw the
    // target at 1x (or hd) and stretch it linearly by the whole worldPx (4.5 at 1080p): the whole game smeared.
    // Zoomed out (worldPx < 1, the editor) k is 1 and the linear stretch shrinks it smoothly, as before.
    // hd still picks the @2x partners (setWorldHdScale below); k only sets the target's resolution.
    int k = std::max(hd, std::max(1, static_cast<int>(s.worldPx + 1e-9)));
    // Never a target the GPU cannot make (row 41, ours: GLES boxes stop at 4096 / 2048 px). A failed target left the world
    // drawn straight onto the screen at k times its size. A smaller k keeps the same view, only the final stretch grows.
    if (const int limit = maxTextureSize(renderer_); limit > 0)
        while (k > 1 && (s.worldW * k > limit || s.worldH * k > limit)) --k;
    if (s.worldW * k != worldW_ || s.worldH * k != worldH_) {
        releaseShadowLayer();  // Object shadow layer: made again at the new size only if shadows are on
        if (world_) SDL_DestroyTexture(world_);
        world_ = SDL_CreateTexture(renderer_, kRenderTargetFormat, SDL_TEXTUREACCESS_TARGET, s.worldW * k, s.worldH * k);
        worldW_ = s.worldW * k;
        worldH_ = s.worldH * k;
    }
    // Whole-number scale: the copy is 1:1 (nearest). Fractional: only the small remainder is linear.
    if (world_)
        SDL_SetTextureScaleMode(world_, s.worldPx != static_cast<double>(k) ? SDL_ScaleModeLinear : SDL_ScaleModeNearest);
    SDL_SetRenderTarget(renderer_, world_);
    SDL_RenderSetScale(renderer_, static_cast<float>(k), static_cast<float>(k));
    SDL_RenderSetViewport(renderer_, nullptr);
    setWorldHdScale(hd);
    setWorldTarget(world_);
    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255);
    SDL_RenderClear(renderer_);
}

void Window::endWorld() {
#ifdef __3DS__
    SDL_N3DS_SetStereoTexture(world_);  // the 3D slider draws the world once per eye (does nothing once set)
#endif
    setWorldHdScale(1);
    setWorldFree(false, nullptr);
    setWorldTarget(nullptr);
    SDL_SetRenderTarget(renderer_, nullptr);
    SDL_RenderSetScale(renderer_, 1, 1);
    SDL_RenderSetViewport(renderer_, nullptr);
    const ScreenLayout& s = screenLayout();
    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255);
    SDL_RenderClear(renderer_);
    SDL_Rect dst{s.worldX, s.worldY, s.screenW, s.screenH};  // 1:1 when free, view * scale when pixel-perfect
    SDL_RenderCopy(renderer_, world_, nullptr, &dst);
}

void Window::repeatWorld() {
    SDL_SetRenderTarget(renderer_, nullptr);
    SDL_RenderSetScale(renderer_, 1, 1);
    SDL_RenderSetViewport(renderer_, nullptr);
    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255);
    SDL_RenderClear(renderer_);
    if (!world_) return;
    const ScreenLayout& s = screenLayout();
    SDL_Rect dst{s.worldX, s.worldY, s.screenW, s.screenH};
    SDL_RenderCopy(renderer_, world_, nullptr, &dst);
}

void Window::beginUi() {
    const float u = static_cast<float>(screenLayout().uiScale);
    SDL_RenderSetScale(renderer_, u, u);
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
}

void Window::beginMenuArea() {
    const ScreenLayout& s = screenLayout();
    SDL_Rect area{s.menuX, s.menuY, kVirtualWidth, kVirtualHeight};
    SDL_RenderSetViewport(renderer_, &area);
}

void Window::endMenuArea() { SDL_RenderSetViewport(renderer_, nullptr); }

void Window::endUi() {
    SDL_RenderSetViewport(renderer_, nullptr);
    SDL_RenderSetScale(renderer_, 1, 1);
}

void Window::present() { SDL_RenderPresent(renderer_); }

bool Window::setVSync(bool on) {
    if (!renderer_ || on == vsync_) return true;
    if (SDL_RenderSetVSync(renderer_, on ? 1 : 0) != 0) {
        SDL_Log("SDL_RenderSetVSync(%d) failed: %s", on ? 1 : 0, SDL_GetError());
        return false;
    }
    vsync_ = on;
    return true;
}

int Window::refreshRate() const {
    SDL_DisplayMode dm;
    const int display = window_ ? SDL_GetWindowDisplayIndex(window_) : 0;
    if (SDL_GetCurrentDisplayMode(display < 0 ? 0 : display, &dm) == 0 && dm.refresh_rate > 0) return dm.refresh_rate;
    return 60;
}

void Window::beginBottom() {
#ifdef __3DS__
    SDL_SetRenderTarget(renderer_, nullptr);
    SDL_N3DS_SetRenderScreen(renderer_, 1);
    SDL_RenderSetViewport(renderer_, nullptr);
    SDL_RenderSetScale(renderer_, 1, 1);
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
#endif
}

void Window::endBottom() {
#ifdef __3DS__
    SDL_N3DS_SetRenderScreen(renderer_, 0);
    SDL_RenderSetViewport(renderer_, nullptr);
#endif
}

void Window::toUi(SDL_Event& e) const {
    int ww = 1, wh = 1, ow = 1, oh = 1;
    SDL_GetWindowSize(window_, &ww, &wh);
    SDL_GetRendererOutputSize(renderer_, &ow, &oh);
#ifdef __3DS__
    // 3DS: the stylus already arrives in screen pixels (n3ds::touchToMouse) and the window keeps SDL's 1280x720 default
    // size, so the window -> output ratio would shrink every tap (a tap on Back at 20,16 landed at 6,5).
    ww = ow;
    wh = oh;
#endif
    const double u = screenLayout().uiScale;  // may be a half step (the editor's Medium)
    auto conv = [&](Sint32& x, Sint32& y) {
        x = static_cast<Sint32>(static_cast<double>(x) * ow / (ww > 0 ? ww : 1) / u);
        y = static_cast<Sint32>(static_cast<double>(y) * oh / (wh > 0 ? wh : 1) / u);
    };
    if (e.type == SDL_MOUSEMOTION) conv(e.motion.x, e.motion.y);
    else if (e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) conv(e.button.x, e.button.y);
}

}  // namespace mvr
