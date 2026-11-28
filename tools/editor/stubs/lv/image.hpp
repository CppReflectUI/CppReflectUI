#pragma once

// Editor stub of lv/image.hpp.

#include <lv/detail/missing.hpp>
#include <lvgl/lvgl.h>

#include <lv/config.hpp>
#include <lv/detail/embedded.hpp>

namespace lv::detail {
template <>
inline constexpr bool included<"lv/image.hpp"> = true;
}  // namespace lv::detail

namespace lv {

namespace detail {
/// What a picture points at in the editor: the compiler decodes the real one.
inline constexpr lv_image_dsc_t stub_image{};
}  // namespace detail

/// The picture of an embedded PNG file, decoded by the compiler into the display's
/// own pixels: lv::image({.src = lv::image_file<logo_png>}).
template <const auto& File>
  requires detail::embedded_bytes<decltype(File)> && detail::included<"lv/image.hpp">
inline constexpr const lv_image_dsc_t* image_file<File> = &detail::stub_image;

/// The alpha-only picture of an embedded PNG file, for a style to tint with image_recolor:
/// the alpha of the file when some pixel is see-through, otherwise the grey value of each pixel.
template <const auto& File>
  requires detail::embedded_bytes<decltype(File)> && detail::included<"lv/image.hpp">
inline constexpr const lv_image_dsc_t* mask_file<File> = &detail::stub_image;

/// The description of a picture that one file decodes: the type of lv::image_object.
using decoded_image = lv_image_dsc_t;

/// A picture that one file defines:
/// template <> const lv::decoded_image lv::image_object<"espresso-72"> = *lv::image_file<espresso_png>;
template <detail::fixed Name>
extern const decoded_image image_object;

/// A picture that another file decodes: lv::image({.src = lv::image_of<"espresso-72">}).
template <detail::fixed Name>
  requires detail::included<"lv/image.hpp">
inline constexpr const lv_image_dsc_t* image_of<Name> = &detail::stub_image;

}  // namespace lv
