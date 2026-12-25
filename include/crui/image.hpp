#pragma once

// Images: the compiler decodes a PNG file and stores its pixels in read-only memory,
// in the form the display draws fastest. The device needs no decoder and no heap.
//
//   constexpr unsigned char logo_png[] = {
//   #embed "logo.png"
//   };
//   constexpr auto logo = crui::image_file<logo_png>;
//
//   crui::image({.src = logo})
//
// A mask, which a style tints with image_recolor, is an alpha-only picture, one byte for each pixel:
//
//   constexpr auto steam = crui::mask_file<steam_png>;
//
// Its bytes are the PNG's alpha when some pixel is see-through, and otherwise the grey value of the pixel
// (0.299 red + 0.587 green + 0.114 blue), so a white shape on black works as it is. The form does not
// depend on the display's colour depth.
//
// A rule changes the colours of a picture while it is decoded (crui/color_rule.hpp):
//
//   constexpr auto dark_town = crui::image_file<town_png, crui::lightness_inverted>;
//
// The stored form of a picture follows the picture and the display (LVGL's colour depth):
//
//   every pixel opaque     the display's own pixels: RGB565, or XRGB8888 at 32 bits
//   some pixels see-through   RGB565 with an alpha plane, or ARGB8888 at 32 bits
//
// Decoding costs compile time: under a second for an icon, seconds for a picture
// of a whole screen. So a picture is at most limits.compile_time_image of the settings
// pixels (128 x 128 by default); a larger one stops the build and names the setting.

#include <crui/detail/missing.hpp>
#include <crui/color_rule.hpp>
#include <crui/config.hpp>
#include <crui/detail/settings.hpp>
#include <crui/detail/embedded.hpp>
#include <crui/detail/png_reader.hpp>
#include <crui/values.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <meta>
#include <span>
#include <vector>

namespace crui::detail {
// This header is read: see crui/detail/missing.hpp.
template <>
inline constexpr bool included<"crui/image.hpp"> = true;
}  // namespace crui::detail

