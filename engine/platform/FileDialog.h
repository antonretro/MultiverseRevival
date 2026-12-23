#pragma once
#include <functional>
#include <string>
#include <vector>

namespace mvr {

// Native Open / Save dialogs (Windows common dialogs; Open also on Android, where the picked file is a copy in the app's
// cache with its own name, valid until the next pick). Empty string when the user cancels or when the platform has no
// dialog (the editor then keeps its own file list). Filters use the Win32 shape: "Label\0*.map;*.sfmb_map\0\0".
std::string openFileDialog(const std::string& title, const std::string& filter, const std::string& initialDir = std::string());
// The same with several files at once where the platform's picker allows it (Android); one file elsewhere.
std::vector<std::string> openFilesDialog(const std::string& title, const std::string& filter, const std::string& initialDir = std::string());
// True when openFileDialog can show a picker here (Windows, Android).
bool hasOpenFileDialog();
// Android: called while the picker covers the game, in place of the app's own "going to the background" handling.
void setFileDialogBackgroundHook(std::function<void()> hook);
// True when `name` fits the first "Label\0*.a;*.b" pair of `filter` (case ignored). Plain string work.
bool matchesFileFilter(const std::string& name, const std::string& filter);
// The Export filters. Built with their length: a plain literal stops at its first NUL, so the dialog got no "*.mmr" pattern.
inline std::string mmrFileFilter() {
    static constexpr char k[] = "Multiverse Revival level (*.mmr)\0*.mmr\0";
    return std::string(k, sizeof k);
}
inline std::string classicFileFilter() {
    static constexpr char k[] = "Mario Multiverse 2.1 level (*.sfmb_map)\0*.sfmb_map\0";
    return std::string(k, sizeof k);
}
inline std::string oldMapFileFilter() {
    static constexpr char k[] = "Older Mario Multiverse level (*.map)\0*.map\0";
    return std::string(k, sizeof k);
}
// `ext` (".mmr", ".sfmb_map"): the file must end with it. The dialog adds it to a name typed without it, and a name typed
// with another ending gets it APPENDED ("World 1.5" -> "World 1.5.mmr", never cut to "World 1.mmr"). When that appended
// name already exists, the player is asked before it is replaced (No: the dialog opens again), because the dialog's own
// overwrite prompt only saw the name as typed (#122 review).
std::string saveFileDialog(const std::string& title, const std::string& filter, const std::string& defaultName,
                           const std::string& initialDir = std::string(), const std::string& ext = std::string());

// The path with `ext` appended unless it already ends with it (case ignored). Used by saveFileDialog; plain string work.
std::string withFileExt(const std::string& path, const std::string& ext);

}  // namespace mvr
