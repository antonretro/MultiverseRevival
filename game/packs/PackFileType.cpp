#include "game/packs/PackFileType.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shlobj.h>
#include <cwctype>
#endif

namespace mvr::packs {

#ifdef _WIN32
namespace {

constexpr const wchar_t* kProgId = L"MultiverseRevival.ThemePack";

bool setValue(const std::wstring& key, const std::wstring& value) {
    HKEY h = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, key.c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &h, nullptr) != ERROR_SUCCESS)
        return false;
    const LONG r = RegSetValueExW(h, nullptr, 0, REG_SZ, reinterpret_cast<const BYTE*>(value.c_str()),
                                  static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(h);
    return r == ERROR_SUCCESS;
}

bool getValue(const std::wstring& key, std::wstring& out, const wchar_t* name = nullptr) {
    wchar_t buf[2048];
    DWORD size = sizeof(buf);
    if (RegGetValueW(HKEY_CURRENT_USER, key.c_str(), name, RRF_RT_REG_SZ, nullptr, buf, &size) != ERROR_SUCCESS) return false;
    out.assign(buf);
    return true;
}

std::wstring lowerW(std::wstring s) {
    for (wchar_t& c : s) c = static_cast<wchar_t>(towlower(c));
    return s;
}

}  // namespace

bool registerPackFileType(std::string& error) {
    wchar_t exe[MAX_PATH * 4];
    const DWORD n = GetModuleFileNameW(nullptr, exe, static_cast<DWORD>(sizeof(exe) / sizeof(exe[0])));
    if (n == 0 || n >= sizeof(exe) / sizeof(exe[0])) {
        error = "Could not find the game's own file.";
        return false;
    }
    const std::wstring path(exe, n);
    const std::wstring classes = L"Software\\Classes\\";
    const std::wstring prog = classes + kProgId;
    const bool ok = setValue(classes + L".mvrpack", kProgId) &&
                    setValue(prog, L"Multiverse Revival theme pack") &&
                    setValue(prog + L"\\DefaultIcon", L"\"" + path + L"\",0") &&
                    setValue(prog + L"\\shell\\open\\command", L"\"" + path + L"\" \"%1\"");
    if (!ok) {
        error = "Windows did not allow the change.";
        return false;
    }
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);  // Explorer picks up the new icon / open command
    return true;
}

bool unregisterPackFileType(std::string& error) {
    wchar_t exe[MAX_PATH * 4];
    const DWORD n = GetModuleFileNameW(nullptr, exe, static_cast<DWORD>(sizeof(exe) / sizeof(exe[0])));
    if (n == 0 || n >= sizeof(exe) / sizeof(exe[0])) {
        error = "Could not find the game's own file.";
        return false;
    }
    const std::wstring classes = L"Software\\Classes\\";
    const std::wstring prog = classes + kProgId;
    std::wstring command;
    if (!getValue(prog + L"\\shell\\open\\command", command)) {
        error = ".mvrpack files are not set to open with the game.";
        return false;
    }
    if (lowerW(command) != lowerW(L"\"" + std::wstring(exe, n) + L"\" \"%1\"")) {
        error = "They are set to open with another copy of the game; nothing changed.";
        return false;
    }
    if (RegDeleteTreeW(HKEY_CURRENT_USER, prog.c_str()) != ERROR_SUCCESS) {
        error = "Windows did not allow the change.";
        return false;
    }
    std::wstring ext;
    if (getValue(classes + L".mvrpack", ext) && ext == kProgId) {
        HKEY h = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, (classes + L".mvrpack").c_str(), 0, KEY_SET_VALUE, &h) == ERROR_SUCCESS) {
            RegDeleteValueW(h, nullptr);  // our default value only; Explorer's OpenWithProgids etc. stay
            RegCloseKey(h);
        }
        RegDeleteKeyW(HKEY_CURRENT_USER, (classes + L".mvrpack").c_str());  // only succeeds when nothing else is in it
    }
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
    return true;
}
bool packFileTypeOverridden() {
    std::wstring prog;
    if (!getValue(L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\FileExts\\.mvrpack\\UserChoice", prog, L"ProgId"))
        return false;
    return lowerW(prog) != lowerW(kProgId);
}
#else
bool packFileTypeOverridden() { return false; }
bool registerPackFileType(std::string& error) {
    error = "Only on Windows.";
    return false;
}
bool unregisterPackFileType(std::string& error) {
    error = "Only on Windows.";
    return false;
}
#endif

}  // namespace mvr::packs
