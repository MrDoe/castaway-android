#include "platform/window_android.hpp"

#include <core/log.hpp>
#include <android/input.h>
#include <android/keycodes.h>
#include <android/native_app_glue/android_native_app_glue.h>
#include <vulkan/vulkan_android.h>

#include <algorithm>
#include <cmath>

namespace vf {

void Window::attach(android_app* app)
{
    m_app = app;
    app->userData = this;
    app->onAppCmd = [](android_app* a, int32_t cmd) {
        if (auto* self = static_cast<Window*>(a->userData))
            self->handleAppCommand(cmd);
    };
    app->onInputEvent = [](android_app* a, AInputEvent* event) -> int32_t {
        auto* self = static_cast<Window*>(a->userData);
        return self ? self->handleInput(event) : 0;
    };
}

bool Window::init(int width, int height, const std::string&, bool)
{
    if (!m_app) {
        spdlog::critical("Android Window::init called before attach()");
        return false;
    }
    m_width = std::max(1, width);
    m_height = std::max(1, height);
    return true;
}

void Window::shutdown() { m_nativeWindow = nullptr; }

void Window::pollEvents()
{
    if (!m_app)
        return;
    int events = 0;
    android_poll_source* source = nullptr;
    while (ALooper_pollAll(0, nullptr, &events, reinterpret_cast<void**>(&source)) >= 0) {
        if (source)
            source->process(m_app, source);
        if (m_app->destroyRequested) {
            m_destroyed = true;
            return;
        }
    }
}

void Window::waitEvents()
{
    if (!m_app)
        return;
    int events = 0;
    android_poll_source* source = nullptr;
    if (ALooper_pollAll(-1, nullptr, &events, reinterpret_cast<void**>(&source)) >= 0 && source)
        source->process(m_app, source);
    if (m_app->destroyRequested)
        m_destroyed = true;
}

void Window::handleAppCommand(int32_t cmd)
{
    switch (cmd) {
    case APP_CMD_INIT_WINDOW:
        m_nativeWindow = m_app->window;
        m_resized = m_nativeWindow != nullptr;
        m_surfaceLost = false;
        break;
    case APP_CMD_TERM_WINDOW:
        // The device and allocator survive; only the surface/swapchain die.
        m_nativeWindow = nullptr;
        m_surfaceLost = true;
        break;
    case APP_CMD_CONFIG_CHANGED:
    case APP_CMD_CONTENT_RECT_CHANGED:
        m_resized = true;
        break;
    case APP_CMD_PAUSE:
        m_focused = false;
        break;
    case APP_CMD_RESUME:
        m_focused = true;
        break;
    case APP_CMD_DESTROY:
        m_destroyed = true;
        break;
    default:
        break;
    }
}

void Window::frameBufferSize(int& w, int& h) const
{
    if (m_nativeWindow) {
        w = std::max(1, ANativeWindow_getWidth(m_nativeWindow));
        h = std::max(1, ANativeWindow_getHeight(m_nativeWindow));
    } else {
        w = m_width;
        h = m_height;
    }
}

glm::ivec2 Window::framebufferSize() const
{
    int w = 1, h = 1;
    frameBufferSize(w, h);
    return { w, h };
}

VkSurfaceKHR Window::createSurface(VkInstance instance) const
{
    if (!m_nativeWindow) {
        spdlog::error("no ANativeWindow - cannot create a Vulkan surface");
        return VK_NULL_HANDLE;
    }
    VkAndroidSurfaceCreateInfoKHR info { VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR };
    info.window = m_nativeWindow;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    VkResult r = vkCreateAndroidSurfaceKHR(instance, &info, nullptr, &surface);
    if (r != VK_SUCCESS)
        spdlog::error("vkCreateAndroidSurfaceKHR failed ({})", int(r));
    return r == VK_SUCCESS ? surface : VK_NULL_HANDLE;
}

vf::SurfaceProvider Window::surfaceProvider() const
{
    vf::SurfaceProvider p;
    p.instanceExtensions = { VK_KHR_SURFACE_EXTENSION_NAME,
                             VK_KHR_ANDROID_SURFACE_EXTENSION_NAME };
    p.userData = const_cast<Window*>(this);
    p.createSurface = [](VkInstance instance, void* userData) -> VkSurfaceKHR {
        return static_cast<Window*>(userData)->createSurface(instance);
    };
    return p;
}

bool Window::keyPressed(int key) const
{
    const auto bit = static_cast<unsigned>(key);
    return bit < 8 * sizeof(m_buttons) ? (m_buttons & (1u << bit)) != 0 : false;
}

bool Window::mouseDown(int button) const
{
    // GLFW_MOUSE_BUTTON_LEFT == 0: the game's hold-to-dig maps to the Dig
    // touch button, which may also be held by a virtual button.
    return button == 0 ? keyPressed(static_cast<int>(TouchButton::Dig)) : false;
}

void Window::getMouseDelta(double& dx, double& dy) const
{
    dx = m_lookDx;
    dy = m_lookDy;
    m_lookDx = m_lookDy = 0.0;
}

void Window::setButton(TouchButton b, bool down)
{
    const unsigned bit = 1u << static_cast<unsigned>(b);
    if (down)
        m_buttons |= bit;
    else
        m_buttons &= ~bit;
}

bool Window::consumeTap(float& x, float& y, bool& down) const
{
    x = m_tapX;
    y = m_tapY;
    down = m_tapDown;
    return m_tapId != -1 || m_tapDown;
}

void Window::updateButtonZones(float x, float y, int32_t pointerId, bool down)
{
    const float zoneTop = m_height * 0.72f;
    if (y < zoneTop || x < m_width * 0.45f)
        return;
    // Five buttons in the bottom-right corner, right to left: Use, Jump,
    // Dig, Torch, Pause.
    const TouchButton order[5] = { TouchButton::Use, TouchButton::Jump,
                                   TouchButton::Dig, TouchButton::Torch,
                                   TouchButton::Pause };
    const float slot = (m_width * 0.55f) / 5.f;
    const int index = std::clamp(int((x - m_width * 0.45f) / slot), 0, 4);
    setButton(order[index], down);
    if (down) {
        m_buttonPointer.button = true;
        m_buttonPointer.id = pointerId;
    } else {
        m_buttonPointer.button = false;
        m_buttonPointer.id = -1;
    }
}

void Window::releasePointer(int32_t id)
{
    if (m_stickPointer.id == id) {
        m_stick = { 0.f, 0.f };
        m_stickPointer = {};
    }
    if (m_lookPointer.id == id)
        m_lookPointer = {};
    if (m_buttonPointer.id == id) {
        // One button at a time: dropping the pointer releases all virtual
        // buttons so a lost UP can never leave the character digging.
        m_buttons = 0;
        m_buttonPointer = {};
    }
}

int32_t Window::handleInput(AInputEvent* event)
{
    if (AInputEvent_getType(event) == AINPUT_EVENT_TYPE_KEY) {
        if (AInputEvent_getKeyCode(event) == AKEYCODE_BACK) {
            const bool down = AKeyEvent_getAction(event) == AKEY_EVENT_ACTION_DOWN;
            setButton(TouchButton::Pause, down);
        }
        return 1;
    }
    if (AInputEvent_getType(event) != AINPUT_EVENT_TYPE_MOTION)
        return 0;

    const int32_t action = AMotionEvent_getAction(event) & AMOTION_EVENT_ACTION_MASK;
    const int32_t index = (AMotionEvent_getAction(event) &
                           AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >>
                          AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;
    const float radius = std::max(48.f, m_width * 0.12f);

    if (action == AMOTION_EVENT_ACTION_DOWN ||
        action == AMOTION_EVENT_ACTION_POINTER_DOWN) {
        const int32_t id = AMotionEvent_getPointerId(event, index);
        const float x = AMotionEvent_getX(event, index);
        const float y = AMotionEvent_getY(event, index);
        if (m_uiTouch && m_tapId == -1) {
            m_tapId = id;
            m_tapX = x;
            m_tapY = y;
            m_tapDown = true;
            return 1;
        }
        if (x >= m_width * 0.45f && y >= m_height * 0.72f) {
            updateButtonZones(x, y, id, true);
        } else if (x < m_width * 0.45f && m_stickPointer.id == -1) {
            m_stickPointer = { id, x, y, x, y, false, false };
        } else if (m_lookPointer.id == -1) {
            m_lookPointer = { id, x, y, x, y, true, false };
        }
        return 1;
    }

    if (action == AMOTION_EVENT_ACTION_MOVE) {
        const size_t count = AMotionEvent_getPointerCount(event);
        for (size_t i = 0; i < count; ++i) {
            const int32_t id = AMotionEvent_getPointerId(event, i);
            const float x = AMotionEvent_getX(event, i);
            const float y = AMotionEvent_getY(event, i);
            if (m_uiTouch && m_tapId == id) {
                m_tapX = x;
                m_tapY = y;
                continue;
            }
            if (m_stickPointer.id == id) {
                glm::vec2 d { (x - m_stickPointer.startX) / radius,
                              -(y - m_stickPointer.startY) / radius };
                if (glm::length(d) > 1.f)
                    d = glm::normalize(d);
                m_stick = d;
            } else if (m_lookPointer.id == id) {
                m_lookDx += double(x - m_lookPointer.x);
                m_lookDy += double(y - m_lookPointer.y);
                m_lookPointer.x = x;
                m_lookPointer.y = y;
            }
        }
        return 1;
    }

    if (action == AMOTION_EVENT_ACTION_UP ||
        action == AMOTION_EVENT_ACTION_POINTER_UP ||
        action == AMOTION_EVENT_ACTION_CANCEL) {
        const int32_t id = AMotionEvent_getPointerId(event, index);
        if (m_uiTouch && m_tapId == id) {
            m_tapX = AMotionEvent_getX(event, index);
            m_tapY = AMotionEvent_getY(event, index);
            m_tapDown = false;
            m_tapId = -1;
            return 1;
        }
        releasePointer(id);
        return 1;
    }
    return 0;
}

} // namespace vf
