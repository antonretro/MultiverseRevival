#ifdef __ANDROID__
#include <SDL.h>
#include <jni.h>
#include <mutex>
#include "engine/net/Http.h"

namespace mvr::net {
namespace {

std::mutex gMutex;
jclass gBridge = nullptr;      // global ref to com.antonretro.multiverse.HttpBridge
jmethodID gRequest = nullptr;  // static byte[] request(String, String, byte[], String[], int)

// The class is loaded through the activity's class loader: FindClass on a thread the game made itself only sees system classes.
bool ensureBridge(JNIEnv* env, std::string& error) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (gBridge && gRequest) return true;
    jobject activity = static_cast<jobject>(SDL_AndroidGetActivity());
    if (!activity) { error = "no activity"; return false; }
    jclass actCls = env->GetObjectClass(activity);
    jmethodID getLoader = env->GetMethodID(actCls, "getClassLoader", "()Ljava/lang/ClassLoader;");
    jobject loader = getLoader ? env->CallObjectMethod(activity, getLoader) : nullptr;
    jclass loaderCls = env->FindClass("java/lang/ClassLoader");
    jmethodID loadClass = env->GetMethodID(loaderCls, "loadClass", "(Ljava/lang/String;)Ljava/lang/Class;");
    jstring name = env->NewStringUTF("com.antonretro.multiverse.HttpBridge");
    jclass local = loader && loadClass ? static_cast<jclass>(env->CallObjectMethod(loader, loadClass, name)) : nullptr;
    if (env->ExceptionCheck()) { env->ExceptionClear(); local = nullptr; }
    env->DeleteLocalRef(name);
    env->DeleteLocalRef(loaderCls);
    if (loader) env->DeleteLocalRef(loader);
    env->DeleteLocalRef(actCls);
    env->DeleteLocalRef(activity);
    if (!local) { error = "HttpBridge class not found"; return false; }
    gRequest = env->GetStaticMethodID(local, "request", "(Ljava/lang/String;Ljava/lang/String;[B[Ljava/lang/String;I)[B");
    if (!gRequest) { env->ExceptionClear(); env->DeleteLocalRef(local); error = "HttpBridge.request not found"; return false; }
    gBridge = static_cast<jclass>(env->NewGlobalRef(local));
    env->DeleteLocalRef(local);
    return true;
}

}  // namespace

namespace {
HttpResponse requestOnce(const std::string& method, const std::string& url, const std::string& body,
                         const std::vector<std::pair<std::string, std::string>>& headers, int timeoutMs);
}

// N-19 (TV box test: the online lists stayed empty on Android): every request is logged to logcat (tag SDL/APP) with its
// result, so a box's failure (TLS, DNS, timeout, a refused answer) shows in `adb logcat` without a debug build. The query
// string is left out of the log (it never holds secrets today, but a search the player typed stays private).
HttpResponse httpRequestAndroid(const std::string& method, const std::string& url, const std::string& body,
                                const std::vector<std::pair<std::string, std::string>>& headers, int timeoutMs) {
    const Uint64 t0 = SDL_GetTicks64();
    HttpResponse res = requestOnce(method, url, body, headers, timeoutMs);
    const std::string shown = url.substr(0, url.find('?'));
    const unsigned ms = static_cast<unsigned>(SDL_GetTicks64() - t0);
    if (res.status > 0)
        SDL_Log("HTTP %s %s -> %d (%zu bytes, %u ms)", method.c_str(), shown.c_str(), res.status, res.body.size(), ms);
    else
        SDL_Log("HTTP %s %s -> failed: %s (%u ms, timeout %d ms)", method.c_str(), shown.c_str(), res.error.c_str(), ms, timeoutMs);
    return res;
}

namespace {
HttpResponse requestOnce(const std::string& method, const std::string& url, const std::string& body,
                         const std::vector<std::pair<std::string, std::string>>& headers, int timeoutMs) {
    HttpResponse res;
    JNIEnv* env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());  // attaches this worker thread to the VM if needed
    if (!env) { res.error = "no JNI"; return res; }
    if (!ensureBridge(env, res.error)) return res;

    jstring jm = env->NewStringUTF(method.c_str());
    jstring ju = env->NewStringUTF(url.c_str());
    jbyteArray jb = nullptr;
    if (!body.empty()) {
        jb = env->NewByteArray(static_cast<jsize>(body.size()));
        env->SetByteArrayRegion(jb, 0, static_cast<jsize>(body.size()), reinterpret_cast<const jbyte*>(body.data()));
    }
    jclass strCls = env->FindClass("java/lang/String");
    jobjectArray jh = env->NewObjectArray(static_cast<jsize>(headers.size() * 2), strCls, nullptr);
    for (size_t i = 0; i < headers.size(); ++i) {
        jstring k = env->NewStringUTF(headers[i].first.c_str());
        jstring v = env->NewStringUTF(headers[i].second.c_str());
        env->SetObjectArrayElement(jh, static_cast<jsize>(i * 2), k);
        env->SetObjectArrayElement(jh, static_cast<jsize>(i * 2 + 1), v);
        env->DeleteLocalRef(k);
        env->DeleteLocalRef(v);
    }
    jbyteArray out = static_cast<jbyteArray>(env->CallStaticObjectMethod(gBridge, gRequest, jm, ju, jb, jh, static_cast<jint>(timeoutMs)));
    if (env->ExceptionCheck()) { env->ExceptionClear(); out = nullptr; }
    env->DeleteLocalRef(jm);
    env->DeleteLocalRef(ju);
    if (jb) env->DeleteLocalRef(jb);
    env->DeleteLocalRef(jh);
    env->DeleteLocalRef(strCls);
    if (!out) { res.error = "request failed"; return res; }

    const jsize n = env->GetArrayLength(out);
    if (n < 4) { env->DeleteLocalRef(out); res.error = "bad reply"; return res; }
    std::string raw(static_cast<size_t>(n), '\0');
    env->GetByteArrayRegion(out, 0, n, reinterpret_cast<jbyte*>(&raw[0]));
    env->DeleteLocalRef(out);
    const int status = (static_cast<unsigned char>(raw[0]) << 24) | (static_cast<unsigned char>(raw[1]) << 16) |
                       (static_cast<unsigned char>(raw[2]) << 8) | static_cast<unsigned char>(raw[3]);
    if (status <= 0) { res.error = raw.substr(4); if (res.error.empty()) res.error = "no answer"; return res; }
    res.status = status;
    res.body = raw.substr(4);
    return res;
}
}  // namespace

}  // namespace mvr::net
#endif  // __ANDROID__
