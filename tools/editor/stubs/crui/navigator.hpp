#pragma once

// Editor stub of crui/navigator.hpp: the screen a program shows and the ones it goes back to.
//
//   constinit crui::navigator nav{screen::home};
//   crui::shown(nav, {.back = crui::swipe_from("bottom", tok.layout.edge)}, crui::is<screen::home>(home_ui), ...)
//
// The editor does not check that every screen has an arm or that the options name a way back; GCC does.

#include <crui/detail/missing.hpp>
#include <crui/computed.hpp>
#include <crui/shown.hpp>
#include <crui/units.hpp>

#include <cstddef>
#include <type_traits>

namespace crui::detail {
template <>
inline constexpr bool included<"crui/navigator.hpp"> = true;
}  // namespace crui::detail

namespace crui {

/// The screen a program shows and the ones it goes back to. The first one is always underneath.
template <class E>
  requires detail::included<"crui/navigator.hpp">
class navigator<E> {
  static_assert(std::is_enum_v<E>, "crui::navigator takes an enum that names the screens: enum class screen { map, home }; constinit "
                                   "crui::navigator nav{screen::home};");
  E home_;

 public:
  using value_type = E;

  constexpr explicit navigator(E home) : home_{home} {}
  navigator(const navigator&) = delete;
  navigator& operator=(const navigator&) = delete;

  /// The screen that is shown.
  E current() const { return home_; }
  /// The same, under the name that a crui::dependency has.
  E get() const { return home_; }
  /// Shows `s` over the screen that stands, or goes back to it when it is in the history.
  void go(E) {}
  /// Shows the screen before. Nothing on the home screen.
  void back() {}
  /// Shows the home screen; every other one leaves the history.
  void home() {}
  /// Shows `s` in the place of the screen that stands, which leaves. On the home screen it is go(s).
  void replace(E) {}
  /// Takes `s` out of the history, wherever it stands. Not for the home screen.
  void close(E) {}

  void set(E) = delete("a crui::navigator is not set, so that every screen has a way back: nav.go(s) shows s over the "
                       "screen that stands, nav.replace(s) in its place");
  navigator& operator=(E) = delete("a crui::navigator is not set, so that every screen has a way back: nav.go(s) shows s over "
                                   "the screen that stands, nav.replace(s) in its place");
};

template <class E>
void bind(const navigator<E>&) = delete(
    "crui: a property does not take the screen itself. Say what it shows for each screen with a crui::computed, and bind that: "
    "constinit crui::computed on_the_map{[](screen s) { return s == screen::map; }, nav};, then crui::bind(on_the_map).");

namespace detail {

template <class E>
struct value_of_dependency<navigator<E>> {
  using type = E;
};
template <class E>
inline constexpr bool is_navigator<navigator<E>> = true;

/// The gesture that goes back: what crui::swipe_from gives.
struct edge_swipe {
  length depth{};
};

/// An edge by its name: "left", "top", "right" or "bottom".
struct edge_named {
  template <std::size_t N>
  consteval edge_named(const char (&)[N]) {}
};

/// What crui::shown takes beside a navigator.
struct navigator_options {
  std::size_t alive = 2;
  /// The gesture that goes back, for every screen: crui::swipe_from("bottom", tok.layout.edge).
  edge_swipe back{};
  /// How the pages come and go, as for a crui::shown of a state.
  transition_spec enter{};
  transition_spec leave{};
  transition_spec enter_back{};
  transition_spec leave_back{};
  /// What the gesture does on the home screen, where nothing is before.
  void (*on_back_at_home)() = nullptr;
};

}  // namespace detail

/// The gesture that goes back: a swipe that starts within `depth` of an edge and goes away from it.
consteval detail::edge_swipe swipe_from(detail::edge_named, length depth) { return {depth}; }

/// Shows the page of the current screen of `nav`.
template <class E, class... A>
constexpr detail::shown_node<navigator<E>, A...> shown(navigator<E>& nav, const detail::navigator_options&, const A&...) {
  return {&nav};
}
template <class E, class... A>
void shown(const navigator<E>&, const A&...) = delete(
    "crui::shown(nav, ...) needs the gesture that goes back, one for every screen: "
    "crui::shown(nav, {.back = crui::swipe_from(\"bottom\", tok.layout.edge)}, ...).");

}  // namespace crui
