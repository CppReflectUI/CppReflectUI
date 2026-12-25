#pragma once

// The fingers on a touch panel, as crui::touch keeps them and as a drag reads them.
//
// LVGL knows a pointer with one place. A touch device hands it a place that never jumps: where the first
// finger came down, moved from then on by the mean way of the fingers that stay down. A finger that lands
// or lifts moves nothing, so a tap, a scroll and a swipe go on as with one finger, and a pinch, whose
// fingers go against each other, stays where it is.
//
// A second finger makes the press something else than a tap: the pressed widget is no longer pressed, as
// after a scroll (which ends a crui::hold), and the release clicks nothing.
//
// A drag that names a scale or a turn finds the fingers of its pointer with touch_of().

#include <crui/detail/click.hpp>
#include <crui/detail/input_guard.hpp>
#include <crui/display.hpp>

#include <lvgl/lvgl.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>

namespace crui::detail {

// How many fingers a crui::touch follows.
inline constexpr std::size_t touch_fingers = 2;

// Where each finger is, and which of them touch.
struct fingers {
  std::array<point, touch_fingers> at{};
  std::array<bool, touch_fingers> down{};

  constexpr std::size_t count() const noexcept { return static_cast<std::size_t>(std::ranges::count(down, true)); }
  constexpr bool any() const noexcept { return count() > 0; }
  constexpr bool all() const noexcept { return count() == touch_fingers; }
  friend constexpr bool operator==(const fingers&, const fingers&) = default;
};

// The picture with one finger, which the device follows, at another place, touching or not.
constexpr fingers with_one_at(fingers all, std::size_t finger, point at, bool down) noexcept {
  all.at[finger] = at;
  all.down[finger] = down;
  return all;
}

// A full queue folds a picture into the newest one it holds when the same fingers touch in both: the newer
// places win, and no landing or lift is lost.
struct merge_finger_moves {
  static constexpr bool merge(fingers& last, const fingers& next) noexcept {
    if (last.down != next.down) return false;
    last.at = next.at;
    return true;
  }
};

// How far apart two points are, squared: enough to say which is nearer.
constexpr std::int64_t apart(point a, point b) noexcept {
  const std::int64_t x = std::int64_t{a.x} - b.x;
  const std::int64_t y = std::int64_t{a.y} - b.y;
  return x * x + y * y;
}

// What it costs to take `report` as the fingers in this order: how far the fingers that touched have to go.
constexpr std::int64_t cost(const fingers& before, const std::array<point, touch_fingers>& report) noexcept {
  std::int64_t sum = 0;
  for (std::size_t i = 0; i < touch_fingers; ++i)
    if (before.down[i]) sum += apart(before.at[i], report[i]);
  return sum;
}

// The finger that one reported point is: the nearest of those that touched, the first when none did.
constexpr std::size_t nearest_finger(const fingers& before, point reported) noexcept {
  std::size_t nearest = 0;
  std::int64_t least = std::numeric_limits<std::int64_t>::max();
  for (std::size_t i = 0; i < touch_fingers; ++i) {
    if (!before.down[i] || apart(before.at[i], reported) >= least) continue;
    least = apart(before.at[i], reported);
    nearest = i;
  }
  return nearest;
}

// Two reported points as the two fingers: in the order that moves the fingers of the picture before least.
constexpr fingers both_paired(const fingers& before, point first, point second) noexcept {
  static_assert(touch_fingers == 2, "the two orders of two points are compared here");
  const bool in_order = cost(before, {first, second}) <= cost(before, {second, first});
  return {.at = in_order ? std::array{first, second} : std::array{second, first}, .down = {true, true}};
}

// Of a report of more than two points, the two that the fingers of the picture before reach with the least
// way, in the order that moves them least. A point that lands anew, listed before the others, is left out.
constexpr fingers best_pair(const fingers& before, std::span<const point> report) noexcept {
  fingers best = both_paired(before, report[0], report[1]);
  std::int64_t least = cost(before, best.at);
  for (std::size_t i = 0; i < report.size(); ++i) {
    for (std::size_t j = i + 1; j < report.size(); ++j) {
      const fingers pair = both_paired(before, report[i], report[j]);
      const std::int64_t way = cost(before, pair.at);
      if (way >= least) continue;
      least = way;
      best  = pair;
    }
  }
  return best;
}

// The fingers of a report that numbers nothing, as a touch chip gives it: each point is the finger of the
// picture before that it is nearest to, so the chip may list its points in any order. Of more points than
// the device follows, the ones nearest the fingers it has are taken.
constexpr fingers paired(const fingers& before, std::span<const point> report) noexcept {
  if (report.empty()) return {.at = before.at, .down = {}};
  if (report.size() == 1) {
    const std::size_t finger = nearest_finger(before, report.front());
    return with_one_at({.at = before.at, .down = {}}, finger, report.front(), true);
  }
  return best_pair(before, report);
}

// What a touch device keeps for LVGL and for a drag: the fingers LVGL saw at its last read, and the place
// of LVGL's one pointer. The device's read function is the one below, so a drag knows such a device by it.
struct touch_core {
  static constexpr std::int32_t halves = 2;  // LVGL's pointer is kept in half pixels: the mean of two ways loses nothing

