#pragma once

// Swipes and holds: a finger that moves across a page, and a finger that stays on a widget.
//
//   const crui::swipe d = co_await crui::swiped(page);                          // any of the four directions
//   co_await crui::swiped<crui::swipe::left, crui::swipe::right>(page);           // only these two
//   crui::swiped(page).then([](crui::swipe d) { ... })                          // an arm of crui::first
//   crui::box({.on_swiped = &on_swipe})                                       // a handler: void on_swipe(crui::swipe)
//
//   crui::state<crui::percent> progress{crui::percent{0}};
//   const bool held = co_await crui::hold(ring, 1 * crui::sec, progress);       // true: the finger stayed down
//
// LVGL sends a swipe while the finger is still down, when it has moved the distance of the pointer's
// gesture limits (crui::pointer takes them), in the direction of the larger movement. It goes to the widget
// that was pressed if that keeps gestures, otherwise to its first ancestor that does: every widget passes
// them on, and a swipe that reaches no such ancestor is lost. A wait for a swipe, and `.on_swiped`, make
// their widget one that keeps them, so a wait on a page sees a swipe that starts anywhere on it, and the
// nearest page that waits gets it. `.gesture_bubble = false` on a widget with no wait turns the swipes off
// for its subtree: nothing above it sees them. A drag that LVGL takes as a scroll is no swipe.
// A swipe that a wait or `.on_swiped` takes ends its press: the button it started on is not clicked.
//
// A drag: states that follow the finger while it is down on a widget or on anything inside it.
//
//   crui::state<crui::length> pan{0 * crui::px};
//   const crui::drag_speed left_at =
//       co_await crui::dragged(grid, {.x = crui::against_finger(pan, 0 * crui::px, 400 * crui::px)});
//
// `crui::with_finger` moves its state as the finger moves (a thing under the finger), `crui::against_finger`
// the other way (how far a view has gone over its content), and each keeps the state between its two limits.
// The drag starts with the read after the finger has gone `.starts_after` (10 px, LVGL's own limit for a
// scroll) in a direction that has a state; until then the press is a tap, and its widget is clicked as ever. From then
// on the pressed widget is no longer pressed and is not clicked. The wait ends when the finger is lifted and
// gives how fast each state moved then, a number for each second, so that the program can let it run on or
// settle it with crui::animate. A drag that begins takes its states from such an animation: its wait ends
// with false, and the finger goes on from where the state stands. A press that LVGL takes as a scroll is no drag: the widget and what is in it
// do not scroll in a direction that is dragged (`.scroll_dir`). A wait sees the pointers that exist when it
// starts.

#include <crui/detail/missing.hpp>
#include <crui/animate.hpp>
#include <crui/task.hpp>
#include <crui/state.hpp>
#include <crui/units.hpp>
#include <crui/view.hpp>

#include <lvgl/lvgl.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <type_traits>
#include <utility>

namespace crui::detail {
// This header is read: see crui/detail/missing.hpp.
template <>
inline constexpr bool included<"crui/gesture.hpp"> = true;

// Whether the swipe `direction` is one of the wanted ones; none listed means every direction.
template <swipe... Wanted>
constexpr bool swipe_wanted(swipe direction) {
  if constexpr (sizeof...(Wanted) == 0)
    return true;
  else
    return ((direction == Wanted) || ...);
}

// The next swipe of a widget, of the directions `Wanted` (every direction when none is named).
template <swipe... Wanted>
struct swipe_source {
  lv_obj_t* widget = nullptr;
  void (*done)(void*) = nullptr;
  void* context = nullptr;
  lv_event_dsc_t* on_code = nullptr;
  swipe seen = swipe::left;
  bool kept_gestures = false;  // this wait made the widget keep its gestures, and gives them back when it ends

