// Swapchain settings that differ between desktop and Android surfaces
// (rhi/surface_choice.hpp).
#include <doctest/doctest.h>

#include <rhi/surface_choice.hpp>

TEST_CASE("android surface: opaque where offered, else what the surface offers")
{
    CHECK(vf::chooseCompositeAlpha(VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR |
                                   VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR) ==
          VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR);
    // the usual Android answer
    CHECK(vf::chooseCompositeAlpha(VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR) ==
          VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR);
}

TEST_CASE("android surface: the compositor rotates, the renderer does not")
{
    // a landscape game on a portrait panel: currentTransform is a rotation, and
    // asking for it would mean drawing sideways
    CHECK(vf::choosePreTransform(VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR |
                                     VK_SURFACE_TRANSFORM_ROTATE_90_BIT_KHR,
                                 VK_SURFACE_TRANSFORM_ROTATE_90_BIT_KHR) ==
          VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR);
    CHECK(vf::choosePreTransform(VK_SURFACE_TRANSFORM_INHERIT_BIT_KHR,
                                 VK_SURFACE_TRANSFORM_INHERIT_BIT_KHR) ==
          VK_SURFACE_TRANSFORM_INHERIT_BIT_KHR);
}