  lv_indev_t* device = nullptr;
  void* queue = nullptr;                                 // the crui::touch that holds the samples
  bool (*next)(void* queue, fingers& into) = nullptr;    // its next sample into `into`; whether more wait
  fingers seen{};                                        // the fingers at LVGL's last read
  lv_point_t place{};                                    // LVGL's pointer, in half pixels
  lv_point_t step{};                                     // how far it went in the last read, also past the display's edge
  lv_obj_t* pressed = nullptr;                           // the widget of the press, while LVGL holds one
  lv_event_dsc_t* on_pressed = nullptr;
  bool two_told = false;                                 // this press has been told of its second finger
  guarded_press press{};                                 // a press that only wakes a resting screen is not shown to LVGL

  // The pointer in whole pixels: the half below, also left of and above the display.
  lv_point_t whole() const noexcept {
    static_assert(halves == 2, "a shift by one bit takes half pixels to pixels");
    return {place.x >> 1, place.y >> 1};
  }

  // The pointer as LVGL gets it: inside the display. A finger that goes on alone after another lifted
  // may take the pointer past the edge, since the pointer did not jump to it.
  lv_point_t shown() const {
    lv_display_t* on = lv_indev_get_display(device);
    const lv_point_t at = whole();
    constexpr std::int32_t first = 0;  // the type LVGL's coordinates have: int on a host, long on Xtensa
    return {std::clamp(at.x, first, lv_display_get_horizontal_resolution(on) - 1),
            std::clamp(at.y, first, lv_display_get_vertical_resolution(on) - 1)};
  }

  // A touch begins: the pointer is where its first finger is.
  void land(const fingers& now) noexcept {
    const auto first = static_cast<std::size_t>(std::ranges::find(now.down, true) - now.down.begin());
    if (first < touch_fingers) place = {now.at[first].x * halves, now.at[first].y * halves};
  }

  // The fingers moved: the pointer goes by the mean way of those that touch before and after.
  void follow(const fingers& now) noexcept {
    static_assert(halves % touch_fingers == 0, "the mean way of the fingers is a whole number of half pixels");
    lv_point_t sum{};
    std::int32_t stayed = 0;
    for (std::size_t i = 0; i < touch_fingers; ++i) {
      if (!seen.down[i] || !now.down[i]) continue;
      sum.x += now.at[i].x - seen.at[i].x;
      sum.y += now.at[i].y - seen.at[i].y;
      ++stayed;
    }
    if (stayed == 0) return;
    place.x += sum.x * halves / stayed;
    place.y += sum.y * halves / stayed;
  }

  // LVGL sees the picture `now`.
  void show(const fingers& now) noexcept {
    const bool begins = !seen.any();
    const lv_point_t before = whole();
    if (begins)
      land(now);
    else
      follow(now);
    step = begins ? lv_point_t{} : lv_point_t{whole().x - before.x, whole().y - before.y};
    seen = now;
  }

  static void read(lv_indev_t* device, lv_indev_data_t* data) {
    auto& self = *static_cast<touch_core*>(lv_indev_get_driver_data(device));
    fingers now = self.seen;
    data->continue_reading = self.next(self.queue, now);
    const bool passes = self.press.pass(device, now.any());
    if (passes) self.show(now);
    self.seen = now;
    data->point = self.shown();
    data->state = passes && now.any() ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
  }

  // The widget of the press is followed no further.
  void forget() noexcept {
    if (on_pressed != nullptr) lv_obj_remove_event_dsc(pressed, on_pressed);
    on_pressed = nullptr;
    pressed = nullptr;
  }

  // A second finger is down on a press: the widget is not held any more, and its release clicks nothing.
  void tell_of_two() {
    two_told = true;
    lv_obj_set_state(pressed, LV_STATE_PRESSED, false);
    hold_back_the_click(device, pressed);
  }

  // LVGL tells a pointer of its press before the widget, and names the widget.
  static void pressed_cb(lv_event_t* e) {
    auto* self = static_cast<touch_core*>(lv_event_get_user_data(e));
    self->forget();
    self->two_told = false;
    self->pressed = static_cast<lv_obj_t*>(lv_event_get_param(e));
    if (self->pressed == nullptr) return;
    self->on_pressed = lv_obj_add_event_cb(self->pressed, &widget_cb, static_cast<lv_event_code_t>(LV_EVENT_ALL | LV_EVENT_PREPROCESS), self);
  }

  // The pressed widget hears every pointer that is on it: only this device's events count.
  static void widget_cb(lv_event_t* e) {
    auto* self = static_cast<touch_core*>(lv_event_get_user_data(e));
    const lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_DELETE) return self->forget();
    if (lv_indev_active() != self->device) return;
    if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) return self->forget();
    if (code == LV_EVENT_PRESSING && self->seen.all() && !self->two_told) self->tell_of_two();
  }
};

// The touch device behind one of LVGL's pointers, or nothing for a pointer of another kind.
inline const touch_core* touch_of(lv_indev_t* device) {
  if (lv_indev_get_read_cb(device) != &touch_core::read) return nullptr;
  return static_cast<const touch_core*>(lv_indev_get_driver_data(device));
}

}  // namespace crui::detail
