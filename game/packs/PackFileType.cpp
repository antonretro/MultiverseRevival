#include "game/packs/PackFileType.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shlobj.h>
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
#else
bool registerPackFileType(std::string& error) {
    error = "Only on Windows.";
    return false;
}
#endif

}  // namespace mvr::packs
