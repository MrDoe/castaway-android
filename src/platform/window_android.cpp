#include "platform/window_android.hpp"

#include <core/log.hpp>
#include <android/input.h>
#include <android/keycodes.h>
#include <android/looper.h>
#include <android/native_app_glue/android_native_app_glue.h>
#include <vulkan/vulkan_android.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace vf {

namespace {
android_app* g_nativeApp = nullptr;
} // namespace

void Window::setNativeApp(android_app* app) { g_nativeApp = app; }

void Window::pumpApp(android_app* app, int timeoutMs)
{
    for (;;) {
        int events = 0;
        android_poll_source* source = nullptr;
        const int result = ALooper_pollOnce(timeoutMs, nullptr, &events,
                                            reinterpret_cast<void**>(&source));
        if (result < 0 && result != ALOOPER_POLL_CALLBACK)
            return; // timeout, wake or error: nothing more is pending
        if (result >= 0 && source)
            source->process(app, source);
        if (app->destroyRequested)
            return;
        timeoutMs = 0; // only the first wait blocks
    }
}

bool Window::init(int, int, const std::string&, bool)
{
    if (!g_nativeApp) {
        spdlog::critical("Android Window::init called before setNativeApp()");
        return false;
    }
    m_app = g_nativeApp;
    m_app->userData = this;
    m_app->onAppCmd = [](android_app* a, int32_t cmd) {
        if (auto* self = static_cast<Window*>(a->userData))
            self->handleAppCommand(cmd);
    };
    m_app->onInputEvent = [](android_app* a, AInputEvent* event) -> int32_t {
        auto* self = static_cast<Window*>(a->userData);
        return self ? self->handleInput(event) : 0;
    };
    // Commands taken before now (while the game files were unpacked) have
    // already updated the glue's own record of the activity.
    m_nativeWindow = m_app->window;
    m_resumed = m_app->activityState != APP_CMD_PAUSE &&
                m_app->activityState != APP_CMD_STOP;
    m_destroyed = m_app->destroyRequested != 0;
    while (!m_destroyed && !m_nativeWindow)
        waitEvents();
    return !m_destroyed;
}

void Window::shutdown()
{
    if (m_app && m_app->userData == this) {
        m_app->userData = nullptr;
        m_app->onAppCmd = nullptr;
        m_app->onInputEvent = nullptr;
    }
    m_releaseSurface = nullptr;
    m_nativeWindow = nullptr;
    m_app = nullptr;
}

void Window::pollEvents()
{
    if (!m_app)
        return;
    pumpApp(m_app, 0);
    m_destroyed = m_destroyed || m_app->destroyRequested != 0;
}

void Window::waitEvents()
{
    if (!m_app)
        return;
    pumpApp(m_app, -1);
    m_destroyed = m_destroyed || m_app->destroyRequested != 0;
}

