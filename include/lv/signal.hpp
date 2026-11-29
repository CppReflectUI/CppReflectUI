#pragma once

// Signal: the design system of this project, as a ready theme.
//
//   #include <lv/signal.hpp>
//
//   lv::display display{app, frame, lv::signal::dark};
//
// `dark` is for indoor devices and OLED screens, `day` for screens read in sunlight.
// Both are made by lv::theme from Signal's design tokens (design/signal), so they
// show how to make a theme of your own. The tokens are here too, for your own styles:
//
//   lv::label({.style = {.text_color = lv::signal::dark_tokens.color.muted}})
//
// The theme covers the screen, boxes, buttons, arcs and bars. The other widgets keep
// LVGL's look, and text keeps LVGL's font. Signal's own typefaces cost compile time and
// flash, so they are in a header of their own: lv/signal_type.hpp.

#include <lv/theme.hpp>
#include <lv/tokens.hpp>

namespace lv::signal {

// The two looks of Signal, as a state a display can follow: `display.follow(mode, {day, dark})`
// with the themes in this order (lv/display.hpp).
enum class mode { day, dark };

// Signal's token files, for a project file whose aliases name Signal's tokens:
//   lv::tokens_over<tokens_json, lv::signal::day_document>   ("{color.surface}" is Signal's surface by day)
constexpr char dark_document[] = {
#embed "signal/dark.json"
    , 0};
constexpr char day_document[] = {
#embed "signal/day.json"
    , 0};

// The same files for a resolver document (lv::resolved_tokens), by the path lvgl26's CMake copies them to in the
// project's build tree: "lvgl26/signal/day.json" and "lvgl26/signal/dark.json".
inline constexpr token_file_entry day_file = token_file<"lvgl26/signal/day.json", day_document>;
inline constexpr token_file_entry dark_file = token_file<"lvgl26/signal/dark.json", dark_document>;

namespace detail {

// The settings of Signal's own token files, which are in the standard's forms whatever the project sets.
struct signal_settings {};


// Shown or not shown: a switch, not a design value.
inline constexpr auto shown = lv::raw(lv::opa::cover);
inline constexpr auto hidden = lv::raw(lv::opa::transparent);

// The font of a kind of text. An empty one sets nothing, and the text keeps LVGL's font.
using font = lv::arg<lv::styled<const lv_font_t*>>;
using spacing = lv::arg<lv::styled<lv::length>>;

// Signal with the tokens of one of its themes. This is the one description of the look:
// lv/signal_type.hpp calls it with Signal's fonts. `body` is the font of all text, and
// `label` the font of the text of a control.
template <const auto& Tok>
consteval lv::theme_styles themed(font body = {}, font label = {}, spacing label_spacing = {}) {
  return lv::theme({
      // A ring shows progress or a reading: square ends, no knob.
      .arc = {.style = {.arc_color = Tok.color.line, .arc_rounded = false, .arc_width = Tok.stroke.track},
              .style_indicator = {.arc_color = Tok.color.active, .arc_rounded = false, .arc_width = Tok.stroke.track},
              .style_knob = {.bg_opa = hidden, .pad_all = Tok.radius._0}},
      .bar = {.style = {.bg_color = Tok.color.line, .bg_opa = shown, .radius = Tok.radius._0},
              .style_indicator = {.bg_color = Tok.color.active, .bg_opa = shown, .radius = Tok.radius._0}},
      // The primary action: a filled block that a finger can hit.
      .button = {.style = {.bg_color = Tok.color.active,
                           .bg_opa = shown,
                           .border_width = Tok.radius._0,
                           .min_height = Tok.size.target,
                           .pad_hor = Tok.space._6,
                           .pad_ver = Tok.space._3,
                           .radius = Tok.radius._0,
                           .shadow_width = Tok.radius._0,
                           .text_color = Tok.color.on_active,
                           .text_font = label,
                           .text_letter_space = label_spacing},
                 .style_pressed = {.bg_color = Tok.color.surface_raised,
                                   .color_filter_opa = hidden,
                                   .text_color = Tok.color.reading,
                                   .transform_height = Tok.radius._0,
                                   .transform_width = Tok.radius._0}},
      // A box lays its children out and draws nothing itself.
      .obj = {.style = {.bg_opa = hidden,
                        .border_width = Tok.radius._0,
                        .pad_all = Tok.space._4,
                        .pad_gap = Tok.space._3,
                        .radius = Tok.radius._0,
                        .shadow_width = Tok.radius._0,
                        .text_color = Tok.color.reading}},
      // Text is inherited: what a box or a label does not say comes from the screen.
      .screen = {.style = {.bg_color = Tok.color.ground,
                           .bg_opa = shown,
                           .text_color = Tok.color.reading,
                           .text_font = body}},
  });
}

}  // namespace detail

inline constexpr auto dark_tokens = lv::tokens<dark_document, detail::signal_settings>;
inline constexpr auto day_tokens = lv::tokens<day_document, detail::signal_settings>;

inline constexpr lv::theme_styles dark = detail::themed<dark_tokens>();
inline constexpr lv::theme_styles day = detail::themed<day_tokens>();

}  // namespace lv::signal
