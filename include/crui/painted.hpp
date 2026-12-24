#pragma once

// A part of the screen whose pixels the program computes as LVGL draws it: a map that turns, a plot, a
// camera's picture sized to fit. crui::painted is a child that paints the widget holding it, over the
// widget's background and under its other children, so what lies on top is ordinary widgets:
//
//   void draw_sheet(crui::painted_line& line, crui::length pan, crui::angle heading) {
//     crui::copy_turned(line, tile, {.at = {233 + pan.raw(), 233}, .pivot = {128, 128}, .turn = heading});
//   }
//
//   crui::group({.size = {466 * px, 466 * px}},
//     crui::painted(&draw_sheet, pan_x, heading),
//     crui::label({.text = "Old Town"}))
//
// The function is called once for each line of pixels that LVGL draws, with the values the named states
// hold then, and a change of one of them draws the widget again. It may be called for a line more than
// once and in any order, so it changes nothing. Nothing is allocated, and no picture of the widget is
// kept: the pixels go straight into what LVGL draws.
//
// The painted area is the widget's whole rectangle, its border included; rounded corners do not cut it.

#include <crui/computed.hpp>
#include <crui/detail/missing.hpp>
#include <crui/display.hpp>
#include <crui/pixels.hpp>
#include <crui/tree.hpp>
#include <crui/units.hpp>

#include <lvgl/lvgl.h>

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <meta>
#include <optional>
#include <tuple>
#include <type_traits>
#include <utility>

namespace crui::detail {
// This header is read: see crui/detail/missing.hpp.
template <>
inline constexpr bool included<"crui/painted.hpp"> = true;

// The forms of pixels that LVGL draws in and that a line writes. LVGL draws a display of swapped RGB565
// in bands of that form, a snapshot and a layer with see-through parts in other ones.
enum class line_form : std::uint8_t { rgb565, rgb565_swapped, rgb888, xrgb8888, argb8888 };

constexpr std::optional<line_form> line_form_of(lv_color_format_t format) {
  switch (format) {
    case LV_COLOR_FORMAT_RGB565: return line_form::rgb565;
    case LV_COLOR_FORMAT_RGB565_SWAPPED: return line_form::rgb565_swapped;
    case LV_COLOR_FORMAT_RGB888: return line_form::rgb888;
    case LV_COLOR_FORMAT_XRGB8888: return line_form::xrgb8888;
    case LV_COLOR_FORMAT_ARGB8888: return line_form::argb8888;
    default: return std::nullopt;
  }
}

constexpr std::size_t bytes_of(line_form form) {
  switch (form) {
    case line_form::rgb565:
    case line_form::rgb565_swapped: return 2;
    case line_form::rgb888: return 3;
    default: return 4;
  }
}

constexpr unsigned packed565(lv_color_t c) {
  return static_cast<unsigned>((c.red >> 3) << 11 | (c.green >> 2) << 5 | c.blue >> 3);
}

// An opaque colour of five, six or five bits widened as LVGL's drawing of a picture widens it, rounded to the
// nearest of the 256 steps, so that a copy and an image are the same pixels.
inline constexpr unsigned widen5 = 2106;  // LVGL's factors, in 256ths: 255 / 31 and 255 / 63
inline constexpr unsigned widen6 = 1037;
constexpr lv_color_t widened565(unsigned p) {
  const unsigned r = p >> 11 & 0x1fU, g = p >> 5 & 0x3fU, b = p & 0x1fU;
  lv_color_t c{};
  c.red   = static_cast<std::uint8_t>(r * widen5 >> 8);
  c.green = static_cast<std::uint8_t>(g * widen6 >> 8);
  c.blue  = static_cast<std::uint8_t>(b * widen5 >> 8);
  return c;
}

template <line_form Form>
inline void store(std::uint8_t* to, lv_color_t c) {
  if constexpr (Form == line_form::rgb565 || Form == line_form::rgb565_swapped) {
    const unsigned p = packed565(c);
    const unsigned low = p & 0xffU, high = p >> 8;
    to[0] = static_cast<std::uint8_t>(Form == line_form::rgb565 ? low : high);
    to[1] = static_cast<std::uint8_t>(Form == line_form::rgb565 ? high : low);
  } else {
    to[0] = c.blue, to[1] = c.green, to[2] = c.red;
    if constexpr (Form != line_form::rgb888) to[3] = 0xff;
  }
}

// One pixel of two bytes, loaded or stored as it is. The builtin, and never std::memcpy: ESP-IDF builds
// with -fno-builtin-memcpy, so that there a copy of two bytes is a call, and two for each pixel took 90 ms a
// frame of a 466 x 466 face.
inline void copy_two(void* to, const void* from) { __builtin_memcpy(to, from, 2); }

// Writes the pixel of a picture (in the display's form) in the form of the line.
template <line_form Form>
inline void store_pixel(std::uint8_t* to, const std::uint8_t* from) {
  if constexpr (sixteen_bits && Form == line_form::rgb565) {
    copy_two(to, from);
  } else if constexpr (sixteen_bits && Form == line_form::rgb565_swapped) {
    std::uint16_t pixel;
    if constexpr (LV_DRAW_BUF_ALIGN % 2 == 0) to = std::assume_aligned<2>(to), from = std::assume_aligned<2>(from);
    copy_two(&pixel, from);
    pixel = std::byteswap(pixel);
    copy_two(to, &pixel);
  } else if constexpr (sixteen_bits) {
    store<Form>(to, widened565(static_cast<unsigned>(from[0] | from[1] << 8)));
  } else {
    lv_color_t c{};
    c.blue = from[0], c.green = from[1], c.red = from[2];
    store<Form>(to, c);
  }
}

// Calls `f` with the form as a constant, so that a run of pixels is written by a loop of its own.
template <class F>
inline void with_form(line_form form, F f) {
  switch (form) {
    case line_form::rgb565: return f(std::integral_constant<line_form, line_form::rgb565>{});
    case line_form::rgb565_swapped: return f(std::integral_constant<line_form, line_form::rgb565_swapped>{});
    case line_form::rgb888: return f(std::integral_constant<line_form, line_form::rgb888>{});
    case line_form::xrgb8888: return f(std::integral_constant<line_form, line_form::xrgb8888>{});
    case line_form::argb8888: return f(std::integral_constant<line_form, line_form::argb8888>{});
  }
}

struct line_access;

}  // namespace crui::detail

