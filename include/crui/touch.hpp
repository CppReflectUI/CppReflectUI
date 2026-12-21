#pragma once

// A touch panel that knows two fingers, as an object of the program, tied to a display.
//
//   crui::display display{app, frame};
//   crui::touch panel{display};            // a queue of 16 samples, inside the object
//   panel.press(0, {60, 35});              // a host that knows which finger is which numbers them
//   panel.press(1, {160, 35});
//   panel.move(1, {200, 35});
//   panel.release(0);
//
//   panel.seen(points);                    // or a chip's whole report, a std::span of crui::point in any order:
//                                          // each point is the finger it is nearest to
//
//   crui::touch panel{display, board};     // or a platform object feeds it: it gets a crui::touch_feed
//
// For LVGL it is a pointer, as crui::pointer is: taps, scrolls, swipes and drags of one finger go on as they
// do there. LVGL's pointer is where the first finger came down and moves by the mean way of the fingers that
// stay down, so it never jumps when a finger lands or lifts. A second finger takes the pressed state off the
// pressed widget, which ends a crui::hold, and the release then clicks nothing.
//
// What two fingers do is said by a drag: crui::dragged takes a scale and a turn beside its two directions
// (crui/gesture.hpp).
//
// A full queue folds a move into the newest sample while the same fingers touch; it keeps every landing and
// lift, and refuses a sample it cannot keep: the call returns false. A finger past the two it follows is
// refused too. Feed it from the code that steps the application, not from an interrupt.
//
// The device is deleted when the object ends, so declare it after its display.

#include <crui/detail/missing.hpp>
#include <crui/detail/fingers.hpp>
#include <crui/detail/input_queue.hpp>
#include <crui/display.hpp>
#include <crui/pointer.hpp>

#include <lvgl/lvgl.h>

#include <cstddef>
#include <span>

namespace crui::detail {
// This header is read: see crui/detail/missing.hpp.
template <>
inline constexpr bool included<"crui/touch.hpp"> = true;
}  // namespace crui::detail

namespace crui {

// What a platform object keeps to feed a touch: feed(finger, at, state) and seen(points) as the touch's own.
// Copied freely; the touch tells its feeder with detach() before it ends.
class touch_feed {
  void* target_ = nullptr;
  bool (*feed_)(void* target, std::size_t finger, point at, contact state) = nullptr;
  bool (*seen_)(void* target, std::span<const point> report) = nullptr;

 public:
  constexpr touch_feed() = default;
  constexpr touch_feed(void* target, bool (*one)(void*, std::size_t, point, contact), bool (*all)(void*, std::span<const point>)) noexcept
      : target_(target), feed_(one), seen_(all) {}

  // Whether it leads to a touch.
  explicit operator bool() const noexcept { return feed_ != nullptr; }

  // One finger, as crui::touch::feed takes it. It must lead to a touch.
  bool operator()(std::size_t finger, point at, contact state) const
    pre(feed_ != nullptr)
  {
    return feed_(target_, finger, at, state);
  }

  // A whole report, as crui::touch::seen takes it. It must lead to a touch.
  bool seen(std::span<const point> report) const
    pre(seen_ != nullptr)
  {
    return seen_(target_, report);
  }

  friend bool operator==(const touch_feed& a, const touch_feed& b) noexcept { return a.target_ == b.target_; }
};

// A platform object that feeds a touch: crui::touch panel{display, board} calls board.attach(feed), and
// board.detach(feed) when the touch ends.
template <class F>
concept touch_feeder = requires(F& f, touch_feed feed) {
  f.attach(feed);
  f.detach(feed);
};

// A queue of `Capacity` samples, each the picture of both fingers.
template <std::size_t Capacity>
  requires detail::touch_capacity<Capacity> && detail::included<"crui/touch.hpp">
class touch<Capacity> : public detail::pointer_device {
  detail::touch_core core_;
  detail::input_queue<detail::fingers, Capacity, detail::merge_finger_moves> queue_{};

  void* feeder_ = nullptr;
  void (*detach_)(void* feeder, touch_feed) = nullptr;

