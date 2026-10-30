#pragma once
#include <string>

namespace mvr {

// Native Open / Save dialogs (Windows common dialogs). Empty string when the user cancels or when the platform has no
// dialog (the editor then keeps its own file list). Filters use the Win32 shape: "Label\0*.map;*.sfmb_map\0\0".
std::string openFileDialog(const std::string& title, const std::string& filter, const std::string& initialDir = std::string());
std::string saveFileDialog(const std::string& title, const std::string& filter, const std::string& defaultName,
                           const std::string& initialDir = std::string());

}  // namespace mvr
