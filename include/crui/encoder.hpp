#pragma once

// A rotary encoder: a knob, a jog wheel or the bezel of a watch, as an object of the program, tied to
// a display.
//
//   crui::display display{app, frame};
//   crui::encoder knob{display};            // before the widgets are made: they join its focus order
//   knob.turn(crui::counter{2});            // the platform pushes what happened: two steps clockwise
//   knob.press();                           // the knob's button
//   knob.release();
//   app.step();                             // LVGL reads every sample: nothing is lost
//
//   crui::encoder wheel{display, window};   // or a platform object feeds it, such as a window:
//                                           // it gets a crui::encoder_feed and calls it
//
// A turn moves the focus to the next or the previous widget, and a press clicks the focused widget,
// or starts to edit it when it has a value (a slider, an arc, a roller): turns then change the value,
// and a press ends the edit. That is LVGL's encoder, but for two things. A press goes to no widget that
// is hidden: the focus moves on to the next one that can be seen, and without one the press is lost. And
// while no widget has the focus, the first step of a turn gives it to one that can be seen.
//
// A widget that takes turns gets them instead, and the focus stays where it is:
//
//   crui::arc({.on_turned = &volume_turned})        // a handler: void volume_turned(crui::counter steps)
//   const crui::counter steps = co_await crui::turned(ring);   // or a wait, in a task
//
// Of several widgets that take turns, the one drawn last wins: a widget of the top layers before one
// of the screen, a later child before an earlier one. A hidden widget takes none.
//
// A full queue adds a turn to the newest one, and refuses a press or a release it cannot keep:
// turn(), press() and release() then return false. Feed the encoder from the code that steps the
// application, not from an interrupt.

#include <crui/detail/missing.hpp>
#include <crui/detail/focus.hpp>
#include <crui/detail/input_guard.hpp>
#include <crui/detail/input_queue.hpp>
#include <crui/display.hpp>
#include <crui/props.hpp>
#include <crui/task.hpp>
#include <crui/units.hpp>
#include <crui/view.hpp>

#include <lvgl/lvgl.h>

#include <cstddef>
#include <cstdint>

namespace crui::detail {
// This header is read: see crui/detail/missing.hpp.
template <>
inline constexpr bool included<"crui/encoder.hpp"> = true;

// The next turn that reaches a widget: what co_await crui::turned(view) waits on.
struct turn_source {
  lv_obj_t* widget = nullptr;
  void (*done)(void*) = nullptr;
  void* context = nullptr;
  lv_event_dsc_t* on_code = nullptr;
  counter seen{};

  turn_source() = default;
  explicit turn_source(lv_obj_t* w) : widget(w) {}
  turn_source(turn_source&&) = default;  // only moved before it is armed
  ~turn_source() { disarm(); }

  bool arm(void (*done_fn)(void*), void* done_context, task_promise_base* owner)
    pre(widget != nullptr)
    pre(owner != nullptr)
  {
    done = done_fn;
    context = done_context;
    if (watch(owner, widget) == nullptr) {
      cancel(owner);
      return true;  // stay suspended, with nothing armed, until the task is ended
    }
    on_code = lv_obj_add_event_cb(widget, &fired_cb, LV_EVENT_ROTARY, this);
    return true;
  }

  void disarm() noexcept {
    if (on_code != nullptr) lv_obj_remove_event_dsc(widget, on_code);
    on_code = nullptr;
  }

  // What the wait gives: the steps of the turn, signed by its direction.
  counter value() const noexcept { return seen; }

  // For crui::first: what to do when a turn comes first. The handler may take the steps.
  template <class F>
    requires std::invocable<F&, counter> || std::invocable<F&>
  handled<turn_source, F> then(F handler) && {
    return {std::move(*this), std::move(handler)};
  }