namespace crui {

// One line of the pixels being painted: the columns left() to right() - 1 of line y() of the widget,
// whose size is width() by height(). LVGL draws a part of the widget at a time, so a line is often not
// the whole width. A column outside it cannot be written.
class painted_line {
 public:
  painted_line(const painted_line&) = delete("a painted line is only good while the function it was given to runs");
  painted_line& operator=(const painted_line&) = delete("a painted line is only good while the function it was given to runs");

  int y() const { return y_; }
  int left() const { return left_; }
  int right() const { return right_; }
  int width() const { return width_; }
  int height() const { return height_; }

  // Sets the pixel of column x.
  void put(int x, lv_color_t colour) pre(x >= left() && x < right()) {
    detail::with_form(form_, [&](auto form) { detail::store<form()>(at(x), colour); });
  }

  // Sets every pixel of the line.
  void fill(lv_color_t colour) {
    detail::with_form(form_, [&](auto form) {
      for (int x = left_; x < right_; ++x) detail::store<form()>(at(x), colour);
    });
  }

 private:
  friend struct detail::line_access;
  painted_line(std::uint8_t* first, detail::line_form form, int y, int left, int right, int width, int height)
      : first_(first), form_(form), y_(y), left_(left), right_(right), width_(width), height_(height) {}

  std::uint8_t* at(int x) const { return first_ + static_cast<std::size_t>(x - left_) * detail::bytes_of(form_); }

  std::uint8_t* first_;  // the pixel of column left_
  detail::line_form form_;
  int y_;
  int left_;
  int right_;
  int width_;
  int height_;
};

// Where a picture lies on a painted widget: its pixel `pivot` at the widget's place `at`, sized by
// `scale` and turned clockwise by `turn` about that place, in tenths of a degree so that a twist turns
// smoothly. With `repeat` the picture goes on in every direction, a pixel `width` further being the same
// pixel again: a ground of squares.
struct placement {
  point at{};
  point pivot{};
  crui::scale scale{};
  crui::decidegrees turn{};
  bool repeat = false;
};

}  // namespace crui