  swipe_source() = default;
  explicit swipe_source(lv_obj_t* w) : widget(w) {}
  swipe_source(swipe_source&&) = default;  // only moved before it is armed
  ~swipe_source() { disarm(); }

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
    kept_gestures = lv_obj_is_gesture_bubble(widget);  // false: .on_swiped or another wait keeps them already
    lv_obj_set_gesture_bubble(widget, false);          // LVGL sends a swipe to a widget that keeps it
    on_code = lv_obj_add_event_cb(widget, &fired_cb, LV_EVENT_GESTURE, this);
    return true;
  }

  void disarm() noexcept {
    if (on_code != nullptr) lv_obj_remove_event_dsc(widget, on_code);
    on_code = nullptr;
    if (kept_gestures) lv_obj_set_gesture_bubble(widget, true);
    kept_gestures = false;
  }

  // What the wait gives: the direction of the swipe.
  swipe value() const noexcept { return seen; }

  // For crui::first: what to do when a swipe comes first. The handler may take the direction.
  template <class F>
    requires std::invocable<F&, swipe> || std::invocable<F&>
  handled<swipe_source, F> then(F handler) && {
    return {std::move(*this), std::move(handler)};
  }

  static void fired_cb(lv_event_t* e) {
    auto* self = static_cast<swipe_source*>(lv_event_get_user_data(e));
    const swipe direction = swipe_of(lv_indev_get_gesture_dir(lv_indev_active()));
    if (!swipe_wanted<Wanted...>(direction)) return;  // another direction: go on waiting
    self->seen = direction;
    take_swipe();
    self->disarm();
    self->done(self->context);  // may destroy this source: nothing after this line
  }
};

// A finger that stays on a widget for a time, with its progress in a state. Done when the time is up
// (the value is true) or when the finger is lifted, slides off, or the drag becomes a scroll (false).
struct hold_source {
  lv_obj_t* widget = nullptr;
  std::uint32_t ms = 0;
  state<percent>* progress = nullptr;
  void (*done)(void*) = nullptr;
  void* context = nullptr;
  lv_event_dsc_t* on_event = nullptr;
  bool running = false;
  bool held = false;

  hold_source() = default;
  hold_source(lv_obj_t* w, std::uint32_t time, state<percent>* p) : widget(w), ms(time), progress(p) {}
  hold_source(hold_source&&) = default;  // only moved before it is armed
  ~hold_source() { disarm(); }

  bool arm(void (*done_fn)(void*), void* done_context, task_promise_base* owner)
    pre(widget != nullptr)
    pre(owner != nullptr)
  {
    done = done_fn;
    context = done_context;
    if (watch(owner, widget) == nullptr) {
      cancel(owner);
      return true;
    }
    on_event = lv_obj_add_event_cb(widget, &event_cb, LV_EVENT_ALL, this);
    if (lv_obj_has_state(widget, LV_STATE_PRESSED)) begin();  // the finger is down already: the time runs from now
    return true;
  }

  void disarm() noexcept {
    stop_animation();
    if (on_event != nullptr) lv_obj_remove_event_dsc(widget, on_event);
    on_event = nullptr;
  }

  bool value() const noexcept { return held; }

  template <class F>
    requires std::invocable<F&, bool> || std::invocable<F&>
  handled<hold_source, F> then(F handler) && {
    return {std::move(*this), std::move(handler)};
  }

 private:
  void show(std::int32_t percent_done) {
    if (progress != nullptr) progress->set(percent{percent_done});
  }

  void stop_animation() noexcept {
    if (running) lv_anim_delete(this, &step_cb);
    running = false;
  }

