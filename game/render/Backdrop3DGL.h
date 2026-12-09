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

bool b3glSupported(SDL_Renderer* r);  // the renderer is the OpenGL backend and GL 3.3 functions load
B3Gl* b3glCreate(SDL_Renderer* r, const Scene3D& scene);  // uploads the scene; nullptr on failure
void b3glDestroy(B3Gl* g);
// Draws the scene (sky, meshes with the palette's shading) for `cam`; returns the SDL texture holding the picture (owned by g), or nullptr.
double b3glGpuMs(const B3Gl* g);  // smoothed GPU time of the 3D pass in ms (0 until the first timer query returns)
// insts: the instances to draw this frame (Backdrop3D's repeated copies; drift already folded into t when 0).
SDL_Texture* b3glDraw(B3Gl* g, SDL_Renderer* r, const Scene3D& scene, const std::vector<B3Instance>& insts, const B3Camera& cam, double seconds);

}  // namespace mvr
