// crui/signal_gesture.hpp: Signal's gesture limits, from include/crui/signal/gesture.json, and a pointer that takes them.
#include <crui/gesture.hpp>
#include <crui/crui.hpp>
#include <crui/pointer.hpp>
#include <crui/signal_gesture.hpp>

#include "check.hpp"

#include <type_traits>

namespace {

using namespace crui::units;

// The values of design/signal/tokens.design.json, section "gesture": LVGL's own defaults.
static_assert(crui::signal::gesture.swipe_distance == 50 * px);
static_assert(crui::signal::gesture.swipe_speed == 3 * px);
static_assert(crui::signal::gesture.scroll_limit == 10 * px);
static_assert(crui::signal::gesture.long_press == 400 * ms);

static_assert(std::is_same_v<decltype(crui::signal::gesture.swipe_distance), crui::token<crui::length>>);
static_assert(std::is_same_v<decltype(crui::signal::gesture.long_press), crui::token<crui::duration>>);

// The group is what a pointer takes.
static_assert(crui::gesture_settings<std::remove_cvref_t<decltype(crui::signal::gesture)>>);

constinit crui::frame<320, 240> frame;

}  // namespace

int main() {
  crui::application app;
  crui::display display{app, frame};
  crui::pointer mouse{display, crui::signal::gesture};
  check(mouse.raw() != nullptr);
  return failures;
}