  void begin() {
    if (running) return;
    show(0);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, this);
    lv_anim_set_user_data(&a, this);
    lv_anim_set_exec_cb(&a, &step_cb);
    lv_anim_set_values(&a, 0, full_percent);
    lv_anim_set_duration(&a, ms);
    lv_anim_set_completed_cb(&a, &completed_cb);
    running = true;
    lv_anim_start(&a);
  }

  // The finger left before the time was up: the progress goes back to nothing.
  void give_up() {
    stop_animation();
    show(0);
    finish(false);
  }

  void finish(bool result) {
    held = result;
    disarm();
    done(context);  // may destroy this source: nothing after this line
  }

  static constexpr std::int32_t full_percent = 100;

  static void step_cb(void* var, std::int32_t value) {
    auto* self = static_cast<hold_source*>(var);
    // A drag that LVGL took as a scroll takes the pressed state off the widget: that is no hold.
    if (!lv_obj_has_state(self->widget, LV_STATE_PRESSED)) {
      self->give_up();
      return;
    }
    self->show(value);
  }

  static void completed_cb(lv_anim_t* a) {
    auto* self = static_cast<hold_source*>(lv_anim_get_user_data(a));
    self->running = false;
    if (lv_obj_has_state(self->widget, LV_STATE_PRESSED)) {
      self->show(full_percent);
      self->finish(true);
    } else {
      self->give_up();
    }
  }

  static void event_cb(lv_event_t* e) {
    auto* self = static_cast<hold_source*>(lv_event_get_user_data(e));
    switch (lv_event_get_code(e)) {
      case LV_EVENT_PRESSED:
        self->begin();
        break;
      case LV_EVENT_RELEASED:
      case LV_EVENT_PRESS_LOST:
        if (self->running) self->give_up();
        break;
      default:
        break;
    }
  }
};

}  // namespace crui::detail

namespace crui {

// How fast something moved: its number in one second.
struct per_second {
  std::int32_t value = 0;
};

// What crui::dragged gives: how fast the state of each direction moved when the finger was lifted. A
// direction with no state gives the finger's own speed, in pixels.
struct drag_speed {
  per_second x;
  per_second y;
};

}  // namespace crui

namespace crui::detail {

// How a state moves with the finger, one function for each state type: `by` is added to its number, and
// the sum is kept between `low` and `high`.
// The number a drag counts with, and the value of such a number. A length in percent counts in percent,
// with its sign: LVGL keeps the negative ones above the positive ones, so its own number has a gap at 0.
template <class T>
constexpr std::int32_t drag_number(const T& v) {
  return number_of(v);
}
constexpr std::int32_t drag_number(length v) {
  return LV_COORD_IS_PCT(v.raw()) ? LV_COORD_GET_PCT(v.raw()) : v.raw();
}
template <class T>
constexpr T drag_value(std::int32_t number, const T&) {
  return value_of_number<T>(number);
}
constexpr length drag_value(std::int32_t number, length like) {
  return LV_COORD_IS_PCT(like.raw()) ? length{percent{number}} : value_of_number<length>(number);
}

template <class T, class O>
void drag_step(void* state_of, std::int32_t by, std::int32_t low, std::int32_t high) {
  auto* moved = static_cast<state<T, O>*>(state_of);
  const T now = moved->get();
  const std::int64_t sum = std::int64_t{drag_number(now)} + by;
  moved->set(drag_value(static_cast<std::int32_t>(std::clamp<std::int64_t>(sum, low, high)), now));
}

// A drag takes its state from an animation of it (crui::animate): the wait for that animation ends, with
// false, and the finger goes on from where the state stands.
template <class T, class O>
void drag_takes(void* state_of) {
  lv_anim_delete(state_of, &state_step<T, O>);
}

// One direction of a drag: the state that follows the finger, and its limits as the state's numbers.
struct drag_axis {
  void* state = nullptr;  // null: nothing follows the finger in this direction
  void (*step)(void*, std::int32_t, std::int32_t, std::int32_t) = nullptr;
  void (*takes)(void*) = nullptr;
  std::int32_t low = 0;
  std::int32_t high = 0;
  std::int32_t sign = 1;  // 1: as the finger moves; -1: the other way

  bool follows() const noexcept { return state != nullptr; }

  // What `finger` pixels are for the state.
  std::int32_t for_state(std::int32_t finger) const noexcept { return finger * sign; }

  // The drag begins: an animation of the state ends.
  void take() const {
    if (follows()) takes(state);
  }

