#include "engine/platform/FileDialog.h"

#include <algorithm>
#include <utility>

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

bool hasOpenFileDialog() { return true; }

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

#elif defined(__ANDROID__)  // the system picker (FilePickBridge.java, #78)

#include <SDL.h>
#include <jni.h>

namespace mvr {
namespace {

std::function<void()> gBackgroundHook;

// com.antonretro.multiverse.FilePickBridge, through the activity's class loader (as engine/net/HttpAndroid.cpp).
jclass bridgeClass(JNIEnv* env, jobject activity) {
    jclass actCls = env->GetObjectClass(activity);
    jmethodID getLoader = env->GetMethodID(actCls, "getClassLoader", "()Ljava/lang/ClassLoader;");
    jobject loader = getLoader ? env->CallObjectMethod(activity, getLoader) : nullptr;
    jclass loaderCls = env->FindClass("java/lang/ClassLoader");
    jmethodID loadClass = env->GetMethodID(loaderCls, "loadClass", "(Ljava/lang/String;)Ljava/lang/Class;");
    jstring name = env->NewStringUTF("com.antonretro.multiverse.FilePickBridge");
    jclass cls = loader && loadClass ? static_cast<jclass>(env->CallObjectMethod(loader, loadClass, name)) : nullptr;
    if (env->ExceptionCheck()) { env->ExceptionClear(); cls = nullptr; }
    env->DeleteLocalRef(name);
    env->DeleteLocalRef(loaderCls);
    if (loader) env->DeleteLocalRef(loader);
    env->DeleteLocalRef(actCls);
    return cls;
}

// Shows the picker and waits for it. The game thread keeps pumping, so SDL pauses (and gives its window back) as for any
// other app in front: SDL_PumpEvents itself sleeps until the player returns.
std::vector<std::string> pick(bool multiple) {
    std::vector<std::string> out;
    JNIEnv* env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
    jobject activity = env ? static_cast<jobject>(SDL_AndroidGetActivity()) : nullptr;
    if (!activity) return out;
    jclass bridge = bridgeClass(env, activity);
    jmethodID open = bridge ? env->GetStaticMethodID(bridge, "open", "(Landroid/app/Activity;Z)Z") : nullptr;
    jmethodID poll = open ? env->GetStaticMethodID(bridge, "poll", "()[Ljava/lang/String;") : nullptr;
    jmethodID cancel = poll ? env->GetStaticMethodID(bridge, "cancel", "()V") : nullptr;
    if (env->ExceptionCheck()) env->ExceptionClear();
    if (cancel && env->CallStaticBooleanMethod(bridge, open, activity, static_cast<jboolean>(multiple))) {
        for (;;) {
            SDL_PumpEvents();
            // SDL waits to pause until its background events have been read; nothing else reads them during this loop.
            SDL_Event e;
            while (SDL_PeepEvents(&e, 1, SDL_GETEVENT, SDL_APP_WILLENTERBACKGROUND, SDL_APP_DIDENTERBACKGROUND) > 0)
                if (e.type == SDL_APP_WILLENTERBACKGROUND && gBackgroundHook) gBackgroundHook();
            if (SDL_HasEvent(SDL_QUIT) || SDL_HasEvent(SDL_APP_TERMINATING)) {
                env->CallStaticVoidMethod(bridge, cancel);
                break;
            }
            if (jobjectArray res = static_cast<jobjectArray>(env->CallStaticObjectMethod(bridge, poll))) {
                const jsize n = env->GetArrayLength(res);
                for (jsize i = 0; i < n; ++i) {
                    jstring s = static_cast<jstring>(env->GetObjectArrayElement(res, i));
                    if (const char* c = s ? env->GetStringUTFChars(s, nullptr) : nullptr) {
                        out.emplace_back(c);
                        env->ReleaseStringUTFChars(s, c);
                    }
                    if (s) env->DeleteLocalRef(s);
                }
                env->DeleteLocalRef(res);
                break;
            }
            SDL_Delay(16);
        }
    }
    if (env->ExceptionCheck()) env->ExceptionClear();
    if (bridge) env->DeleteLocalRef(bridge);
    env->DeleteLocalRef(activity);
    // Taps and keys from before the picker opened must not press the menu under it.
    // (Releases stay, so nothing is left held down.)
    for (const Uint32 type : {SDL_KEYDOWN, SDL_MOUSEBUTTONDOWN, SDL_FINGERDOWN, SDL_CONTROLLERBUTTONDOWN, SDL_JOYBUTTONDOWN})
        SDL_FlushEvent(type);
    return out;
}

}  // namespace

std::vector<std::string> openFilesDialog(const std::string&, const std::string& filter, const std::string&) {
    std::vector<std::string> out;
    const std::vector<std::string> picked = pick(true);
    for (const std::string& p : picked)
        if (matchesFileFilter(p, filter)) out.push_back(p);
    // Android's picker cannot grey out other kinds of files.
    if (out.size() < picked.size())
        SDL_AndroidShowToast(out.empty() ? "That kind of file can't be imported here." : "Some files were skipped: wrong kind.", 1, -1, 0, 0);
    return out;
}
std::string openFileDialog(const std::string&, const std::string& filter, const std::string&) {
    const std::vector<std::string> picked = pick(false);
    if (picked.empty()) return {};
    if (matchesFileFilter(picked.front(), filter)) return picked.front();
    SDL_AndroidShowToast("That kind of file can't be imported here.", 1, -1, 0, 0);
    return {};
}
std::string saveFileDialog(const std::string&, const std::string&, const std::string&, const std::string&, const std::string&) {
    return std::string();
}
bool hasOpenFileDialog() { return true; }
void setFileDialogBackgroundHook(std::function<void()> hook) { gBackgroundHook = std::move(hook); }
}  // namespace mvr

#else  // no native dialog: the editor's own file list still works

namespace mvr {
std::string openFileDialog(const std::string&, const std::string&, const std::string&) { return std::string(); }
std::string saveFileDialog(const std::string&, const std::string&, const std::string&, const std::string&, const std::string&) {
    return std::string();
}
bool hasOpenFileDialog() { return false; }
}  // namespace mvr

#endif

namespace mvr {
#ifndef __ANDROID__
std::vector<std::string> openFilesDialog(const std::string& title, const std::string& filter, const std::string& initialDir) {
    const std::string one = openFileDialog(title, filter, initialDir);
    return one.empty() ? std::vector<std::string>{} : std::vector<std::string>{one};
}
void setFileDialogBackgroundHook(std::function<void()>) {}
#endif

bool matchesFileFilter(const std::string& name, const std::string& filter) {
    auto lower = [](std::string s) {
        for (char& c : s) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        return s;
    };
    const size_t a = filter.find('\0');
    if (a == std::string::npos) return true;  // no patterns given
    const std::string pats = lower(filter.substr(a + 1, filter.find('\0', a + 1) - a - 1)), n = lower(name);
    for (size_t i = 0; i < pats.size();) {
        const size_t end = std::min(pats.find(';', i), pats.size());
        std::string p = pats.substr(i, end - i);
        if (p == "*.*" || p == "*") return true;
        if (!p.empty() && p[0] == '*') p.erase(0, 1);
        if (!p.empty() && n.size() >= p.size() && n.compare(n.size() - p.size(), p.size(), p) == 0) return true;
        i = end + 1;
    }
    return pats.empty();
}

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
