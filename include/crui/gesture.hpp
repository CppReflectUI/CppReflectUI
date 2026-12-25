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
//
// Two fingers, on a crui::touch (crui/touch.hpp), size and turn what is dragged:
//
//   crui::state<crui::scale> zoom{crui::scale{256}};
//   crui::state<crui::angle> heading{0 * crui::deg};
//   co_await crui::dragged(map, {.scale = crui::with_pinch(zoom, crui::scale{128}, crui::scale{1024}),
//                                .turn = crui::with_twist(heading),
//                                .x = crui::with_finger(across, low, high),
//                                .y = crui::with_finger(down, low, high)});
//
// The scale grows as the fingers go apart, by how far apart they went, between its two limits. The heading
// turns as the line between the fingers turns, clockwise for a growing number, and begins again after a full
// turn. With a scale or a turn, `.x` and `.y` are lengths in pixels and say where the point lies that the
// thing is sized and turned about, counted from the middle of the dragged widget: they then move so that
// what is under each finger stays under it, also at a limit of the scale as far as that allows. Such a drag
// begins when one of two fingers has gone `.starts_after`, and a second finger joins a drag that runs. A
// lift while two fingers are down, or just after one of them left, gives no speed: the last finger of a
// pinch slides as it goes. With a pointer of one finger the scale and the heading stay as they are.

#include <crui/detail/missing.hpp>
#include <crui/detail/click.hpp>
#include <crui/detail/fingers.hpp>
#include <crui/detail/pinch.hpp>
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
#include <new>
#include <span>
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

// The progress of a hold that was cut short, going back to nothing. It runs after the source is gone, as
// detail::after_sources says, and follows the state so that a state that went first is left alone.
struct hold_reset : deferred_node {
  watch_node follow{};
  state<percent>* progress = nullptr;

  static void run_cb(deferred_node& node) {
    auto& self = static_cast<hold_reset&>(node);
    state<percent>* const left = self.follow.linked() ? self.progress : nullptr;
    watch_list::remove(self.follow);
    lv_free(&self);
    if (left != nullptr) left->set(percent{0});
  }

  // Made when the wait begins, so that cutting it short takes no memory. Null without it.
  static hold_reset* make(state<percent>& progress) noexcept {
    void* memory = lv_malloc(sizeof(hold_reset));
    if (memory == nullptr) return nullptr;
    auto* reset = ::new (memory) hold_reset{};
    reset->progress = &progress;
    reset->run = &run_cb;
    reset->follow.changed = [](watch_node&) {};
    return reset;
  }

  // From here the record is the queue's, and frees itself.
  void queue() noexcept {
    graph_access::watchers(*progress).append(follow);
    after_sources().add(*this);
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
  hold_reset* reset = nullptr;  // for a hold with a progress, from arm() until it is cut short
  bool running = false;
  bool held = false;

  hold_source() = default;
  hold_source(lv_obj_t* w, std::uint32_t time, state<percent>* p) : widget(w), ms(time), progress(p) {}
  hold_source(hold_source&&) = default;  // only moved before it is armed
  ~hold_source() {
    disarm();
    lv_free(reset);
  }

  bool arm(void (*done_fn)(void*), void* done_context, task_promise_base* owner)
    pre(widget != nullptr)
    pre(owner != nullptr)
  {
    done = done_fn;
    context = done_context;
    if (watch(owner, widget) == nullptr || !make_reset()) {
      cancel(owner);
      return true;
    }
    on_event = lv_obj_add_event_cb(widget, &event_cb, LV_EVENT_ALL, this);
    if (lv_obj_has_state(widget, LV_STATE_PRESSED)) begin();  // the finger is down already: the time runs from now
    return true;
  }

  // A hold that is ended while its time runs (the finger left, its task ends, another wait of crui::first
  // wins) puts the progress back to nothing, once this source is done with.
  void disarm() noexcept {
    if (running && reset != nullptr) std::exchange(reset, nullptr)->queue();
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
  bool make_reset() noexcept {
    if (progress != nullptr) reset = hold_reset::make(*progress);
    return progress == nullptr || reset != nullptr;
  }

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
      self->finish(false);
      return;
    }
    self->show(value);
  }

  static void completed_cb(lv_anim_t* a) {
    auto* self = static_cast<hold_source*>(lv_anim_get_user_data(a));
    if (!lv_obj_has_state(self->widget, LV_STATE_PRESSED)) {
      self->finish(false);
      return;
    }
    self->running = false;  // the time is up: the progress stays full
    self->show(full_percent);
    self->finish(true);
  }

