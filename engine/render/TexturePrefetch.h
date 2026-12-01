#pragma once
// Background PNG decode for pictures a style switch is about to need (ours). The theme picker asks for a style's big
// pictures once a card has had focus for a moment; TextureCache::get() finds the decoded surface here and only uploads
// it. Two worker threads, a byte cap on what is kept, and a newer request cancels the older one's queued files.
#include <filesystem>
#include <vector>

struct SDL_Surface;

namespace mvr::prefetch {

// Decodes these files in the background (biggest first is the caller's order). Files of an earlier request that have
// not started are dropped; decoded ones stay until taken or pushed out by the byte cap (96 MB of pixels).
void request(const std::vector<std::filesystem::path>& files);
// A decoded surface for `file` (the caller frees it), waiting for a decode already running; nullptr when it was never
// requested, is still queued (it is then dropped: the caller loads it itself) or failed.
SDL_Surface* take(const std::filesystem::path& file);
// Joins the workers and frees every decoded picture (before IMG_Quit at exit).
void shutdown();
// Counters for the timing test.
struct Stats { int requested = 0, hits = 0, queuedMisses = 0; };
Stats stats();

}  // namespace mvr::prefetch