  static void fired_cb(lv_event_t* e) {
    auto* self = static_cast<turn_source*>(lv_event_get_user_data(e));
    self->seen = counter{lv_event_get_rotary_diff(e)};
    self->disarm();
    self->done(self->context);  // may destroy this source: nothing after this line
  }
};

// Whether a widget has the handler `cb`.
inline bool has_handler(lv_obj_t* o, lv_event_cb_t cb) {
  const std::uint32_t count = lv_obj_get_event_count(o);
  for (std::uint32_t i = 0; i < count; ++i)
    if (lv_event_dsc_get_cb(lv_obj_get_event_dsc(o, i)) == cb) return true;
  return false;
}

// Whether a widget takes turns: it has `.on_turned`, or a task waits on it with crui::turned.
inline bool takes_turns(lv_obj_t* o) { return has_handler(o, &turn_handler_cb) || has_handler(o, &turn_source::fired_cb); }

// Whether the widgets drawn before `o` in its parent take no turn: `o` is a visible glass over a leaving page.
inline bool ends_the_search(lv_obj_t* o) { return !lv_obj_is_hidden(o) && has_handler(o, &turn_stop_cb); }

// The widget below `root` that takes turns and is drawn last, or null. A hidden widget hides its children,
// and a page that leaves takes none: the search among the children ends at the glass over it.
inline lv_obj_t* turn_taker_below(lv_obj_t* root) {
  if (root == nullptr || lv_obj_is_hidden(root)) return nullptr;
  for (std::uint32_t i = lv_obj_get_child_count(root); i > 0; --i) {
    lv_obj_t* child = lv_obj_get_child(root, static_cast<std::int32_t>(i - 1));
    if (ends_the_search(child)) break;
    if (lv_obj_t* found = turn_taker_below(child)) return found;
  }
  return takes_turns(root) ? root : nullptr;
}

// The widget of a display that gets the next turn, or null when the focus gets it.
inline lv_obj_t* turn_taker(lv_display_t* d) {
  if (lv_obj_t* found = turn_taker_below(lv_display_get_layer_sys(d))) return found;
  if (lv_obj_t* found = turn_taker_below(lv_display_get_layer_top(d))) return found;
  return turn_taker_below(lv_display_get_screen_active(d));
}

// The focus order that encoders share: LVGL's default group, made by the first encoder. Every
// focusable widget made after it joins it.
inline lv_group_t* focus_order() {
  lv_group_t* g = lv_group_get_default();
  if (g == nullptr) {
    g = lv_group_create();
    contract_assert(g != nullptr);  // LVGL's heap is too small for a focus order
    lv_group_set_default(g);
  }
  return g;
}

// What an encoder reports: the steps turned since the sample before, and whether its button is down.
struct encoder_sample {
  std::int32_t steps = 0;
  bool down = false;
};

// A turn can be added to the sample before when the button did not change: no press or release is lost.
struct merge_turns {
  static constexpr bool merge(encoder_sample& last, encoder_sample next) noexcept {
    if (last.down != next.down) return false;
    last.steps += next.steps;
    return true;
  }
};

// LVGL takes the steps of one read in 16 bits.
constexpr std::int16_t whole_steps(std::int32_t steps) {
  return static_cast<std::int16_t>(steps < -32767 ? -32767 : (steps > 32767 ? 32767 : steps));
}

}  // namespace crui::detail

namespace crui {

// What a platform object keeps to feed an encoder: turn(steps), press() and release() as the encoder's own.
// Copied freely.
class encoder_feed {
  void* target_ = nullptr;
  bool (*feed_)(void* target, std::int32_t steps, bool down) = nullptr;
  bool down_ = false;

 public:
  constexpr encoder_feed() = default;
  constexpr encoder_feed(void* target, bool (*feed)(void*, std::int32_t, bool)) noexcept : target_(target), feed_(feed) {}

  // False for a feed that leads to no encoder.
  explicit operator bool() const noexcept { return feed_ != nullptr; }

  bool turn(counter steps)
    pre(feed_ != nullptr)
  {
    return feed_(target_, steps.value, down_);
  }
  bool press()
    pre(feed_ != nullptr)
  {
    down_ = true;
    return feed_(target_, 0, true);
  }
  bool release()
    pre(feed_ != nullptr)
  {
    down_ = false;
    return feed_(target_, 0, false);
  }

  friend bool operator==(const encoder_feed& a, const encoder_feed& b) noexcept { return a.target_ == b.target_; }
};

// A platform object that feeds an encoder: crui::encoder knob{display, window} calls
// window.attach(feed), and window.detach(feed) when the encoder ends.
template <class F>
concept encoder_feeder = requires(F& f, encoder_feed feed) {
  f.attach(feed);
  f.detach(feed);
};

// An encoder with a queue of `Capacity` samples.
template <std::size_t Capacity>
  requires detail::encoder_capacity<Capacity> && detail::included<"crui/encoder.hpp">
class encoder<Capacity> {
  lv_indev_t* raw_;
  detail::input_queue<detail::encoder_sample, Capacity, detail::merge_turns> queue_{};
  bool down_ = false;  // the button, as the newest sample LVGL took has it
  bool lost_ = false;  // this press reaches no widget: it woke a resting screen, or nothing was in sight to press
  detail::guarded_press press_{};