  static bool next_of(void* self, detail::fingers& into) {
    auto& queue = static_cast<touch*>(self)->queue_;
    if (auto sample = queue.pop()) into = *sample;
    return !queue.empty();
  }

  static bool feed_of(void* self, std::size_t finger, point at, contact state) {
    return static_cast<touch*>(self)->feed(finger, at, state);
  }
  static bool seen_of(void* self, std::span<const point> report) { return static_cast<touch*>(self)->seen(report); }

  template <class F>
  static void detach_from(void* feeder, touch_feed feed) {
    static_cast<F*>(feeder)->detach(feed);
  }

  // The picture LVGL will see last: the newest one queued, or the one it saw.
  const detail::fingers& newest() const { return queue_.empty() ? core_.seen : queue_.back(); }

  // A picture that differs from the newest is a sample, and LVGL reads at its next step.
  bool keep(const detail::fingers& now) {
    if (now == newest()) return true;
    const bool kept = queue_.push(now);
    read_soon();
    return kept;
  }

 public:
  explicit touch(display& screen)
      : pointer_device(screen, &core_, &detail::touch_core::read), core_{.device = raw(), .queue = this, .next = &next_of} {
    lv_indev_add_event_cb(raw(), &detail::touch_core::pressed_cb, LV_EVENT_PRESSED, &core_);
  }

  // A touch with the thresholds of a design: crui::touch panel{display, tok.gesture}.
  template <gesture_settings L>
  touch(display& screen, const L& limits) : touch(screen) {
    set_gestures(limits);
  }
  touch(display&&) = delete("the touch keeps a pointer to its display: declare the display first, then the touch");

  // A touch that `feeder`, a platform object such as a board, feeds.
  template <touch_feeder F>
  touch(display& screen, F& feeder) : touch(screen) {
    feeder_ = &feeder;
    detach_ = &detach_from<F>;
    feeder.attach(handle());
  }

  // A touch that `feeder` feeds, with the thresholds of a design.
  template <touch_feeder F, gesture_settings L>
  touch(display& screen, F& feeder, const L& limits) : touch(screen, feeder) {
    set_gestures(limits);
  }

  touch(const touch&) = delete;
  touch& operator=(const touch&) = delete;
  ~touch() {
    if (detach_ != nullptr) detach_(feeder_, handle());
    core_.forget();
  }

  // What a platform object keeps to feed this touch.
  touch_feed handle() noexcept { return {this, &feed_of, &seen_of}; }

  // How many fingers a touch follows: they are numbered from 0.
  static constexpr std::size_t fingers = detail::touch_fingers;

  // What happened to one finger, in order. False for a number that is no finger, and when the queue is full
  // and could not fold the sample into its newest.
  bool feed(std::size_t finger, point at, contact state) {
    if (finger >= fingers) return false;
    return keep(detail::with_one_at(newest(), finger, at, state == contact::pressed));
  }

  // A finger touches at `at`, moves to `to`, lets go where it is. A finger that does not touch moves nothing.
  bool press(std::size_t finger, point at) { return feed(finger, at, contact::pressed); }
  bool move(std::size_t finger, point to) {
    if (finger >= fingers) return false;
    return !newest().down[finger] || feed(finger, to, contact::pressed);
  }
  bool release(std::size_t finger) {
    if (finger >= fingers) return false;
    return feed(finger, newest().at[finger], contact::released);
  }

  // A whole report of a chip that numbers nothing: every point that touches, in any order, none when all
  // fingers have lifted. False for more points than `fingers` (the first of them are taken), and when the
  // queue could not keep the sample.
  bool seen(std::span<const point> report) {
    const bool kept = keep(detail::paired(newest(), report));
    return kept && report.size() <= fingers;
  }
};

explicit touch(display&) -> touch<>;
template <gesture_settings L>
touch(display&, const L&) -> touch<>;
template <touch_feeder F>
touch(display&, F&) -> touch<>;
template <touch_feeder F, gesture_settings L>
touch(display&, F&, const L&) -> touch<>;

}  // namespace crui
