#pragma once
// How the phone screen is divided between the on-screen controls. Pure, so the
// desktop tests cover it; window_android.cpp passes the real surface size.
#include <algorithm>

namespace vf {

// Touch buttons are exposed through the same keyPressed()/mouseDown() shape
// the game's input code already uses, so gamePollKeys() needs no Android
// branch. Values are deliberately small positive ints, away from GLFW's range.
enum class TouchButton : int {
    Use = 1,
    Jump = 2,
    Dig = 3,
    Torch = 4,
    Pause = 5,
};

namespace touch {

enum class Zone { Stick, Look, Button };

struct Hit {
    Zone zone = Zone::Look;
    TouchButton button = TouchButton::Use; // meaningful for Zone::Button
};

// Left of this fraction of the width is the stick; below that fraction of the
// height, the rest of the width is the button row.
inline constexpr float kStickWidth = 0.45f;
inline constexpr float kButtonTop = 0.72f;

inline Hit hitTest(float x, float y, int width, int height)
{
    const float split = float(width) * kStickWidth;
    if (x < split)
        return { Zone::Stick };
    if (y < float(height) * kButtonTop)
        return { Zone::Look };
    // five buttons, left to right
    constexpr TouchButton order[] = { TouchButton::Use, TouchButton::Jump,
                                      TouchButton::Dig, TouchButton::Torch,
                                      TouchButton::Pause };
    const float slot = (float(width) - split) / 5.f;
    return { Zone::Button, order[std::clamp(int((x - split) / slot), 0, 4)] };
}

} // namespace touch
} // namespace vf
