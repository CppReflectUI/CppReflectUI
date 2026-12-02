#pragma once

// Editor stub of crui/encoded_image.hpp.

#include <crui/detail/missing.hpp>
#include <lvgl/lvgl.h>

#include <crui/detail/embedded.hpp>

namespace crui::detail {
template <>
inline constexpr bool included<"crui/encoded_image.hpp"> = true;
}  // namespace crui::detail

namespace crui {

/// An embedded PNG or JPEG file kept as it is, and decoded on the device by LVGL:
/// crui::image({.src = crui::encoded_image<photo_jpg>}). Needs CPPREFLECTUI_PNG or CPPREFLECTUI_JPEG.
template <const auto& File>
  requires detail::embedded_bytes<decltype(File)> && detail::included<"crui/encoded_image.hpp">
inline constexpr const lv_image_dsc_t* encoded_image<File> = nullptr;

}  // namespace crui
