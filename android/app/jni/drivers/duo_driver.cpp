#include "duo_driver.h"
#include <adrenotools/driver.h>
#include <android/log.h>
#include <dlfcn.h>
#include <jni.h>
#include <cstdio>
#include <string>
#include <unistd.h>

namespace duo {
PFN_vkGetInstanceProcAddr GetInstanceProcAddr = vkGetInstanceProcAddr;
std::atomic<bool> presented{false};
}

namespace {
std::string value(JNIEnv *env, jstring input) {
    const char *chars = env->GetStringUTFChars(input, nullptr);
    if (!chars) return {};
    std::string result(chars);
    env->ReleaseStringUTFChars(input, chars);
    return result;
}

// AdrenoTools can fall back to the stock driver on some Android releases.
// Require the selected library to be mapped before reporting success.
bool mapped(const std::string &suffix) {
    FILE *fp = fopen("/proc/self/maps", "re");
    if (!fp) return false;
    char line[4096];
    bool found = false;
    while (fgets(line, sizeof(line), fp)) {
        const auto n = strcspn(line, "\n");
        if (n >= suffix.size() && !memcmp(line+n-suffix.size(), suffix.c_str(), suffix.size())) {
            found = true;
            break;
        }
    }
    fclose(fp);
    return found;
}

bool probe(PFN_vkGetInstanceProcAddr proc, const std::string &driver, VkPhysicalDeviceProperties &gpu) {
    auto create = reinterpret_cast<PFN_vkCreateInstance>(proc(nullptr, "vkCreateInstance"));
    if (!create) return false;
    const char *extensions[] = {"VK_KHR_surface", "VK_KHR_android_surface"};
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.pApplicationName = "Oblivion Duo";
    app.apiVersion = VK_MAKE_VERSION(1, 1, 0);
    VkInstanceCreateInfo ci{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    ci.pApplicationInfo = &app;
    ci.enabledExtensionCount = 2;
    ci.ppEnabledExtensionNames = extensions;
    VkInstance instance{};
    if (create(&ci, nullptr, &instance) != VK_SUCCESS) return false;
    auto destroy = reinterpret_cast<PFN_vkDestroyInstance>(proc(instance, "vkDestroyInstance"));
    auto enumerate = reinterpret_cast<PFN_vkEnumeratePhysicalDevices>(proc(instance, "vkEnumeratePhysicalDevices"));
    auto properties = reinterpret_cast<PFN_vkGetPhysicalDeviceProperties>(proc(instance, "vkGetPhysicalDeviceProperties"));
    uint32_t count = 1;
    VkPhysicalDevice device{};
    bool ok = destroy && enumerate && properties && proc(instance, "vkCreateAndroidSurfaceKHR")
            && proc(instance, "vkGetDeviceProcAddr");
    if (ok) {
        auto result = enumerate(instance, &count, &device);
        ok = (result == VK_SUCCESS || result == VK_INCOMPLETE) && count && device;
    }
    if (ok) {
        properties(device, &gpu);
        ok = gpu.apiVersion >= app.apiVersion && mapped(driver);
    }
    if (destroy) destroy(instance, nullptr);
    return ok;
}
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_tj_oblivion_DriverRuntime_load(JNIEnv *env, jclass, jstring tmp, jstring hooks,
                                       jstring directory, jstring name) {
    if (access("/dev/kgsl-3d0", F_OK) || duo::usingCustomDriver()) return nullptr;
    auto cache = value(env, tmp), libs = value(env, hooks), path = value(env, directory), file = value(env, name);
    if (cache.empty() || libs.empty() || path.empty() || file.empty()) return nullptr;
    // Both the Android loader and the driver's dispatch tables live for this process.
    void *handle = adrenotools_open_libvulkan(RTLD_NOW | RTLD_LOCAL, ADRENOTOOLS_DRIVER_CUSTOM,
        cache.c_str(), libs.c_str(), (path + "/").c_str(), file.c_str(), nullptr, nullptr);
    if (!handle) return nullptr;
    auto proc = reinterpret_cast<PFN_vkGetInstanceProcAddr>(dlsym(handle, "vkGetInstanceProcAddr"));
    VkPhysicalDeviceProperties gpu{};
    auto suffix = path.substr(path.find_last_of('/')) + "/" + file;
    if (!proc || !probe(proc, suffix, gpu)) {
        __android_log_print(ANDROID_LOG_WARN, "DuoVulkan", "Driver probe failed, using system Vulkan");
        return nullptr;
    }
    duo::GetInstanceProcAddr = proc;
    __android_log_print(ANDROID_LOG_INFO, "DuoVulkan", "Custom Vulkan selected on %s", gpu.deviceName);
    return env->NewStringUTF(gpu.deviceName);
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_tj_oblivion_DriverRuntime_ready(JNIEnv *, jclass) {
    return duo::presented.load(std::memory_order_acquire);
}
