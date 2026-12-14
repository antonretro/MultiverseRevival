#include "game/screens/BugReport.h"
#include <SDL_image.h>
#ifdef __ANDROID__
#include <SDL_system.h>
#include <jni.h>
#endif
#include <miniz.h>
#include <cctype>
#include <ctime>
#include <deque>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include <vector>
#include "game/states/LevelViewer.h"

namespace mvr::bugreport {
namespace fs = std::filesystem;

namespace {
std::mutex gMutex;
std::deque<std::string> gLines;
SDL_LogOutputFunction gPrev = nullptr;
void* gPrevData = nullptr;
constexpr size_t kKeep = 200;

void ringOut(void* data, int category, SDL_LogPriority priority, const char* message) {
    {
        std::lock_guard<std::mutex> lock(gMutex);
        gLines.emplace_back(message ? message : "");
        while (gLines.size() > kKeep) gLines.pop_front();
    }
    if (gPrev) gPrev(gPrevData, category, priority, message);
    (void)data;
}

#ifdef __ANDROID__
// com.antonretro.multiverse.ReportBridge.saveToDownloads(src, name): the shared Downloads path, or "" when it could not copy.
// The class comes through the activity's class loader (as engine/net/HttpAndroid.cpp: FindClass alone sees system classes).
std::string copyToDownloads(const std::string& src, const std::string& name) {
    JNIEnv* env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
    jobject activity = env ? static_cast<jobject>(SDL_AndroidGetActivity()) : nullptr;
    if (!activity) return {};
    std::string out;
    jclass actCls = env->GetObjectClass(activity);
    jmethodID getLoader = env->GetMethodID(actCls, "getClassLoader", "()Ljava/lang/ClassLoader;");
    jobject loader = getLoader ? env->CallObjectMethod(activity, getLoader) : nullptr;
    jclass loaderCls = env->FindClass("java/lang/ClassLoader");
    jmethodID loadClass = env->GetMethodID(loaderCls, "loadClass", "(Ljava/lang/String;)Ljava/lang/Class;");
    jstring cname = env->NewStringUTF("com.antonretro.multiverse.ReportBridge");
    jclass bridge = loader && loadClass ? static_cast<jclass>(env->CallObjectMethod(loader, loadClass, cname)) : nullptr;
    if (env->ExceptionCheck()) { env->ExceptionClear(); bridge = nullptr; }
    if (bridge) {
        jmethodID m = env->GetStaticMethodID(bridge, "saveToDownloads", "(Ljava/lang/String;Ljava/lang/String;)Ljava/lang/String;");
        if (m) {
            jstring js = env->NewStringUTF(src.c_str());
            jstring jn = env->NewStringUTF(name.c_str());
            jstring res = static_cast<jstring>(env->CallStaticObjectMethod(bridge, m, js, jn));
            if (env->ExceptionCheck()) { env->ExceptionClear(); res = nullptr; }
            if (res) {
                if (const char* c = env->GetStringUTFChars(res, nullptr)) { out = c; env->ReleaseStringUTFChars(res, c); }
                env->DeleteLocalRef(res);
            }
            env->DeleteLocalRef(js);
            env->DeleteLocalRef(jn);
        } else {
            env->ExceptionClear();
        }
        env->DeleteLocalRef(bridge);
    }
    env->DeleteLocalRef(cname);
    env->DeleteLocalRef(loaderCls);
    if (loader) env->DeleteLocalRef(loader);
    env->DeleteLocalRef(actCls);
    env->DeleteLocalRef(activity);
    return out;
}
#endif
}  // namespace

void installLogRing() {
    SDL_LogOutputFunction cur = nullptr;
    void* curData = nullptr;
    SDL_LogGetOutputFunction(&cur, &curData);
    if (cur == ringOut) return;
    gPrev = cur;
    gPrevData = curData;
    SDL_LogSetOutputFunction(ringOut, nullptr);
}

std::string scrub(const std::string& text) {
    // "<drive>:\Users\<name>" or "/Users/<name>" / "/home/<name>" (either slash) -> "<user>"
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size();) {
        size_t j = i;
        if (j + 2 < text.size() && std::isalpha(static_cast<unsigned char>(text[j])) && text[j + 1] == ':' && (text[j + 2] == '\\' || text[j + 2] == '/')) j += 3;
        else if (text[j] == '\\' || text[j] == '/') j += 1;
        else { out += text[i++]; continue; }
        auto word = [&](const char* w) {
            const size_t n = std::char_traits<char>::length(w);
            if (j + n >= text.size()) return false;
            for (size_t k = 0; k < n; ++k)
                if (std::tolower(static_cast<unsigned char>(text[j + k])) != w[k]) return false;
            return text[j + n] == '\\' || text[j + n] == '/';
        };
        size_t k = std::string::npos;
        if (word("users")) k = j + 6;
        else if (word("home")) k = j + 5;
        if (k == std::string::npos) { out += text[i++]; continue; }
        while (k < text.size() && text[k] != '\\' && text[k] != '/' && text[k] != '"' && text[k] != ' ') ++k;  // the user's name
        out += "<user>";
        i = k;
    }
    return out;
}

