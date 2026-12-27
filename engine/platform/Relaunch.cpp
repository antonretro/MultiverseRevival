#include "engine/platform/Relaunch.h"

#include <SDL.h>
#include <cstdio>
#include <filesystem>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#elif defined(__linux__) && !defined(__ANDROID__)
#include <fcntl.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#elif defined(__ANDROID__)
#include <jni.h>
#endif

namespace mvr::relaunch {

namespace {
bool g_exitAfterQuit = false;
#if defined(__ANDROID__)
// N-14: com.antonretro.multiverse.MultiverseActivity.canRestart() / scheduleRestart(activity), through the activity's class
// loader (as game/screens/BugReport.cpp). withActivity: the method takes the Activity (scheduleRestart, lanHostStart, lanHostStop).
bool callActivity(const char* method, bool withActivity) {
    JNIEnv* env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
    jobject activity = env ? static_cast<jobject>(SDL_AndroidGetActivity()) : nullptr;
    if (!activity) return false;
    bool out = false;
    jclass actCls = env->GetObjectClass(activity);
    jmethodID getLoader = env->GetMethodID(actCls, "getClassLoader", "()Ljava/lang/ClassLoader;");
    jobject loader = getLoader ? env->CallObjectMethod(activity, getLoader) : nullptr;
    jclass loaderCls = env->FindClass("java/lang/ClassLoader");
    jmethodID loadClass = env->GetMethodID(loaderCls, "loadClass", "(Ljava/lang/String;)Ljava/lang/Class;");
    jstring cname = env->NewStringUTF("com.antonretro.multiverse.MultiverseActivity");
    jclass cls = loader && loadClass ? static_cast<jclass>(env->CallObjectMethod(loader, loadClass, cname)) : nullptr;
    if (env->ExceptionCheck()) { env->ExceptionClear(); cls = nullptr; }
    if (cls) {
        jmethodID m = env->GetStaticMethodID(cls, method, withActivity ? "(Landroid/app/Activity;)Z" : "()Z");
        if (m) out = withActivity ? env->CallStaticBooleanMethod(cls, m, activity) : env->CallStaticBooleanMethod(cls, m);
        if (env->ExceptionCheck()) { env->ExceptionClear(); out = false; }
        env->DeleteLocalRef(cls);
    }
    env->DeleteLocalRef(cname);
    env->DeleteLocalRef(loaderCls);
    if (loader) env->DeleteLocalRef(loader);
    env->DeleteLocalRef(actCls);
    env->DeleteLocalRef(activity);
    return out;
}
#endif
Plan& plan() {
    static Plan p;
    return p;
}
bool& captured() {
    static bool c = false;
    return c;
}

#if defined(_WIN32)
std::string toUtf8(const wchar_t* w, int n = -1) {
    if (!w) return {};
    const int len = WideCharToMultiByte(CP_UTF8, 0, w, n, nullptr, 0, nullptr, nullptr);
    if (len <= 0) return {};
    std::string s(static_cast<size_t>(len), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w, n, s.data(), len, nullptr, nullptr);
    if (n < 0 && !s.empty() && s.back() == '\0') s.pop_back();
    return s;
}
std::wstring toWide(const std::string& s) {
    if (s.empty()) return {};
    const int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<size_t>(len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), w.data(), len);
    return w;
}
#endif
}  // namespace

void captureLaunch() {
    Plan& p = plan();
    p = Plan{};
    captured() = true;
#if defined(_WIN32)
    wchar_t buf[32768];
    const DWORD n = GetModuleFileNameW(nullptr, buf, static_cast<DWORD>(std::size(buf)));
    if (n > 0 && n < std::size(buf)) p.exe = toUtf8(buf, static_cast<int>(n));
    int count = 0;
    if (LPWSTR* wargv = CommandLineToArgvW(GetCommandLineW(), &count)) {
        for (int i = 1; i < count; ++i) p.args.push_back(toUtf8(wargv[i]));
        LocalFree(wargv);
    }
    const DWORD d = GetCurrentDirectoryW(static_cast<DWORD>(std::size(buf)), buf);
    if (d > 0 && d < std::size(buf)) p.workDir = toUtf8(buf, static_cast<int>(d));
#elif defined(__linux__) && !defined(__ANDROID__)
    std::error_code ec;
    p.exe = std::filesystem::read_symlink("/proc/self/exe", ec).string();
    if (FILE* f = std::fopen("/proc/self/cmdline", "rb")) {  // NUL-separated argv
        std::string all;
        char chunk[4096];
        for (size_t n; (n = std::fread(chunk, 1, sizeof chunk, f)) > 0;) all.append(chunk, n);
        std::fclose(f);
        size_t start = all.find('\0');  // skip argv[0]
        while (start != std::string::npos && start + 1 < all.size()) {
            const size_t end = all.find('\0', start + 1);
            p.args.push_back(all.substr(start + 1, end == std::string::npos ? std::string::npos : end - start - 1));
            start = end;
        }
    }
    p.workDir = std::filesystem::current_path(ec).string();
#endif
}

