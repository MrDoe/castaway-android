// Menu-only touch adapter: gameplay touches belong to the virtual stick and
// look drag; the menus are plain ImGui buttons and sliders, so a single finger
// is forwarded as a held mouse press. Called before ImGui::NewFrame().
#include "app/app.hpp"

#ifdef VF_MOBILE
#include "platform/window.hpp"

#include <imgui.h>

namespace vf {
namespace app {

void App::feedTouchToImGui()
{
    ImGuiIO& io = ImGui::GetIO();
    const bool menus = !m_game.active || m_game.screen != GameScreen::Playing;
    m_window.setUiTouchMode(menus);
    if (!menus) {
        io.MouseDown[0] = false;
        return;
    }

    float x = 0.f, y = 0.f;
    bool down = false;
    if (m_window.consumeTap(x, y, down)) {
        io.MousePos = ImVec2(x, y);
        io.MouseDown[0] = down;
    } else {
        io.MouseDown[0] = false;
    }
}

} // namespace app
} // namespace vf
#endif // VF_MOBILE
