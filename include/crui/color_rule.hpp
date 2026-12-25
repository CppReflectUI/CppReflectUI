#pragma once

// A rule for the colours of a picture: what each colour becomes where the picture is decoded.
//
//   crui::image({.src = crui::image_file<town_png, crui::lightness_inverted>})   // the compiler decodes
//
//   crui::pixel_writer writer{dark ? crui::lightness_inverted : crui::color_kept};  // the program decodes
//
// A rule is a function of one colour, so a program writes its own as one:
//
//   constexpr lv_color_t without_blue(lv_color_t c) { c.blue = 0; return c; }
//
// It is asked once for each colour of a palette, and once for each pixel of a picture that has none. It gets
// the colour as the file has it, with eight bits a channel, and never the transparency, which stays. The same
// colour in must give the same colour out: nobody promises how often a rule is asked, or in which order.
//
// This is not the style image_recolor, which mixes one colour into a picture each time it is drawn.

#include <crui/detail/missing.hpp>

#include <lvgl/lvgl.h>

#include <algorithm>
#include <cstdint>

namespace crui::detail {
// This header is read: see crui/detail/missing.hpp.
template <>
inline constexpr bool included<"crui/color_rule.hpp"> = true;

inline constexpr int full_channel = 255;
}  // namespace crui::detail

namespace crui {

// What a colour of a picture becomes. Never null: color_kept is the rule that changes nothing.
using color_rule = detail::color_function;

// The colour as it is.
constexpr lv_color_t color_kept(lv_color_t colour) { return colour; }

// The lightness of HSL turned round, with the hue and the saturation of HSL kept: white becomes black, a pale
// blue a deep one. A light map so becomes a dark one whose water is still blue. The rule applied to its own
// result gives the first colour again, exactly. A pure colour, such as full yellow, is halfway between black
// and white in HSL and stays as it is.
constexpr lv_color_t lightness_inverted(lv_color_t colour) {
  // HSL's lightness is half the sum of the largest and the smallest channel, so turning it round moves all
  // three channels by the same amount, and none leaves its range.
  const int largest  = std::max(std::max(colour.red, colour.green), colour.blue);
  const int smallest = std::min(std::min(colour.red, colour.green), colour.blue);
  const int moved    = detail::full_channel - largest - smallest;
  return {
    .blue  = static_cast<std::uint8_t>(colour.blue + moved),
    .green = static_cast<std::uint8_t>(colour.green + moved),
    .red   = static_cast<std::uint8_t>(colour.red + moved),
  };
}

}  // namespace crui
