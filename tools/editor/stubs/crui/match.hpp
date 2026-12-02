#pragma once

// Editor stub of crui/match.hpp: choosing by value, checked at compile time.
//
//   const char* name = crui::match(m)(
//       crui::is<mode::off>.then([] { return "Off"; }),
//       crui::otherwise.then([] { return "On"; }));
//
// The editor does not check that every value has an arm; GCC does.

#include <concepts>
#include <type_traits>
#include <utility>

namespace crui {

namespace detail {

template <class Pattern, class F>
struct arm {
  F handler;
};

// An arm of crui::shown (crui/shown.hpp): a pattern and the tree it shows, or none (T = void).
template <class Pattern, class T>
struct tree_arm;
struct arm_options;

template <auto... Values>
struct one_of {
  /// An arm of crui::shown that shows `tree`: crui::is<page::home>(home_ui).
  template <class T>
  constexpr tree_arm<one_of, T> operator()(const T& tree) const {
    return {&tree, {}};
  }
  /// The same with what happens when it is shown: crui::is<page::home>(home_ui, {.on_shown = &start}).
  template <class T>
  constexpr tree_arm<one_of, T> operator()(const T& tree, const arm_options& options) const {
    return {&tree, options};
  }
  /// An arm of crui::shown that shows nothing: crui::is<page::none>().
  template <class Nothing = void>
  constexpr tree_arm<one_of, Nothing> operator()() const {
    return {};
  }

  /// What to do when the value is one of these: crui::is<1, 2>.then([] { ... }).
  template <std::move_constructible F>
  constexpr arm<one_of, F> then(F handler) const {
    return {std::move(handler)};
  }
};

struct anything {
  /// The last arm of crui::shown: crui::otherwise(tree), crui::otherwise().
  template <class T>
  constexpr tree_arm<anything, T> operator()(const T& tree) const {
    return {&tree, {}};
  }
  template <class T>
  constexpr tree_arm<anything, T> operator()(const T& tree, const arm_options& options) const {
    return {&tree, options};
  }
  template <class Nothing = void>
  constexpr tree_arm<anything, Nothing> operator()() const {
    return {};
  }

  /// What to do for every other value: crui::otherwise.then([] { ... }).
  template <std::move_constructible F>
  constexpr arm<anything, F> then(F handler) const {
    return {std::move(handler)};
  }
};

template <class F, class Subject>
struct arm_result : std::invoke_result<F&> {};
template <class F, class Subject>
  requires std::invocable<F&, const Subject&>
struct arm_result<F, Subject> : std::invoke_result<F&, const Subject&> {};

template <class... R>
struct match_result : std::common_type<R...> {};
template <class... R>
  requires(std::is_void_v<R> && ...)
struct match_result<R...> {
  using type = void;
};

template <class Subject>
struct matcher {
  const Subject& subject;

  /// The arms, in order: the handler of the arm that matches runs, and its result is the result.
  template <class... Pattern, class... F>
    requires(sizeof...(F) > 0)
  constexpr typename match_result<typename arm_result<F, Subject>::type...>::type operator()(
      arm<Pattern, F>... arms) && { __builtin_unreachable(); }
};

}  // namespace detail

/// The pattern "equal to one of these values": crui::is<mode::eco>, crui::is<1, 2>.
template <auto... Values>
inline constexpr detail::one_of<Values...> is{};

/// The pattern "anything else". It is the last arm.
inline constexpr detail::anything otherwise{};

/// Chooses by the value of `subject`: crui::match(m)(arm, arm, ...). For an enum, every
/// enumerator needs exactly one arm, or a last crui::otherwise.
template <std::equality_comparable Subject>
constexpr detail::matcher<Subject> match(const Subject& subject) {
  return {subject};
}

}  // namespace crui