namespace crui::detail {

struct line_access {
  static painted_line make(std::uint8_t* first, line_form form, int y, int left, int right, int width, int height) {
    return {first, form, y, left, right, width, height};
  }
  static std::uint8_t* at(const painted_line& line, int x) { return line.at(x); }
  static line_form form(const painted_line& line) { return line.form_; }
};

// 1 in the 16.16 numbers in which a picture is walked.
inline constexpr std::int32_t whole_step = 1 << 16;

// The sine of a whole number of degrees in those numbers, exactly 1 and -1 where it is.
inline std::int32_t sine_of_degrees(std::int32_t degrees) {
  const std::int32_t s = lv_trigo_sin(static_cast<std::int16_t>(degrees % 360));
  if (s >= LV_TRIGO_SIN_MAX - 1) return whole_step;
  if (s <= 1 - LV_TRIGO_SIN_MAX) return -whole_step;
  return s * (whole_step >> LV_TRIGO_SHIFT);
}

inline constexpr std::int32_t tenths_in_a_degree = 10;
inline constexpr std::int32_t tenths_in_a_turn = 360 * tenths_in_a_degree;

// The sine of a number of tenths of a degree, between the sines of the two whole degrees around it.
inline std::int32_t sine_of(std::int32_t tenths) {
  const std::int32_t at = ((tenths % tenths_in_a_turn) + tenths_in_a_turn) % tenths_in_a_turn;
  const std::int32_t degree = at / tenths_in_a_degree, part = at % tenths_in_a_degree;
  const std::int32_t from = sine_of_degrees(degree);
  return from + (sine_of_degrees(degree + 1) - from) * part / tenths_in_a_degree;
}

constexpr std::int64_t floor_div(std::int64_t a, std::int64_t b) { return a / b - (a % b != 0 && (a % b < 0) != (b < 0)); }
constexpr std::int64_t ceil_div(std::int64_t a, std::int64_t b) { return -floor_div(-a, b); }

// The steps k of [first, last) for which 0 <= start + k * step < limit.
struct steps_inside {
  std::int64_t first = 0;
  std::int64_t last = 0;
};

constexpr steps_inside within(steps_inside r, std::int64_t start, std::int64_t step, std::int64_t limit) {
  if (step == 0) return start >= 0 && start < limit ? r : steps_inside{};
  // The first k that is inside and the first that is past: a step downwards enters at the limit and leaves at 0.
  const std::int64_t from = step > 0 ? ceil_div(-start, step) : ceil_div(start - (limit - 1), -step);
  const std::int64_t to = step > 0 ? ceil_div(limit - start, step) : floor_div(start, -step) + 1;
  return {std::max(r.first, from), std::min(r.last, to)};
}

// Where a line walks over a picture: the place of its first pixel and the step to the next one, in 16.16.
struct walk_of_line {
  std::int64_t u, v, du, dv;
};

// The place in the picture of the middle of the line's first pixel, and the step per column: the
// widget's place turned back and sized back about `where.at`.
inline walk_of_line walked(const painted_line& line, const placement& where) {
  const std::int64_t cos = sine_of(where.turn.tenths + 90 * tenths_in_a_degree);
  const std::int64_t sin = sine_of(where.turn.tenths);
  const std::int64_t size = where.scale.count;
  // Twice the way from `at` to the middle of the pixel, so that it is a whole number.
  const std::int64_t dx = 2 * (std::int64_t{line.left()} - where.at.x) + 1;
  const std::int64_t dy = 2 * (std::int64_t{line.y()} - where.at.y) + 1;
  // A 64-bit division is a call of hundreds of cycles on a small core: a picture at its own size needs
  // none, and a step fits 32 bits.
  const auto halved = [size](std::int64_t twice) {
    return size == LV_SCALE_NONE ? twice >> 1 : floor_div(twice * LV_SCALE_NONE, 2 * size);
  };
  const auto step = [&](std::int64_t by) {
    return static_cast<std::int32_t>(by) * LV_SCALE_NONE / where.scale.count;
  };
  return {halved(cos * dx + sin * dy) + std::int64_t{where.pivot.x} * whole_step,
          halved(cos * dy - sin * dx) + std::int64_t{where.pivot.y} * whole_step, step(cos), step(-sin)};
}

// Whether no pixel of the line's row can lie over the picture, told by multiplications alone: of many
// pictures side by side a line crosses few.
inline bool passes_by(const painted_line& line, int width, int height, const placement& where) {
  const std::int64_t cos = sine_of(where.turn.tenths + 90 * tenths_in_a_degree);
  const std::int64_t sin = sine_of(where.turn.tenths);
  const std::int64_t left = -std::int64_t{where.pivot.x}, right = width - std::int64_t{where.pivot.x};
  const std::int64_t top = -std::int64_t{where.pivot.y}, bottom = height - std::int64_t{where.pivot.y};
  // How far down from `at` the turned picture reaches, at its own size, in 16.16.
  const std::int64_t highest = std::min(sin * left, sin * right) + std::min(cos * top, cos * bottom);
  const std::int64_t lowest = std::max(sin * left, sin * right) + std::max(cos * top, cos * bottom);
  const std::int64_t down = std::int64_t{line.y()} - where.at.y;
  constexpr std::int64_t row = std::int64_t{whole_step} * LV_SCALE_NONE;  // one row, in those numbers
  return (down + 2) * row <= highest * where.scale.count || (down - 1) * row >= lowest * where.scale.count;
}

// The pixels of a picture: `rows` begin `stride` bytes apart.
struct source_pixels {
  const std::uint8_t* rows;
  std::size_t stride;
  int width;
  int height;
};

// A place or a step of a picture that repeats, brought to its first copy: 0 up to `span`.
constexpr std::int64_t wrapped(std::int64_t at, std::int64_t span) { return (at % span + span) % span; }

// The pixel at column `u` and row `v`, both in 16.16.
inline const std::uint8_t* pixel_at(source_pixels from, std::uint32_t u, std::uint32_t v) {
  return from.rows + static_cast<std::size_t>(v >> 16) * from.stride +
         static_cast<std::size_t>(u >> 16) * bytes_of_a_pixel;
}

template <line_form Form>
inline void copy_run(std::uint8_t* to, const source_pixels from, const walk_of_line& w, std::int64_t count) {
  constexpr std::size_t step = bytes_of(Form);
  // Every place of the run lies in the picture, so 32 bits hold it, also for a step backwards.
  std::uint32_t u = static_cast<std::uint32_t>(w.u), v = static_cast<std::uint32_t>(w.v);
  const auto du = static_cast<std::uint32_t>(w.du), dv = static_cast<std::uint32_t>(w.dv);
  for (auto k = static_cast<std::int32_t>(count); k > 0; --k, to += step, u += du, v += dv)
    store_pixel<Form>(to, pixel_at(from, u, v));
}

// The same, over a picture that goes on in every direction. The place and the step are kept inside the
// picture, so that a pixel costs an addition and a comparison, not two divisions.
template <line_form Form>
inline void copy_repeated(std::uint8_t* to, const source_pixels from, const walk_of_line& w, std::int64_t count) {
  constexpr std::size_t step = bytes_of(Form);
  const std::int64_t wide = std::int64_t{from.width} * whole_step, high = std::int64_t{from.height} * whole_step;
  std::uint32_t u = static_cast<std::uint32_t>(wrapped(w.u, wide)), v = static_cast<std::uint32_t>(wrapped(w.v, high));
  const auto du = static_cast<std::uint32_t>(wrapped(w.du, wide)), dv = static_cast<std::uint32_t>(wrapped(w.dv, high));
  for (auto k = static_cast<std::int32_t>(count); k > 0; --k, to += step) {
    store_pixel<Form>(to, pixel_at(from, u, v));
    u += du, v += dv;
    if (u >= static_cast<std::uint32_t>(wide)) u -= static_cast<std::uint32_t>(wide);
    if (v >= static_cast<std::uint32_t>(high)) v -= static_cast<std::uint32_t>(high);
  }
}

// The forms whose pixels are those of a picture, as they are or with their two bytes changed over.
template <line_form Form>
inline constexpr bool copies_in_blocks =
    Form == (sixteen_bits ? line_form::rgb565 : line_form::xrgb8888) ||
    (sixteen_bits && Form == line_form::rgb565_swapped);

// `count` pixels of one row of a picture, which lie one after another in the line as well.
template <line_form Form>
inline void copy_block(std::uint8_t* to, const std::uint8_t* from, std::size_t count) {
  if constexpr (Form != line_form::rgb565_swapped) {
    std::memcpy(to, from, count * bytes_of_a_pixel);
  } else {
    // Both lie on a multiple of two bytes when LVGL's buffers do: a pixel is then one load and one store.
    if constexpr (LV_DRAW_BUF_ALIGN % 2 == 0) to = std::assume_aligned<2>(to), from = std::assume_aligned<2>(from);
    for (std::size_t k = 0; k < count; ++k) {
      std::uint16_t pixel;
      copy_two(&pixel, from + 2 * k);
      pixel = std::byteswap(pixel);
      copy_two(to + 2 * k, &pixel);
    }
  }
}

// A run that is not turned and at its own size: a row of the picture, or with `repeat` the row over and over.
template <line_form Form>
inline void copy_straight(std::uint8_t* to, const source_pixels& from, const walk_of_line& w, std::int64_t count,
                          bool repeat) {
  const std::int64_t wide = std::int64_t{from.width} * whole_step, high = std::int64_t{from.height} * whole_step;
  int column = static_cast<int>((repeat ? wrapped(w.u, wide) : w.u) >> 16);
  const std::uint8_t* row = from.rows + static_cast<std::size_t>((repeat ? wrapped(w.v, high) : w.v) >> 16) * from.stride;
  for (auto left = static_cast<int>(count); left > 0; column = 0) {
    const int piece = std::min(left, from.width - column);
    copy_block<Form>(to, row + static_cast<std::size_t>(column) * bytes_of_a_pixel, static_cast<std::size_t>(piece));
    to += static_cast<std::size_t>(piece) * bytes_of(Form);
    left -= piece;
  }
}

// The columns of the line that the picture covers. A repeated picture covers them all.
inline steps_inside covered(const painted_line& line, const walk_of_line& w, const source_pixels& from,
                            bool repeat) {
  const std::int64_t count = line.right() - line.left();
  steps_inside r{0, count};
  const std::int64_t wide = std::int64_t{from.width} * whole_step, high = std::int64_t{from.height} * whole_step;
  const auto holds = [](std::int64_t at, std::int64_t limit) { return at >= 0 && at < limit; };
  // Both ends inside: so is all between, and no division has to find the ends.
  if (repeat || (holds(w.u, wide) && holds(w.v, high) && holds(w.u + (count - 1) * w.du, wide) &&
                 holds(w.v + (count - 1) * w.dv, high)))
    return r;
  r = within(r, w.u, w.du, wide);
  return within(r, w.v, w.dv, high);
}

// A run of pixels of the picture into the line, in the form of the line.
template <line_form Form>
inline void write_run(std::uint8_t* to, const source_pixels& from, const walk_of_line& w, std::int64_t count,
                      bool repeat) {
  if constexpr (copies_in_blocks<Form>)
    if (w.du == whole_step && w.dv == 0) return copy_straight<Form>(to, from, w, count, repeat);
  if (repeat)
    copy_repeated<Form>(to, from, w, count);
  else
    copy_run<Form>(to, from, w, count);
}

inline void copy_placed(painted_line& line, const source_pixels& from, const placement& where) {
  if (where.scale.count <= 0) return;
  if (!where.repeat && passes_by(line, from.width, from.height, where)) return;
  walk_of_line w = walked(line, where);
  const steps_inside r = covered(line, w, from, where.repeat);
  if (r.first >= r.last) return;
  w.u += r.first * w.du, w.v += r.first * w.dv;
  std::uint8_t* to = line_access::at(line, line.left() + static_cast<int>(r.first));
  with_form(line_access::form(line), [&](auto form) {
    write_run<form()>(to, from, w, r.last - r.first, where.repeat);
  });
}

// ---- a band at once ---------------------------------------------------------------------------------

// The lines of a widget that LVGL draws in one go: columns [left, right) of lines [top, bottom), of a widget
// `width` by `height`. `first` is the pixel of column left of line top, and the lines lie `row_bytes` apart.
struct pixel_band {
  std::uint8_t* first;
  std::size_t row_bytes;
  line_form form;
  int left, right, top, bottom, width, height;
};

// The narrowest strip that a band is cut into.
inline constexpr int narrowest_strip = 16;

// How wide a strip of a band may be, so that the rows of the picture it reads stay in a data cache of
// `cache` bytes: a turned line crosses more rows the longer it is, the steeper the turn and the smaller the
// picture is drawn. No cache, or no turn: the whole band.
inline int strip_width(std::size_t cache, std::size_t stride, const placement& where, int whole) {
  const std::int64_t steep = std::abs(sine_of(where.turn.tenths));
  if (cache == 0 || stride == 0 || steep == 0) return whole;
  const std::int64_t rows = static_cast<std::int64_t>(cache / stride);
  const std::int64_t across = rows * where.scale.count * whole_step / (steep * LV_SCALE_NONE);
  return static_cast<int>(std::clamp<std::int64_t>(across, std::min(narrowest_strip, whole), whole));
}

// The number of each line of a band, divided by `by`, rounded down, without a division for each line.
struct rows_divided {
  std::int64_t whole, rest, step_whole, step_rest, by;
  rows_divided(std::int64_t first, std::int64_t step, std::int64_t divisor)
      : whole(floor_div(first, divisor)),
        rest(first - whole * divisor),
        step_whole(floor_div(step, divisor)),
        step_rest(step - step_whole * divisor),
        by(divisor) {}
  void next() {
    whole += step_whole, rest += step_rest;
    if (rest >= by) rest -= by, ++whole;
  }
};

// The walk of the first column of every line of a band over a picture, as walked() gives it for one line.
struct walk_of_band {
  rows_divided u, v;
  std::int64_t pivot_u, pivot_v;
  std::int32_t du, dv;
};

inline walk_of_band walked(const pixel_band& band, const placement& where) {
  const std::int64_t cos = sine_of(where.turn.tenths + 90 * tenths_in_a_degree);
  const std::int64_t sin = sine_of(where.turn.tenths);
  const std::int64_t size = where.scale.count;
  const std::int64_t dx = 2 * (std::int64_t{band.left} - where.at.x) + 1;
  const std::int64_t dy = 2 * (std::int64_t{band.top} - where.at.y) + 1;
  const auto step = [&](std::int64_t by) {
    return static_cast<std::int32_t>(by) * LV_SCALE_NONE / where.scale.count;
  };
  return {{(cos * dx + sin * dy) * LV_SCALE_NONE, 2 * sin * LV_SCALE_NONE, 2 * size},
          {(cos * dy - sin * dx) * LV_SCALE_NONE, 2 * cos * LV_SCALE_NONE, 2 * size},
          std::int64_t{where.pivot.x} * whole_step, std::int64_t{where.pivot.y} * whole_step, step(cos), step(-sin)};
}

// Whether no pixel of columns [first, last] of the band can lie over the picture, told by its four corners:
// the walk only rises or only falls along a line and down a column.
inline bool passes_by(walk_of_band walk, int first, int last, int lines, const source_pixels& from) {
  const std::int64_t n = lines - 1;
  const auto down = [n](const rows_divided& r) {
    return n * r.step_whole + (r.rest + n * r.step_rest) / r.by;
  };
  const auto outside = [](std::int64_t top, std::int64_t fall, std::int64_t left, std::int64_t right,
                          std::int64_t limit) {
    const std::int64_t low = top + std::min<std::int64_t>(fall, 0) + std::min(left, right);
    const std::int64_t high = top + std::max<std::int64_t>(fall, 0) + std::max(left, right);
    return high < 0 || low >= limit;
  };
  return outside(walk.u.whole + walk.pivot_u, down(walk.u), std::int64_t{first} * walk.du,
                 std::int64_t{last} * walk.du, std::int64_t{from.width} * whole_step) ||
         outside(walk.v.whole + walk.pivot_v, down(walk.v), std::int64_t{first} * walk.dv,
                 std::int64_t{last} * walk.dv, std::int64_t{from.height} * whole_step);
}

// Columns [first, last) of the band, counted from its left, one line after another.
inline void copy_strip(const pixel_band& band, const source_pixels& from, bool repeat, walk_of_band walk,
                       int first, int last) {
  const std::size_t pixel = bytes_of(band.form);
  std::uint8_t* row = band.first + static_cast<std::size_t>(first) * pixel;
  for (int y = band.top; y < band.bottom; ++y, row += band.row_bytes, walk.u.next(), walk.v.next()) {
    const painted_line line =
      line_access::make(row, band.form, y, band.left + first, band.left + last, band.width, band.height);
    walk_of_line w{walk.u.whole + walk.pivot_u + std::int64_t{first} * walk.du,
                   walk.v.whole + walk.pivot_v + std::int64_t{first} * walk.dv, walk.du, walk.dv};
    const steps_inside r = covered(line, w, from, repeat);
    if (r.first >= r.last) continue;
    w.u += r.first * w.du, w.v += r.first * w.dv;
    with_form(band.form, [&](auto form) {
      write_run<form()>(row + static_cast<std::size_t>(r.first) * pixel, from, w, r.last - r.first, repeat);
    });
  }
}

// What copy_placed() puts into each line of a band, set up once for the band and written strip by strip.
inline void copy_band(const pixel_band& band, const source_pixels& from, const placement& where, int strip) {
  if (where.scale.count <= 0) return;
  const walk_of_band walk = walked(band, where);
  const int columns = band.right - band.left, lines = band.bottom - band.top;
  for (int first = 0; first < columns; first += strip) {
    const int last = std::min(first + strip, columns);
    if (where.repeat || !passes_by(walk, first, last - 1, lines, from))
      copy_strip(band, from, where.repeat, walk, first, last);
  }
}

// ---- the node ---------------------------------------------------------------------------------------

// The function that paints: a line, and the value of each state that the node names.
template <class... Deps>
using line_painter = void (*)(painted_line&, value_of<Deps>...);

// Waits for LVGL's draw units, in an LVGL that queues what it draws.
template <class D>
inline constexpr std::meta::info wait_for_drawing = find_later<D>("lv_draw_dispatch_wait_for_request");

// Lets LVGL finish what it has queued for the layer, so that the background lies under what is painted.
// LVGL v10 draws at once and queues nothing.
template <class Layer>
inline void finish_drawing(Layer* layer, lv_display_t* display) {
  if constexpr (requires { layer->draw_task_head; }) {
    while (layer->draw_task_head != nullptr) {
      [:wait_for_drawing<Layer>:]();
      lv_draw_dispatch_layer(display, layer);
    }
  }
}

// Whether the layer has pixels to paint in. LVGL v9.6 makes them when the first thing is drawn, v10 with the layer.
template <class Layer>
inline bool has_pixels(Layer* layer) {
  if constexpr (requires { lv_draw_layer_alloc_buf(layer); }) return lv_draw_layer_alloc_buf(layer) != nullptr;
  else return layer->draw_buf != nullptr;
}

// Calls `each` with the band of the widget that the event's layer draws, once what lies under it is drawn.
template <class Each>
inline void paint_band(lv_event_t* e, Each each) {
  lv_layer_t* layer = lv_event_get_layer(e);
  const std::optional<line_form> form = line_form_of(layer->color_format);
  if (!form) {
    LV_LOG_WARN("crui::painted draws nothing in a layer of this color format");
    return;
  }
  lv_area_t area;
  lv_obj_get_coords(lv_event_get_current_target_obj(e), &area);
  const lv_area_t& clip = layer->_clip_area;
  const lv_area_t piece{std::max(area.x1, clip.x1), std::max(area.y1, clip.y1), std::min(area.x2, clip.x2),
                        std::min(area.y2, clip.y2)};
  if (piece.x1 > piece.x2 || piece.y1 > piece.y2) return;
  finish_drawing(layer, lv_obj_get_display(lv_event_get_current_target_obj(e)));
  if (!has_pixels(layer)) return;
  each(pixel_band{static_cast<std::uint8_t*>(lv_draw_buf_goto_xy(
                    layer->draw_buf, static_cast<std::uint32_t>(piece.x1 - layer->buf_area.x1),
                    static_cast<std::uint32_t>(piece.y1 - layer->buf_area.y1))),
                  layer->draw_buf->header.stride, *form, piece.x1 - area.x1, piece.x2 - area.x1 + 1,
                  piece.y1 - area.y1, piece.y2 - area.y1 + 1, area.x2 - area.x1 + 1, area.y2 - area.y1 + 1});
}

// Calls `each` with every line of that band.
template <class Each>
inline void paint_lines(lv_event_t* e, Each each) {
  paint_band(e, [&](const pixel_band& band) {
    std::uint8_t* row = band.first;
    for (int y = band.top; y < band.bottom; ++y, row += band.row_bytes) {
      painted_line line = line_access::make(row, band.form, y, band.left, band.right, band.width, band.height);
      each(line);
    }
  });
}

template <class... Deps>
struct painted_node {
  line_painter<Deps...> paint;
  std::tuple<const Deps*...> states;