  void move(std::int32_t finger) const {
    if (follows() && finger != 0) step(state, for_state(finger), low, high);
  }
};

// Whether a state can be kept between two values, in order: other numbers of 32 bits, and lengths that
// are both pixels or both a percentage, of either sign.
template <class T>
constexpr bool is_a_range(const T& low, const T& high) {
  return is_a_step_of(low) && is_a_step_of(high) && number_of(low) <= number_of(high);
}
constexpr bool is_a_range(length low, length high) {
  const bool pixels = LV_COORD_IS_PX(low.raw()) && LV_COORD_IS_PX(high.raw());
  const bool percents = LV_COORD_IS_PCT(low.raw()) && LV_COORD_IS_PCT(high.raw());
  return (pixels || percents) && drag_number(low) <= drag_number(high);
}

template <class T, class O>
drag_axis axis_of(state<T, O>& moved, const T& low, const T& high, std::int32_t sign) {
  return {.state = &moved, .step = &drag_step<T, O>, .takes = &drag_takes<T, O>, .low = drag_number(low), .high = drag_number(high), .sign = sign};
}

// The finger's last movements, for its speed when it is lifted: what it had gone at each of the last reads.
struct drag_trail {
  static constexpr std::size_t reads = 4;         // a speed over fewer reads jumps with one late sample
  static constexpr std::uint32_t window_ms = 150; // a finger that rested this long before it left has no speed
  static constexpr std::int32_t ms_in_second = 1000;

  struct sample {
    std::uint32_t at = 0;
    lv_point_t gone{};
  };
  std::array<sample, reads> kept{};
  std::size_t count = 0;

  void add(std::uint32_t at, lv_point_t gone) noexcept {
    if (count == reads) {
      std::shift_left(kept.begin(), kept.end(), 1);
      --count;
    }
    kept[count++] = {at, gone};
  }

  // Pixels a second between the oldest read inside the window and the newest one, as the finger went.
  lv_point_t speed(std::uint32_t now) const noexcept {
    for (std::size_t i = 0; i + 1 < count; ++i) {
      const std::uint32_t age = now - kept[i].at;
      const std::uint32_t took = kept[count - 1].at - kept[i].at;
      if (age > window_ms || took == 0) continue;
      const auto rate = [&](std::int32_t from, std::int32_t to) {
        return static_cast<std::int32_t>(std::int64_t{to - from} * ms_in_second / took);
      };
      return {rate(kept[i].gone.x, kept[count - 1].gone.x), rate(kept[i].gone.y, kept[count - 1].gone.y)};
    }
    return {0, 0};
  }
};

// Whether `inner` is `outer` or a widget inside it.
inline bool is_within(const lv_obj_t* inner, const lv_obj_t* outer) noexcept {
  while (inner != nullptr && inner != outer) inner = lv_obj_get_parent(inner);
  return inner != nullptr;
}

// What LVGL calls for its pointer after a drag: the click of the release is not given to the widget. It
// takes itself off with that click, or with the next press when LVGL sent none.
inline void eat_click_cb(lv_event_t* e) {
  const lv_event_code_t code = lv_event_get_code(e);
  lv_indev_t* finger = lv_indev_active();
  // LVGL sends these three to the pointer before the widget, and only those can be held back.
  if (code == LV_EVENT_SHORT_CLICKED || code == LV_EVENT_CLICKED) lv_indev_stop_processing(finger);
  if (code == LV_EVENT_CLICKED || code == LV_EVENT_PRESSED) lv_indev_remove_event_cb_with_user_data(finger, &eat_click_cb, nullptr);
}

// LVGL sends a single, a double and a triple click to the widget itself, past its pointer: a handler on
// the widget, before its others, holds that one back. It takes itself off with it, or with the widget's
// next press when LVGL sent none.
inline void eat_streak_cb(lv_event_t* e) {
  const lv_event_code_t code = lv_event_get_code(e);
  const bool streak = code == LV_EVENT_SINGLE_CLICKED || code == LV_EVENT_DOUBLE_CLICKED || code == LV_EVENT_TRIPLE_CLICKED;
  if (!streak && code != LV_EVENT_PRESSED) return;
  if (streak) {
    lv_event_stop_processing(e);
    lv_event_stop_bubbling(e);
  }
  lv_obj_remove_event_cb_with_user_data(lv_event_get_current_target_obj(e), &eat_streak_cb, nullptr);
}

// A drag of a widget: see the top of this file.
struct drag_source {
  lv_obj_t* widget = nullptr;
  drag_axis x;
  drag_axis y;
  std::int32_t starts_after = 0;
  void (*done)(void*) = nullptr;
  void* context = nullptr;
  bool armed = false;
  lv_obj_t* pressed = nullptr;       // the widget under the finger, while a press is followed
  lv_event_dsc_t* on_press = nullptr;
  lv_indev_t* finger = nullptr;
  lv_point_t gone{};                 // how far the finger has gone since it came down
  bool past_limit = false;           // the finger has gone far enough: the next read begins the drag
  bool dragging = false;
  drag_trail trail;
  drag_speed seen;
  bool* ended_ = nullptr;            // set when this source is destroyed while it moves its states
  bool keeps_swipes = false;         // the pressed widget passed gestures on before the drag began

