#pragma once

// Editor stub of crui/list.hpp: rows that change, shown by crui::each.
//
//   constinit crui::list<track, 20> tracks;
//   constexpr auto ui = crui::column[crui::each(tracks, &track::id)[crui::label({.text = crui::bind(&track::title)})]];
//   tracks.push_back({{1}, "Intro"});

#include <crui/detail/missing.hpp>
#include <crui/state.hpp>
#include <crui/tree.hpp>

#include <concepts>
#include <cstddef>
#include <expected>
#include <string>
#include <type_traits>

namespace crui::detail {
template <>
inline constexpr bool included<"crui/list.hpp"> = true;
}  // namespace crui::detail

namespace crui {

/// Why a change to a crui::list did not happen, or is not shown.
enum class list_error {
  full,           // the list holds as many rows as it can; nothing changed
  out_of_memory,  // LVGL had no memory for a row's widgets
};

/// A list of up to N rows of type T: the model of crui::each. A row keeps its address
/// from insert to erase. Make it a `constinit` global, as a state is.
template <class T, std::size_t N>
  requires detail::included<"crui/list.hpp">
class list<T, N> {
  state<counter> count_{};

 public:
  using value_type = T;

  constexpr list() {}
  list(const list&) = delete;
  list& operator=(const list&) = delete;
  ~list() {}

  /// The most rows it holds.
  static constexpr std::size_t capacity() { return N; }
  std::size_t size() const { __builtin_unreachable(); }
  bool empty() const { __builtin_unreachable(); }
  /// The number of rows as a state, to bind to or compute from.
  constexpr const state<counter>& count() const { return count_; }
  const T& operator[](std::size_t) const { __builtin_unreachable(); }
  const T* begin() const { __builtin_unreachable(); }
  const T* end() const { __builtin_unreachable(); }

  /// Adds a row before row `at`. list_error::full or out_of_memory: nothing changed.
  [[nodiscard]] std::expected<void, list_error> insert(std::size_t at, T value) { __builtin_unreachable(); }
  [[nodiscard]] std::expected<void, list_error> push_back(T value) { __builtin_unreachable(); }
  /// Removes row `at`. Every view deletes its widgets.
  void erase(std::size_t at) {}
  /// Moves row `from` to place `to`. Every view moves its widgets.
  void move(std::size_t from, std::size_t to) {}
  /// Changes row `at` with `f(row)`; every view sets that row's bound properties again.
  template <class F>
    requires std::invocable<F&, T&>
  void update(std::size_t at, F f) {}
  /// Replaces all rows. A view keeps the widgets of each key it finds again.
  template <class R>
  [[nodiscard]] std::expected<void, list_error> assign(R&& rows) { __builtin_unreachable(); }
  /// Removes all rows.
  void clear() {}
  /// True while the views follow a change: the list must not change then.
  bool telling() const { __builtin_unreachable(); }
};

namespace detail {

template <class F>
struct field_type {
  using type = F;
};
template <>
struct field_type<std::string> {
  using type = const char*;
};
template <std::size_t M>
struct field_type<char[M]> {
  using type = const char*;
};

/// What crui::each takes after the key: {.on_row = &start, .selected = crui::bind(current)}.
template <class T, class K>
struct each_options {
  void (*on_row)(obj row, const T& value) = nullptr;
  binding<K> selected{};
};

template <class S, class T, class K, class... Row>
struct each_node {
  /// The row template: crui::each(tracks, &track::id)[crui::label(...)].
  template <tree_node R>
    requires(sizeof...(Row) == 0)
  constexpr each_node<S, T, K, R> operator[](const R&) const {
    return {};
  }
};

template <class S, class T, class K, class... Row>
inline constexpr bool is_structural<each_node<S, T, K, Row...>> = true;

template <class S, class Row>
struct visible_node {};

template <class S, class Row>
inline constexpr bool is_structural<visible_node<S, Row>> = true;

}  // namespace detail

/// Binds a property of a row template to a field of the row: .text = crui::bind(&track::title).
template <class C, class F>
  requires(!std::is_function_v<F>)
consteval detail::row_binding<typename detail::field_type<F>::type> bind(F C::*) {
  return {};
}

/// Binds a text property of a row template to a number field: crui::bind(&track::plays, "{} plays").
template <class C, class F>
  requires(!std::is_function_v<F>)
consteval detail::row_formatted_binding<F> bind(F C::*, text_format) {
  return {};
}

/// What crui::each_visible takes after the list:
/// {.at = crui::bind(pan), .row_size = 128 * crui::px, .rows = 5}.
struct visible_options {
  binding<length> at{};  ///< how far the list has moved: a state of crui::length
  length row_size{};     ///< from the start of one row to the start of the next, in pixels
  int rows = 0;          ///< the rows that are kept: as many as the window shows at once
};

/// The rows of a list that a window shows, and no more. The list stands where a state says:
///   crui::each_visible(entries, {.at = crui::bind(pan), .row_size = 128 * crui::px, .rows = 5}, entry_row)
template <class S, class R>
  requires tree_node<R> && requires { typename S::value_type; }
constexpr detail::visible_node<S, R> each_visible(const S& rows, visible_options options, const R& row) {
  return {};
}

/// A row of the row template for each row of `rows`, named by the key `key`:
///   crui::each(tracks, &track::id)[row template]
///   crui::each(tracks, &track::id, {.on_row = &start, .selected = crui::bind(current)})[row template]
template <class S, class T, class K>
  requires std::same_as<typename S::value_type, T>
constexpr detail::each_node<S, T, K> each(const S& rows, K T::* key, detail::each_options<T, K> options = {}) {
  return {};
}

/// The row template as the last argument: crui::each(tracks, &track::id, {...}, track_row).
template <class S, class T, class K, class R>
  requires std::same_as<typename S::value_type, T> && tree_node<R>
constexpr detail::each_node<S, T, K, R> each(const S& rows, K T::* key, detail::each_options<T, K> options, const R& row) {
  return {};
}

/// Without options: crui::each(tracks, &track::id, track_row).
template <class S, class T, class K, class R>
  requires std::same_as<typename S::value_type, T> && tree_node<R>
constexpr detail::each_node<S, T, K, R> each(const S& rows, K T::* key, const R& row) {
  return {};
}

/// The widgets of one row, by the ids of its row template: crui::row_view<card>{row}.get<"title">().
template <const auto& Template>
  requires tree_node<decltype(Template)>
class row_view {
 public:
  constexpr explicit row_view(obj root) {}

  /// The root widget of the row.
  obj root() const { __builtin_unreachable(); }

  /// A typed view of the widget with this id in the row.
  template <detail::fixed Name>
    requires stub::has_id<Template, Name>
  stub::view_of_id<Template, Name> get() const { __builtin_unreachable(); }
};

}  // namespace crui
