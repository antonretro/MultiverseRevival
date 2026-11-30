#pragma once

struct SDL_Renderer;
struct SDL_Texture;
struct SDL_Rect;

namespace mvr {

class LevelViewer;

// Options > LIVE PREVIEW (ours): draws the real game into `box` (device pixels) for the focused Options row `item`.
// `world` is the world pass's render target (Window::worldTarget, or any texture the viewer rendered into); it is copied
// at a whole number of screen pixels per game pixel (1:1 at 720p, 2:1 at 1080p), so Pixel grid / Smooth, HD textures and
// the view show exactly as they will. Window size / View / Full screen rows show the whole view (its shape); Pixel grid
// and HD textures zoom in 2x to show the pixels. The viewer's real HUD goes on top at the live UI-to-world size ratio.
// Leaves the renderer's scale, viewport and clip at their defaults (1, full, none).
void drawOptionsPreview(SDL_Renderer* r, SDL_Texture* world, LevelViewer& viewer, const SDL_Rect& box, int item);

}  // namespace mvr