const Plan& launchPlan() {
    if (!captured()) captureLaunch();
    return plan();
}

bool supported() {
#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
    return true;
#elif defined(__ANDROID__)
    static const bool can = callActivity("canRestart", false);  // Android 7-9 (N-14)
    return can;
#else
    return false;
#endif
}

std::string quoteArg(const std::string& a) {
    if (!a.empty() && a.find_first_of(" \t\n\v\"") == std::string::npos) return a;
    std::string out = "\"";
    size_t slashes = 0;
    for (const char c : a) {
        if (c == '\\') { ++slashes; continue; }
        if (c == '"') out.append(slashes * 2 + 1, '\\');  // backslashes before a quote are doubled, the quote escaped
        else out.append(slashes, '\\');
        slashes = 0;
        out.push_back(c);
    }
    out.append(slashes * 2, '\\');  // before the closing quote
    out.push_back('"');
    return out;
}

std::string commandLine(const Plan& p) {
    std::string s = quoteArg(p.exe);
    for (const std::string& a : p.args) s += " " + quoteArg(a);
    return s;
}

bool exitAfterQuit() { return g_exitAfterQuit; }

bool spawnProcess([[maybe_unused]] const Plan& p) {
#if defined(__ANDROID__)
    // The activity starts the app again shortly (AlarmManager); this process must then end after the clean quit, or the
    // next activity would reuse its old native state (app/main.cpp calls std::_Exit(0) when exitAfterQuit()).
    g_exitAfterQuit = callActivity("scheduleRestart", true);
    SDL_Log(g_exitAfterQuit ? "Restart: scheduled by the activity" : "Restart: the activity could not schedule it");
    return g_exitAfterQuit;
#endif
    if (p.exe.empty()) return false;
#if defined(_WIN32)
    const std::wstring exe = toWide(p.exe), dir = toWide(p.workDir);
    std::wstring cmd = toWide(commandLine(p));  // CreateProcessW may write into it
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, dir.empty() ? nullptr : dir.c_str(), &si, &pi)) {
        SDL_Log("Restart: CreateProcess failed (error %lu) for %s", static_cast<unsigned long>(GetLastError()), p.exe.c_str());
        return false;
    }
    CloseHandle(pi.hThread);  // not waited for: the new copy runs on its own
    CloseHandle(pi.hProcess);
    SDL_Log("Restart: started %s (pid %lu)", p.exe.c_str(), static_cast<unsigned long>(pi.dwProcessId));
    return true;
#elif defined(__linux__) && !defined(__ANDROID__)
    // Everything the child needs is made BEFORE fork(): the game has other threads (audio, loaders), so the child may only
    // make async-signal-safe calls (close, chdir, execv, write, _exit), never malloc.
    std::vector<char*> argv;
    argv.push_back(const_cast<char*>(p.exe.c_str()));
    for (const std::string& a : p.args) argv.push_back(const_cast<char*>(a.c_str()));
    argv.push_back(nullptr);
    const char* exe = p.exe.c_str();
    const char* dir = p.workDir.empty() ? nullptr : p.workDir.c_str();
    // Inherited descriptors: SDL / the game open some without O_CLOEXEC, so the new copy may inherit a few (harmless: files
    // and sockets it never uses, released when it exits). Closing every one is not cheap or portable; this pipe is marked.
    int ready[2];  // closed on exec (O_CLOEXEC): a byte arrives only when exec failed
    if (pipe2(ready, O_CLOEXEC) != 0) return false;
    const pid_t pid = fork();
    if (pid < 0) { close(ready[0]); close(ready[1]); return false; }
    if (pid == 0) {
        close(ready[0]);
        if (dir && chdir(dir) != 0) {}
        execv(exe, argv.data());
        const char fail = 1;
        if (write(ready[1], &fail, 1) < 0) {}
        _exit(127);
    }
    close(ready[1]);
    char b = 0;
    const ssize_t got = read(ready[0], &b, 1);
    close(ready[0]);
    if (got > 0) { waitpid(pid, nullptr, 0); SDL_Log("Restart: could not start %s", p.exe.c_str()); return false; }
    SDL_Log("Restart: started %s (pid %d)", p.exe.c_str(), static_cast<int>(pid));
    return true;
#else
    return false;
#endif
}

bool restart(const std::function<bool()>& save, const Plan& p, const Spawner& spawn) {
#if defined(__ANDROID__)
    if (!supported()) return false;  // no exe path on Android: the activity restarts itself (spawnProcess)
#else
    if (!supported() || p.exe.empty()) return false;
#endif
    if (save && !save()) {
        SDL_Log("Restart: the config could not be saved; not restarting");
        return false;
    }
    return spawn && spawn(p);
}

}  // namespace mvr::relaunch

namespace mvr::platform {
void lanHosting(bool on) {
#if defined(__ANDROID__)
    static bool held = false;
    if (on == held) return;
    const bool ok = relaunch::callActivity(on ? "lanHostStart" : "lanHostStop", true);
    held = on && ok;
#else
    (void)on;
#endif
}
}  // namespace mvr::platform