  drag_source() = default;
  drag_source(lv_obj_t* w, const drag_axis& along_x, const drag_axis& along_y, std::int32_t slop)
      : widget(w), x(along_x), y(along_y), starts_after(slop) {}
  drag_source(drag_source&&) = default;  // only moved before it is armed
  ~drag_source() {
    if (ended_ != nullptr) *ended_ = true;
    disarm();
  }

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
    armed = true;
    for (lv_indev_t* i = lv_indev_get_next(nullptr); i != nullptr; i = lv_indev_get_next(i))
      if (lv_indev_get_type(i) == LV_INDEV_TYPE_POINTER) lv_indev_add_event_cb(i, &pressed_cb, LV_EVENT_PRESSED, this);
    return true;
  }

  void disarm() noexcept {
    let_go();
    if (!armed) return;
    armed = false;
    for (lv_indev_t* i = lv_indev_get_next(nullptr); i != nullptr; i = lv_indev_get_next(i))
      lv_indev_remove_event_cb_with_user_data(i, &pressed_cb, this);
  }

  drag_speed value() const noexcept { return seen; }

  template <class F>
    requires std::invocable<F&, drag_speed> || std::invocable<F&>
  handled<drag_source, F> then(F handler) && {
    return {std::move(*this), std::move(handler)};
  }

 private:
  // The press is followed no further.
  void let_go() noexcept {
    if (on_press != nullptr) lv_obj_remove_event_dsc(pressed, on_press);
    if (std::exchange(keeps_swipes, false)) lv_obj_set_gesture_bubble(pressed, true);
    on_press = nullptr;
    pressed = nullptr;
  }

  void follow(lv_obj_t* under_finger, lv_indev_t* pointer) {
    pressed = under_finger;
    finger = pointer;
    gone = {0, 0};
    past_limit = false;
    dragging = false;
    trail = {};
    on_press = lv_obj_add_event_cb(pressed, &event_cb, static_cast<lv_event_code_t>(LV_EVENT_ALL | LV_EVENT_PREPROCESS), this);
  }

  // How far the finger has gone in a direction that has a state.
  std::int32_t reach() const noexcept {
    return std::max(x.follows() ? std::abs(gone.x) : 0, y.follows() ? std::abs(gone.y) : 0);
  }

  // Whether the drag begins with this read. LVGL decides on a scroll after it has told the widget of the
  // read, so the drag begins one read after the finger passed the limit, when LVGL has not taken the press.
  bool begins() {
    if (lv_indev_get_scroll_obj(finger) != nullptr) {
      let_go();  // LVGL scrolls: no drag
      return false;
    }
    if (!std::exchange(past_limit, past_limit || reach() >= starts_after)) return false;
    dragging = true;
    lv_obj_set_state(pressed, LV_STATE_PRESSED, false);  // as a scroll does: the widget is not held any more
    hold_back_the_click();
    keep_the_swipes();
    return true;
  }

