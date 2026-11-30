#pragma once
// Swapchain settings a surface constrains. Desktop surfaces offer an opaque,
// unrotated swapchain; Android ones usually only "inherit" the alpha mode and
// report the panel's rotation as the current transform.
#include <vulkan/vulkan.h>

namespace vf {

inline VkCompositeAlphaFlagBitsKHR chooseCompositeAlpha(VkCompositeAlphaFlagsKHR supported)
{
    if (supported & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR)
        return VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    // the lowest mode offered (a surface offers at least one)
    return static_cast<VkCompositeAlphaFlagBitsKHR>(supported & (~supported + 1u));
}

// Identity leaves any rotation to the compositor: the renderer draws upright
// in window coordinates.
inline VkSurfaceTransformFlagBitsKHR choosePreTransform(
    VkSurfaceTransformFlagsKHR supported, VkSurfaceTransformFlagBitsKHR current)
{
    return (supported & VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR)
               ? VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR
               : current;
}

} // namespace vf
