// The parts of crui::dragged that no pointer is needed for: the speed of a finger from its last reads, and
// how a direction moves its state.
#include <crui/gesture.hpp>
#include <crui/crui.hpp>

#include "check.hpp"

#include <cstdint>
#include <cstdio>

namespace {

using namespace crui::units;

constexpr int pan_last = 400;
constinit crui::state<crui::length> pan{0 * px};
constinit crui::state<crui::counter> level{crui::counter{0}};

// The speed of a finger, from what it had gone at its last reads.
void the_trail_gives_a_speed() {
  using crui::detail::drag_trail;
  drag_trail trail;
  check(trail.speed(0).x == 0);  // no read
  trail.add(1000, {5, -5});
  check(trail.speed(1040).x == 0);  // one read says nothing
  trail.add(1040, {15, -25});
  check(trail.speed(1080).x == 250 && trail.speed(1080).y == -500);
  for (std::uint32_t i = 2; i <= 6; ++i) trail.add(1000 + 40 * i, {15 + 4 * static_cast<std::int32_t>(i - 1), -25});
  check(trail.count == drag_trail::reads);  // the oldest reads are gone
  check(trail.speed(1280).x == 100 && trail.speed(1280).y == 0);
  // A read older than the window does not count, and with one read inside it there is no speed.
  check(trail.speed(1240 + drag_trail::window_ms).x == 0);
  check(trail.speed(1160 + drag_trail::window_ms).x == 100);
  // LVGL's tick starts again from 0 after 49.7 days: reads on both sides of that give the speed
  // of reads 40 ms apart, as anywhere else.
  constexpr std::uint32_t before_the_wrap = 0xFFFFFFEC;  // 20 ms before the tick is 0 again
  constexpr std::uint32_t after_the_wrap = 20;
  drag_trail wrapped;
  wrapped.add(before_the_wrap, {5, -5});
  wrapped.add(after_the_wrap, {15, -25});
  check(wrapped.speed(after_the_wrap).x == 250 && wrapped.speed(after_the_wrap).y == -500);
  check(wrapped.speed(before_the_wrap + drag_trail::window_ms + 1).x == 0);
  // Two reads at one time give no speed.
  drag_trail twice;
  twice.add(10, {0, 0});
  twice.add(10, {9, 9});
  check(twice.speed(10).x == 0);
}

void the_axes_know_their_way() {
  using crui::detail::drag_axis;
  check(!drag_axis{}.follows());
  const drag_axis with = crui::with_finger(level, crui::counter{-5}, crui::counter{5});
  const drag_axis against = crui::against_finger(pan, 0 * px, pan_last * px);
  check(with.follows() && with.for_state(7) == 7 && against.for_state(7) == -7);
  level = crui::counter{0};
  with.move(-9);
  check(level.get() == crui::counter{-5});
  with.move(0);
  drag_axis{}.move(4);  // nothing to move
  check(crui::detail::is_a_range(0 * px, 0 * px) && crui::detail::is_a_range(crui::length{10 * pct}, crui::length{20 * pct}));
  check(!crui::detail::is_a_range(1 * px, 0 * px) && !crui::detail::is_a_range(0 * px, crui::length{10 * pct}));
  // A percentage counts with its sign, whatever number LVGL keeps for it.
  check(crui::detail::is_a_range(crui::length{-20 * pct}, crui::length{-10 * pct}));
  check(crui::detail::is_a_range(crui::length{-10 * pct}, crui::length{10 * pct}));
  check(!crui::detail::is_a_range(crui::length{-10 * pct}, crui::length{-20 * pct}));
  check(!crui::detail::is_a_range(crui::size_content, crui::size_content));
  check(crui::detail::is_a_range(crui::counter{-1}, crui::counter{1}));
  check(!crui::detail::is_a_range(crui::counter{2}, crui::counter{1}));
  check(!crui::detail::is_within(nullptr, nullptr));
}

}  // namespace

int main() {
  lv_init();
  the_trail_gives_a_speed();
  the_axes_know_their_way();
  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
