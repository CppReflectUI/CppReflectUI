#pragma once

// Editor stub of crui/touch.hpp: a touch panel that knows two fingers, tied to a display.
//
//   crui::touch panel{display};            // a queue of 16 samples
//   panel.press(0, {60, 35}); panel.press(1, {160, 35}); panel.move(1, {200, 35}); panel.release(0);
//   panel.seen(points);                    // a chip's whole report, in any order

#include <crui/detail/missing.hpp>
#include <crui/display.hpp>
#include <crui/pointer.hpp>

#include <crui/units.hpp>

#include <cstddef>
#include <span>

namespace crui::detail {
template <>
inline constexpr bool included<"crui/touch.hpp"> = true;
}  // namespace crui::detail

namespace crui {

/// What a platform object keeps to feed a touch.
class touch_feed {
 public:
  constexpr touch_feed() = default;
  explicit operator bool() const noexcept { __builtin_unreachable(); }
  /// One finger, as crui::touch::feed takes it.
  bool operator()(std::size_t, point, contact) const { __builtin_unreachable(); }
  /// A whole report, as crui::touch::seen takes it.
  bool seen(std::span<const point>) const { __builtin_unreachable(); }
  friend bool operator==(const touch_feed&, const touch_feed&) noexcept { __builtin_unreachable(); }
};

/// A platform object that feeds a touch: attach(feed) and detach(feed).
template <class F>
concept touch_feeder = requires(F& f, touch_feed feed) {
  f.attach(feed);
  f.detach(feed);
};

/// A touch panel fed by the platform through a queue of `Capacity` samples, each the picture of both fingers.
template <std::size_t Capacity>
  requires detail::touch_capacity<Capacity> && detail::included<"crui/touch.hpp">
class touch<Capacity> {
 public:
  /// How many fingers a touch follows: they are numbered from 0.
  static constexpr std::size_t fingers = 2;

  explicit touch(display&) {}
  /// A touch with the thresholds of a design: crui::touch panel{display, tok.gesture}.
  template <gesture_settings L>
  touch(display&, const L&) {}
  /// A touch that `feeder`, a platform object such as a board, feeds.
  template <touch_feeder F>
  touch(display&, F&) {}
  template <touch_feeder F, gesture_settings L>
  touch(display&, F&, const L&) {}
  touch(display&&) = delete("the touch keeps a pointer to its display: declare the display first, then the touch");
  /// What a platform object keeps to feed this touch.
  touch_feed handle() noexcept { __builtin_unreachable(); }
  touch(const touch&) = delete;
  touch& operator=(const touch&) = delete;
  /// What happened to one finger, in order. False for a number that is no finger, and when the queue is full
  /// and could not merge it.
  bool feed(std::size_t, point, contact) { __builtin_unreachable(); }
  bool press(std::size_t, point) { __builtin_unreachable(); }
  bool move(std::size_t, point) { __builtin_unreachable(); }
  bool release(std::size_t) { __builtin_unreachable(); }
  /// A whole report of a chip that numbers nothing: every point that touches, in any order.
  bool seen(std::span<const point>) { __builtin_unreachable(); }
  lv_indev_t* raw() const { __builtin_unreachable(); }
};

explicit touch(display&) -> touch<>;
template <gesture_settings L>
touch(display&, const L&) -> touch<>;
template <touch_feeder F>
touch(display&, F&) -> touch<>;
template <touch_feeder F, gesture_settings L>
touch(display&, F&, const L&) -> touch<>;

}  // namespace crui
