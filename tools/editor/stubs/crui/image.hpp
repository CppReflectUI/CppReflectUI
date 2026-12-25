#pragma once

// Editor stub of crui/image.hpp.

#include <crui/detail/missing.hpp>
#include <lvgl/lvgl.h>

#include <crui/color_rule.hpp>
#include <crui/config.hpp>
#include <crui/detail/embedded.hpp>

namespace crui::detail {
template <>
inline constexpr bool included<"crui/image.hpp"> = true;
}  // namespace crui::detail

namespace crui {

namespace detail {
/// What a picture points at in the editor: the compiler decodes the real one.
inline constexpr lv_image_dsc_t stub_image{};
}  // namespace detail

/// The picture of an embedded PNG file, decoded by the compiler into the display's
/// own pixels: crui::image({.src = crui::image_file<logo_png>}).
template <const auto& File>
  requires detail::embedded_bytes<decltype(File)> && detail::included<"crui/image.hpp">
inline constexpr const lv_image_dsc_t* image_file<File> = &detail::stub_image;

/// The same with each colour as a rule has it: crui::image_file<town_png, crui::lightness_inverted>.
template <const auto& File, color_rule Rule>
  requires detail::embedded_bytes<decltype(File)> && detail::included<"crui/image.hpp">
inline constexpr const lv_image_dsc_t* image_file<File, Rule> = &detail::stub_image;

/// The alpha-only picture of an embedded PNG file, for a style to tint with image_recolor:
/// the alpha of the file when some pixel is see-through, otherwise the grey value of each pixel.
template <const auto& File>
  requires detail::embedded_bytes<decltype(File)> && detail::included<"crui/image.hpp">
inline constexpr const lv_image_dsc_t* mask_file<File> = &detail::stub_image;

/// The description of a picture that one file decodes: the type of crui::image_object.
using decoded_image = lv_image_dsc_t;

/// A picture that one file defines:
/// template <> const crui::decoded_image crui::image_object<"espresso-72"> = *crui::image_file<espresso_png>;
template <detail::fixed Name>
extern const decoded_image image_object;

/// A picture that another file decodes: crui::image({.src = crui::image_of<"espresso-72">}).
template <detail::fixed Name>
  requires detail::included<"crui/image.hpp">
inline constexpr const lv_image_dsc_t* image_of<Name> = &detail::stub_image;

}  // namespace crui
