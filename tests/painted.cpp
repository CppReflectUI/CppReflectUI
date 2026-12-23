// editor-check: skip, the test names the clipping of copy_turned, which the stubs do not declare
// crui::painted and crui::copy_turned. The display draws as a board does: bands of the screen into a buffer
// with guard words on both sides, in each form of pixels LVGL can draw in. The checks read what the display
// was sent, not the objects.

#include <crui/crui.hpp>
#include <crui/painted.hpp>
#include <crui/image.hpp>

#include "check.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <string_view>
#include <vector>

namespace {

using namespace crui::units;

constexpr int across = 64;
constexpr int band_lines = 10;
constexpr int sheet = 48;       // the painted widget
constexpr int sheet_at = 8;     // where it lies on the screen
constexpr int tile = 16;        // the side of the picture

constexpr lv_color_t red = crui::rgb(0xff0000);
constexpr lv_color_t green = crui::rgb(0x00ff00);
constexpr lv_color_t blue = crui::rgb(0x0000ff);
constexpr unsigned under = 0x202020;  // the background of the sheet
constexpr unsigned over = 0xffffff;   // the box that lies on it

// ---- the columns of a line that a picture reaches ---------------------------------------------------

// The steps k for which 0 <= start + k * step < limit: the limit itself is outside, going up and going down.
constexpr bool steps_are(std::int64_t start, std::int64_t step, std::int64_t limit, std::int64_t first, std::int64_t last) {
  const auto r = crui::detail::within({0, 100}, start, step, limit);
  return r.first == first && r.last == last;
}
static_assert(steps_are(-6, 3, 6, 2, 4));    // 0 and 3; 6 is the limit
static_assert(steps_are(-7, 3, 6, 3, 5));    // 2 and 5
static_assert(steps_are(10, -3, 7, 2, 4));   // 4 and 1; 7 is the limit
static_assert(steps_are(9, -3, 7, 1, 4));    // 6, 3 and 0
static_assert(steps_are(5, 0, 6, 0, 100));   // no step: all of them or none
static_assert(steps_are(6, 0, 6, 0, 0));
static_assert(steps_are(-1, 0, 6, 0, 0));
static_assert(steps_are(0, 0, 6, 0, 100));   // the first place is inside
static_assert(steps_are(-2, 1, 6, 2, 8));    // a step of one

// floor_div and ceil_div against the meaning of the words, over every sign and remainder.
consteval bool divides_down_and_up() {
  constexpr int most = 20;
  for (int a = -most; a <= most; ++a)
    for (int b = -most; b <= most; ++b) {
      if (b == 0) continue;
      const std::int64_t down = crui::detail::floor_div(a, b), up = crui::detail::ceil_div(a, b);
      // down is the greatest whole number not above a / b, up the least not below it.
      const auto not_above = [&](std::int64_t q) { return b > 0 ? q * b <= a : q * b >= a; };
      const auto not_below = [&](std::int64_t q) { return b > 0 ? q * b >= a : q * b <= a; };
      if (!not_above(down) || not_above(down + 1) || !not_below(up) || not_below(up - 1)) return false;
    }
  return true;
}
static_assert(divides_down_and_up());

// Each form of LVGL has its own line and its own size; the rest have none.
using crui::detail::line_form;
using crui::detail::line_form_of;
static_assert(line_form_of(LV_COLOR_FORMAT_RGB565) == line_form::rgb565);
static_assert(line_form_of(LV_COLOR_FORMAT_RGB565_SWAPPED) == line_form::rgb565_swapped);
static_assert(line_form_of(LV_COLOR_FORMAT_RGB888) == line_form::rgb888);
static_assert(line_form_of(LV_COLOR_FORMAT_XRGB8888) == line_form::xrgb8888);
static_assert(line_form_of(LV_COLOR_FORMAT_ARGB8888) == line_form::argb8888);
static_assert(!line_form_of(LV_COLOR_FORMAT_A8));
static_assert(crui::detail::bytes_of(line_form::rgb565) == 2 && crui::detail::bytes_of(line_form::rgb888) == 3 &&
              crui::detail::bytes_of(line_form::argb8888) == 4);

// ---- the display ------------------------------------------------------------------------------------

constexpr std::uint32_t guard = 0x5afe5afeU;
constexpr std::size_t guard_words = 64;
struct guarded_band {
  std::array<std::uint32_t, guard_words> before;
  std::array<std::uint32_t, across * band_lines> pixels;
  std::array<std::uint32_t, guard_words> after;
};
alignas(LV_DRAW_BUF_ALIGN) guarded_band band;

lv_color_format_t form = LV_COLOR_FORMAT_NATIVE;
std::array<unsigned, across * across> seen{};  // 0xRRGGBB of each pixel sent

unsigned from565(unsigned p) { return (p >> 11) << 19 | ((p >> 5) & 0x3f) << 10 | (p & 0x1f) << 3; }

unsigned colour_of(const std::uint8_t* p) {
  if (form == LV_COLOR_FORMAT_RGB565) return from565(static_cast<unsigned>(p[0] | p[1] << 8));
  if (form == LV_COLOR_FORMAT_RGB565_SWAPPED) return from565(static_cast<unsigned>(p[1] | p[0] << 8));
  return static_cast<unsigned>(p[2] << 16 | p[1] << 8 | p[0]);
}

void keep(lv_display_t* display, const lv_area_t* area, std::uint8_t* sent) {
  const std::size_t pixel = lv_color_format_get_size(form);
  const std::size_t stride = lv_draw_buf_width_to_stride(static_cast<std::uint32_t>(lv_area_get_width(area)), form);
  for (std::int32_t y = area->y1; y <= area->y2; ++y, sent += stride)
    for (std::int32_t x = area->x1; x <= area->x2; ++x)
      seen[static_cast<std::size_t>(y * across + x)] = colour_of(sent + static_cast<std::size_t>(x - area->x1) * pixel);
  lv_display_flush_ready(display);
}

// Five bits of red and blue and six of green are what every form keeps.
bool near(unsigned drawn, unsigned wanted) { return (drawn & 0xf8fcf8) == (wanted & 0xf8fcf8); }

unsigned on_screen(int x, int y) { return seen[static_cast<std::size_t>(y * across + x)]; }
unsigned on_sheet(int x, int y) { return on_screen(sheet_at + x, sheet_at + y); }

void draw_now() { lv_refr_now(nullptr); }

bool guards_hold() {
  return std::ranges::all_of(band.before, [](std::uint32_t w) { return w == guard; }) &&
         std::ranges::all_of(band.after, [](std::uint32_t w) { return w == guard; });
}

// ---- put, fill, the states --------------------------------------------------------------------------

constinit crui::state<crui::length> column{crui::length{5 * px}};
int lines_of_other_size = 0;

void draw_marks(crui::painted_line& line, crui::length at) {
  if (line.width() != sheet || line.height() != sheet) ++lines_of_other_size;
  if (line.y() == 0) return line.fill(blue);
  const int x = at.raw();
  if (x >= line.left() && x < line.right()) line.put(x, red);
}

// A sheet with nothing of the theme on it: what is read is what was asked for.
constexpr auto bare(lv_color_t colour) {
  return crui::style({.bg_color = crui::raw(colour), .bg_opa = crui::raw(crui::opa::cover), .border_width = crui::raw(0 * px),
                      .pad_all = crui::raw(0 * px), .radius = crui::raw(0 * px)});
}

constexpr auto marks = crui::group(
  {.scroll_dir = "none", .size = {across * px, across * px}, .style = bare(crui::rgb(0x000000))},
  crui::group(
    {.scroll_dir = "none", .size = {sheet * px, sheet * px}, .x = sheet_at * px, .y = sheet_at * px,
     .style = bare(crui::rgb(under))},
    crui::painted(&draw_marks, column),
    crui::group({.size = {8 * px, 8 * px}, .x = 30 * px, .y = 30 * px, .style = bare(crui::rgb(over))})
  )
);

void a_line_writes_where_it_is_told(crui::application&) {
  auto root = crui::mount<marks>(crui::screen_active());
  check(root.has_value());
  if (!root) return;
  lines_of_other_size = 0;
  column = crui::length{5 * px};
  draw_now();
  check(lines_of_other_size == 0);
  for (int x = 0; x < sheet; ++x) check(near(on_sheet(x, 0), 0x0000ff));
  check(near(on_sheet(5, 1), 0xff0000) && near(on_sheet(5, sheet - 1), 0xff0000));
  check(near(on_sheet(4, 1), under) && near(on_sheet(6, 1), under));  // the background shows elsewhere
  check(near(on_sheet(34, 34), over));                               // and what lies on top stays on top
  check(near(on_screen(sheet_at - 1, sheet_at + 1), 0x000000) && near(on_screen(sheet_at + sheet, sheet_at), 0x000000));
  column = crui::length{20 * px};  // a change of the state draws the sheet again
  draw_now();
  check(near(on_sheet(20, 1), 0xff0000) && near(on_sheet(5, 1), under));
  check(guards_hold());
}

// ---- copy_turned ------------------------------------------------------------------------------------

constinit crui::pixel_room<tile, tile> tile_room;
constinit crui::pixels picture{tile_room};
constinit std::array<crui::pixel_room<tile, tile>, 4> solid_room;
constinit std::array<crui::pixels<tile, tile>, 4> solid{crui::pixels{solid_room[0]}, crui::pixels{solid_room[1]},
                                                       crui::pixels{solid_room[2]}, crui::pixels{solid_room[3]}};

// Every pixel of the picture another colour, in steps that five bits keep.
lv_color_t pattern(int x, int y) {
  return crui::rgb(static_cast<std::uint32_t>(x * 16) << 16 | static_cast<std::uint32_t>(y * 16) << 8 | 0x40U);
}
unsigned wanted_at(int x, int y) { return static_cast<unsigned>(x * 16) << 16 | static_cast<unsigned>(y * 16) << 8 | 0x40U; }

constinit crui::state<crui::angle> heading{crui::angle{0}};
constinit crui::state<crui::scale> size_of{crui::scale{256}};

// The picture with its middle in the middle of the sheet.
void draw_picture(crui::painted_line& line, crui::angle turn, crui::scale size) {
  crui::copy_turned(line, picture, {.at = {24, 24}, .pivot = {8, 8}, .scale = size, .turn = turn});
}

constexpr auto turned = crui::group(
  {.scroll_dir = "none", .size = {across * px, across * px}, .style = bare(crui::rgb(0x000000))},
  crui::group(
    {.scroll_dir = "none", .size = {sheet * px, sheet * px}, .x = sheet_at * px, .y = sheet_at * px,
     .style = bare(crui::rgb(under))},
    crui::painted(&draw_picture, heading, size_of)
  )
);

// The sheet shows `from(x, y)` of the picture at each of its pixels, and its background elsewhere.
template <class Map>
int wrong_pixels(Map from) {
  int wrong = 0;
  for (int y = 0; y < sheet; ++y)
    for (int x = 0; x < sheet; ++x) {
      const auto [u, v] = from(x, y);
      const bool inside = u >= 0 && u < tile && v >= 0 && v < tile;
      wrong += !near(on_sheet(x, y), inside ? wanted_at(u, v) : under);
    }
  return wrong;
}

struct place_in_picture {
  int u, v;
};

void a_picture_is_copied_turned_and_sized(crui::application&) {
  auto root = crui::mount<turned>(crui::screen_active());
  check(root.has_value());
  if (!root) return;
  const auto floor_half = [](int n) { return n < 0 ? -((1 - n) / 2) : n / 2; };
  heading = crui::angle{0};
  size_of = crui::scale{256};
  draw_now();
  check(wrong_pixels([](int x, int y) { return place_in_picture{x - 16, y - 16}; }) == 0);
  size_of = crui::scale{512};  // twice the size: each pixel of the picture is two by two
  draw_now();
  check(wrong_pixels([&](int x, int y) { return place_in_picture{floor_half(x - 8), floor_half(y - 8)}; }) == 0);
  size_of = crui::scale{256};
  heading = crui::angle{90};  // a quarter turn clockwise: the picture's top is on the right
  draw_now();
  check(wrong_pixels([](int x, int y) { return place_in_picture{y - 16, 31 - x}; }) == 0);
  heading = crui::angle{-90};
  draw_now();
  check(wrong_pixels([](int x, int y) { return place_in_picture{31 - y, x - 16}; }) == 0);
  heading = crui::angle{540};
  draw_now();
  check(wrong_pixels([](int x, int y) { return place_in_picture{31 - x, 31 - y}; }) == 0);
  size_of = crui::scale{0};  // no size: nothing of the picture
  draw_now();
  check(wrong_pixels([](int, int) { return place_in_picture{-1, -1}; }) == 0);
  check(guards_hold());
}

// The same picture through LVGL's own image lands on the same pixels.
constexpr auto shown_by_lvgl = crui::group(
  {.scroll_dir = "none", .size = {across * px, across * px}, .style = bare(crui::rgb(0x000000))},
  crui::group(
    {.scroll_dir = "none", .size = {sheet * px, sheet * px}, .x = sheet_at * px, .y = sheet_at * px,
     .style = bare(crui::rgb(under))},
    crui::image({.src = crui::bind(picture), .x = 16 * px, .y = 16 * px})
  )
);

void a_copy_at_its_own_size_is_the_image(crui::application&) {
  std::array<unsigned, across * across> by_image{};
  if (auto root = crui::mount<shown_by_lvgl>(crui::screen_active())) {
    draw_now();
    by_image = seen;
  }
  heading = crui::angle{0};
  size_of = crui::scale{256};
  auto root = crui::mount<turned>(crui::screen_active());
  check(root.has_value());
  draw_now();
  check(std::ranges::equal(seen, by_image, [](unsigned a, unsigned b) { return ((a ^ b) & 0xffffff) == 0; }));
}

constinit crui::state<crui::decidegrees> tenths{crui::decidegrees{0}};
void draw_repeated(crui::painted_line& line, crui::decidegrees turn) {
  crui::copy_turned(line, picture, {.at = {10, 10}, .pivot = {3, 5}, .turn = turn, .repeat = true});
}

// A picture that repeats: the whole sheet is the picture over and over, about the place it is turned from.
constexpr auto repeated = crui::group(
  {.scroll_dir = "none", .size = {across * px, across * px}, .style = bare(crui::rgb(0x000000))},
  crui::group(
    {.scroll_dir = "none", .size = {sheet * px, sheet * px}, .x = sheet_at * px, .y = sheet_at * px,
     .style = bare(crui::rgb(under))},
    crui::painted(&draw_repeated, tenths)
  )
);

void a_picture_that_repeats_fills_the_sheet(crui::application&) {
  auto root = crui::mount<repeated>(crui::screen_active());
  check(root.has_value());
  if (!root) return;
  const auto mod = [](int n) { return ((n % tile) + tile) % tile; };
  tenths = crui::decidegrees{0};
  draw_now();
  // The picture's pixel (3, 5) lies at (10, 10): pixel (x, y) shows the picture's (x - 7, y - 5) in the tile.
  check(wrong_pixels([&](int x, int y) { return place_in_picture{mod(x - 7), mod(y - 5)}; }) == 0);
  tenths = crui::decidegrees{900};  // a quarter turn about (10, 10)
  draw_now();
  check(wrong_pixels([&](int x, int y) { return place_in_picture{mod(3 + (y - 10)), mod(5 - (x - 10) - 1)}; }) == 0);
  check(guards_hold());
}

// A turn of a few tenths of a degree is no turn at all of a small picture, and ten of them are a degree.
void tenths_of_a_degree_turn_smoothly(crui::application&) {
  using crui::detail::sine_of;
  check(sine_of(0) == 0 && sine_of(900) == crui::detail::whole_step && sine_of(-900) == -crui::detail::whole_step);
  check(sine_of(3600) == 0 && sine_of(1800 + 3600) == 0);
  check(sine_of(5) > 0 && sine_of(5) < sine_of(10) && sine_of(10) < sine_of(15));
  check(sine_of(10) == crui::detail::sine_of_degrees(1));
  check(sine_of(-5) < 0);
}

// Four solid pictures that meet, turned and sized: no pixel between them keeps what was there before.
constinit crui::state<crui::angle> round{crui::angle{0}};
constinit crui::state<crui::scale> grown{crui::scale{256}};

void draw_four(crui::painted_line& line, crui::angle turn, crui::scale size) {
  for (int i = 0; i < 4; ++i)
    crui::copy_turned(line, solid[static_cast<std::size_t>(i)],
                      {.at = {24, 24}, .pivot = {i % 2 == 0 ? tile : 0, i < 2 ? tile : 0}, .scale = size, .turn = turn});
}

constexpr auto four = crui::group(
  {.scroll_dir = "none", .size = {across * px, across * px}, .style = bare(crui::rgb(0x000000))},
  crui::group(
    {.scroll_dir = "none", .size = {sheet * px, sheet * px}, .x = sheet_at * px, .y = sheet_at * px,
     .style = bare(crui::rgb(under))},
    crui::painted(&draw_four, round, grown)
  )
);

void pictures_that_meet_leave_no_seam(crui::application&) {
  auto root = crui::mount<four>(crui::screen_active());
  check(root.has_value());
  if (!root) return;
  constexpr int degrees_apart = 7;
  for (const int size : {200, 256, 333}) {
    grown = crui::scale{size};
    for (int degrees = 0; degrees < 360; degrees += degrees_apart) {
      round = crui::angle{degrees};
      draw_now();
      // The disk inside the four pictures, less a pixel of rounding.
      const int reach = tile * size / 256 - 1;
      int holes = 0;
      for (int y = 0; y < sheet; ++y)
        for (int x = 0; x < sheet; ++x) {
          const int dx = x - 24, dy = y - 24;
          holes += dx * dx + dy * dy < reach * reach && near(on_sheet(x, y), under);
        }
      check(holes == 0);
    }
  }
  check(guards_hold());
}

// A snapshot, as the pictures of sliding pages are taken, paints into a buffer of its own.
void a_snapshot_holds_what_is_painted(crui::application&) {
  auto root = crui::mount<marks>(crui::screen_active());
  check(root.has_value());
  if (!root) return;
  column = crui::length{5 * px};
  lv_draw_buf_t* taken = lv_snapshot_take(lv_screen_active(), LV_COLOR_FORMAT_RGB565);
  check(taken != nullptr);
  if (taken == nullptr) return;
  const auto at = [&](int x, int y) {
    const auto* p = static_cast<const std::uint8_t*>(
      lv_draw_buf_goto_xy(taken, static_cast<std::uint32_t>(sheet_at + x), static_cast<std::uint32_t>(sheet_at + y)));
    return from565(static_cast<unsigned>(p[0] | p[1] << 8));
  };
  check(near(at(5, 1), 0xff0000) && near(at(4, 1), under) && near(at(34, 34), over));
  lv_draw_buf_destroy(taken);
}

// Under a widget that is see-through LVGL draws the sheet into a layer of its own.
constexpr auto faded = crui::group(
  {.scroll_dir = "none", .size = {across * px, across * px}, .style = bare(crui::rgb(0x000000))},
  crui::group(
    {.id = "veil", .scroll_dir = "none", .size = {sheet * px, sheet * px}, .x = sheet_at * px, .y = sheet_at * px,
     .style = bare(crui::rgb(under))},
    crui::painted(&draw_marks, column)
  )
);

void a_sheet_that_is_see_through_is_still_painted(crui::application&) {
  auto root = crui::mount<faded>(crui::screen_active());
  check(root.has_value());
  if (!root) return;
  column = crui::length{5 * px};
  root->get<"veil">().set({.style = crui::style({.opa_layered = crui::raw(50 * pct)})});
  draw_now();
  const unsigned line = on_sheet(5, 1);
  check((line >> 16) > 0x60 && (line >> 16) < 0xa0 && (line & 0xff) < 0x20);  // half of the red
  check(guards_hold());
}

// ---- a band at once ---------------------------------------------------------------------------------

// A band copied at once, in strips of any width, holds what copying its lines one by one puts there.
void a_band_holds_what_its_lines_hold(crui::application&) {
  using namespace crui::detail;
  constexpr int wide = 97, high = 23, spare = 3;
  std::uint32_t seed = 1;
  const auto between = [&](int from, int to) {
    seed = seed * 1664525U + 1013904223U;
    return from + static_cast<int>((seed >> 8) % static_cast<std::uint32_t>(to - from + 1));
  };
  const source_pixels from{picture.rows().data(), picture.stride(), tile, tile};
  const std::array forms{line_form::rgb565, line_form::rgb565_swapped, line_form::rgb888, line_form::xrgb8888};
  int differ = 0, touched = 0;
  for (int pass = 0; pass < 3000; ++pass) {
    const line_form shape = forms[static_cast<std::size_t>(pass) % forms.size()];
    const std::size_t row = wide * bytes_of(shape) + spare;
    std::vector<std::uint8_t> lines(row * high, 0x5a), at_once(row * high, 0x5a);
    const bool upright = pass % 5 == 0, own = pass % 3 == 0, repeat = pass % 7 == 0;
    const crui::placement where{
      .at     = {between(-20, 120), between(-20, 60)},
      .pivot  = {between(-4, 20), between(-4, 20)},
      .scale  = crui::scale{own ? 256 : between(30, 2000)},
      .turn   = crui::decidegrees{upright ? 900 * between(0, 3) : between(-3600, 3600)},
      .repeat = repeat
    };
    const int left = between(0, 30), top = between(0, 30), columns = between(1, wide), rows = between(1, high);
    for (int y = 0; y < rows; ++y) {
      crui::painted_line line = line_access::make(lines.data() + static_cast<std::size_t>(y) * row, shape, top + y, left,
                                            left + columns, 200, 200);
      copy_placed(line, from, where);
    }
    copy_band({at_once.data(), row, shape, left, left + columns, top, top + rows, 200, 200}, from, where,
              between(1, wide));
    if (lines != at_once) ++differ;
    if (lines != std::vector<std::uint8_t>(row * high, 0x5a)) ++touched;
  }
  check(differ == 0);
  check(touched > 1000);  // the rounds do copy something
}

// A strip reads no more rows of its picture than the data cache holds.
void a_strip_fits_the_data_cache(crui::application&) {
  using crui::detail::strip_width;
  constexpr std::size_t cache = 64 * 1024, stride = 512;  // 128 rows
  const auto at = [](int turn, int size) {
    return crui::placement{.scale = crui::scale{size}, .turn = crui::decidegrees{turn}};
  };
  check(strip_width(cache, stride, at(0, 256), 466) == 466);
  check(strip_width(cache, stride, at(1800, 256), 466) == 466);
  check(strip_width(0, stride, at(900, 256), 466) == 466);
  check(strip_width(cache, stride, at(900, 256), 466) == 128);
  check(strip_width(cache, stride, at(2700, 512), 466) == 256);
  check(strip_width(cache, stride, at(900, 128), 466) == 64);
  check(strip_width(cache, stride, at(300, 256), 466) == 256);
  check(strip_width(cache, stride, at(900, 16), 466) == crui::detail::narrowest_strip);
  check(strip_width(cache, stride, at(900, 16), 7) == 7);
}

// ---- the sines a turned picture walks by -------------------------------------------------------------

// Exactly 1 and -1 where the sine is, and between two whole degrees the part of the way between their sines.
void the_sines_are_exact_where_it_matters() {
  using crui::detail::sine_of;
  using crui::detail::sine_of_degrees;
  constexpr std::int32_t one = crui::detail::whole_step;
  check(sine_of_degrees(90) == one && sine_of_degrees(270) == -one);
  check(sine_of_degrees(0) == 0 && sine_of_degrees(180) == 0);
  check(sine_of_degrees(89) < one && sine_of_degrees(91) < one && sine_of_degrees(269) > -one && sine_of_degrees(271) > -one);
  check(std::abs(sine_of_degrees(30) - one / 2) <= one / 1000);
  check(sine_of(305) == sine_of_degrees(30) + (sine_of_degrees(31) - sine_of_degrees(30)) / 2);
  check(sine_of(-3595) == sine_of(5) && sine_of(-295) == sine_of(3305) && sine_of(-10805) == sine_of(3595));
  check(sine_of(-8105) == sine_of(2695));  // two turns back and between two degrees
}

// ---- a part of a line -------------------------------------------------------------------------------

int part_left = 0, part_right = 0, part_width = 0;

// Red in the first and the last column that may be written, green between them.
void draw_ends(crui::painted_line& line, crui::length) {
  if (line.y() != 20) return;
  part_left = line.left(), part_right = line.right(), part_width = line.width();
  line.fill(green);
  line.put(line.left(), red);
  line.put(line.right() - 1, red);
}

constinit crui::state<crui::length> unused{crui::length{0 * px}};
constexpr auto ends = crui::group(
  {.scroll_dir = "none", .size = {across * px, across * px}, .style = bare(crui::rgb(0x000000))},
  crui::group({.id = "sheet", .scroll_dir = "none", .size = {sheet * px, sheet * px}, .x = sheet_at * px, .y = sheet_at * px,
               .style = bare(crui::rgb(under))},
              crui::painted(&draw_ends, unused))
);

// When LVGL draws a part of the widget, the line is that part, and its columns are the widget's.
void a_part_of_a_line_is_that_part() {
  auto root = crui::mount<ends>(crui::screen_active());
  check(root.has_value());
  if (!root) return;
  draw_now();
  check(part_left == 0 && part_right == sheet && part_width == sheet);
  constexpr int from = 10, to = 30;  // columns of the sheet, the last one in
  const lv_area_t part{sheet_at + from, sheet_at, sheet_at + to, sheet_at + sheet - 1};
  lv_obj_invalidate_area(root->get<"sheet">().raw(), &part);
  draw_now();
  check(part_left == from && part_right == to + 1 && part_width == sheet);
  check(near(on_sheet(from, 20), 0xff0000) && near(on_sheet(to, 20), 0xff0000) && near(on_sheet(from + 1, 20), 0x00ff00));
  check(near(on_sheet(to - 1, 20), 0x00ff00));
}

// A line says the width of its widget and its height, each as its own.
int wide_width = 0, wide_height = 0;
void measure(crui::painted_line& line, crui::length) { wide_width = line.width(), wide_height = line.height(); }
constexpr auto wide = crui::group({.size = {sheet * px, (sheet / 2) * px}}, crui::painted(&measure, unused));

void a_line_knows_the_size_of_its_widget() {
  auto root = crui::mount<wide>(crui::screen_active());
  check(root.has_value());
  draw_now();
  check(wide_width > 0 && wide_height > 0 && wide_width == 2 * wide_height);
}

// ---- a column outside the line ends the program -----------------------------------------------------

std::string_view outside_column;

void draw_outside(crui::painted_line& line, crui::length) {
  if (outside_column == "before") line.put(line.left() - 1, red);
  if (outside_column == "after") line.put(line.right(), red);
  if (outside_column == "further") line.put(line.right() + 1, red);
}

constexpr auto outside = crui::group({.size = {sheet * px, sheet * px}}, crui::painted(&draw_outside, unused));

int violation(lv_display_t* display, std::string_view which) {
  static std::array<std::uint32_t, across * band_lines> lines;
  lv_display_set_buffers(display, lines.data(), nullptr, sizeof lines, LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(display, [](lv_display_t* on, const lv_area_t*, std::uint8_t*) { lv_display_flush_ready(on); });
  outside_column = which;
  auto root = crui::mount<outside>(crui::screen_active());
  draw_now();
  std::printf("no contract violation\n");
  return root ? 0 : 1;
}

}  // namespace

int main(int argc, char** argv) {
  crui::application app;
  lv_display_t* display = lv_display_create(across, across);
  if (display == nullptr) return 1;
  if (argc == 2) return violation(display, argv[1]);
  the_sines_are_exact_where_it_matters();
  band.before.fill(guard);
  band.after.fill(guard);
  for (const lv_color_format_t each : {LV_COLOR_FORMAT_NATIVE, LV_COLOR_FORMAT_RGB565, LV_COLOR_FORMAT_RGB565_SWAPPED,
                                       LV_COLOR_FORMAT_RGB888, LV_COLOR_FORMAT_XRGB8888}) {
    form = each;
    lv_display_set_color_format(display, each);
    const std::uint32_t bytes = lv_draw_buf_width_to_stride(across, each) * band_lines;
    lv_display_set_buffers(display, band.pixels.data(), nullptr, bytes, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, keep);
    picture.fill(red);
    for (int y = 0; y < tile; ++y)
      for (int x = 0; x < tile; ++x) picture.put(x, y, pattern(x, y));
    for (auto& each_solid : solid) each_solid.fill(green);
    const int before = failures;
    a_line_writes_where_it_is_told(app);
    a_picture_is_copied_turned_and_sized(app);
    a_copy_at_its_own_size_is_the_image(app);
    pictures_that_meet_leave_no_seam(app);
    a_picture_that_repeats_fills_the_sheet(app);
    tenths_of_a_degree_turn_smoothly(app);
    a_band_holds_what_its_lines_hold(app);
    a_strip_fits_the_data_cache(app);
    a_sheet_that_is_see_through_is_still_painted(app);
    a_snapshot_holds_what_is_painted(app);
    a_part_of_a_line_is_that_part();
    a_line_knows_the_size_of_its_widget();
    if (failures != before) std::printf("in color format %d\n", static_cast<int>(each));
  }
  return failures == 0 ? 0 : 1;
}
