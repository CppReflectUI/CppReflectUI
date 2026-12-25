#pragma once

// Editor stub of crui/style.hpp.
//
//   constexpr auto card = crui::style({.bg_color = tok.color.card, .radius = tok.radius.card});
//   crui::box({.style = card})
//
// The members of a style are in crui/generated.hpp: crui::stub::style_t.

#include <crui/generated.hpp>
#include <crui/token_types.hpp>
#include <crui/values.hpp>

namespace crui {

namespace detail {
using style_t = stub::style_t;
}  // namespace detail

/// The type of a widget's `.style`: crui::style. Where a part takes a style to apply.
template <class S, class D = void>
concept style_value = std::same_as<std::remove_cvref_t<S>, detail::style_t>;

/// A style value: crui::style({.bg_color = tok.color.card, .radius = tok.radius.card}).
/// Keep it in a constexpr variable to give it a name and reuse it.
constexpr stub::style_t style(stub::style_t s) {
  return s;
}

/// A style for one part in one state, merged into a style with |:
///   .style = base | crui::on("knob", "pressed", {.bg_color = tok.color.active})
/// The names are LVGL's parts (main, indicator, knob, items, cursor, ...) and states
/// (pressed, checked, focused, disabled, ...).
constexpr stub::style_t on(const char*, const char*, stub::style_t s) {
  return s;
}
/// One name: a part in the default state, or a state of the main part.
constexpr stub::style_t on(const char*, stub::style_t s) {
  return s;
}

/// What the text of a widget, and of the widgets in it, lies on, where the compiler cannot tell. Nothing is drawn:
///   .style = tok.text.caption | crui::text_ground(tok.color.scrim)
template <class D = void>
constexpr stub::style_t text_ground(styled<lv_color_t>) {
  return {};
}
/// The darkest and the lightest colour of the ground: the text must be readable on all between them.
template <class D = void>
constexpr stub::style_t text_ground(styled<lv_color_t>, styled<lv_color_t>) {
  return {};
}

/// The text of a widget, and of the widgets in it, is not checked, for a reason:
///   .style = tok.text.caption | crui::contrast_unchecked<"the user picks the photo">
template <detail::fixed Why>
  requires(!Why.sv().empty())
inline constexpr stub::style_t contrast_unchecked{};

/// A widget that is smaller than a finger hits with ease, and the widgets in it, are not checked, for a reason:
///   .style = crui::look<"key"> | crui::touch_unchecked<"sixteen keys share a small face">
template <detail::fixed Why>
  requires(!Why.sv().empty())
inline constexpr stub::style_t touch_unchecked{};

/// Which characters the font of a widget holds, where the compiler cannot tell:
///   .style = crui::style({.text_font = crui::bind(title)}) | crui::font_holds("0123456789")
template <class D = void>
constexpr stub::style_t font_holds(std::string_view) {
  return {};
}

/// The texts of a widget, and of the widgets in it, are not checked for characters that their font cannot draw, for a
/// reason:
///   .style = crui::style({.text_font = crui::bind(title)}) | crui::glyphs_unchecked<"the file holds every letter of Europe">
template <detail::fixed Why>
  requires(!Why.sv().empty())
inline constexpr stub::style_t glyphs_unchecked{};

namespace stub {

/// Two styles merge with |: what the right one sets wins.
constexpr style_t operator|(style_t base, const style_t&) {
  return base;
}
/// A shadow token sets the shadow's color, offsets, width and spread.
constexpr style_t operator|(style_t s, const token<shadow_token>&) {
  return s;
}
/// A border token sets the border's color and width.
constexpr style_t operator|(style_t s, const token<border_token>&) {
  return s;
}
/// A typography token sets the letter spacing. The font comes from a crui::typeface.
constexpr style_t operator|(style_t s, const token<typography_token>&) {
  return s;
}
/// A transition token sets the duration of animations.
constexpr style_t operator|(style_t s, const token<transition_token>&) {
  return s;
}

}  // namespace stub

}  // namespace crui
