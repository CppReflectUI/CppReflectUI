#pragma once

// Signal: the design system of this project, as a ready theme.
//
//   #include <crui/signal.hpp>
//
//   crui::display display{app, frame, crui::signal::dark};
//
// `dark` is for indoor devices and OLED screens, `day` for screens read in sunlight.
// Both are made by crui::theme from Signal's design tokens (design/signal), so they
// show how to make a theme of your own. The tokens are here too, for your own styles:
//
//   crui::label({.style = {.text_color = crui::signal::dark_tokens.color.muted}})
//
// The theme covers the screen, boxes, buttons, arcs and bars. The other widgets keep
// LVGL's look, and text keeps LVGL's font. Signal's own typefaces cost compile time and
// flash, so they are in a header of their own: crui/signal_type.hpp.

#include <crui/theme.hpp>
#include <crui/signal_motion_file.hpp>
#include <crui/tokens.hpp>

#include <cstdint>

namespace crui::signal {

// The two looks of Signal, as a state a display can follow: `display.follow(mode, {day, dark})`
// with the themes in this order (crui/display.hpp).
enum class mode { day, dark };

// Signal's token files, for a project file whose aliases name Signal's tokens:
//   crui::tokens_over<tokens_json, crui::signal::day_document>   ("{color.surface}" is Signal's surface by day)
constexpr char dark_document[] = {
#embed "signal/dark.json"
    , 0};
constexpr char day_document[] = {
#embed "signal/day.json"
    , 0};

// The same files for a resolver document (crui::resolved_tokens), by the path CppReflectUI's CMake copies them to in the
// project's build tree: "cppreflectui/signal/day.json" and "cppreflectui/signal/dark.json".
inline constexpr token_file_entry day_file = token_file<"cppreflectui/signal/day.json", day_document>;
inline constexpr token_file_entry dark_file = token_file<"cppreflectui/signal/dark.json", dark_document>;

namespace detail {

// The settings of Signal's own token files, which are in the standard's forms whatever the project sets.
struct signal_settings {};

// Signal's motion (crui/signal_motion.hpp names it `crui::signal::motion`): the theme takes how long a press takes and
// its curve from it.
// One token of the motion file, read alone: the theme needs two of its six, and the whole file as a struct cost
// every file that includes this header 1.2 percent (crui/signal_motion.hpp makes the struct).
template <class T>
consteval T motion_token(std::string_view path) {
  const json::value root = crui::detail::token_root<motion_json>();
  return crui::detail::read_token(crui::detail::read_as<T>{}, crui::detail::token_scope{root}, crui::detail::walk_path(root, path).at["$value"]);
}

// A control point of the press's curve as LVGL counts it, 0 to 1 being 0 to LV_BEZIER_VAL_MAX.
constexpr std::int32_t bezier_point(double v) { return static_cast<std::int32_t>(v * LV_BEZIER_VAL_MAX + (v < 0 ? -0.5 : 0.5)); }

// The path of a press: Signal's ease-out. A transition of LVGL's takes a path and no parameters, so the curve's
// points are constants here.
inline std::int32_t press_path(const lv_anim_t* a) {
  constexpr crui::bezier c = motion_token<crui::bezier>("ease.out");
  const std::int32_t t = lv_map(a->act_time, 0, static_cast<std::int32_t>(a->duration), 0, LV_BEZIER_VAL_MAX);
  const std::int32_t step = lv_cubic_bezier(t, bezier_point(c.x1), bezier_point(c.y1), bezier_point(c.x2), bezier_point(c.y2));
  return a->start_value + ((step * (a->end_value - a->start_value)) >> LV_BEZIER_VAL_SHIFT);
}

// What a press or a check moves together: the background and the text, so a control never shows one state's
// background under the other's text.
inline constexpr lv_style_prop_t press_props[] = {LV_STYLE_BG_COLOR, LV_STYLE_BG_OPA, LV_STYLE_TEXT_COLOR, LV_STYLE_PROP_INV};

inline constexpr lv_style_transition_dsc_t press_transition{
    .props = press_props,
    .user_data = nullptr,
    .path_xcb = &press_path,
    .time = motion_token<crui::duration>("duration.press").raw(),
    .delay = 0,
};


// Shown or not shown: a switch, not a design value.
inline constexpr auto shown = crui::raw(crui::opa::cover);
inline constexpr auto hidden = crui::raw(crui::opa::transparent);

// The font of a kind of text. An empty one sets nothing, and the text keeps LVGL's font.
using font = crui::arg<crui::styled<const lv_font_t*>>;
using spacing = crui::arg<crui::styled<crui::length>>;

// Signal with the tokens of one of its themes. This is the one description of the look:
// crui/signal_type.hpp calls it with Signal's fonts. `body` is the font of all text, and
// `label` the font of the text of a control.
template <const auto& Tok>
consteval crui::theme_styles themed(font body = {}, font label = {}, spacing label_spacing = {}) {
  return crui::theme({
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
                           .text_letter_space = label_spacing,
                           .transition = &press_transition},
                 .style_pressed = {.bg_color = Tok.color.surface_raised,
                                   .color_filter_opa = hidden,
                                   .text_color = Tok.color.reading,
                                   .transform_height = Tok.radius._0,
                                   .transform_width = Tok.radius._0,
                                   .transition = &press_transition}},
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

inline constexpr auto dark_tokens = crui::tokens<dark_document, detail::signal_settings>;
inline constexpr auto day_tokens = crui::tokens<day_document, detail::signal_settings>;

inline constexpr crui::theme_styles dark = detail::themed<dark_tokens>();
inline constexpr crui::theme_styles day = detail::themed<day_tokens>();

}  // namespace crui::signal
