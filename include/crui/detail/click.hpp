#pragma once

// A press that turned into something else clicks nothing: a drag that began, or a second finger that came
// down. Its click is held back from the moment that is known, not from the release, so that a wait which
// has ended by then leaves no click either.

#include <lvgl/lvgl.h>

namespace crui::detail {

// What LVGL calls for its pointer after such a press: the click of the release is not given to the widget.
// It takes itself off with that click, or with the next press when LVGL sent none.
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

// The release of the press that `finger` holds on `pressed` clicks nothing. Asked twice for one press, by a
// drag and by a second finger, it still holds the click back once: the handlers are there once.
inline void hold_back_the_click(lv_indev_t* finger, lv_obj_t* pressed) {
  lv_indev_remove_event_cb_with_user_data(finger, &eat_click_cb, nullptr);
  lv_obj_remove_event_cb_with_user_data(pressed, &eat_streak_cb, nullptr);
  lv_indev_add_event_cb(finger, &eat_click_cb, LV_EVENT_ALL, nullptr);
  lv_obj_add_event_cb(pressed, &eat_streak_cb, static_cast<lv_event_code_t>(LV_EVENT_ALL | LV_EVENT_PREPROCESS), nullptr);
}

}  // namespace crui::detail
