#pragma once

// The focus and what cannot be seen: LVGL moves the focus past hidden widgets, but leaves it on one that is
// hidden later, and clicks it there. And it leaves a focus order with no focus, where it drops every turn, when the
// first widget of the order is made inside a hidden one.

#include <lvgl/lvgl.h>

#include <cstdint>

namespace crui::detail {

// Whether `o` or a widget it lies in is hidden.
inline bool is_out_of_sight(const lv_obj_t* o) {
  while (o != nullptr && !lv_obj_is_hidden(o)) o = lv_obj_get_parent(o);
  return o != nullptr;
}

// Whether the focus is on a widget that can be seen, after it moved on from one that cannot.
inline bool focus_in_sight(lv_group_t* g) {
  const auto seen = [g] {
    const lv_obj_t* o = lv_group_get_focused(g);
    return o != nullptr && !is_out_of_sight(o);
  };
  if (seen()) return true;
  lv_group_focus_next(g);
  return seen();
}

// The first step of a turn gives a focus order with no focus one: the first widget in sight, or the last for a
// turn the other way. Returns the steps that are left, which LVGL takes.
inline std::int32_t steps_after_focus(lv_group_t* g, std::int32_t steps) {
  if (lv_group_get_focused(g) != nullptr) return steps;
  if (steps < 0) {
    lv_group_focus_prev(g);
    return steps + 1;
  }
  lv_group_focus_next(g);
  return steps - 1;
}

}  // namespace crui::detail
