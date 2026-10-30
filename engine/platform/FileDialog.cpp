#include "engine/platform/FileDialog.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <commdlg.h>
#include <algorithm>
#include <iterator>
#include <vector>

namespace mvr {
namespace {

std::wstring widen(const std::string& s) {
    if (s.empty()) return std::wstring();
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), w.data(), n);
    return w;
}

std::string narrow(const wchar_t* w) {
    if (!w || !*w) return std::string();
    const int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    std::string s(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w, -1, s.data(), n, nullptr, nullptr);
    if (!s.empty() && s.back() == '\0') s.pop_back();
    return s;
}

// The dialog wants a double-NUL terminated wide filter; our callers pass the plain UTF-8 filter string that already
// ends with one NUL, so copy it as wide (the inner NULs survive) and add the final terminator.
std::wstring wideFilter(const std::string& filter) {
    std::wstring out;
    for (char ch : filter) out.push_back(ch == '\0' ? L'\0' : static_cast<wchar_t>(static_cast<unsigned char>(ch)));
    out.push_back(L'\0');
    out.push_back(L'\0');
    return out;
}

}  // namespace

std::string openFileDialog(const std::string& title, const std::string& filter, const std::string& initialDir) {
    wchar_t file[32768] = {};
    const std::wstring filterW = wideFilter(filter);
    const std::wstring titleW = widen(title);
    const std::wstring dirW = widen(initialDir);
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.lpstrFilter = filterW.c_str();
    ofn.lpstrFile = file;
    ofn.nMaxFile = static_cast<DWORD>(std::size(file));
    ofn.lpstrTitle = titleW.empty() ? nullptr : titleW.c_str();
    ofn.lpstrInitialDir = dirW.empty() ? nullptr : dirW.c_str();
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_EXPLORER;
    if (!GetOpenFileNameW(&ofn)) return std::string();
    return narrow(file);
}

std::string saveFileDialog(const std::string& title, const std::string& filter, const std::string& defaultName,
                           const std::string& initialDir) {
    wchar_t file[32768] = {};
    const std::wstring nameW = widen(defaultName);
    if (!nameW.empty() && nameW.size() + 1 < std::size(file))
        std::copy(nameW.begin(), nameW.end(), file);
    const std::wstring filterW = wideFilter(filter);
    const std::wstring titleW = widen(title);
    const std::wstring dirW = widen(initialDir);
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.lpstrFilter = filterW.c_str();
    ofn.lpstrFile = file;
    ofn.nMaxFile = static_cast<DWORD>(std::size(file));
    ofn.lpstrTitle = titleW.empty() ? nullptr : titleW.c_str();
    ofn.lpstrInitialDir = dirW.empty() ? nullptr : dirW.c_str();
    ofn.lpstrDefExt = L"map";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_EXPLORER;
    if (!GetSaveFileNameW(&ofn)) return std::string();
    return narrow(file);
}

}  // namespace mvr

#else  // no native dialog: the editor's own file list still works

namespace mvr {
std::string openFileDialog(const std::string&, const std::string&, const std::string&) { return std::string(); }
std::string saveFileDialog(const std::string&, const std::string&, const std::string&, const std::string&) { return std::string(); }
}  // namespace mvr

#endif
