// Which depth/stencil format the renderer asks for (rhi/depth_format.hpp).
#include <doctest/doctest.h>

#include <rhi/depth_format.hpp>

#include <initializer_list>

namespace {

constexpr VkFormatFeatureFlags kUsable =
    VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT;

// a GPU that offers `features` for exactly the listed formats
auto gpu(std::initializer_list<VkFormat> formats, VkFormatFeatureFlags features = kUsable)
{
    return [=](VkFormat asked) -> VkFormatFeatureFlags {
        for (VkFormat f : formats)
            if (f == asked)
                return features;
        return 0;
    };
}

} // namespace

TEST_CASE("android depth: 24-bit depth where the GPU has it")
{
    CHECK(vf::chooseDepthStencilFormat(gpu(
              { VK_FORMAT_D24_UNORM_S8_UINT, VK_FORMAT_D32_SFLOAT_S8_UINT })) ==
          VK_FORMAT_D24_UNORM_S8_UINT);
}

TEST_CASE("android depth: float depth where the GPU has no 24-bit format")
{
    // AMD, and the Android emulator on it
    CHECK(vf::chooseDepthStencilFormat(gpu({ VK_FORMAT_D32_SFLOAT_S8_UINT })) ==
          VK_FORMAT_D32_SFLOAT_S8_UINT);
}

TEST_CASE("android depth: a format the pyramid cannot sample does not count")
{
    const auto attachOnly = [](VkFormat f) -> VkFormatFeatureFlags {
        if (f == VK_FORMAT_D24_UNORM_S8_UINT)
            return VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT;
        return f == VK_FORMAT_D32_SFLOAT_S8_UINT ? kUsable : 0;
    };
    CHECK(vf::chooseDepthStencilFormat(attachOnly) == VK_FORMAT_D32_SFLOAT_S8_UINT);
    CHECK(vf::chooseDepthStencilFormat(gpu({})) == VK_FORMAT_UNDEFINED);
}
