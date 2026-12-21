#pragma once

// Editor stub of crui/pixels.hpp: a picture whose pixels arrive while the program runs.
//
//   constinit crui::pixel_room<256, 256> room;
//   constinit crui::pixels tile{room};
//   crui::image({.src = crui::bind(tile)})
//   tile.put(x, y, crui::rgb(0xff8000));
//   tile.changed();

#include <crui/detail/missing.hpp>
#include <crui/state.hpp>
#include <crui/units.hpp>
#include <lvgl/lvgl.h>

#include <cstddef>
#include <cstdint>
#include <span>

namespace crui::detail {
template <>
inline constexpr bool included<"crui/pixels.hpp"> = true;
}  // namespace crui::detail

namespace crui {

/// The bytes of a picture of Width x Height pixels, in the display's form: all zeros at the start, so the
/// program places them where its zeroed data lies.
template <int Width, int Height>
  requires detail::pixel_size<Width, Height> && detail::included<"crui/pixels.hpp">
struct pixel_room<Width, Height> {
  std::uint8_t memory[1]{};  // Clang takes no constinit room whose bytes have no initializer
};

/// A picture over a room, which an image follows: crui::image({.src = crui::bind(picture)}). Write its
/// pixels, then call changed(). The room and the picture outlive the widgets that follow the picture.
template <int Width, int Height>
  requires detail::pixel_size<Width, Height> && detail::included<"crui/pixels.hpp">
class pixels<Width, Height> {
 public:
  constexpr explicit pixels(pixel_room<Width, Height>&) {}
  pixels(pixel_room<Width, Height>&&) = delete("the picture keeps the address of its room: declare the room first");
  pixels(const pixels&)               = delete("the widgets that follow a crui::pixels keep its address");
  pixels& operator=(const pixels&)    = delete("the widgets that follow a crui::pixels keep its address");

  static constexpr int width() { return Width; }
  static constexpr int height() { return Height; }

  /// Sets one pixel.
  void put(int, int, lv_color_t) {}
  /// Sets every pixel.
  void fill(lv_color_t) {}
  /// The bytes of row `y` in the display's form: pixel_bytes() bytes for each pixel.
  std::span<std::uint8_t> row(int) { __builtin_unreachable(); }
  static constexpr std::size_t pixel_bytes() { return 2; }
  /// All rows as one piece: row y begins stride() bytes after row y - 1.
  std::span<std::uint8_t> rows() { __builtin_unreachable(); }
  static constexpr std::size_t stride() { return static_cast<std::size_t>(Width) * 2; }
  /// Says that the pixels are other ones now: every image that follows the picture draws again.
  void changed() {}
};

template <int Width, int Height>
pixels(pixel_room<Width, Height>&) -> pixels<Width, Height>;

/// Binds an image's source to a picture: .src = crui::bind(tile).
template <int Width, int Height>
constexpr binding<const lv_image_dsc_t*> bind(const pixels<Width, Height>&) {
  return {};
}

}  // namespace crui
