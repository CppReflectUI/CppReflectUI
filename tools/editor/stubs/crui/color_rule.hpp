#pragma once

// Editor stub of crui/color_rule.hpp: a rule for the colours of a picture.
//
//   crui::image({.src = crui::image_file<town_png, crui::lightness_inverted>})
//   crui::pixel_writer writer{dark ? crui::lightness_inverted : crui::color_kept};

#include <crui/detail/missing.hpp>
#include <lvgl/lvgl.h>

namespace crui::detail {
template <>
inline constexpr bool included<"crui/color_rule.hpp"> = true;
}  // namespace crui::detail

namespace crui {

/// What a colour of a picture becomes where the picture is decoded: a function of one colour, never null.
using color_rule = detail::color_function;

/// The colour as it is.
constexpr lv_color_t color_kept(lv_color_t colour) { return colour; }

/// The lightness of HSL turned round, with the hue and the saturation kept: a light map becomes a dark one.
/// Applied to its own result it gives the first colour again.
constexpr lv_color_t lightness_inverted(lv_color_t colour) { return colour; }

}  // namespace crui
