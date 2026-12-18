#include <adrenotools/driver.h>
#include <android/log.h>
#include <dlfcn.h>
#include <stdlib.h>
#include <string>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "ArkhamVK", __VA_ARGS__)

static std::string with_slash(const char* s) {
    std::string r(s);
    if (!r.empty() && r.back() != '/') r.push_back('/');
    return r;
}

extern "C" void* arkham_open_vulkan(void) {
    const char* hook = getenv("ARKHAM_VK_HOOK_DIR");
    const char* dir  = getenv("ARKHAM_VK_DRIVER_DIR");
    const char* name = getenv("ARKHAM_VK_DRIVER_NAME");

    if (hook && hook[0] && dir && dir[0] && name && name[0]) {
        std::string hdir = with_slash(hook);
        std::string ddir = with_slash(dir);
        LOGI("Loading Turnip/Custom driver: %s%s (hooks: %s)", ddir.c_str(), name, hdir.c_str());
        void* h = adrenotools_open_libvulkan(
            RTLD_NOW,
            ADRENOTOOLS_DRIVER_CUSTOM,
            nullptr,
            hdir.c_str(),
            ddir.c_str(),
            name,
            nullptr,
            nullptr
        );
        if (h) {
            LOGI("Custom Vulkan driver loaded!");
            return h;
        }
        LOGI("Custom driver failed, falling back to system libvulkan.so");
    } else {
        LOGI("Using system default libvulkan.so");
    }
    return dlopen("libvulkan.so", RTLD_NOW | RTLD_LOCAL);
}