  // A press that is dragged is no swipe, as one that scrolls is none: LVGL would send the swipe to the
  // first widget from the pressed one up that keeps gestures, and a handler there (.on_swiped) takes the
  // press away. So the pressed widget keeps them while it is dragged, and the handler of this source,
  // which LVGL calls before the widget's own, stops them there.
  void keep_the_swipes() {
    keeps_swipes = lv_obj_is_gesture_bubble(pressed);
    if (keeps_swipes) lv_obj_set_gesture_bubble(pressed, false);
  }

  // The release of a press that was dragged clicks nothing, also when the wait has ended by then (an
  // item of crui::first that lost): so it is held back from here on, not from the release.
  void hold_back_the_click() {
    lv_indev_add_event_cb(finger, &eat_click_cb, LV_EVENT_ALL, nullptr);
    lv_obj_add_event_cb(pressed, &eat_streak_cb, static_cast<lv_event_code_t>(LV_EVENT_ALL | LV_EVENT_PREPROCESS), nullptr);
  }

  // The finger is down and LVGL has read it once more.
  void moved() {
    lv_point_t step;
    lv_indev_get_vect(finger, &step);
    gone.x += step.x;
    gone.y += step.y;
    trail.add(lv_tick_get(), gone);
    const bool began = !dragging;
    if (began) {
      step = gone;  // the way to here is not lost: what is dragged stays under the finger
      if (!begins()) return;
    }
    // A watcher of a state, or the wait of an animation that the drag ends, may end the task and with it
    // this source and a state that lives in the task: each of the four calls is the last when it did.
    const drag_axis first = x;
    const drag_axis second = y;
    bool ended = false;
    ended_ = &ended;
    move_both(first, second, began, step, ended);
    if (ended) return;
    ended_ = nullptr;
  }

  static void move_both(const drag_axis& first, const drag_axis& second, bool began, lv_point_t step, const bool& ended) {
    if (began) first.take();
    if (began && !ended) second.take();
    if (!ended) first.move(step.x);
    if (!ended) second.move(step.y);
  }

  // The finger left. After a drag the wait is over; a tap is LVGL's to handle, and the wait goes on.
  void lifted() {
    if (!dragging) return let_go();
    const lv_point_t speed = trail.speed(lv_tick_get());
    seen = {.x = {x.for_state(speed.x)}, .y = {y.for_state(speed.y)}};
    disarm();
    done(context);  // may destroy this source: nothing after this line
  }

  static void pressed_cb(lv_event_t* e) {
    auto* self = static_cast<drag_source*>(lv_event_get_user_data(e));
    auto* under_finger = static_cast<lv_obj_t*>(lv_event_get_param(e));
    if (self->pressed != nullptr || !is_within(under_finger, self->widget)) return;
    self->follow(under_finger, lv_indev_active());
  }

  // The widget hears every pointer that is on it: only the one that is followed moves the states.
  bool hears(lv_event_code_t code) const noexcept { return code == LV_EVENT_DELETE || lv_indev_active() == finger; }

  static void event_cb(lv_event_t* e) {
    auto* self = static_cast<drag_source*>(lv_event_get_user_data(e));
    const lv_event_code_t code = lv_event_get_code(e);
    if (!self->hears(code)) return;
    if (code == LV_EVENT_GESTURE && self->dragging) lv_event_stop_processing(e);
    switch (code) {
      case LV_EVENT_PRESSING:
        return self->moved();
      case LV_EVENT_RELEASED:
      case LV_EVENT_PRESS_LOST:
      case LV_EVENT_DELETE:  // the widget under the finger goes: a drag of it ends as a lost press
        return self->lifted();
      default:
        return;
    }
  }
};

}  // namespace crui::detail