  static void event_cb(lv_event_t* e) {
    auto* self = static_cast<hold_source*>(lv_event_get_user_data(e));
    switch (lv_event_get_code(e)) {
      case LV_EVENT_PRESSED:
        self->begin();
        break;
      case LV_EVENT_RELEASED:
      case LV_EVENT_PRESS_LOST:
        if (self->running) self->finish(false);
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

// Where a state stands, as the number a drag counts with.
template <class T, class O>
std::int32_t drag_stands(void* state_of) {
  return drag_number(static_cast<state<T, O>*>(state_of)->get());
}

// Whether a limit of a state counts pixels: what two fingers can keep under them.
template <class T>
constexpr bool counts_pixels(const T&) {
  return false;
}
constexpr bool counts_pixels(length limit) {
  return LV_COORD_IS_PX(limit.raw());
}

// A heading goes round: `by` is added to its number, and past `full`, the numbers of a full turn, it
// begins again.
template <class T, class O>
void turn_step(void* state_of, std::int32_t by, std::int32_t, std::int32_t full) {
  auto* turned = static_cast<state<T, O>*>(state_of);
  const std::int64_t sum = (std::int64_t{number_of(turned->get())} + by) % full;
  turned->set(value_of_number<T>(static_cast<std::int32_t>(sum < 0 ? sum + full : sum)));
}

// One direction of a drag: the state that follows the finger, and its limits as the state's numbers.
struct drag_axis {
  void* state = nullptr;  // null: nothing follows the finger in this direction
  void (*step)(void*, std::int32_t, std::int32_t, std::int32_t) = nullptr;
  void (*takes)(void*) = nullptr;
  std::int32_t (*number)(void*) = nullptr;
  std::int32_t low = 0;
  std::int32_t high = 0;
  std::int32_t sign = 1;  // 1: as the finger moves; -1: the other way
  bool pixels = false;    // its numbers are pixels

  bool follows() const noexcept { return state != nullptr; }

  // Where the state stands; 0 when nothing follows.
  std::int32_t stands() const { return follows() ? number(state) : 0; }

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
  return {.state = &moved,
          .step = &drag_step<T, O>,
          .takes = &drag_takes<T, O>,
          .number = &drag_stands<T, O>,
          .low = drag_number(low),
          .high = drag_number(high),
          .sign = sign,
          .pixels = counts_pixels(low)};
}

struct drag_source;

// What one read of LVGL moves.
struct drag_move {
  lv_point_t pointer{};    // how far LVGL's pointer went: the way of one finger, the mean way of two
  lv_point_t place{};      // how far the states of the two directions go, as the finger moves
  std::int32_t scale = 0;  // the numbers the scale and the heading go by
  std::int32_t turn = 0;
  bool pair = false;       // two fingers were down at this read and at the one before
  pair_base then{};        // the fingers and the kept parts after this read, when the states follow it
};

// What two fingers do in a read, worked out by a function that only a drag with a scale or a turn names:
// a drag of one finger links none of that arithmetic.
using pair_follower = void (*)(drag_source&, drag_move&);

// The scale of a drag: the state that follows how far apart two fingers are.
struct pinch_axis {
  drag_axis axis{};
  pair_follower pair = nullptr;

  operator drag_axis() const = delete("crui: a scale follows two fingers: it is the .scale of crui::dragged, not its .x or .y.");
};

// The turn of a drag: the state that follows the line between two fingers.
struct twist_axis {
  drag_axis axis{};
  pair_follower pair = nullptr;
  std::int32_t tenths = 1;  // tenths of a degree in one of the state's numbers

  operator drag_axis() const = delete("crui: a heading follows two fingers: it is the .turn of crui::dragged, not its .x or .y.");
};

// What a drag moves.
struct drag_axes {
  pinch_axis scale{};
  twist_axis turn{};
  drag_axis x{};
  drag_axis y{};
};

// The two fingers of a drag, from one read to the next.
struct finger_pair {
  bool on = false;            // both were down at the read before
  pair_base base{};           // where they were when the states last followed, and what those steps kept
  std::int32_t reach = 0;     // how far one of them has gone since both were down, until the drag begins
  bool left = false;          // one of two has lifted during this press,
  std::uint32_t left_at = 0;  // and when

  void join(const std::array<point, touch_fingers>& now) noexcept {
    on = true;
    base = {.fingers = now, .heading = tenths_of(way_between(now[0], now[1]))};
  }

  void leave() noexcept {
    reach = 0;
    if (!std::exchange(on, false)) return;
    left = true;
    left_at = lv_tick_get();
  }
};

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

// A drag of a widget: see the top of this file.
struct drag_source {
  lv_obj_t* widget = nullptr;
  drag_axis scale;
  drag_axis turn;
  drag_axis x;
  drag_axis y;
  std::int32_t starts_after = 0;
  pair_follower two = nullptr;       // set when a scale or a turn follows two fingers
  std::int32_t turn_tenths = 1;      // tenths of a degree in one number of the turn's state
  finger_pair pair;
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
  drag_source(lv_obj_t* w, const drag_axes& moved, std::int32_t slop)
      : widget(w),
        scale(moved.scale.axis),
        turn(moved.turn.axis),
        x(moved.x),
        y(moved.y),
        starts_after(slop),
        two(moved.scale.pair != nullptr ? moved.scale.pair : moved.turn.pair),
        turn_tenths(moved.turn.tenths) {}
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
    pair = {};
    on_press = lv_obj_add_event_cb(pressed, &event_cb, static_cast<lv_event_code_t>(LV_EVENT_ALL | LV_EVENT_PREPROCESS), this);
  }

  // How far the finger has gone in a direction that has a state, or one of two fingers since both are down.
  std::int32_t reach() const noexcept {
    return std::max({x.follows() ? std::abs(gone.x) : 0, y.follows() ? std::abs(gone.y) : 0, pair.reach});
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
    hold_back_the_click(finger, pressed);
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

  // What this read does: the way of the pointer, and with two fingers what the pair does. A touch says its
  // own way, which the edge of the display does not hold as it holds the pointer LVGL gets.
  drag_move this_read() {
    drag_move m{};
    lv_indev_get_vect(finger, &m.pointer);
    if (const touch_core* device = touch_of(finger)) m.pointer = device->step;
    if (two != nullptr) two(*this, m);
    if (!m.pair) m.place = m.pointer;
    return m;
  }

  // The finger is down and LVGL has read it once more.
  void moved() {
    drag_move m = this_read();
    gone.x += m.pointer.x;
    gone.y += m.pointer.y;
    trail.add(lv_tick_get(), gone);
    const bool began = !dragging;
    if (began && !begins()) return;
    if (began && !m.pair) m.place = gone;  // the way to here is not lost: what is dragged stays under the finger
    if (m.pair) pair.base = m.then;
    // A watcher of a state, or the wait of an animation that the drag ends, may end the task and with it
    // this source and a state that lives in the task: each call is the last when it did.
    const std::array steps{axis_step{scale, m.scale}, axis_step{turn, m.turn}, axis_step{x, m.place.x}, axis_step{y, m.place.y}};
    bool ended = false;
    ended_ = &ended;
    move_all(steps, began, ended);
    if (ended) return;
    ended_ = nullptr;
  }

  // A state of the drag and how far it goes in this read.
  struct axis_step {
    drag_axis axis;
    std::int32_t by = 0;
  };

  static void move_all(std::span<const axis_step> steps, bool began, const bool& ended) {
    for (const axis_step& s : steps)
      if (began && !ended) s.axis.take();
    for (const axis_step& s : steps)
      if (!ended) s.axis.move(s.by);
  }

  // A lift while two fingers are down, or just after one of them left, is no throw: the last finger of a
  // pinch slides as it goes.
  bool no_throw() const { return pair.on || (pair.left && lv_tick_elaps(pair.left_at) < drag_trail::window_ms); }

  // The finger left. After a drag the wait is over; a tap is LVGL's to handle, and the wait goes on.
  void lifted() {
    if (!dragging) return let_go();
    const lv_point_t speed = no_throw() ? lv_point_t{} : trail.speed(lv_tick_get());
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

// Where the states of a drag stand for two fingers. The thing's own point is the middle of the dragged
// widget when the states of the two directions stand at 0.
inline pair_states stands_for_pair(const drag_source& drag) {
  constexpr std::int64_t halves = 2;
  lv_area_t area;
  lv_obj_get_coords(drag.widget, &area);
  return {.sizes = drag.scale.follows(),
          .stands = drag.scale.follows() ? drag.scale.stands() : 1,
          .scale = drag.scale.follows() ? std::clamp(drag.scale.stands(), drag.scale.low, drag.scale.high) : 1,
          .low = drag.scale.low,
          .high = drag.scale.high,
          .turns = drag.turn.follows(),
          .tenths_a_number = drag.turn_tenths,
          .own = {(std::int64_t{area.x1} + area.x2 + 1) * step_parts / halves + std::int64_t{drag.x.for_state(drag.x.stands())} * step_parts,
                  (std::int64_t{area.y1} + area.y2 + 1) * step_parts / halves + std::int64_t{drag.y.for_state(drag.y.stands())} * step_parts}};
}

// What the fingers of a drag's pointer do in one read: with two fingers at this read and at the one before,
// the steps of the scale, of the heading and of the two directions.
inline void follow_two(drag_source& drag, drag_move& m) {
  const touch_core* device = touch_of(drag.finger);
  if (device == nullptr) return;  // a pointer of another kind has one finger
  if (!device->seen.all()) return drag.pair.leave();
  if (!drag.pair.on) return drag.pair.join(device->seen.at);
  drag.pair.reach = farthest(drag.pair.base.fingers, device->seen.at);
  const pair_step does = pair_does(drag.pair.base, device->seen.at, stands_for_pair(drag));
  m.pair = true;
  m.scale = does.scale;
  m.turn = does.turn;
  m.place = {does.place.x, does.place.y};
  m.then = does.then;
}

}  // namespace crui::detail

namespace crui {

// What follows the finger in crui::dragged: nothing in a direction that is left out. A scale and a turn
// follow two fingers.
struct drag_options {
  static constexpr std::int32_t scroll_limit_of_lvgl = 10;  // LV_INDEV_DEF_SCROLL_LIMIT, which LVGL has no getter for
  detail::pinch_axis scale{};
  length starts_after = length::px(scroll_limit_of_lvgl);    // closer than this a press is a tap
  detail::twist_axis turn{};
  detail::drag_axis x{};
  detail::drag_axis y{};
};

namespace detail {

// Whether a drag moves something.
inline bool moves_a_state(const drag_options& what) noexcept {
  return what.scale.axis.follows() || what.turn.axis.follows() || what.x.follows() || what.y.follows();
}

// Whether two fingers can keep what is dragged under them: with a scale or a turn, a state of a direction
// counts pixels.
inline bool keeps_under_two(const drag_options& what) noexcept {
  if (!what.scale.axis.follows() && !what.turn.axis.follows()) return true;
  return (!what.x.follows() || what.x.pixels) && (!what.y.follows() || what.y.pixels);
}

}  // namespace detail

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

// A scale that follows two fingers, kept between `low` and `high`: it grows by how far apart they went.
template <class O>
detail::pinch_axis with_pinch(state<scale, O>& sized, scale low, scale high)
  pre(low.count > 0 && low.count <= high.count && high.count <= detail::most_scale_count)  // above nothing, the smaller first, within what a step holds
{
  return {.axis = detail::axis_of(sized, low, high, 1), .pair = &detail::follow_two};
}

template <class T, class O>
detail::pinch_axis with_pinch(state<T, O>&, std::type_identity_t<T>, std::type_identity_t<T>) = delete(
    "crui: two fingers size a state of crui::scale: crui::state<crui::scale> zoom{crui::scale{256}}, and "
    "crui::with_pinch(zoom, crui::scale{128}, crui::scale{1024}). 256 is the thing's own size.");

// A heading that follows the line between two fingers: a state of crui::angle, in whole degrees, or of
// crui::decidegrees. It goes from 0 up to a full turn and begins again.
template <class T, class O>
  requires std::same_as<T, angle> || std::same_as<T, decidegrees>
detail::twist_axis with_twist(state<T, O>& heading) {
  constexpr std::int32_t tenths = static_cast<decidegrees>(T{1}).tenths;  // of a degree, in one of the state's numbers
  return {.axis = {.state = &heading,
                   .step = &detail::turn_step<T, O>,
                   .takes = &detail::drag_takes<T, O>,
                   .number = &detail::drag_stands<T, O>,
                   .low = 0,
                   .high = detail::full_turn / tenths},
          .pair = &detail::follow_two,
          .tenths = tenths};
}

template <class T, class O>
detail::twist_axis with_twist(state<T, O>&) = delete(
    "crui: two fingers turn a state of crui::angle or of crui::decidegrees: "
    "crui::state<crui::angle> heading{0 * crui::deg}, and crui::with_twist(heading).");

// States that follow the finger while it is down on a widget:
// co_await crui::dragged(grid, {.x = crui::against_finger(pan, first, last)}). See the top of this file.
// The states must outlive the wait.
template <view_value V>
detail::drag_source dragged(const V& widget, const drag_options& what)
  pre(detail::moves_a_state(what))                            // a drag moves something
  pre(LV_COORD_IS_PX(what.starts_after.raw()) && what.starts_after.raw() >= 0)  // a way in pixels
  pre(detail::keeps_under_two(what))                          // with a scale or a turn, .x and .y count pixels
{
  return detail::drag_source{widget.raw(), {.scale = what.scale, .turn = what.turn, .x = what.x, .y = what.y}, what.starts_after.raw()};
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
// 100 while the finger stays, and back to 0 when the hold ends before its time: also when the wait is ended
// first, by a deleted widget or by another wait of crui::first. The state must outlive the wait.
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
