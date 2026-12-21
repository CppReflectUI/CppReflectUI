// crui::pixels: a picture whose pixels change at run time, followed by an image. The checks read what
// LVGL drew, not the object.

#include <crui/crui.hpp>
#include <crui/pixels.hpp>

#include "check.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>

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

}  // namespace

int main() {
  lv_init();
  lv_display_t* display = lv_display_create(across, across);
  static std::uint8_t band[across * across * 4];
  lv_display_set_buffers(display, band, nullptr, sizeof band, LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(display, &keep);
  an_image_draws_the_pixels_that_were_put();
  a_row_is_the_display_form();
  lv_deinit();
  return failures == 0 ? 0 : 1;
}
