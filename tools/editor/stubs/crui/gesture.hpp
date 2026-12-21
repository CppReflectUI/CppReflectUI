#pragma once

// Editor stub of crui/gesture.hpp.

#include <crui/detail/missing.hpp>
#include <crui/state.hpp>
#include <crui/units.hpp>
#include <crui/view.hpp>

#include <concepts>
#include <cstdint>
#include <type_traits>

namespace crui::detail {
template <>
inline constexpr bool included<"crui/gesture.hpp"> = true;

template <swipe... Wanted>
struct swipe_source {
  template <class F>
  swipe_source then(F) && {
    __builtin_unreachable();
  }
  swipe await_resume() { __builtin_unreachable(); }
  bool await_ready() { __builtin_unreachable(); }
  template <class H>
  void await_suspend(H) {}
};

struct hold_source {
  template <class F>
  hold_source then(F) && {
    __builtin_unreachable();
  }
  bool await_resume() { __builtin_unreachable(); }
  bool await_ready() { __builtin_unreachable(); }
  template <class H>
  void await_suspend(H) {}
};

struct drag_axis {};
/// What crui::with_pinch gives: the `.scale` of a drag, never a direction.
struct pinch_axis {
  operator drag_axis() const = delete("crui: a scale follows two fingers: it is the .scale of crui::dragged, not its .x or .y.");
};
/// What crui::with_twist gives: the `.turn` of a drag, never a direction.
struct twist_axis {
  operator drag_axis() const = delete("crui: a heading follows two fingers: it is the .turn of crui::dragged, not its .x or .y.");
};
}  // namespace crui::detail

namespace crui {

/// How fast something moved: its number in one second.
struct per_second {
  std::int32_t value = 0;
};

/// What crui::dragged gives: how fast the state of each direction moved when the finger was lifted.
struct drag_speed {
  per_second x;
  per_second y;
};

/// What follows the finger in crui::dragged: nothing in a direction that is left out. A scale and a turn
/// follow two fingers.
struct drag_options {
  detail::pinch_axis scale{};
  length starts_after = length::px(10);
  detail::twist_axis turn{};
  detail::drag_axis x{};
  detail::drag_axis y{};
};

}  // namespace crui

namespace crui::detail {
struct drag_source {
  template <class F>
  drag_source then(F) && {
    __builtin_unreachable();
  }
  drag_speed await_resume() { __builtin_unreachable(); }
  bool await_ready() { __builtin_unreachable(); }
  template <class H>
  void await_suspend(H) {}
};
}  // namespace crui::detail

namespace crui {

/// A state that moves as the finger moves, kept between `low` and `high`: the place of a thing under the finger.
template <class T, class O>
detail::drag_axis with_finger(state<T, O>&, std::type_identity_t<T>, std::type_identity_t<T>) {
  __builtin_unreachable();
}

/// A state that moves the other way: how far a view has gone over its content.
template <class T, class O>
detail::drag_axis against_finger(state<T, O>&, std::type_identity_t<T>, std::type_identity_t<T>) {
  __builtin_unreachable();
}

/// A scale that follows two fingers on a crui::touch, kept between `low` and `high`: it grows by how far apart
/// they went. crui::with_pinch(zoom, crui::scale{128}, crui::scale{1024}); 256 is the thing's own size.
template <class O>
detail::pinch_axis with_pinch(state<scale, O>&, scale, scale) {
  __builtin_unreachable();
}

template <class T, class O>
detail::pinch_axis with_pinch(state<T, O>&, std::type_identity_t<T>, std::type_identity_t<T>) = delete(
    "crui: two fingers size a state of crui::scale: crui::state<crui::scale> zoom{crui::scale{256}}, and "
    "crui::with_pinch(zoom, crui::scale{128}, crui::scale{1024}). 256 is the thing's own size.");

/// A heading that follows the line between two fingers: a state of crui::angle, in whole degrees, or of
/// crui::decidegrees. It goes from 0 up to a full turn and begins again.
template <class T, class O>
  requires std::same_as<T, angle> || std::same_as<T, decidegrees>
detail::twist_axis with_twist(state<T, O>&) {
  __builtin_unreachable();
}

template <class T, class O>
detail::twist_axis with_twist(state<T, O>&) = delete(
    "crui: two fingers turn a state of crui::angle or of crui::decidegrees: "
    "crui::state<crui::angle> heading{0 * crui::deg}, and crui::with_twist(heading).");

/// States that follow the finger while it is down on a widget:
/// co_await crui::dragged(grid, {.x = crui::against_finger(pan, first, last)}) gives a crui::drag_speed when the
/// finger is lifted. A press that stays within `.starts_after` is a tap.
template <view_value V>
detail::drag_source dragged(const V&, const drag_options&) {
  __builtin_unreachable();
}

template <view_value V>
void dragged(const V&) = delete(
    "crui: crui::dragged names the states that follow the finger: "
    "crui::dragged(widget, {.x = crui::against_finger(pan, first, last)}), with .y for the other direction.");

/// The next swipe of a widget: co_await crui::swiped(page) gives a crui::swipe. Name directions to wait for only
/// those: crui::swiped<crui::swipe::left, crui::swipe::right>(page).
template <swipe... Wanted, view_value V>
detail::swipe_source<Wanted...> swiped(const V&) {
  __builtin_unreachable();
}

/// A finger that stays on a widget for a time: co_await crui::hold(ring, 1 * crui::sec, progress) gives true when it
/// did, false when it was lifted or the drag became a scroll. `progress` goes from 0 to 100.
template <view_value V>
detail::hold_source hold(const V&, duration, state<percent>&) {
  __builtin_unreachable();
}

/// The same, with no progress to show.
template <view_value V>
detail::hold_source hold(const V&, duration) {
  __builtin_unreachable();
}

}  // namespace crui