namespace crui {

namespace detail {

consteval bool has_alpha(const png_reader::picture& p) {
  const std::size_t stride = p.w * p.step;
  for (std::size_t y = 0; y < p.h; ++y) {
    const unsigned char* row = p.rows + y * (stride + 1) + 1;
    for (std::size_t x = 0; x < p.w; ++x)
      if (png_reader::pixel(p, row + x * p.step).a != 255) return true;
  }
  return false;
}

// What LVGL is told about stored pixels, and how many bytes they take.
struct image_layout {
  lv_color_format_t format;
  std::uint32_t stride;  // bytes in a row of the first plane
  std::size_t size;      // bytes of all planes
};

// The bytes of a row of `row` bytes, when rows start at a multiple of `align`.
consteval std::uint32_t aligned(std::uint32_t row, std::uint32_t align) { return (row + align - 1) / align * align; }

// The depth that stands for a mask in the functions below: one byte for each pixel, whatever the display.
// No display has it (LVGL's depths are 1, 8, 16, 24 and 32), so a picture for a display of 8 bits is
// never stored as a mask.
inline constexpr int mask_depth = -1;

// How a picture is stored: sixteen bits for each pixel, or thirty-two, with an alpha plane
// (RGB565A8) or an alpha byte (ARGB8888) when some pixel is see-through.
consteval image_layout layout_for(std::uint32_t w, std::uint32_t h, bool alpha, int depth, std::uint32_t align) {
  if (depth == mask_depth) return {LV_COLOR_FORMAT_A8, w, static_cast<std::size_t>(w) * h};
  if (depth != 16) {
    const std::uint32_t stride = aligned(w * 4, align);
    return {alpha ? LV_COLOR_FORMAT_ARGB8888 : LV_COLOR_FORMAT_XRGB8888, stride, static_cast<std::size_t>(stride) * h};
  }
  const std::uint32_t stride = alpha ? w * 2 : aligned(w * 2, align);
  return {alpha ? LV_COLOR_FORMAT_RGB565A8 : LV_COLOR_FORMAT_RGB565, stride,
          static_cast<std::size_t>(stride) * h + (alpha ? static_cast<std::size_t>(w) * h : 0)};
}

// Sixteen bits for each pixel, the low byte first. With `alpha`, a byte of alpha for
// each pixel follows the colours, and rows have no padding: LVGL asks none of that form.
consteval void write_rgb565(const png_reader::picture& p, bool alpha, std::uint32_t stride, std::uint8_t* out) {
  const std::size_t from = p.w * p.step;
  std::uint8_t* mask = out + static_cast<std::size_t>(stride) * p.h;
  for (std::size_t y = 0; y < p.h; ++y) {
    const unsigned char* at = p.rows + y * (from + 1) + 1;
    std::uint8_t* colour = out + y * stride;
    for (std::size_t x = 0; x < p.w; ++x, at += p.step) {
      const auto c = png_reader::pixel(p, at);
      const unsigned v = (c.r >> 3) << 11 | (c.g >> 2) << 5 | c.b >> 3;
      *colour++ = static_cast<std::uint8_t>(v), *colour++ = static_cast<std::uint8_t>(v >> 8);
      if (alpha) *mask++ = c.a;
    }
  }
}

// One byte for each pixel: its alpha when the picture has a see-through pixel, otherwise its grey value
// (Rec. 601 luma in integers: 77, 150 and 29 are 0.299, 0.587 and 0.114 of 256).
consteval void write_a8(const png_reader::picture& p, std::uint8_t* out) {
  const bool from_alpha = has_alpha(p);
  const std::size_t from = p.w * p.step;
  for (std::size_t y = 0; y < p.h; ++y) {
    const unsigned char* at = p.rows + y * (from + 1) + 1;
    for (std::size_t x = 0; x < p.w; ++x, at += p.step) {
      const auto c = png_reader::pixel(p, at);
      *out++ = from_alpha ? c.a : static_cast<std::uint8_t>((77u * c.r + 150u * c.g + 29u * c.b) >> 8);
    }
  }
}

// Four bytes for each pixel: blue, green, red, then alpha.
consteval void write_argb8888(const png_reader::picture& p, std::uint32_t stride, std::uint8_t* out) {
  const std::size_t from = p.w * p.step;
  for (std::size_t y = 0; y < p.h; ++y) {
    const unsigned char* at = p.rows + y * (from + 1) + 1;
    std::uint8_t* to = out + y * stride;
    for (std::size_t x = 0; x < p.w; ++x, at += p.step) {
      const auto c = png_reader::pixel(p, at);
      *to++ = c.b, *to++ = c.g, *to++ = c.r, *to++ = c.a;
    }
  }
}

// A PNG file, as a template argument: the address of its bytes, which is a short name. A symbol made
// from the pixels would be as long as they are, and Apple's linker stops at a million characters.
struct png_source {
  const unsigned char* data;
  std::size_t size;
};

consteval png_reader::bytes bytes_of(png_source file) { return {file.data, file.size}; }

// The rows of the picture with their filters undone, filled through a pointer.
// A call with constant arguments inside a template runs twice in GCC 16.2, so each step
// below takes its arguments as parameters of a function, and the variable templates only call.
template <std::size_t Size>
consteval std::array<unsigned char, Size> rows_of(png_source file) {
  std::array<unsigned char, Size> out{};
  png_reader::decode(bytes_of(file), out.data());
  return out;
}

// In a constant evaluation of its own and as a named variable: the layout and the pixels read it,
// so the file is decoded once.
template <png_source File>
inline constexpr std::array<unsigned char, png_reader::rows_size(bytes_of(File))> decoded_rows =
    rows_of<png_reader::rows_size(bytes_of(File))>(File);

consteval image_layout layout_of(png_source file, const unsigned char* rows, int depth, std::uint32_t align) {
  const auto p = png_reader::picture_from(bytes_of(file), rows);
  return layout_for(p.w, p.h, has_alpha(p), depth, align);
}

template <png_source File, int Depth, std::uint32_t Align>
inline constexpr image_layout layout = layout_of(File, decoded_rows<File>.data(), Depth, Align);

// The stored pixels, written through a pointer into an array of their own.
template <std::size_t Size>
consteval std::array<std::uint8_t, Size> stored_from(const png_reader::picture& p, image_layout form, int depth) {
  std::array<std::uint8_t, Size> out{};
  if (depth == mask_depth)
    write_a8(p, out.data());
  else if (depth == 16)
    write_rgb565(p, form.format == LV_COLOR_FORMAT_RGB565A8, form.stride, out.data());
  else
    write_argb8888(p, form.stride, out.data());
  return out;
}

template <std::size_t Size>
consteval std::array<std::uint8_t, Size> pixels_of(png_source file, const unsigned char* rows, image_layout form,
                                                   int depth) {
  return stored_from<Size>(png_reader::picture_from(bytes_of(file), rows), form, depth);
}

// Aligned as LVGL wants the data of a draw buffer: it reads RGB565 pixels as 16-bit words, and an
// RGB565A8 picture of an odd number of pixels has an odd size, so the next one would start at an
// odd address. tests/image.cpp checks the alignment.
template <png_source File, int Depth, std::uint32_t Align, std::size_t Size>
alignas(LV_DRAW_BUF_ALIGN) inline constexpr std::array<std::uint8_t, Size> stored_pixels =
    pixels_of<Size>(File, decoded_rows<File>.data(), layout<File, Depth, Align>, Depth);

template <png_source File, int Depth, std::uint32_t Align, std::size_t Size>
inline constexpr const std::uint8_t* stored_data = stored_pixels<File, Depth, Align, Size>.data();

consteval const std::uint8_t* stored_pixels_of(png_source file, int depth, std::uint32_t align, std::size_t size) {
  using std::meta::reflect_constant;
  return std::meta::extract<const std::uint8_t*>(std::meta::substitute(
      ^^stored_data, {reflect_constant(file), reflect_constant(depth), reflect_constant(align), reflect_constant(size)}));
}

consteval image_layout stored_layout(png_source file, int depth, std::uint32_t align) {
  using std::meta::reflect_constant;
  return std::meta::extract<image_layout>(std::meta::substitute(
      ^^layout, {reflect_constant(file), reflect_constant(depth), reflect_constant(align)}));
}

// LVGL keeps the width, the height and the bytes of a row in 16 bits each.
consteval void check_size(std::uint32_t w, std::uint32_t h, std::uint32_t stride, std::size_t most) {
  if (w > 0xffff || h > 0xffff || stride > 0xffff)
    fail("crui: this picture is " + decimal(w) + " x " + decimal(h) + " pixels, with rows of " + decimal(stride) +
         " bytes. LVGL holds a picture of at most 65535 pixels each way, and rows of at most 65535 bytes.");
  if (static_cast<std::size_t>(w) * h > most)
    fail("crui: this picture is " + decimal(w) + " x " + decimal(h) + " pixels, and the compiler decodes at most " + decimal(most) +
         " (a large picture makes the build slow). To allow it, raise limits.compile_time_image in the settings.");
}

// The description of the picture of `file`, without its pixels. `depth` is the display's colour depth, `most`
// the largest picture the project allows, and `align` what LVGL wants the bytes of a row to be a multiple of.
consteval lv_image_dsc_t described(png_reader::bytes file, int depth, std::size_t most, std::uint32_t align) {
  const std::uint32_t w = png_reader::width_of(file), h = png_reader::height_of(file);
  check_size(w, h, layout_for(w, h, false, depth, align).stride, most);  // a stride with alpha is never wider
  const image_layout form = stored_layout({file.data(), file.size()}, depth, align);
  lv_image_dsc_t dsc{};
  dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
  dsc.header.cf = static_cast<std::uint32_t>(form.format) & 0xff;
  dsc.header.w = w & 0xffff, dsc.header.h = h & 0xffff;
  dsc.header.stride = form.stride & 0xffff;
  dsc.data_size = static_cast<std::uint32_t>(form.size);
  return dsc;
}

// The picture of the PNG file `file` as a constant LVGL image.
consteval const lv_image_dsc_t* make_image(png_reader::bytes file, int depth, std::size_t most,
                                           std::uint32_t align = LV_DRAW_BUF_STRIDE_ALIGN) {
  lv_image_dsc_t dsc = described(file, depth, most, align);
  dsc.data = stored_pixels_of({file.data(), file.size()}, depth, align, dsc.data_size);
  return std::define_static_array(std::vector{dsc}).data();
}

// ---- a rule for the colours -------------------------------------------------------------

inline constexpr int rgba_colour = 6;  // the colour type of a PNG with red, green, blue and alpha

// The picture as rows of red, green, blue and alpha, each colour as `rule` has it. The rule gets the colour of
// the file, before a display of sixteen bits rounds it. A picture is mostly runs of one colour, so the colour
// before is remembered.
template <std::size_t Size>
consteval std::array<unsigned char, Size> rows_by(const png_reader::picture& p, color_rule rule) {
  std::array<unsigned char, Size> out{};
  unsigned char* to = out.data();
  png_reader::rgba before{};
  lv_color_t made = rule({});
  for (std::size_t y = 0; y < p.h; ++y) {
    const unsigned char* at = p.rows + y * (p.w * p.step + 1) + 1;
    ++to;  // the byte of the row's filter
    for (std::size_t x = 0; x < p.w; ++x, at += p.step) {
      const auto c = png_reader::pixel(p, at);
      if (c.r != before.r || c.g != before.g || c.b != before.b)
        made = rule({.blue = c.b, .green = c.g, .red = c.r}), before = c;
      *to++ = made.red, *to++ = made.green, *to++ = made.blue, *to++ = c.a;
    }
  }
  return out;
}

consteval std::size_t rgba_rows_size(png_reader::bytes file) {
  return (static_cast<std::size_t>(png_reader::width_of(file)) * png_reader::pixel_steps[rgba_colour] + 1) *
         png_reader::height_of(file);
}

// The file is decoded once for all rules, and the symbols are named by the file and the rule.
template <png_source File, color_rule Rule>
inline constexpr std::array<unsigned char, rgba_rows_size(bytes_of(File))> ruled_rows =
    rows_by<rgba_rows_size(bytes_of(File))>(png_reader::picture_from(bytes_of(File), decoded_rows<File>.data()), Rule);

template <std::size_t Size>
consteval std::array<std::uint8_t, Size> pixels_by(png_source file, const unsigned char* rows, image_layout form, int depth) {
  const png_reader::picture p{.w = png_reader::width_of(bytes_of(file)), .h = png_reader::height_of(bytes_of(file)),
                              .colour = rgba_colour, .step = png_reader::pixel_steps[rgba_colour], .rows = rows,
                              .palette = {}, .transparency = {}};
  return stored_from<Size>(p, form, depth);
}

template <png_source File, int Depth, std::uint32_t Align, std::size_t Size, color_rule Rule>
alignas(LV_DRAW_BUF_ALIGN) inline constexpr std::array<std::uint8_t, Size> ruled_pixels =
    pixels_by<Size>(File, ruled_rows<File, Rule>.data(), layout<File, Depth, Align>, Depth);

template <png_source File, int Depth, std::uint32_t Align, std::size_t Size, color_rule Rule>
inline constexpr const std::uint8_t* ruled_data = ruled_pixels<File, Depth, Align, Size, Rule>.data();

// The picture of `file` with each colour as `rule` has it.
consteval const lv_image_dsc_t* make_image_by(png_reader::bytes file, color_rule rule, int depth, std::size_t most,
                                              std::uint32_t align = LV_DRAW_BUF_STRIDE_ALIGN) {
  using std::meta::reflect_constant;
  lv_image_dsc_t dsc = described(file, depth, most, align);
  dsc.data = std::meta::extract<const std::uint8_t*>(std::meta::substitute(
      ^^ruled_data, {reflect_constant(png_source{file.data(), file.size()}), reflect_constant(depth), reflect_constant(align),
                     reflect_constant(std::size_t{dsc.data_size}), reflect_constant(rule)}));
  return std::define_static_array(std::vector{dsc}).data();
}

// O only delays reading the project's setting until an image is made.
template <const auto& File, class O = override>
inline constexpr const lv_image_dsc_t* image_of = make_image(File, LV_COLOR_DEPTH, detail::project<O>.limits.compile_time_image.value);

template <const auto& File, color_rule Rule, class O = override>
inline constexpr const lv_image_dsc_t* image_by =
    make_image_by(File, Rule, LV_COLOR_DEPTH, detail::project<O>.limits.compile_time_image.value);

// The mask of the PNG file: the same limit, and the same decoding, with one byte for each pixel.
template <const auto& File, class O = override>
inline constexpr const lv_image_dsc_t* mask_of = make_image(File, mask_depth, detail::project<O>.limits.compile_time_image.value);

}  // namespace detail

// The picture of the embedded PNG file `File`, decoded by the compiler: what an
// image widget takes as its `.src`.
template <const auto& File>
  requires detail::embedded_bytes<decltype(File)> && detail::included<"crui/image.hpp">
inline constexpr const lv_image_dsc_t* image_file<File> = detail::image_of<File>;

// The same with each colour as a rule has it, such as crui::lightness_inverted. The transparency stays.
template <const auto& File, color_rule Rule>
  requires detail::embedded_bytes<decltype(File)> && detail::included<"crui/image.hpp">
inline constexpr const lv_image_dsc_t* image_file<File, Rule> = detail::image_by<File, Rule>;

// The alpha-only picture of the embedded PNG file `File`, for a style to tint with image_recolor:
// the alpha of the file when some pixel is see-through, otherwise the grey value of each pixel.
template <const auto& File>
  requires detail::embedded_bytes<decltype(File)> && detail::included<"crui/image.hpp">
inline constexpr const lv_image_dsc_t* mask_file<File> = detail::mask_of<File>;

// A picture that is decoded in a file of its own. Every file that shows it names it, and only that
// file pays for the decoding (docs/images.md, "Pictures of a program in several files"):
//
//   crui::image({.src = crui::image_of<"espresso-72">})
//
// The picture is an object that one file defines, from a picture or a mask that it decodes:
//
//   template <>
//   const crui::decoded_image crui::image_object<"espresso-72"> = *crui::image_file<espresso_png>;
//
// The object is the description of the picture; its pixels stay in the defining file. A file that
// names a picture and defines none decodes nothing: the address of an object is a constant. No
// token names a picture, so the name is checked by the build, which stops before the link when a
// picture that a file names has no defining file (cmake/check_fonts.cmake).
using decoded_image = lv_image_dsc_t;

template <detail::fixed Name>
extern const decoded_image image_object;

template <detail::fixed Name>
  requires detail::included<"crui/image.hpp">
inline constexpr const lv_image_dsc_t* image_of<Name> = &image_object<Name>;

}  // namespace crui