namespace crui {

// What follows the finger in crui::dragged: nothing in a direction that is left out.
struct drag_options {
  static constexpr std::int32_t scroll_limit_of_lvgl = 10;  // LV_INDEV_DEF_SCROLL_LIMIT, which LVGL has no getter for
  length starts_after = length::px(scroll_limit_of_lvgl);    // closer than this a press is a tap
  detail::drag_axis x{};
  detail::drag_axis y{};
};

// A state that moves as the finger moves, kept between `low` and `high`: the place of a thing under the finger.
template <class T, class O>
  requires detail::animated_value<T>
detail::drag_axis with_finger(state<T, O>& moved, std::type_identity_t<T> low, std::type_identity_t<T> high)
  pre(detail::is_a_range(low, high))  // lengths in pixels or both in percent, low first
{
  return detail::axis_of(moved, low, high, 1);
}

// A state that moves the other way: how far a view has gone over its content.
template <class T, class O>
  requires detail::animated_value<T>
detail::drag_axis against_finger(state<T, O>& moved, std::type_identity_t<T> low, std::type_identity_t<T> high)
  pre(detail::is_a_range(low, high))
{
  return detail::axis_of(moved, low, high, -1);
}

template <class T, class O>
detail::drag_axis with_finger(state<T, O>&, std::type_identity_t<T>, std::type_identity_t<T>) = delete(
    "crui: a finger moves a state of one whole number: a length, a crui::percent, a crui::counter, a named number, "
    "an integer or a quantity with an integer number.");
template <class T, class O>
detail::drag_axis against_finger(state<T, O>&, std::type_identity_t<T>, std::type_identity_t<T>) = delete(
    "crui: a finger moves a state of one whole number: a length, a crui::percent, a crui::counter, a named number, "
    "an integer or a quantity with an integer number.");

// States that follow the finger while it is down on a widget:
// co_await crui::dragged(grid, {.x = crui::against_finger(pan, first, last)}). See the top of this file.
// The states must outlive the wait.
template <view_value V>
detail::drag_source dragged(const V& widget, const drag_options& what)
  pre(what.x.follows() || what.y.follows())                   // a drag moves something
  pre(LV_COORD_IS_PX(what.starts_after.raw()) && what.starts_after.raw() >= 0)  // a way in pixels
{
  return detail::drag_source{widget.raw(), what.x, what.y, what.starts_after.raw()};
}

// A drag names what it moves.
template <view_value V>
void dragged(const V&) = delete(
    "crui: crui::dragged names the states that follow the finger: "
    "crui::dragged(widget, {.x = crui::against_finger(pan, first, last)}), with .y for the other direction.");

// The next swipe of a widget: co_await crui::swiped(page). Name directions to wait for only those:
// crui::swiped<crui::swipe::left, crui::swipe::right>(page).
template <swipe... Wanted, view_value V>
detail::swipe_source<Wanted...> swiped(const V& widget) {
  return detail::swipe_source<Wanted...>{widget.raw()};
}

// A finger that stays on a widget for `time`: co_await crui::hold(ring, 1 * crui::sec, progress) gives true when
// it did, false when the finger was lifted, slid off, or the drag became a scroll. `progress` goes from 0 to
// 100 while the finger stays, and back to 0 when it leaves. The state must outlive the wait.
template <view_value V>
detail::hold_source hold(const V& widget, duration time, state<percent>& progress) {
  return detail::hold_source{widget.raw(), static_cast<std::uint32_t>(time.ms), &progress};
}

// The progress of a hold is a state of percents.
template <view_value V, class T>
  requires(!std::same_as<T, percent>)
void hold(const V&, duration, state<T>&) = delete(
    "crui: the progress of crui::hold is a crui::state<crui::percent>: crui::state<crui::percent> progress{crui::percent{0}}. "
    "It goes from 0 to 100 while the finger stays.");

// The same, with no progress to show.
template <view_value V>
detail::hold_source hold(const V& widget, duration time) {
  return detail::hold_source{widget.raw(), static_cast<std::uint32_t>(time.ms), nullptr};
}

}  // namespace crui
