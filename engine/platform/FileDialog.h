#pragma once
#include <string>

namespace mvr {

// Native Open / Save dialogs (Windows common dialogs). Empty string when the user cancels or when the platform has no
// dialog (the editor then keeps its own file list). Filters use the Win32 shape: "Label\0*.map;*.sfmb_map\0\0".
std::string openFileDialog(const std::string& title, const std::string& filter, const std::string& initialDir = std::string());
// `ext` (".mmr", ".sfmb_map"): the file must end with it. The dialog adds it to a name typed without it, and a name typed
// with another ending gets it APPENDED ("World 1.5" -> "World 1.5.mmr", never cut to "World 1.mmr"). When that appended
// name already exists, the player is asked before it is replaced (No: the dialog opens again), because the dialog's own
// overwrite prompt only saw the name as typed (#122 review).
std::string saveFileDialog(const std::string& title, const std::string& filter, const std::string& defaultName,
                           const std::string& initialDir = std::string(), const std::string& ext = std::string());

// The path with `ext` appended unless it already ends with it (case ignored). Used by saveFileDialog; plain string work.
std::string withFileExt(const std::string& path, const std::string& ext);

}  // namespace mvr
