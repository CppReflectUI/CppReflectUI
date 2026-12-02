#pragma once

// Editor stub of crui/events.hpp: one event of one widget, as something to wait for.
//
//   co_await button.next().clicked;
//
// The struct that view.next() returns is written by the stub generator: crui::stub::events.

#include <lvgl/lvgl.h>

#include <concepts>
#include <type_traits>

namespace crui {

namespace detail {
template <class Value, class F>
struct handled;
}  // namespace detail

/// One event of one widget: co_await it, or give it to crui::first with a handler.
template <lv_event_code_t Code>
struct event_ref {
  lv_obj_t* widget;

  /// For crui::first: what to do when this event is the first to happen.
  ///   button.next().clicked.then([] { ... })
  template <std::invocable F>
  detail::handled<void, F> then(F handler) const;
};

}  // namespace crui
