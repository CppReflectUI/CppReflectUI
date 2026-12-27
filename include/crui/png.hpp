#pragma once

// A widget, or a whole screen, as a PNG picture, without a display to look at.
// Hosted: it allocates, and write_png writes a file.
//
//   auto file = crui::write_png(crui::screen_active(), "screen.png");   // std::expected
//   auto once = crui::write_new_png(crui::screen_active(), "screen.png");  // never replaces a file
//   auto bytes = crui::encode_png(crui::screen_active());               // the file in memory
//   auto shown = crui::write_png(frame, "shown.png");                   // what a display drew into a frame
//
// A frame's picture is what the display last showed. Making it draws nothing and takes nothing from
// LVGL's heap, so a test may take one at any moment without changing what it tests.
//
// LVGL must be built with LV_USE_SNAPSHOT. The picture is 8-bit RGBA, drawn by
// lv_snapshot_take: what the widget and its children look like now, whether or
// not a display has shown them yet. The PNG is written by crui/detail/png.hpp,
// because LVGL's public API reads PNG files but does not write them.

#include <crui/detail/png.hpp>
#include <crui/detail/settings.hpp>
#include <crui/display.hpp>
#include <crui/view.hpp>

#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <expected>
#include <span>
#include <vector>

namespace crui {

enum class png_error {
  no_picture,    // LVGL could not draw the widget: it has no size, or memory ran out
  cannot_write,  // the file could not be opened or written
  file_exists,   // write_new_png: there is a file, or a link, of that name already
};

// The widget `what` and its children as the bytes of a PNG file.
// O only delays reading the project's settings until the function is used.
template <class O = override>
std::expected<std::vector<std::uint8_t>, png_error> encode_png(obj what)
  pre(what.raw() != nullptr)
{
  detail::require<^^allow_settings::allocation, O, "crui::encode_png", " The bytes of the file are a std::vector.">();
  lv_draw_buf_t* picture = lv_snapshot_take(what.raw(), LV_COLOR_FORMAT_ARGB8888);
  if (picture == nullptr) return std::unexpected(png_error::no_picture);
  auto file = detail::png::encode(picture->data, picture->header.w, picture->header.h,
                                  picture->header.stride);
  lv_draw_buf_destroy(picture);
  return file;
}

namespace detail {

// Why a file could not be opened for writing.
inline png_error open_error(int error) {
  return error == EEXIST ? png_error::file_exists : png_error::cannot_write;
}

// Draws `what` and writes it to `path`, opened with the fopen mode `mode`.
template <class O>
std::expected<void, png_error> write_png_file(obj what, const char* path, const char* mode) {
  require<^^allow_settings::files, O, "crui::write_png">();
  const auto file = encode_png<O>(what);
  if (!file) return std::unexpected(file.error());
  errno = 0;
  std::FILE* out = std::fopen(path, mode);
  if (out == nullptr) return std::unexpected(open_error(errno));
  const bool written = std::fwrite(file->data(), 1, file->size(), out) == file->size();
  const bool closed = std::fclose(out) == 0;
  if (!written || !closed) return std::unexpected(png_error::cannot_write);
  return {};
}

}  // namespace detail

namespace detail {

// A channel of `bits` bits as one of eight: the largest value stays the largest.
constexpr std::uint8_t eight_bits(unsigned value, unsigned bits) {
  constexpr unsigned most = 255;
  const unsigned full     = (1U << bits) - 1U;
  return static_cast<std::uint8_t>((value * most + full / 2U) / full);
}

// A pixel of RGB565, low byte first, as blue, green, red.
inline void from_rgb565(const std::byte* in, std::uint8_t* out) {
  constexpr unsigned red_bits = 5, green_bits = 6, blue_bits = 5;
  const unsigned packed = std::to_integer<unsigned>(in[0]) | std::to_integer<unsigned>(in[1]) << 8U;
  out[0] = eight_bits(packed & ((1U << blue_bits) - 1U), blue_bits);
  out[1] = eight_bits(packed >> blue_bits & ((1U << green_bits) - 1U), green_bits);
  out[2] = eight_bits(packed >> (blue_bits + green_bits), red_bits);
}

// A pixel of three or four bytes, which LVGL keeps as blue, green, red.
inline void from_bytes(const std::byte* in, std::uint8_t* out) {
  for (std::size_t i = 0; i < 3; ++i) out[i] = std::to_integer<std::uint8_t>(in[i]);
}

// The lines of a frame in LVGL's own color format as a PNG file. What a display has drawn is opaque.
inline std::vector<std::uint8_t> frame_png(std::span<const std::byte> lines, std::uint32_t width,
                                           std::uint32_t height, std::size_t stride)
  pre(lines.size() >= stride * height)
{
  constexpr std::size_t out_pixel = 4, opaque = 255, rgb565_bytes = 2;
  const std::size_t pixel = lv_color_format_get_size(LV_COLOR_FORMAT_NATIVE);
  const auto one = pixel == rgb565_bytes ? &from_rgb565 : &from_bytes;
  std::vector<std::uint8_t> wide(std::size_t{width} * height * out_pixel, static_cast<std::uint8_t>(opaque));
  for (std::uint32_t y = 0; y < height; ++y)
    for (std::uint32_t x = 0; x < width; ++x)
      one(lines.data() + stride * y + pixel * x, wide.data() + (std::size_t{width} * y + x) * out_pixel);
  return png::encode(wide.data(), width, height, std::size_t{width} * out_pixel);
}

// Writes the bytes of a file at `path`.
inline std::expected<void, png_error> write_bytes(std::span<const std::uint8_t> file, const char* path) {
  errno = 0;
  std::FILE* out = std::fopen(path, "wb");
  if (out == nullptr) return std::unexpected(open_error(errno));
  const bool written = std::fwrite(file.data(), 1, file.size(), out) == file.size();
  const bool closed  = std::fclose(out) == 0;
  if (!written || !closed) return std::unexpected(png_error::cannot_write);
  return {};
}

}  // namespace detail

// What a display drew into `shown`, as the bytes of a PNG file: the picture the display showed last.
// It draws nothing and takes nothing from LVGL's heap. While a display slides its pages as pictures
// (display.slide_with) it draws nothing into its frame, so the frame then holds the screen before the slide.
// O only delays reading the project's settings.
template <std::int32_t Width, std::int32_t Height, class O = override>
std::vector<std::uint8_t> encode_png(const frame<Width, Height>& shown) {
  detail::require<^^allow_settings::allocation, O, "crui::encode_png", " The bytes of the file are a std::vector.">();
  return detail::frame_png(shown.bytes(), static_cast<std::uint32_t>(Width), static_cast<std::uint32_t>(Height),
                           frame<Width, Height>::stride);
}

// Writes what a display drew into `shown` to a PNG file at `path`. A file that is there already is replaced.
template <std::int32_t Width, std::int32_t Height, class O = override>
std::expected<void, png_error> write_png(const frame<Width, Height>& shown, const char* path)
  pre(path != nullptr)
{
  detail::require<^^allow_settings::files, O, "crui::write_png">();
  return detail::write_bytes(encode_png<Width, Height, O>(shown), path);
}

// Writes the widget `what` and its children to a PNG file at `path`. A file that
// is there already is replaced.
template <class O = override>
std::expected<void, png_error> write_png(obj what, const char* path)
  pre(what.raw() != nullptr)
  pre(path != nullptr)
{
  return detail::write_png_file<O>(what, path, "wb");
}

// The same, for a name that comes from outside: it only ever makes a new file.
// If `path` names a file or a symbolic link, nothing is written (fopen mode "x").
template <class O = override>
std::expected<void, png_error> write_new_png(obj what, const char* path)
  pre(what.raw() != nullptr)
  pre(path != nullptr)
{
  return detail::write_png_file<O>(what, path, "wbx");
}

}  // namespace crui
