#pragma once

// How many pages of crui::shown nodes enter or leave now. crui::shown counts the animations of its transitions:
// one more as it starts one, one less as LVGL deletes it, which LVGL does on every way an animation ends (it
// completed, a newer one took its place, its widget was deleted, LVGL itself ended). crui::settled reads it.
// Like all of LVGL, use it from the UI thread only.

namespace crui::detail {

inline int& pages_moving() noexcept {
  static constinit int count = 0;
  return count;
}

}  // namespace crui::detail
