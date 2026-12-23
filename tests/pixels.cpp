// crui::pixels: a picture whose pixels change at run time, followed by an image. The checks read what
// LVGL drew, not the object.

#include <crui/crui.hpp>
#include <crui/pixels.hpp>

#include "check.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>

// A side is from 1 to the 65,535 that LVGL's sixteen bits hold.
static_assert(crui::detail::most_pixels_a_side == 65'535);
static_assert(crui::detail::pixel_size<1, 1> && crui::detail::pixel_size<65'535, 65'535>);
static_assert(!crui::detail::pixel_size<0, 1> && !crui::detail::pixel_size<1, 0>);
static_assert(!crui::detail::pixel_size<-1, 1> && !crui::detail::pixel_size<1, -1>);
static_assert(!crui::detail::pixel_size<65'536, 1> && !crui::detail::pixel_size<1, 65'536>);

// A row is its pixels, rounded up to the next multiple of LVGL's stride alignment.
constexpr std::size_t three = 3 * crui::detail::bytes_of_a_pixel;
static_assert(crui::detail::row_bytes(3) >= three && crui::detail::row_bytes(3) < three + LV_DRAW_BUF_STRIDE_ALIGN);
static_assert(crui::detail::row_bytes(3) % LV_DRAW_BUF_STRIDE_ALIGN == 0);

namespace {

constexpr int side = 16;
constinit crui::pixel_room<side, side> room;
constinit crui::pixels picture{room};

constexpr auto ui = crui::group(
  {.size = {side * crui::px, side * crui::px}}, crui::image({.id = "shown", .src = crui::bind(picture)})
);

constexpr lv_color_t red = crui::rgb(0xff0000);
constexpr lv_color_t blue = crui::rgb(0x0000ff);
constexpr lv_color_t green = crui::rgb(0x00ff00);

// What the display was sent: only what LVGL was told to draw again reaches it, so a picture whose change
// tells nobody stays as it was here. A snapshot would draw the widget anew and prove nothing.
constexpr int across = 64;
constinit std::uint8_t frame[across * across * 4]{};
constexpr std::size_t pixel_bytes = LV_COLOR_DEPTH == 16 ? 2 : 4;

void keep(lv_display_t* display, const lv_area_t* area, std::uint8_t* sent) {
  const std::size_t wide = static_cast<std::size_t>(lv_area_get_width(area)) * pixel_bytes;
  for (std::int32_t y = area->y1; y <= area->y2; ++y, sent += wide)
    std::copy_n(sent, wide, frame + (static_cast<std::size_t>(y) * across + static_cast<std::size_t>(area->x1)) * pixel_bytes);
  lv_display_flush_ready(display);
}

// The colour the display holds at a place, as 0xRRGGBB, after LVGL drew what it was told to.
unsigned drawn_at(unsigned x, unsigned y) {
  lv_refr_now(nullptr);
  const std::uint8_t* p = frame + (static_cast<std::size_t>(y) * across + x) * pixel_bytes;
  if (pixel_bytes == 2) {
    const unsigned packed = static_cast<unsigned>(p[1] << 8 | p[0]);
    return (packed >> 11) << 19 | ((packed >> 5) & 0x3f) << 10 | (packed & 0x1f) << 3;
  }
  return static_cast<unsigned>(p[2] << 16 | p[1] << 8 | p[0]);
}

// Sixteen bits keep five bits of red and blue and six of green: the top bits are what is compared.
bool near(unsigned drawn, unsigned wanted) { return (drawn & 0xf8fcf8) == (wanted & 0xf8fcf8); }

void an_image_draws_the_pixels_that_were_put() {
  auto root = crui::mount<ui>(crui::screen_active());
  check(root.has_value());
  if (!root) return;
  picture.fill(red);
  picture.changed();
  check(near(drawn_at(0, 0), 0xff0000) && near(drawn_at(side - 1, side - 1), 0xff0000));

  picture.fill(blue);
  // Other pixels under the same object: the image draws them after changed(), and again after the next.
  picture.put(3, 5, green);
  picture.changed();
  check(near(drawn_at(0, 0), 0x0000ff));
  check(near(drawn_at(3, 5), 0x00ff00) && near(drawn_at(5, 3), 0x0000ff));
  picture.fill(green);
  picture.changed();
  check(near(drawn_at(8, 8), 0x00ff00));
}

void a_row_is_the_display_form() {
  check(picture.row(0).size() == side * picture.pixel_bytes());
  check(picture.width() == side && picture.height() == side);
  check(picture.rows().size() == side * picture.stride() && picture.rows().data() == picture.row(0).data());
  check(picture.row(1).data() == picture.rows().data() + picture.stride());
  picture.put(1, 2, red);
  const auto row = picture.row(2);
  if (picture.pixel_bytes() == 2)
    check(row[2] == 0x00 && row[3] == 0xf8);  // RGB565, the low byte first
  else
    check(row[4] == 0x00 && row[5] == 0x00 && row[6] == 0xff);  // blue, green, red
}

// What LVGL is told of the picture.
void the_description_is_the_pictures_own() {
  const lv_image_dsc_t* described = picture.source().get();
  check(described->header.magic == LV_IMAGE_HEADER_MAGIC);
  check(described->header.w == side && described->header.h == side);
  check(described->header.stride == picture.stride());
  check(described->data == picture.rows().data() && described->data_size == picture.rows().size());
}

// The rows of a picture that is only read are the same bytes.
void a_picture_read_shows_the_same_rows() {
  static_assert(std::is_same_v<decltype(picture.rows()), std::span<std::uint8_t>>);
  const auto& read_only = std::as_const(picture);
  static_assert(std::is_same_v<decltype(read_only.rows()), std::span<const std::uint8_t>>);
  check(read_only.rows().data() == picture.rows().data() && read_only.rows().size() == side * picture.stride());
}

// The first and the last place of each direction are inside.
void the_corners_are_inside() {
  picture.put(0, 0, red);
  picture.put(side - 1, side - 1, red);
  check(picture.row(0).data() == picture.rows().data() && picture.row(side - 1).size() == side * picture.pixel_bytes());
}

// A place outside the picture ends the program. The numbers come from the command line, so that no compiler
// works the call out beforehand.
int violation(std::string_view which, int x, int y) {
  if (which == "put") picture.put(x, y, red);
  if (which == "row") static_cast<void>(picture.row(y).size());
  std::printf("no contract violation\n");
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc == 4) return violation(argv[1], std::atoi(argv[2]), std::atoi(argv[3]));
  lv_init();
  lv_display_t* display = lv_display_create(across, across);
  static std::uint8_t band[across * across * 4];
  lv_display_set_buffers(display, band, nullptr, sizeof band, LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(display, &keep);
  an_image_draws_the_pixels_that_were_put();
  a_row_is_the_display_form();
  the_description_is_the_pictures_own();
  a_picture_read_shows_the_same_rows();
  the_corners_are_inside();
  lv_deinit();
  return failures == 0 ? 0 : 1;
}
