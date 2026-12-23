#pragma once

// What crui::theme makes and crui::display takes. crui/theme.hpp builds it; this header is
// all that a display needs to know.

#include <crui/config.hpp>
#include <crui/detail/style_add.hpp>
#include <lvgl/lvgl.h>

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace crui {

class theme_styles;

namespace detail {

// One style of a theme: for which widgets, for which part or state.
struct theme_entry {
  const lv_obj_class_t* widget;  // null: a screen
  lv_style_selector_t selector;
  const lv_style_t* style;  // null: the end of the theme
};

// LVGL calls this for every new widget, inside its creation, so a style without room in LVGL's
// heap is left out rather than failing the widget: the next allocation of the mount fails it.
inline void apply_theme(lv_theme_t* theme, lv_obj_t* o) {
  const lv_obj_class_t* widget = lv_obj_get_parent(o) != nullptr ? lv_obj_get_class(o) : nullptr;
  for (auto e = static_cast<const theme_entry*>(lv_theme_get_user_data(theme)); e->style != nullptr; ++e)
    if (e->widget == widget) static_cast<void>(add_style(o, e->style, e->selector));
}

// The entry that ends a theme's list.
inline const theme_entry* theme_end(const theme_entry* first) {
  while (first->style != nullptr) ++first;
  return first;
}

// Puts the styles of the theme `to` where the theme `from` put its own, in this widget and in all it
// holds. Entry i of `to` takes the place of entry i of `from`: LVGL swaps the style where it stands in the
// widget's list, so a look or a node's style that was added after the theme still wins over it, and nothing
// is allocated. A widget that holds no style of `from` (a group removed them all) is left as it is.
// Both lists have the same shape: the same class and selector in each position.
inline void restyle(lv_obj_t* o, const theme_entry* from, const theme_entry* to) {
  const lv_obj_class_t* widget = lv_obj_get_parent(o) != nullptr ? lv_obj_get_class(o) : nullptr;
  for (const theme_entry *a = from, *b = to; a->style != nullptr; ++a, ++b)
    if (a->widget == widget && a->style != b->style) static_cast<void>(lv_obj_replace_style(o, a->style, b->style, a->selector));
  for (std::uint32_t i = 0, n = lv_obj_get_child_count(o); i < n; ++i) restyle(lv_obj_get_child(o, static_cast<int32_t>(i)), from, to);
}

// How many themes a display follows at most.
inline constexpr std::size_t most_followed_themes = 8;

// Whether two lists of entries have the same shape: the same class and selector in each position.
inline bool same_shape(const theme_entry* a, const theme_entry* b) {
  for (; a->style != nullptr && b->style != nullptr; ++a, ++b)
    if (a->widget != b->widget || a->selector != b->selector) return false;
  return a->style == nullptr && b->style == nullptr;
}

struct theme_access;

}  // namespace detail

// What crui::theme returns: a view of the theme's styles in read-only memory. Give it
// to a crui::display.
class theme_styles {
 public:
  constexpr theme_styles() = default;

  // True for a theme that sets nothing.
  constexpr bool empty() const { return count_ == 0; }

 private:
  friend struct detail::theme_access;

  constexpr theme_styles(const detail::theme_entry* first, std::size_t count) : first_(first), count_(count) {}

  const detail::theme_entry* first_ = nullptr;
  // A number, not a look at the pointer: under a sanitizer GCC 16.2 does not treat a
  // null check of a static address as a constant.
  std::size_t count_ = 0;
};

namespace detail {

struct theme_access {
  // `count` styles, then the entry that ends the list.
  static constexpr theme_styles make(const theme_entry* first, std::size_t count) { return {first, count}; }
  static constexpr const theme_entry* first(theme_styles t) { return t.first_; }
  // The entries of a theme, ending with the entry that has no style: a theme that sets nothing has one entry, the end.
  static constexpr const theme_entry* entries(theme_styles t) { return t.count_ != 0 ? t.first_ : &none; }
  static constexpr std::size_t count(const theme_styles& t) { return t.count_; }
  static constexpr theme_entry none{nullptr, 0, nullptr};
};

// The look of LVGL alone, and the look of a theme over it, as types: what is worked out for a theme is a
// template, and under a sanitizer GCC 16.2 does not compare the address of a theme with null.
struct lvgl_alone {
  using display = lv_display_t;
  static constexpr std::size_t count = 0;
};
template <const theme_styles& T>
struct with_theme {
  using display = lv_display_t;
  using later = void;  // what the templates of crui/theme.hpp are made for, known only where a theme is
  static constexpr std::size_t count = theme_access::count(T);  // of its styles
  static constexpr const theme_styles& theme = T;
};

template <const theme_styles&... T>
struct theme_list {};

// widget_classes<>::of("button") is the address of lv_button_class, reflected, and null for a screen. crui/theme.hpp
// defines it.
template <class D>
struct widget_classes;

}  // namespace detail

// The themes that a program gives its display, declared once, in a header that every file with a tree includes:
//
//   template <> inline constexpr auto crui::display_themes<crui::override> = crui::themes_of<crui::signal::dark>;
//
// Several, when the display follows a state: in the order of display.follow. A display starts with the first. The
// compiler checks with them that every text can be read (docs/contrast.md), and a tree is mounted only on a display
// that holds one of them. A program that declares none is checked on LVGL's own look.
template <const theme_styles&... T>
inline constexpr detail::theme_list<T...> themes_of{};

template <class = override>
inline constexpr detail::theme_list<> display_themes{};

namespace detail {

// Whether the display that shows `o` holds one of the `count` themes, or LVGL's own look when there is none.
inline bool holds_a_theme_of(const lv_obj_t* o, const theme_entry* const* themes, std::size_t count) {
  lv_theme_t* theme = lv_display_get_theme(lv_obj_get_display(o));
  const void* held = theme != nullptr ? lv_theme_get_user_data(theme) : nullptr;
  const void* const plain = &theme_access::none;  // a theme that sets nothing is LVGL's look
  if (held == nullptr) held = plain;
  if (count == 0) return held == plain;
  for (std::size_t i = 0; i < count; ++i)
    if (themes[i] == held) return true;
  return false;
}

template <class List>
struct declared_themes;
template <const theme_styles&... T>
struct declared_themes<theme_list<T...>> {
  // One more, so that the array is none of no elements.
  static constexpr const theme_entry* entries[] = {theme_access::entries(T)..., nullptr};
  static bool shown_by(const lv_obj_t* o) { return holds_a_theme_of(o, entries, sizeof...(T)); }
  static constexpr theme_styles first() {
    if constexpr (sizeof...(T) != 0) return T...[0];
    else return {};
  }
};

// The theme a display starts with when it is given none: the first that the program declares. W, a number of the
// display's, delays reading the declaration until a display is made.
template <std::int32_t W>
constexpr theme_styles theme_of_the_program() {
  return declared_themes<std::remove_cvref_t<decltype(display_themes<std::conditional_t<(W > 0), override, void>>)>>::first();
}

}  // namespace detail

}  // namespace crui