  // What one crui::painted keeps while its widget exists: its place in the lists of the states.
  template <const auto& Tree, std::size_t... Path>
  struct storage {
    lv_obj_t* widget = nullptr;
    std::optional<dependencies<Deps...>> follows;

    storage() = default;
    storage(const storage&) = delete;
    storage& operator=(const storage&) = delete;
    ~storage() {
      if (follows) follows->unfollow();
    }

    static void changed(watch_node& node) {
      lv_obj_invalidate(static_cast<storage*>(static_cast<dependency_node&>(node).owner)->widget);
    }

    static void draw(lv_event_t* e) {
      auto& s = *static_cast<storage*>(lv_event_get_user_data(e));
      paint_lines(e, [&](painted_line& line) {
        auto call = [&](auto&&... values) { descend<Path...>(Tree).paint(line, std::forward<decltype(values)>(values)...); };
        s.follows->call(call);
      });
    }
  };

  template <const auto& Tree, std::size_t... Path>
  static lv_obj_t* build(lv_obj_t* parent, build_state& st) {
    auto& s = storage_of<Tree, Path...>(st);
    s.widget = parent;
    std::apply([&](const Deps*... d) { s.follows.emplace(*d...); }, descend<Path...>(Tree).states);
    s.follows->follow(&s.changed, &s);
    if (lv_obj_add_event_cb(parent, &s.draw, LV_EVENT_DRAW_MAIN_END, &s) == nullptr) st.ok = false;
    lv_obj_invalidate(parent);
    return parent;
  }
};

}  // namespace crui::detail

