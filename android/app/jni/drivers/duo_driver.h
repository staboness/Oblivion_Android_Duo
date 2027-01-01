#pragma once
#include <atomic>
#include <vulkan/vulkan.h>

namespace duo {
    // Configured on the SDL thread before any DXVK instance exists.
    extern PFN_vkGetInstanceProcAddr GetInstanceProcAddr;
    extern std::atomic<bool> presented;
    inline bool usingCustomDriver() { return GetInstanceProcAddr != vkGetInstanceProcAddr; }
    inline void framePresented() {
        if (usingCustomDriver() && !presented.load(std::memory_order_relaxed))
            presented.store(true, std::memory_order_release);
    }
}