  void* feeder_ = nullptr;
  void (*detach_)(void* feeder, encoder_feed) = nullptr;

  template <class F>
  static void detach_from(void* feeder, encoder_feed feed) {
    static_cast<F*>(feeder)->detach(feed);
  }

  static void read(lv_indev_t* raw, lv_indev_data_t* data) {
    auto& self = *static_cast<encoder*>(lv_indev_get_driver_data(raw));
    detail::encoder_sample now{0, self.down_};
    if (auto next = self.queue_.pop()) now = *next;
    self.see_the_button(now.down);
    data->state = now.down && !self.lost_ ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    data->key = LV_KEY_ENTER;
    data->continue_reading = !self.queue_.empty();
    if (now.steps == 0 || !detail::turn_passes(raw)) return;
    if (lv_obj_t* taker = detail::turn_taker(lv_indev_get_display(raw))) {
      std::int32_t steps = now.steps;
      lv_obj_send_event(taker, LV_EVENT_ROTARY, &steps);  // may delete widgets: nothing of them after this line
    } else if (data->state == LV_INDEV_STATE_RELEASED) {  // LVGL drops a turn while the button is down
      data->enc_diff = detail::whole_steps(detail::steps_after_focus(lv_indev_get_group(raw), now.steps));
    }
  }

  void see_the_button(bool down) {
    const bool begins = down && !down_;
    const bool passes = press_.pass(raw_, down);
    if (begins) lost_ = !passes || !detail::focus_in_sight(lv_indev_get_group(raw_));
    down_ = down;
  }

  static bool feed_of(void* self, std::int32_t steps, bool down) { return static_cast<encoder*>(self)->feed(steps, down); }

  bool feed(std::int32_t steps, bool down) {
    const bool kept = queue_.push({steps, down});
    lv_timer_ready(lv_indev_get_read_timer(raw_));  // LVGL reads at its next step
    return kept;
  }

  // The button as the newest sample has it.
  bool newest_down() const { return queue_.empty() ? down_ : queue_.back().down; }

 public:
  explicit encoder(display& screen) : raw_(lv_indev_create()) {
    contract_assert(raw_ != nullptr);  // LVGL's heap is too small for an input device
    lv_indev_set_type(raw_, LV_INDEV_TYPE_ENCODER);
    lv_indev_set_display(raw_, screen.raw());
    lv_indev_set_driver_data(raw_, this);
    lv_indev_set_read_cb(raw_, &read);
    lv_indev_set_group(raw_, detail::focus_order());
  }
  encoder(display&&) = delete("the encoder keeps a pointer to its display: declare the display first, then the encoder");

  // An encoder that `feeder`, a platform object such as a window, feeds.
  template <encoder_feeder F>
  encoder(display& screen, F& feeder) : encoder(screen) {
    feeder_ = &feeder;
    detach_ = &detach_from<F>;
    feeder.attach(handle());
  }

  encoder(const encoder&) = delete;
  encoder& operator=(const encoder&) = delete;

  ~encoder() {
    if (detach_ != nullptr) detach_(feeder_, handle());
    press_.let_go();
    lv_indev_delete(raw_);
  }

  // The LVGL input device, for code that still calls the C API.
  lv_indev_t* raw() const { return raw_; }

  // What a platform object keeps to feed this encoder.
  encoder_feed handle() noexcept { return {this, &feed_of}; }

  // The encoder was turned by `steps`: clockwise is positive. False when the queue is full and the
  // button changed since its newest sample, so the turn could not be added to it.
  bool turn(counter steps) { return steps.value == 0 || feed(steps.value, newest_down()); }

  // The button goes down, and up. False when the queue is full.
  bool press() { return feed(0, true); }
  bool release() { return feed(0, false); }
};

explicit encoder(display&) -> encoder<>;
template <encoder_feeder F>
encoder(display&, F&) -> encoder<>;

// The next turn that reaches a widget: const crui::counter steps = co_await crui::turned(ring). The widget
// takes the turns of its display's encoder while the task waits.
template <view_value V>
detail::turn_source turned(const V& widget) {
  return detail::turn_source{widget.raw()};
}

}  // namespace crui