void Window::handleAppCommand(int32_t cmd)
{
    switch (cmd) {
    case APP_CMD_INIT_WINDOW:
        m_nativeWindow = m_app->window;
        m_resized = m_nativeWindow != nullptr;
        break;
    case APP_CMD_TERM_WINDOW:
        // The device and allocator survive; only the surface/swapchain die.
        if (m_releaseSurface)
            m_releaseSurface();
        m_nativeWindow = nullptr;
        break;
    case APP_CMD_WINDOW_RESIZED:
    case APP_CMD_CONFIG_CHANGED:
    case APP_CMD_CONTENT_RECT_CHANGED:
        m_resized = true;
        break;
    case APP_CMD_PAUSE:
        m_resumed = false;
        releaseAllPointers(); // the fingers' UP events may never arrive
        break;
    case APP_CMD_RESUME:
        m_resumed = true;
        break;
    case APP_CMD_GAINED_FOCUS:
        m_hasFocus = true;
        break;
    case APP_CMD_LOST_FOCUS:
        m_hasFocus = false;
        releaseAllPointers();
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
    w = h = 1;
    if (m_nativeWindow) {
        w = std::max(1, ANativeWindow_getWidth(m_nativeWindow));
        h = std::max(1, ANativeWindow_getHeight(m_nativeWindow));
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

void Window::setUiTouchMode(bool on)
{
    // Closing the menus under a held finger must not leave the mouse pressed.
    if (!on && m_uiPointer != -1) {
        m_uiTouches.push_back({ m_uiX, m_uiY, false });
        m_uiPointer = -1;
    }
    m_uiTouch = on;
}

std::vector<Window::UiTouch> Window::takeUiTouches()
{
    return std::exchange(m_uiTouches, {});
}

void Window::releasePointer(int32_t id)
{
    if (m_uiPointer == id) {
        m_uiTouches.push_back({ m_uiX, m_uiY, false });
        m_uiPointer = -1;
    }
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

void Window::releaseAllPointers()
{
    if (m_uiPointer != -1)
        releasePointer(m_uiPointer);
    m_stickPointer = m_lookPointer = m_buttonPointer = {};
    m_stick = { 0.f, 0.f };
    m_buttons = 0;
}

int32_t Window::handleInput(AInputEvent* event)
{
    if (AInputEvent_getType(event) == AINPUT_EVENT_TYPE_KEY) {
        // Everything but Back (volume, media keys) stays with the system.
        if (AKeyEvent_getKeyCode(event) != AKEYCODE_BACK)
            return 0;
        setButton(TouchButton::Pause,
                  AKeyEvent_getAction(event) == AKEY_EVENT_ACTION_DOWN);
        return 1;
    }
    if (AInputEvent_getType(event) != AINPUT_EVENT_TYPE_MOTION)
        return 0;

    const int32_t action = AMotionEvent_getAction(event) & AMOTION_EVENT_ACTION_MASK;
    const int32_t index = (AMotionEvent_getAction(event) &
                           AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >>
                          AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;
    const glm::ivec2 screen = framebufferSize();
    const float radius = std::max(48.f, float(screen.x) * 0.12f);

    if (action == AMOTION_EVENT_ACTION_DOWN ||
        action == AMOTION_EVENT_ACTION_POINTER_DOWN) {
        const int32_t id = AMotionEvent_getPointerId(event, index);
        const float x = AMotionEvent_getX(event, index);
        const float y = AMotionEvent_getY(event, index);
        if (m_uiTouch) {
            if (m_uiPointer == -1) {
                m_uiPointer = id;
                m_uiX = x;
                m_uiY = y;
                m_uiTouches.push_back({ x, y, true });
            }
            return 1;
        }
        const touch::Hit hit = touch::hitTest(x, y, screen.x, screen.y);
        if (hit.zone == touch::Zone::Button) {
            setButton(hit.button, true);
            m_buttonPointer = { id, x, y, x, y };
        } else if (hit.zone == touch::Zone::Stick && m_stickPointer.id == -1) {
            m_stickPointer = { id, x, y, x, y };
        } else if (m_lookPointer.id == -1) {
            m_lookPointer = { id, x, y, x, y };
        }
        return 1;
    }

    if (action == AMOTION_EVENT_ACTION_MOVE) {
        const size_t count = AMotionEvent_getPointerCount(event);
        for (size_t i = 0; i < count; ++i) {
            const int32_t id = AMotionEvent_getPointerId(event, i);
            const float x = AMotionEvent_getX(event, i);
            const float y = AMotionEvent_getY(event, i);
            if (m_uiPointer == id) {
                if (x != m_uiX || y != m_uiY)
                    m_uiTouches.push_back({ x, y, true });
                m_uiX = x;
                m_uiY = y;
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

    if (action == AMOTION_EVENT_ACTION_CANCEL) {
        releaseAllPointers();
        return 1;
    }
    if (action == AMOTION_EVENT_ACTION_UP ||
        action == AMOTION_EVENT_ACTION_POINTER_UP) {
        const int32_t id = AMotionEvent_getPointerId(event, index);
        if (m_uiPointer == id) {
            m_uiX = AMotionEvent_getX(event, index);
            m_uiY = AMotionEvent_getY(event, index);
        }
        releasePointer(id);
        return 1;
    }
    return 0;
}

} // namespace vf
