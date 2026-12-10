#pragma once

// Editor stub of crui/encoder.hpp.

#include <crui/detail/missing.hpp>
#include <crui/display.hpp>
#include <crui/units.hpp>
#include <crui/view.hpp>

#include <cstddef>

namespace crui::detail {
template <>
inline constexpr bool included<"crui/encoder.hpp"> = true;

struct turn_source {
  template <class F>
  turn_source then(F) && {
    __builtin_unreachable();
  }
  counter await_resume() { __builtin_unreachable(); }
  bool await_ready() { __builtin_unreachable(); }
  template <class H>
  void await_suspend(H) {}
};
}  // namespace crui::detail

namespace crui {

/// What a platform object keeps to feed an encoder: turn(steps), press() and release() as the encoder's own.
class encoder_feed {
 public:
  constexpr encoder_feed() = default;
  explicit operator bool() const noexcept { return false; }
  bool turn(counter) { return false; }
  bool press() { return false; }
  bool release() { return false; }
  friend bool operator==(const encoder_feed&, const encoder_feed&) noexcept { return true; }
};

/// A platform object that feeds an encoder: crui::encoder knob{display, window} calls window.attach(feed),
/// and window.detach(feed) when the encoder ends.
template <class F>
concept encoder_feeder = requires(F& f, encoder_feed feed) {
  f.attach(feed);
  f.detach(feed);
};

/// A rotary encoder: a knob, a jog wheel or the bezel of a watch, tied to a display. Declare it before the
/// widgets are made: they join its focus order. A turn moves the focus, a press clicks or edits the focused
/// widget, and a widget with `.on_turned`, or one a task waits on with crui::turned, gets the turns instead.
template <std::size_t Capacity>
  requires detail::encoder_capacity<Capacity> && detail::included<"crui/encoder.hpp">
class encoder<Capacity> {
 public:
  explicit encoder(display&) {}
  /// An encoder that `feeder`, a platform object such as a window, feeds.
  template <encoder_feeder F>
  encoder(display&, F&) {}
  encoder(display&&) = delete("the encoder keeps a pointer to its display: declare the display first, then the encoder");
  encoder(const encoder&) = delete;

  /// The LVGL input device, for code that still calls the C API.
  lv_indev_t* raw() const { return nullptr; }
  /// What a platform object keeps to feed this encoder.
  encoder_feed handle() noexcept { return {}; }
  /// The encoder was turned by `steps`: clockwise is positive. False when the queue could not keep it.
  bool turn(counter) { return false; }
  /// The button goes down, and up. False when the queue is full.
  bool press() { return false; }
  bool release() { return false; }
};

explicit encoder(display&) -> encoder<>;
template <encoder_feeder F>
encoder(display&, F&) -> encoder<>;

/// The next turn that reaches a widget: co_await crui::turned(ring) gives a crui::counter, signed by the
/// direction. The widget takes the turns of its display's encoder while the task waits.
template <view_value V>
detail::turn_source turned(const V&) {
  __builtin_unreachable();
}

}  // namespace crui
