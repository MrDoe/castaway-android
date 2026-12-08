// Android touch input adapter. The pure game only knows GameKeys; this maps
// the virtual stick and buttons from Window onto exactly the same struct the
// keyboard path produces, so updateGame() needs no platform branch.
#include "app/app.hpp"

#ifdef VF_MOBILE
#include "platform/window.hpp"

namespace vf {
namespace app {

GameKeys App::gameTouchKeys()
{
    GameKeys k;
    const glm::vec2 stick = m_window.stick();
    k.move = stick;
    k.run = glm::length(stick) > 0.85f;

    const auto down = [&](TouchButton b) {
        return m_window.keyPressed(static_cast<int>(b));
    };
    k.jump = down(TouchButton::Jump);
    k.use = down(TouchButton::Use);
    // in the water no tool is swung: the same button dives (Jump swims up)
    const bool swim = m_game.swimming();
    k.dive = swim && down(TouchButton::Dig);
    k.dig = !swim && down(TouchButton::Dig);
    k.torch = down(TouchButton::Torch);
    k.pause = down(TouchButton::Pause);
    k.bag = down(TouchButton::Bag); // the update takes the edge
    // the next tool: once per press
    const bool swap = down(TouchButton::Swap);
    k.wheel = swap && !m_touchSwapHeld ? 1 : 0;
    m_touchSwapHeld = swap;
    // The phone is always fullscreen; there is no F11 equivalent.
    return k;
}

} // namespace app
} // namespace vf
#endif // VF_MOBILE
