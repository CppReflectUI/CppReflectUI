#pragma once

// An application worth clicking, written with CppReflectUI only. The same source runs on the host
// and in the browser: platform.cpp gives it a display, a clock and a pointer.
//
// A dial that moves with the two buttons, a slider and a switch that write to states, a
// counter of clicks, and a task that ticks on its own.
#include <crui/crui.hpp>

#include <cstdint>

namespace demo {

using namespace crui::units;

inline constexpr std::int32_t width        = 480;
inline constexpr std::int32_t height       = 360;
inline constexpr std::int32_t step_of_dial = 10;

inline constinit crui::state dial{crui::counter{}};    // the arc, moved by the buttons
inline constinit crui::state clicks{crui::counter{}};  // every click on a button
inline constinit crui::state ticks{crui::counter{}};   // counted by a task
inline constinit crui::state volume{crui::counter{}};  // the slider
inline constinit crui::state lamp{false};              // the switch

inline void more() {
  dial.update([](crui::counter c) { return c.value + step_of_dial > 100 ? c : c += step_of_dial; });
  ++clicks;
}
inline void fewer() {
  dial.update([](crui::counter c) { return c.value - step_of_dial < 0 ? c : c -= step_of_dial; });
  ++clicks;
}

inline constexpr auto dial_view = crui::arc(
  {
    .range = {0, 100},
    .size  = {130 * px, 130 * px},
    .value = crui::bind(dial),
  },
  crui::label({.align = "center", .text = crui::bind(dial, "{}")})
);

inline constexpr auto stepper = crui::row(
  {.flex_align = {"center", "center", "center"}, .size = {crui::size_content, crui::size_content}},
  crui::button({.ext_click_area = 24, .on_clicked = &fewer}, crui::label({.text = "-"})),
  crui::label({.text = crui::bind(clicks, "{} clicks")}),
  crui::button({.ext_click_area = 24, .on_clicked = &more}, crui::label({.text = "+"}))
);

inline constexpr auto switches = crui::row(
  {.flex_align = {"center", "center", "center"}, .size = {crui::size_content, crui::size_content}},
  crui::slider({
    .ext_click_area = 18,  // a finger may press beside the thin bar
    .range          = {0, 100},
    .size           = {200 * px, 12 * px},
    .value          = crui::bind(volume),
  }),
  crui::toggle({.checked = crui::bind(lamp), .ext_click_area = 9}),
  crui::label({.text = crui::bind(ticks, "{} ticks")})
);

inline constexpr auto ui = crui::column(
  {.flex_align = {"center", "center", "center"}, .size = {width * px, height * px}},
  crui::label({.text = "CppReflectUI in the browser"}), dial_view, stepper, switches
);

// The task that makes the screen live without input.
inline crui::task<> tick() {
  for (;;) {
    co_await crui::sleep(250 * ms);
    ++ticks;
  }
}

}  // namespace demo

// What platform.cpp and main need of an application: its size, its tree, a way to start its task on the
// mounted tree, and the values of its states for a test. The other application, bounce/, gives the same.
// The platform mounts the tree and checks the result.
namespace app {

inline constexpr std::int32_t width  = demo::width;
inline constexpr std::int32_t height = demo::height;
inline constexpr const auto& ui      = demo::ui;

// The task belongs to the mounted tree: it ends when the tree is unmounted, so mounting it again
// starts exactly one.
template <class Mounted>
void start(const Mounted& root) {
  crui::spawn(demo::tick(), root->root());
}

// 0 the dial, 1 the clicks, 2 the ticks, 3 the slider, 4 the switch (1 when on). Else -1.
inline std::int32_t state(std::int32_t which) {
  switch (which) {
    case 0:
      return demo::dial.get().value;
    case 1:
      return demo::clicks.get().value;
    case 2:
      return demo::ticks.get().value;
    case 3:
      return demo::volume.get().value;
    case 4:
      return demo::lamp.get() ? 1 : 0;
    default:
      return -1;
  }
}

}  // namespace app
