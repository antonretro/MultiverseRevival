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
                           const std::string& initialDir, const std::string& ext) {
    std::string name = defaultName;
    const std::wstring filterW = wideFilter(filter);
    const std::wstring titleW = widen(title);
    const std::wstring dirW = widen(initialDir);
    const std::wstring extW = widen(!ext.empty() && ext[0] == '.' ? ext.substr(1) : (ext.empty() ? std::string("map") : ext));
    for (;;) {
        wchar_t file[32768] = {};
        const std::wstring nameW = widen(name);
        if (!nameW.empty() && nameW.size() + 1 < std::size(file))
            std::copy(nameW.begin(), nameW.end(), file);
        OPENFILENAMEW ofn{};
        ofn.lStructSize = sizeof(ofn);
        ofn.lpstrFilter = filterW.c_str();
        ofn.lpstrFile = file;
        ofn.nMaxFile = static_cast<DWORD>(std::size(file));
        ofn.lpstrTitle = titleW.empty() ? nullptr : titleW.c_str();
        ofn.lpstrInitialDir = dirW.empty() ? nullptr : dirW.c_str();
        ofn.lpstrDefExt = extW.c_str();
        ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_EXPLORER;
        if (!GetSaveFileNameW(&ofn)) return std::string();
        const std::string picked = narrow(file);
        if (ext.empty()) return picked;
        const std::string out = withFileExt(picked, ext);
        if (out == picked || GetFileAttributesW(widen(out).c_str()) == INVALID_FILE_ATTRIBUTES) return out;
        // The dialog asked about the name as typed; the file really written is the appended one, which exists.
        const std::string leaf = out.substr(out.find_last_of("\\/") == std::string::npos ? 0 : out.find_last_of("\\/") + 1);
        const std::wstring msg = widen(leaf + " already exists.\nDo you want to replace it?");
        const int a = MessageBoxW(nullptr, msg.c_str(), titleW.empty() ? L"Save" : titleW.c_str(),
                                  MB_YESNOCANCEL | MB_ICONWARNING | MB_DEFBUTTON2);
        if (a == IDYES) return out;
        if (a != IDNO) return std::string();
        name = leaf;  // No: pick again, starting from that name
    }
}

}  // namespace mvr

#else  // no native dialog: the editor's own file list still works

namespace mvr {
std::string openFileDialog(const std::string&, const std::string&, const std::string&) { return std::string(); }
std::string saveFileDialog(const std::string&, const std::string&, const std::string&, const std::string&, const std::string&) {
    return std::string();
}
}  // namespace mvr

#endif

namespace mvr {
std::string withFileExt(const std::string& path, const std::string& ext) {
    if (ext.empty() || path.size() < ext.size()) return path + ext;
    for (size_t i = 0; i < ext.size(); ++i) {
        char a = path[path.size() - ext.size() + i], b = ext[i];
        if (a >= 'A' && a <= 'Z') a = static_cast<char>(a - 'A' + 'a');
        if (b >= 'A' && b <= 'Z') b = static_cast<char>(b - 'A' + 'a');
        if (a != b) return path + ext;
    }
    return path;
}
}  // namespace mvr
