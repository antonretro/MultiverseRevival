#pragma once
// Background PNG decode for pictures a style switch is about to need (ours). The theme picker asks for a style's big
// pictures once a card has had focus for a moment; TextureCache::get() finds the decoded surface here and only uploads
// it. Up to two workers, a byte cap on what is kept, and a newer request cancels the older one's queued files.
#include <filesystem>
#include <vector>

struct SDL_Surface;

namespace mvr::prefetch {

// Decodes these files in the background (biggest first is the caller's order). Files of an earlier request that have
// not started are dropped; decoded ones stay until taken or pushed out by the byte cap (Android 24 MiB, desktop 96 MiB).
void request(const std::vector<std::filesystem::path>& files);
// A decoded surface for `file` (the caller frees it), waiting for a decode already running; nullptr when it was never
// requested, is still queued (it is then dropped: the caller loads it itself) or failed.
SDL_Surface* take(const std::filesystem::path& file);
// Theme picker pictures (b6-pickerperf): like request(), but nothing already asked for is cancelled (the picture being
// warmed up must not drop the focused card's switch prefetch, nor the other way round).
void add(const std::vector<std::filesystem::path>& files);
// How many of these files are still queued or decoding (0 = all decoded, failed, taken, or never asked for). Never waits.
int pending(const std::vector<std::filesystem::path>& files);
// Drops these add()ed files: queued ones are not decoded, decoded ones nobody took are freed (a running decode finishes and
// is kept until the byte cap pushes it out). Files a request() also asked for are kept.
void forget(const std::vector<std::filesystem::path>& files);
// While one lives (UI thread), take() copies a file a switch request() asked for instead of taking it, so drawing a picker
// picture never uses up the focused card's Apply prefetch; add()ed files are still taken.
struct ShareScope {
    ShareScope();
    ~ShareScope();
    ShareScope(const ShareScope&) = delete;
    ShareScope& operator=(const ShareScope&) = delete;
};
// Joins the workers and frees every decoded picture (before IMG_Quit at exit).
void shutdown();
// Counters for the timing test.
struct Stats { int requested = 0, hits = 0, queuedMisses = 0; };
Stats stats();

}  // namespace mvr::prefetch
