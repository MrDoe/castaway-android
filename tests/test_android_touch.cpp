// Where a finger lands on the phone screen (platform/touch_zones.hpp).
#include <doctest/doctest.h>

#include <platform/touch_zones.hpp>

using vf::TouchButton;
using vf::touch::hitTest;
using vf::touch::Zone;

TEST_CASE("android touch: the seven buttons fill the bottom right of the real screen")
{
    // 2400x1080: the button row starts at x = 1080 and y = 777.6, 188 px a slot
    const struct {
        float x;
        TouchButton button;
    } slots[] = { { 1150.f, TouchButton::Use },  { 1330.f, TouchButton::Jump },
                  { 1520.f, TouchButton::Dig },  { 1710.f, TouchButton::Swap },
                  { 1900.f, TouchButton::Bag },  { 2090.f, TouchButton::Torch },
                  { 2399.f, TouchButton::Pause } };
    for (const auto& s : slots) {
        CAPTURE(s.x);
        const auto hit = hitTest(s.x, 1000.f, 2400, 1080);
        CHECK(hit.zone == Zone::Button);
        CHECK(hit.button == s.button);
    }
}

TEST_CASE("android touch: the left side walks and the upper right looks")
{
    CHECK(hitTest(200.f, 1000.f, 2400, 1080).zone == Zone::Stick);
    CHECK(hitTest(200.f, 100.f, 2400, 1080).zone == Zone::Stick);
    CHECK(hitTest(2000.f, 300.f, 2400, 1080).zone == Zone::Look);
    CHECK(hitTest(2399.f, 770.f, 2400, 1080).zone == Zone::Look);
}

TEST_CASE("android touch: the zones scale with the screen")
{
    // the same finger position is a button on a small screen, not on a big one
    CHECK(hitTest(1200.f, 600.f, 1280, 720).zone == Zone::Button);
    CHECK(hitTest(1200.f, 600.f, 2400, 1080).zone == Zone::Look);
}
