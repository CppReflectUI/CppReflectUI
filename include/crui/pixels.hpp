#pragma once

// A picture whose pixels arrive while the program runs: a tile of a map, a frame of a camera, a chart.
// The object holds the pixels, in the form the display draws fastest, and an image follows it:
//
//   constinit crui::pixel_room<256, 256> room;   // the bytes: all zeros, so the program places them
//   constinit crui::pixels tile{room};           // the picture over them
//
//   crui::image({.src = crui::bind(tile)})
//
//   tile.put(x, y, crui::rgb(0xff8000));   // or write whole rows: tile.row(y)
//   tile.changed();                         // every image that follows it draws again
//
// Nothing is allocated: the bytes are the room, which holds nothing but zeros at the start and so lies where
// the program puts it (on a device, in the memory for zeroed data). Every pixel is opaque. The room and the
// picture must outlive the widgets that follow the picture. The pixels are written, and changed() is called,
// where the widgets are used: LVGL may draw the bytes at any step.

#include <crui/detail/missing.hpp>
#include <crui/state.hpp>
#include <crui/units.hpp>

#include <lvgl/lvgl.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>

namespace crui::detail {
// This header is read: see crui/detail/missing.hpp.
template <>
inline constexpr bool included<"crui/pixels.hpp"> = true;

// The display's own opaque pixels: sixteen bits (RGB565), or four bytes at a colour depth of 32.
inline constexpr bool sixteen_bits            = LV_COLOR_DEPTH == 16;
inline constexpr std::size_t bytes_of_a_pixel = sixteen_bits ? 2 : 4;

// The bytes of a row of `width` pixels: LVGL wants a row to start at a multiple of its stride alignment.
constexpr std::size_t row_bytes(int width) {
  const std::size_t plain = static_cast<std::size_t>(width) * bytes_of_a_pixel;
  return (plain + LV_DRAW_BUF_STRIDE_ALIGN - 1) / LV_DRAW_BUF_STRIDE_ALIGN * LV_DRAW_BUF_STRIDE_ALIGN;
}

constexpr lv_image_dsc_t describe(int width, int height, const std::uint8_t* data) {
  lv_image_dsc_t dsc{};
  dsc.header.magic  = LV_IMAGE_HEADER_MAGIC;
  dsc.header.cf     = sixteen_bits ? LV_COLOR_FORMAT_RGB565 : LV_COLOR_FORMAT_XRGB8888;
  dsc.header.w      = static_cast<std::uint32_t>(width) & 0xffff;
  dsc.header.h      = static_cast<std::uint32_t>(height) & 0xffff;
  dsc.header.stride = static_cast<std::uint32_t>(row_bytes(width)) & 0xffff;
  dsc.data_size     = static_cast<std::uint32_t>(row_bytes(width) * static_cast<std::size_t>(height));
  dsc.data          = data;
  return dsc;
}

// Writes one opaque pixel in the display's form: the low byte of RGB565 first, or blue, green, red and a
// byte that is not read.
constexpr void write_pixel(std::uint8_t* to, lv_color_t colour) {
  if (sixteen_bits) {
    const unsigned packed = (colour.red >> 3) << 11 | (colour.green >> 2) << 5 | colour.blue >> 3;
    to[0] = static_cast<std::uint8_t>(packed & 0xff), to[1] = static_cast<std::uint8_t>(packed >> 8);
  } else {
    to[0] = colour.blue, to[1] = colour.green, to[2] = colour.red, to[3] = 0xff;
  }
}

// The largest side of a picture that is copied: its places in 16.16 then stay within 32 bits.
inline constexpr int most_copied_pixels = 32767;

// What crui::bind(picture) hands a property: the table of the picture's state S, through a function of its own, by
// which a reader that takes a crui::pixels and no other pointer knows it (crui::collage). Small: each side of
// the picture is at most most_copied_pixels.

template <class S, bool Small>
const source_ops& pixels_ops() {
  return source_ops_of<S>();
}

}  // namespace crui::detail

namespace crui {

template <int Width, int Height>
  requires detail::pixel_size<Width, Height> && detail::included<"crui/pixels.hpp">
struct pixel_room<Width, Height> {
  alignas(LV_DRAW_BUF_ALIGN) std::uint8_t memory[detail::row_bytes(Width) * Height];
};

template <int Width, int Height>
  requires detail::pixel_size<Width, Height> && detail::included<"crui/pixels.hpp">
class pixels<Width, Height> {
 public:
  constexpr explicit pixels(pixel_room<Width, Height>& room)
      : bytes_(room.memory), description_(detail::describe(Width, Height, room.memory)), shown_(&description_) {}
  pixels(pixel_room<Width, Height>&&) = delete("the picture keeps the address of its room: declare the room first");
  pixels(const pixels&)            = delete("the widgets that follow a crui::pixels keep its address");
  pixels& operator=(const pixels&) = delete("the widgets that follow a crui::pixels keep its address");

  static constexpr int width() { return Width; }
  static constexpr int height() { return Height; }

  // Sets one pixel.
  void put(int x, int y, lv_color_t colour) pre(x >= 0 && x < Width && y >= 0 && y < Height) {
    detail::write_pixel(row(y).data() + static_cast<std::size_t>(x) * detail::bytes_of_a_pixel, colour);
  }

  // Sets every pixel.
  void fill(lv_color_t colour) {
    for (int y = 0; y < Height; ++y)
      for (int x = 0; x < Width; ++x) put(x, y, colour);
  }

  // The bytes of row `y` in the display's form, for a decoder that writes whole rows: pixel_bytes() bytes
  // for each pixel (RGB565 with the low byte first, or blue, green, red and one more byte).
  std::span<std::uint8_t> row(int y) pre(y >= 0 && y < Height) {
    return {bytes_ + static_cast<std::size_t>(y) * detail::row_bytes(Width),
            static_cast<std::size_t>(Width) * detail::bytes_of_a_pixel};
  }
  static constexpr std::size_t pixel_bytes() { return detail::bytes_of_a_pixel; }

  // All rows as one piece, for a decoder that writes the whole picture: row y begins stride() bytes after
  // row y - 1, which is more than its pixels take when LVGL wants rows to start at a multiple.
  std::span<std::uint8_t> rows() { return {bytes_, detail::row_bytes(Width) * static_cast<std::size_t>(Height)}; }
  std::span<const std::uint8_t> rows() const { return {bytes_, detail::row_bytes(Width) * static_cast<std::size_t>(Height)}; }
  static constexpr std::size_t stride() { return detail::row_bytes(Width); }

  // Says that the pixels are other ones now: every image that follows the picture draws again. A state of
  // a pointer tells its watchers at every set, also of the same address.
  void changed() { shown_.set(&description_); }

  // What crui::bind(picture) follows.
  constexpr const state<const lv_image_dsc_t*>& source() const { return shown_; }

 private:
  std::uint8_t* bytes_;
  lv_image_dsc_t description_;
  state<const lv_image_dsc_t*> shown_;
};

template <int Width, int Height>
pixels(pixel_room<Width, Height>&) -> pixels<Width, Height>;

// Binds an image's source to a picture: .src = crui::bind(tile).
template <int Width, int Height>
constexpr auto bind(const pixels<Width, Height>& picture) {
  auto bound = bind(picture.source());
  bound.ops = &detail::pixels_ops<std::remove_cvref_t<decltype(picture.source())>,
                                  Width <= detail::most_copied_pixels && Height <= detail::most_copied_pixels>;
  return bound;
}

}  // namespace crui
