// Menu-only touch adapter: gameplay touches belong to the virtual stick and
// look drag; the menus are plain ImGui buttons and sliders, so a single finger
// is forwarded as the mouse. It also stands in for the rest of a platform
// backend. Called before ImGui::NewFrame().
#include "app/app.hpp"

#ifdef VF_MOBILE
#include "platform/window.hpp"

#include <imgui.h>

#include <algorithm>

namespace vf {
namespace app {

void App::feedTouchToImGui()
{
    ImGuiIO& io = ImGui::GetIO();
    // with no GLFW backend nobody else reports the screen and the clock
    const VkExtent2D screen = m_swapchain.extent();
    io.DisplaySize = ImVec2(float(screen.width), float(screen.height));
    io.DeltaTime = std::max(m_lastFrameMs / 1000.0f, 1e-4f);

    m_window.setUiTouchMode(!m_game.active || m_game.screen != GameScreen::Playing);
    io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);
    // queued events: ImGui spreads a press and release over frames itself
    for (const auto& touch : m_window.takeUiTouches()) {
        io.AddMousePosEvent(touch.x, touch.y);
        io.AddMouseButtonEvent(0, touch.down);
    }
}

} // namespace app
} // namespace vf
#endif // VF_MOBILE
