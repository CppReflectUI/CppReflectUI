// editor-check: skip, the test names the internals of crui::image_file, which the stubs do not declare
// crui::color_rule: a rule for the colours of a picture, applied by the compiler (crui::image_file) and by the
// program (crui::pixel_writer).

#include <crui/color_rule.hpp>
#include <crui/crui.hpp>
#include <crui/image.hpp>
#include <crui/pixels.hpp>

#include "check.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <span>
#include <string_view>
#include <vector>

namespace {

using namespace crui::units;
using bytes = std::span<const std::uint8_t>;

constexpr unsigned char flag_png[] = {
#embed "images/flag.png"
};  // 24 x 16 RGB: red, white, blue
constexpr unsigned char palette_png[] = {
#embed "images/palette.png"
};  // 8 x 8: red, green, blue in turn; the second has an alpha of 128
constexpr unsigned char ring_png[] = {
#embed "images/ring.png"
};  // 32 x 32 RGBA
constexpr unsigned char row3_png[] = {
#embed "images/row3.png"
};  // 3 x 2 RGB: red, green, blue; then blue, green, red
constexpr unsigned char keyed_grey_png[] = {
#embed "images/keyed_grey.png"
};  // 3 x 1 grey: 7, 8, 9; 8 is see-through

constexpr std::size_t most = 128 * 128;

constexpr std::uint32_t hex(lv_color_t c) {
  return static_cast<std::uint32_t>(c.red) << 16 | static_cast<std::uint32_t>(c.green) << 8 | c.blue;
}
constexpr std::uint32_t inverted(std::uint32_t colour) { return hex(crui::lightness_inverted(crui::rgb(colour))); }

// The header says that it was read, so no fallback stands in for it (crui/detail/missing.hpp).
static_assert(crui::detail::included<"crui/color_rule.hpp">);

static_assert(inverted(0xffffff) == 0x000000 && inverted(0x000000) == 0xffffff);
static_assert(inverted(0xf2efe9) == 0x16130d);  // a pale ground becomes a dark one of the same tint
static_assert(inverted(0xaad3df) == 0x204955);  // a pale blue becomes a deep one
static_assert(inverted(0xffff00) == 0xffff00 && inverted(0x0000ff) == 0x0000ff);  // halfway in HSL
static_assert(hex(crui::color_kept(crui::rgb(0x123456))) == 0x123456);

// Every third value of each channel, both ends included, worked out while the program runs.
void the_rule_undoes_itself_and_keeps_the_hue() {
  constexpr unsigned step = 3, end = 256;
  unsigned undone = 0, moved_as_one = 0, turned = 0, all = 0;
  for (unsigned r = 0; r < end; r += step)
    for (unsigned g = 0; g < end; g += step)
      for (unsigned b = 0; b < end; b += step, ++all) {
        const lv_color_t was = crui::rgb(r << 16 | g << 8 | b), is = crui::lightness_inverted(was);
        undone += hex(crui::lightness_inverted(is)) == hex(was);
        // HSL's hue and saturation follow from the differences of the channels.
        moved_as_one += is.red - is.green == was.red - was.green && is.green - is.blue == was.green - was.blue;
        turned += std::max({is.red, is.green, is.blue}) == 255 - std::min({was.red, was.green, was.blue});
      }
  check(all == 86 * 86 * 86);
  check(undone == all && moved_as_one == all && turned == all);
}

// ---- the compiler applies the rule ----------------------------------------------------

// Red and blue change places, so a rule is seen on a pure colour too.
constexpr lv_color_t swapped(lv_color_t c) { return {.blue = c.red, .green = c.green, .red = c.blue}; }
constexpr lv_color_t twice(lv_color_t c) { return crui::lightness_inverted(crui::lightness_inverted(c)); }
// Green follows from red, so a colour that was rounded before the rule is found out.
constexpr lv_color_t low_bits(lv_color_t c) { return {.blue = 0, .green = static_cast<std::uint8_t>((c.red & 7) << 5), .red = 0}; }

constexpr auto flag32      = crui::detail::make_image_by(flag_png, &crui::lightness_inverted, 32, most);
constexpr auto palette32   = crui::detail::make_image_by(palette_png, &swapped, 32, most);
constexpr auto palette16   = crui::detail::make_image_by(palette_png, &swapped, 16, most);
constexpr auto grey32      = crui::detail::make_image_by(keyed_grey_png, &crui::lightness_inverted, 32, most);
constexpr auto low16       = crui::detail::make_image_by(keyed_grey_png, &low_bits, 16, most);
constexpr auto padded16    = crui::detail::make_image_by(row3_png, &swapped, 16, most, 4);
constexpr auto ring32      = crui::detail::make_image(ring_png, 32, most);
constexpr auto ring_twice  = crui::detail::make_image_by(ring_png, &twice, 32, most);
constexpr auto ring_once   = crui::detail::make_image_by(ring_png, &crui::lightness_inverted, 32, most);

// A program's own rule, written in place with no name of LVGL's type.
constexpr auto no_blue = crui::image_file<row3_png, [](auto c) { c.blue = 0; return c; }>;

std::uint32_t pixel32(const lv_image_dsc_t* image, unsigned x, unsigned y) {
  const std::uint8_t* p = image->data + y * image->header.stride + 4 * x;
  return static_cast<std::uint32_t>(p[2] << 16 | p[1] << 8 | p[0]);
}
unsigned pixel16(const lv_image_dsc_t* image, unsigned x, unsigned y) {
  const std::uint8_t* p = image->data + y * image->header.stride + 2 * x;
  return static_cast<unsigned>(p[1] << 8 | p[0]);
}
bool same_bytes(const lv_image_dsc_t* a, const lv_image_dsc_t* b) {
  return a->header.cf == b->header.cf && std::ranges::equal(std::span{a->data, a->data_size}, std::span{b->data, b->data_size});
}

constexpr std::size_t pixel_bytes = crui::detail::bytes_of_a_pixel;

// Whether a pixel in the form of the display holds a colour.
bool holds(const std::uint8_t* pixel, std::uint32_t colour) {
  std::uint8_t wanted[pixel_bytes]{};
  crui::detail::write_pixel(wanted, crui::rgb(colour));
  // The fourth byte of XRGB8888 says nothing.
  return std::equal(wanted, wanted + std::min<std::size_t>(pixel_bytes, 3), pixel);
}

void a_rule_changes_true_colour() {
  check(flag32->header.cf == LV_COLOR_FORMAT_XRGB8888);
  check(flag32->header.w == 24 && flag32->header.h == 16);
  // White turns black, and pure red and blue stay.
  check(pixel32(flag32, 0, 0) == 0xff0000);
  check(pixel32(flag32, 8, 15) == 0x000000);
  check(pixel32(flag32, 23, 7) == 0x0000ff);
}

// A palette, in both forms of the display, with its transparency.
void a_rule_changes_a_palette() {
  constexpr std::uint32_t in32[] = {0x0000ff, 0x00ff00, 0xff0000};
  constexpr unsigned in16[]      = {0x001f, 0x07e0, 0xf800};
  for (unsigned x = 0; x < std::size(in32); ++x) check(pixel32(palette32, x, 0) == in32[x] && pixel16(palette16, x, 0) == in16[x]);
  check(palette32->data[3] == 255 && palette32->data[7] == 128);
  check(palette16->header.cf == LV_COLOR_FORMAT_RGB565A8);
  check(palette16->data[128] == 255 && palette16->data[129] == 128);
}

// The file names its see-through colour by its own colour, not by the rule's.
void a_rule_changes_grey() {
  constexpr std::uint32_t wanted[] = {0xf8f8f8, 0xf7f7f7, 0xf6f6f6};
  constexpr unsigned alpha[]       = {255, 0, 255};
  for (unsigned x = 0; x < std::size(wanted); ++x) check(pixel32(grey32, x, 0) == wanted[x] && grey32->data[4 * x + 3] == alpha[x]);
}

void a_rule_may_be_a_lambda() {
  constexpr std::uint32_t wanted[] = {0xff0000, 0x00ff00, 0x000000};
  constexpr std::uint8_t file[]    = {0xff, 0, 0, 0, 0xff, 0, 0, 0, 0xff};
  std::uint8_t to[std::size(wanted) * pixel_bytes]{};
  crui::pixel_writer{[](auto c) static { c.blue = 0; return c; }}.put_rgb(to, file);
  for (unsigned x = 0; x < std::size(wanted); ++x) {
    const std::size_t at = x * pixel_bytes;
    check(holds(no_blue->data + at, wanted[x]) && holds(to + at, wanted[x]));
  }
}

void a_ruled_picture_has_the_padding_of_any_other() {
  check(padded16->header.stride == 8);
  check(pixel16(padded16, 0, 0) == 0x001f && pixel16(padded16, 2, 0) == 0xf800);
  check(pixel16(padded16, 0, 1) == 0xf800);
}

// A display of sixteen bits drops the low three bits of red. The rule still gets them: 7, 8 and 9 end in 7, 0 and 1.
void a_rule_gets_the_colour_of_the_file() {
  check(pixel16(low16, 0, 0) == (0xe0 >> 2) << 5 && pixel16(low16, 1, 0) == 0 && pixel16(low16, 2, 0) == (0x20 >> 2) << 5);
}

void a_rule_applied_twice_gives_the_picture_again() {
  check(same_bytes(ring_twice, ring32) && !same_bytes(ring_once, ring32));
  bool alpha_kept = true;
  for (std::size_t at = 3; at < ring32->data_size; at += 4) alpha_kept = alpha_kept && ring_once->data[at] == ring32->data[at];
  check(alpha_kept);
}

// ---- the program applies the rule -------------------------------------------------------

//! [writer]
constexpr int side = 4;
constinit crui::pixel_room<side, side> room;
constinit crui::pixels tile{room};

// What a decoder hands over: the colours of a palette, and for each pixel its place among them.
struct decoded {
  std::span<const std::uint8_t> palette;  // red, green and blue of each colour
  std::span<const std::uint8_t> places;
};

void show(const decoded& file, bool dark) {
  crui::pixel_writer writer{dark ? crui::lightness_inverted : crui::color_kept};
  writer.palette(file.palette);
  for (int y = 0; y < tile.height(); ++y)
    writer.put_indexed(tile.row(y), file.places.subspan(static_cast<std::size_t>(y * side), side));
  tile.changed();
}
//! [writer]

constexpr auto ui = crui::group(
  {.size = {40 * px, 40 * px}}, crui::image({.src = crui::bind(tile)}),
  crui::image({.src = crui::image_file<flag_png, crui::lightness_inverted>, .y = 8 * px})
);

// What the display was sent.
constexpr int across = 40;
constinit std::uint8_t frame[across * across * 4]{};

void keep(lv_display_t* display, const lv_area_t* area, std::uint8_t* sent) {
  const std::size_t wide = static_cast<std::size_t>(lv_area_get_width(area)) * pixel_bytes;
  for (std::int32_t y = area->y1; y <= area->y2; ++y, sent += wide)
    std::copy_n(sent, wide, frame + (static_cast<std::size_t>(y) * across + static_cast<std::size_t>(area->x1)) * pixel_bytes);
  lv_display_flush_ready(display);
}

bool drawn(unsigned x, unsigned y, std::uint32_t colour) {
  lv_refr_now(nullptr);
  return holds(frame + (static_cast<std::size_t>(y) * across + x) * pixel_bytes, colour);
}

constexpr std::uint8_t town[] = {0xf2, 0xef, 0xe9, 0xaa, 0xd3, 0xdf, 0xff, 0xff, 0xff};  // ground, water, a road
constexpr std::uint8_t places[side * side] = {0, 1, 2, 0, 0, 1, 2, 0, 2, 2, 2, 2, 0, 1, 2, 0};

bool tile_shows(std::uint32_t ground, std::uint32_t water, std::uint32_t road) {
  return drawn(0, 0, ground) && drawn(1, 0, water) && drawn(3, 2, road);
}

void a_tile_turns_dark_and_light_again() {
  auto root = crui::mount<ui>(crui::screen_active());
  check(root.has_value());
  if (!root) return;
  const decoded file{.palette = town, .places = places};
  show(file, false);
  check(tile_shows(0xf2efe9, 0xaad3df, 0xffffff));
  show(file, true);
  check(tile_shows(0x16130d, 0x204955, 0x000000));
  show(file, false);
  check(tile_shows(0xf2efe9, 0xaad3df, 0xffffff));
  // The picture the compiler made is drawn beside it: red, black where the file has white, blue.
  check(drawn(0, 8, 0xff0000) && drawn(8, 8, 0x000000) && drawn(23, 23, 0x0000ff));
}

template <std::size_t Pixels>
using row_of = std::array<std::uint8_t, Pixels * pixel_bytes>;

void true_colour_is_written_pixel_by_pixel() {
  const crui::pixel_writer writer{&crui::lightness_inverted};
  constexpr std::uint8_t rgb[]  = {0xff, 0xff, 0xff, 0xaa, 0xd3, 0xdf};
  constexpr std::uint8_t rgba[] = {0xff, 0xff, 0xff, 0x00, 0xaa, 0xd3, 0xdf, 0x80};  // the alpha is not read
  row_of<2> three{}, four{};
  writer.put_rgb(three, rgb);
  writer.put_rgba(four, rgba);
  check(holds(&three[0], 0x000000) && holds(&three[pixel_bytes], 0x204955));
  check(three == four);
  crui::pixel_writer{}.put_rgb(three, rgb);  // without a rule the colours are the file's
  check(holds(&three[0], 0xffffff) && holds(&three[pixel_bytes], 0xaad3df));
}

int asked = 0;
lv_color_t counted(lv_color_t c) { return ++asked, c; }

void a_rule_is_asked_once_for_each_colour_of_a_palette() {
  crui::pixel_writer writer{&counted};
  writer.palette(town);
  row_of<side * side> row{};
  writer.put_indexed(row, places);
  check(asked == 3);
}

// A damaged file may have more colours than places can name, a colour that is cut off, or name one it lacks.
void a_damaged_palette_reads_nothing_beside_it() {
  std::vector<std::uint8_t> colours(3 * 257, 0xff);
  crui::pixel_writer full{};
  full.palette(colours);
  row_of<1> last{};
  full.put_indexed(last, std::array<std::uint8_t, 1>{255});
  check(holds(&last[0], 0xffffff));
  crui::pixel_writer cut{};
  cut.palette(bytes{town}.first(5));
  row_of<2> two{};
  cut.put_indexed(two, std::array<std::uint8_t, 2>{0, 1});
  check(holds(&two[0], 0xf2efe9) && holds(&two[pixel_bytes], 0x000000));
}

constexpr std::size_t most_bytes = 16;  // of a row or a line in the cases of tests/CMakeLists.txt

// A row and a line of other lengths, and a rule that is null, end the program.
int violation(std::string_view which, std::size_t row_bytes, std::size_t line_bytes) {
  static std::uint8_t row_room[most_bytes]{}, line_room[most_bytes]{};
  const std::span<std::uint8_t> row{row_room, std::min(row_bytes, most_bytes)};
  const bytes line{line_room, std::min(line_bytes, most_bytes)};
  const crui::pixel_writer writer{which == "null" ? nullptr : &crui::color_kept};
  if (which == "indexed") writer.put_indexed(row, line);
  if (which == "rgb") writer.put_rgb(row, line);
  if (which == "rgba") writer.put_rgba(row, line);
  std::printf("no contract violation\n");
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc == 4) return violation(argv[1], static_cast<std::size_t>(std::atoi(argv[2])), static_cast<std::size_t>(std::atoi(argv[3])));
  the_rule_undoes_itself_and_keeps_the_hue();
  a_rule_changes_true_colour();
  a_rule_changes_a_palette();
  a_rule_changes_grey();
  a_ruled_picture_has_the_padding_of_any_other();
  a_rule_may_be_a_lambda();
  a_rule_gets_the_colour_of_the_file();
  a_rule_applied_twice_gives_the_picture_again();
  true_colour_is_written_pixel_by_pixel();
  a_rule_is_asked_once_for_each_colour_of_a_palette();
  a_damaged_palette_reads_nothing_beside_it();
  lv_init();
  lv_display_t* display = lv_display_create(across, across);
  static std::uint8_t band[across * across * 4];
  lv_display_set_buffers(display, band, nullptr, sizeof band, LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(display, &keep);
  a_tile_turns_dark_and_light_again();
  lv_deinit();
  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
