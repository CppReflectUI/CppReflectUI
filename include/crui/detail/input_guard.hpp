#pragma once

// Who hears of an input before the widgets of a display do: crui::screen_rest, for the touch that wakes a resting
// screen. A display has one guard, or none, and then every input reaches the widgets.
//
// The input objects ask it as LVGL reads a sample, so a press is judged by the screen as it is when LVGL sees the
// press. A press is taken from the widgets whole: LVGL is told of no contact from its first sample to its release,
// so nothing is pressed, clicked, swiped or dragged, and nothing has to be undone.

#include <crui/display.hpp>

#include <lvgl/lvgl.h>

#include <utility>

namespace crui::detail {

struct input_guard {
  bool (*press_began)(input_guard& self) = nullptr;  // whether the press is kept from the widgets
  void (*press_ended)(input_guard& self) = nullptr;
  bool (*turned)(input_guard& self) = nullptr;       // whether the turn is kept from the widgets
};

// The guard of the display that `device` belongs to, or null.
inline input_guard* guard_of(lv_indev_t* device) {
  display* d = display_of_raw(lv_indev_get_display(device));
  return d != nullptr ? display_access::guard(*d) : nullptr;
}

// Whether a turn of `device` reaches the widgets. It tells the guard, so ask once for each turn.
inline bool turn_passes(lv_indev_t* device) {
  input_guard* guard = guard_of(device);
  return guard == nullptr || !guard->turned(*guard);
}

// The press of one input device, from its first sample to its release.
class guarded_press {
  lv_indev_t* device_ = nullptr;
  bool down_ = false;
  bool kept_back_ = false;

 public:
  guarded_press() = default;
  guarded_press(const guarded_press&) = delete;
  guarded_press& operator=(const guarded_press&) = delete;
  ~guarded_press() { let_go(); }

  // The device ends: a press it still has keeps the screen lit no longer. Call it while the device exists.
  void let_go() {
    if (std::exchange(down_, false)) end();
    kept_back_ = false;
  }

  // Whether a sample reaches the widgets. False for each sample of a press that is kept back, its release included.
  bool pass(lv_indev_t* device, bool down) {
    if (down == down_) return !kept_back_;
    device_ = device;
    down_ = down;
    if (down) {
      input_guard* guard = guard_of(device);
      kept_back_ = guard != nullptr && guard->press_began(*guard);
      return !kept_back_;
    }
    end();
    return !std::exchange(kept_back_, false);
  }

 private:
  void end() const {
    if (input_guard* guard = guard_of(device_)) guard->press_ended(*guard);
  }
};

}  // namespace crui::detail
