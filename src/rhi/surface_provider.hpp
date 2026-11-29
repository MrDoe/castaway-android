#pragma once
#include <vulkan/vulkan.h>
#include <vector>

namespace vf {

// Everything Context needs to know about the window system. The desktop
// provider is Window::surfaceProvider() (GLFW); the Android provider supplies
// VK_KHR_android_surface and vkCreateAndroidSurfaceKHR instead. Keeping this
// a plain value type means the RHI has no GLFW or platform headers at all.
struct SurfaceProvider {
    std::vector<const char*> instanceExtensions;
    VkSurfaceKHR (*createSurface)(VkInstance, void*) = nullptr;
    void* userData = nullptr;
};

} // namespace vf
