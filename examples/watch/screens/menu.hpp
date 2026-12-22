#pragma once

// A menu that a long press opens over a page. It closes on a key, on a tap beside the keys, and by itself.
// The tasks that close it belong to the whole program: they only set states.

#include "../design/design.hpp"

#include <crui/crui.hpp>
#include <crui/gesture.hpp>
#include <crui/task.hpp>

namespace watch {

// `Hidden` hides the menu, and each of `Beneath` hides what the menu would lie on while it is open.
template <auto& Hidden, auto&... Beneath>
struct held_menu {
  static inline int openings = 0;

  static void close() {
    ++openings;
    Hidden = true;
    ((Beneath = false), ...);
  }

  static crui::task<> close_later() {
    const int mine = ++openings;
    co_await crui::sleep(*tok.duration.map_menu);
    if (mine == openings) close();
  }

  static void open() {
    Hidden = false;
    ((Beneath = true), ...);
    crui::spawn(close_later());
  }

  // Opens the menu when a finger stays still on `on`. The task belongs to that widget's page.
  static crui::task<> follow_a_hold(crui::obj on) {
    for (;;)
      if (co_await crui::hold(on, *tok.duration.map_hold)) open();
  }
};

}  // namespace watch
