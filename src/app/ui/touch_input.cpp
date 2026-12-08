// Menu-only touch adapter: gameplay touches belong to the virtual stick and
// look drag; the menus are plain ImGui buttons and sliders, so a single finger
// is forwarded as the mouse. It also stands in for the rest of a platform
// backend. Called before ImGui::NewFrame().
#include "app/app.hpp"

#ifdef VF_MOBILE
#include "platform/touch_zones.hpp"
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

void App::drawTouchControls()
{
    const GameRuntime& g = m_game;
    if (!g.active || g.screen != GameScreen::Playing)
        return;
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    const float fs = std::min(ImGui::GetFontSize(), screen.y / 28.f);
    const float split = screen.x * vf::touch::kStickWidth;
    const float top = screen.y * vf::touch::kButtonTop;
    const float slotW = (screen.x - split) / float(vf::touch::kButtonCount);
    const float pad = fs * 0.22f;
    struct Btn {
        vf::TouchButton id;
        std::string label;
        bool show;
    };
    // what the Dig button is called: the tool in the hand
    std::string toolName = "Tool";
    if (const vf::game::ItemDef* held = g.data.item(g.state.equipped))
        toolName = held->toolName;
    const bool haveTool = !g.state.heldTool(g.data).empty();
    const bool swim = g.swimming();
    const Btn btns[vf::touch::kButtonCount] = {
        { vf::TouchButton::Use, "Use", !g.prompt.empty() },
        { vf::TouchButton::Jump, "Jump", true },
        { vf::TouchButton::Dig, swim ? std::string("Dive") : toolName, swim || haveTool },
        { vf::TouchButton::Swap, "Swap", g.state.tools(g.data).size() > 1 },
        { vf::TouchButton::Bag, "Bag", true },
        { vf::TouchButton::Torch, "Torch", g.state.can("torch") },
        { vf::TouchButton::Pause, "Menu", true },
    };

    const auto icon = [&](vf::TouchButton id, ImVec2 c, float r, ImU32 col) {
        const float t = std::max(1.5f, r * 0.12f);
        switch (id) {
        case vf::TouchButton::Use:
            dl->AddCircle(c, r * 0.55f, col, 0, t);
            dl->AddLine(ImVec2(c.x, c.y - r * 0.15f), ImVec2(c.x, c.y + r * 0.55f), col, t);
            dl->AddLine(ImVec2(c.x - r * 0.35f, c.y + r * 0.15f),
                        ImVec2(c.x, c.y - r * 0.15f), col, t);
            dl->AddLine(ImVec2(c.x + r * 0.35f, c.y + r * 0.15f),
                        ImVec2(c.x, c.y - r * 0.15f), col, t);
            break;
        case vf::TouchButton::Jump:
            dl->AddTriangleFilled(ImVec2(c.x, c.y - r * 0.65f), ImVec2(c.x - r * 0.55f, c.y),
                                  ImVec2(c.x + r * 0.55f, c.y), col);
            dl->AddRectFilled(ImVec2(c.x - r * 0.18f, c.y - r * 0.05f),
                              ImVec2(c.x + r * 0.18f, c.y + r * 0.65f), col, r * 0.08f);
            break;
        case vf::TouchButton::Torch:
            dl->AddRectFilled(ImVec2(c.x - r * 0.12f, c.y + r * 0.05f),
                              ImVec2(c.x + r * 0.12f, c.y + r * 0.65f), col, r * 0.06f);
            dl->AddRectFilled(ImVec2(c.x - r * 0.28f, c.y - r * 0.02f),
                              ImVec2(c.x + r * 0.28f, c.y + r * 0.12f), col, r * 0.06f);
            dl->AddTriangleFilled(ImVec2(c.x, c.y - r * 0.72f),
                                  ImVec2(c.x - r * 0.32f, c.y - r * 0.05f),
                                  ImVec2(c.x + r * 0.32f, c.y - r * 0.05f),
                                  IM_COL32(255, 199, 92, (col >> 24)));
            dl->AddTriangleFilled(ImVec2(c.x, c.y - r * 0.52f),
                                  ImVec2(c.x - r * 0.16f, c.y - r * 0.08f),
                                  ImVec2(c.x + r * 0.16f, c.y - r * 0.08f),
                                  IM_COL32(255, 245, 200, (col >> 24)));
            break;
        case vf::TouchButton::Dig: // a haft with a head across its top
            if (swim) { // or, in the water, the way down
                dl->AddTriangleFilled(ImVec2(c.x, c.y + r * 0.65f), ImVec2(c.x - r * 0.55f, c.y),
                                      ImVec2(c.x + r * 0.55f, c.y), col);
                dl->AddRectFilled(ImVec2(c.x - r * 0.18f, c.y - r * 0.65f),
                                  ImVec2(c.x + r * 0.18f, c.y + r * 0.05f), col, r * 0.08f);
                break;
            }
            dl->AddLine(ImVec2(c.x - r * 0.35f, c.y + r * 0.65f), ImVec2(c.x + r * 0.2f, c.y - r * 0.45f),
                        col, t * 1.4f);
            dl->AddLine(ImVec2(c.x - r * 0.15f, c.y - r * 0.65f), ImVec2(c.x + r * 0.65f, c.y - r * 0.25f),
                        col, t * 1.8f);
            break;
        case vf::TouchButton::Swap: // two arrows chasing each other
            dl->AddLine(ImVec2(c.x - r * 0.6f, c.y - r * 0.25f), ImVec2(c.x + r * 0.5f, c.y - r * 0.25f), col, t);
            dl->AddTriangleFilled(ImVec2(c.x + r * 0.7f, c.y - r * 0.25f), ImVec2(c.x + r * 0.35f, c.y - r * 0.5f),
                                  ImVec2(c.x + r * 0.35f, c.y), col);
            dl->AddLine(ImVec2(c.x + r * 0.6f, c.y + r * 0.35f), ImVec2(c.x - r * 0.5f, c.y + r * 0.35f), col, t);
            dl->AddTriangleFilled(ImVec2(c.x - r * 0.7f, c.y + r * 0.35f), ImVec2(c.x - r * 0.35f, c.y + r * 0.1f),
                                  ImVec2(c.x - r * 0.35f, c.y + r * 0.6f), col);
            break;
        case vf::TouchButton::Bag: // a rucksack
            dl->AddRectFilled(ImVec2(c.x - r * 0.5f, c.y - r * 0.4f), ImVec2(c.x + r * 0.5f, c.y + r * 0.7f), col,
                              r * 0.2f);
            dl->AddRect(ImVec2(c.x - r * 0.28f, c.y - r * 0.68f), ImVec2(c.x + r * 0.28f, c.y - r * 0.3f), col,
                        r * 0.15f, 0, t);
            dl->AddRectFilled(ImVec2(c.x - r * 0.3f, c.y + r * 0.12f), ImVec2(c.x + r * 0.3f, c.y + r * 0.34f),
                              IM_COL32(20, 24, 30, 200), r * 0.08f);
            break;
        case vf::TouchButton::Pause:
            for (int b = -1; b <= 1; ++b) {
                const float y = c.y + b * r * 0.38f;
                dl->AddRectFilled(ImVec2(c.x - r * 0.55f, y - r * 0.08f),
                                  ImVec2(c.x + r * 0.55f, y + r * 0.08f), col, r * 0.06f);
            }
            break;
        default:
            break;
        }
    };

    for (int i = 0; i < vf::touch::kButtonCount; ++i) {
        if (!btns[i].show)
            continue;
        const ImVec2 bmin(split + i * slotW + pad, top + pad);
        const ImVec2 bmax(split + (i + 1) * slotW - pad, screen.y - pad);
        const ImVec2 center((bmin.x + bmax.x) * 0.5f, (bmin.y + bmax.y) * 0.5f);
        const bool pressed = m_window.keyPressed(static_cast<int>(btns[i].id));
        const float rad = fs * 0.45f;

        // Shadow
        dl->AddRectFilled(ImVec2(bmin.x + 2.f, bmin.y + 3.f), ImVec2(bmax.x + 2.f, bmax.y + 3.f),
                          IM_COL32(0, 0, 0, 70), rad);
        // Background
        const ImU32 bg = pressed ? IM_COL32(235, 185, 85, 175) : IM_COL32(20, 24, 30, 180);
        dl->AddRectFilled(bmin, bmax, bg, rad);
        // Top highlight
        const ImU32 hl = pressed ? IM_COL32(255, 240, 200, 45) : IM_COL32(255, 255, 255, 22);
        dl->AddRectFilled(ImVec2(bmin.x + 2.f, bmin.y + 2.f),
                          ImVec2(bmax.x - 2.f, bmin.y + (bmax.y - bmin.y) * 0.45f),
                          hl, rad * 0.8f);
        // Border
        const ImU32 border = pressed ? IM_COL32(255, 225, 160, 230) : IM_COL32(244, 238, 224, 95);
        dl->AddRect(bmin, bmax, border, rad, 0, pressed ? 2.2f : 1.4f);

        const ImU32 fg = pressed ? IM_COL32(28, 22, 10, 255) : IM_COL32(244, 238, 224, 240);
        const ImU32 fgDim = pressed ? IM_COL32(28, 22, 10, 200) : IM_COL32(244, 238, 224, 170);
        const float iconR = fs * 0.72f;
        const ImVec2 iconC(center.x, center.y - fs * 0.45f);
        icon(btns[i].id, iconC, iconR, fg);

        const char* label = btns[i].label.c_str();
        const float labelSz = fs * 0.62f;
        const ImVec2 ts = ImGui::GetFont()->CalcTextSizeA(labelSz, 1e9f, 0.f, label);
        dl->AddText(ImGui::GetFont(), labelSz,
                    ImVec2(center.x - ts.x * 0.5f, bmax.y - pad - ts.y - fs * 0.08f), fgDim,
                    label);
    }
}

} // namespace app
} // namespace vf
#endif // VF_MOBILE