namespace crui {

template <class... Deps>
inline constexpr bool detail::is_structural<detail::painted_node<Deps...>> = true;

// Paints the widget that holds it: paint(line, values...) for each line of pixels, with the values of the
// states, and again after one of them changes. See the top of this file.
template <class F, dependency... Deps>
constexpr detail::painted_node<Deps...> painted(F paint, const Deps&... states) {
  static_assert(std::is_convertible_v<F, detail::line_painter<Deps...>>,
                "crui::painted takes a function of a line and the values of the states, void paint(crui::painted_line& "
                "line, value...), or a lambda without captures of the same parameters");
  if constexpr (std::is_convertible_v<F, detail::line_painter<Deps...>>)
    return {paint, {&states...}};
  else
    return {};
}
template <class F, class... T>
  requires(!(dependency<T> && ...))
void painted(F, const T&...) = delete(
    "crui::painted follows states: each argument after the function is a crui::state or a crui::computed");

// Copies into the line what the picture shows there, placed, sized and turned (crui::placement): each
// pixel is the picture's nearest one. Columns that the picture does not reach keep what they hold.
template <int Width, int Height>
void copy_turned(painted_line& line, const pixels<Width, Height>& picture, const placement& where) {
  static_assert(Width <= detail::most_copied_pixels && Height <= detail::most_copied_pixels,
                "crui::copy_turned copies a picture of at most 32767 pixels a side");
  detail::copy_placed(line, {picture.rows().data(), pixels<Width, Height>::stride(), Width, Height}, where);
}

}  // namespace crui
