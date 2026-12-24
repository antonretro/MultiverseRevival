#pragma once
// GPU path of the Wonder 3D background (Beta 5.5): raw OpenGL 3.3 (desktop) drawing into its own FBO-backed texture that the 2D SDL
// renderer then copies into the world. Needs the SDL renderer to run on its OpenGL backend (engine/platform/Window.cpp sets it;
// MVR_RENDER_DRIVER switches back). The CPU path in Backdrop3D.cpp is the fallback when this returns false / is not available.
//
// How it shares the context: SDL's OpenGL renderer owns the GL context and the window. We never create another one. Per frame:
// SDL_RenderFlush (SDL's queued draws go first), save the GL state we touch, bind our FBO whose colour attachment is the GL texture
// of an SDL target texture (SDL_GL_BindTexture reads the id), draw with our own shaders, resolve MSAA into it, restore the state,
// and the caller SDL_RenderCopy's that texture into the world.
#include "game/render/Backdrop3D.h"

struct SDL_Renderer;
struct SDL_Texture;

namespace mvr {

struct B3Gl;  // GL objects: shaders, per-mesh buffers, textures, FBOs

// Only for tools/wonder/bake_layers.cpp, which turns a layered world into flat see-through pictures for the consoles (Backdrop::
// useFlat): a plain grey behind the pieces instead of the sky, and the sky height the haze is read at (screen height * scale + offset).
struct B3Bake { bool on = false, plain = false; float grey = 0, skyScale = 1, skyOffset = 0; };
inline B3Bake gB3Bake;

bool b3glSupported(SDL_Renderer* r);  // the renderer is the OpenGL backend and GL 3.3 functions load
B3Gl* b3glCreate(SDL_Renderer* r, const Scene3D& scene);  // uploads the scene; nullptr on failure
void b3glDestroy(B3Gl* g);
// Draws the scene (sky, meshes with the palette's shading) for `cam`; returns the SDL texture holding the picture (owned by g), or nullptr.
void b3glSetHalf(B3Gl* g, bool on);  // half the picture size each way (a busy card); the timing starts over
double b3glGpuMs(const B3Gl* g);  // smoothed GPU time of the 3D pass in ms (0 until the first timer query returns)
SDL_Texture* b3glDraw(B3Gl* g, SDL_Renderer* r, const Scene3D& scene, const B3Camera& cam, double seconds, const B3Blocks* blocks = nullptr);

}  // namespace mvr