std::string save(SDL_Renderer* r, const LevelViewer& v, const std::string& build, const std::string& screen) {
#if defined(__3DS__) || defined(__WII__) || defined(__WIIU__)
    (void)r; (void)v; (void)build; (void)screen;
    return {};
#else
    std::error_code ec;
    fs::path dir;
#ifdef __ANDROID__
    // Discord report (Beta 6.5): on Android the button did nothing (the report was PC only). The zip is made in the app's
    // own folder (Android/data/<app>/files/BugReports, no permission needed), then copied to the shared Downloads at the end
    // (copyToDownloads): Android 11+ hides Android/data from file managers and the Discord picker.
    if (const char* ext = SDL_AndroidGetExternalStoragePath()) dir = fs::path(ext) / "BugReports";
    else if (const char* in = SDL_AndroidGetInternalStoragePath()) dir = fs::path(in) / "BugReports";
    else return {};
#else
    if (char* base = SDL_GetBasePath()) { dir = fs::path(base) / "BugReports"; SDL_free(base); }
    else dir = fs::path("BugReports");
#endif
    fs::create_directories(dir, ec);
    const std::time_t t = std::time(nullptr);
    std::tm tmv{};
    if (const std::tm* lt = std::localtime(&t)) tmv = *lt;
    char stamp[64];
    std::strftime(stamp, sizeof stamp, "%Y%m%d_%H%M%S", &tmv);
    fs::path zip = dir / (std::string("BugReport_") + stamp + ".zip");
    for (int n = 2; fs::exists(zip, ec) && n < 100; ++n) zip = dir / (std::string("BugReport_") + stamp + "_" + std::to_string(n) + ".zip");

    // screenshot.png: the frame on screen now (through a temporary file next to the zip)
    std::vector<char> png;
    int w = 0, h = 0;
    if (r && SDL_GetRendererOutputSize(r, &w, &h) == 0 && w > 0 && h > 0)
        if (SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888)) {
            const fs::path tmp = dir / (std::string("shot_") + stamp + ".png");
            if (SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch) == 0 && IMG_SavePNG(s, tmp.string().c_str()) == 0) {
                std::ifstream in(tmp, std::ios::binary);
                png.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
            }
            SDL_FreeSurface(s);
            fs::remove(tmp, ec);
        }

    // info.txt
    std::ostringstream info;
    char when[64];
    std::strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", &tmv);
    info << "Multiverse Revival bug report\n"
         << "build: " << build << "\n"
         << "platform: " << SDL_GetPlatform() << "\n"
         << "made: " << when << "\n"
         << "screen: " << screen << "\n"
         << "level: " << scrub(v.level().title) << " (file " << scrub(v.worldName()) << ")\n"
         << "style / theme: " << v.level().gameTheme << " / " << v.level().theme << "\n"
         << "stage: " << LevelViewer::stageName(v.stage()) << ", " << v.level().widthTiles << "x" << v.level().heightTiles << " tiles\n"
         << "playing: " << (v.playing() ? "yes" : "no (editor)") << "\n"
         << "mario: x " << v.playerX() << ", y " << v.playerY() << ", " << (v.playerBig() ? "big" : "small") << "\n"
         << "\nlast log lines:\n";
    {
        std::lock_guard<std::mutex> lock(gMutex);
        for (const std::string& l : gLines) info << scrub(l) << "\n";
    }
    const std::string infoText = info.str();
    const std::string levelText = scrub(v.level().raw.dump(1));

    bool ok = mz_zip_add_mem_to_archive_file_in_place(zip.string().c_str(), "info.txt", infoText.data(), infoText.size(), nullptr, 0, MZ_BEST_COMPRESSION) != 0;
    ok = ok && mz_zip_add_mem_to_archive_file_in_place(zip.string().c_str(), "level.json", levelText.data(), levelText.size(), nullptr, 0, MZ_BEST_COMPRESSION) != 0;
    if (ok && !png.empty())
        ok = mz_zip_add_mem_to_archive_file_in_place(zip.string().c_str(), "screenshot.png", png.data(), png.size(), nullptr, 0, MZ_NO_COMPRESSION) != 0;
    if (!ok) {
        SDL_Log("Bug report: could not write %s", scrub(zip.string()).c_str());
        fs::remove(zip, ec);
        return {};
    }
    SDL_Log("Bug report: %s", scrub(zip.string()).c_str());
#ifdef __ANDROID__
    // Android 10+: copy it into the shared Downloads (platform/android/.../ReportBridge.java), where file managers and the
    // Discord picker can reach it; the app-folder copy is then removed. Android 9 and older keep the app folder (reachable).
    if (const std::string shared = copyToDownloads(zip.string(), zip.filename().string()); !shared.empty()) {
        fs::remove(zip, ec);
        SDL_Log("Bug report: copied to %s", shared.c_str());
        return shared;
    }
#endif
    return zip.string();
#endif
}

}  // namespace mvr::bugreport
