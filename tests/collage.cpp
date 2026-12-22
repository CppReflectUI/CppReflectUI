// crui::collage: the widget shows the pictures where the program put them, as crui::copy_turned places them.

#include <crui/crui.hpp>
#include <crui/collage.hpp>

#include "check.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace {

using namespace crui::units;

constexpr int across = 64, tile = 16;

constinit crui::pixel_room<tile, tile> red_room, green_room;
constinit crui::pixels red{red_room}, green{green_room};
constinit crui::collage_pictures<2> pictures;
constinit crui::state moved{0 * px};
constinit crui::state zoom{crui::scale{256}};

constexpr auto screen = crui::group(
  {.scroll_dir = "none", .size = {across * px, across * px}, .style = crui::style({.bg_color = crui::raw(crui::rgb(0x000000)), .bg_opa = crui::raw(100 * pct), .border_width = crui::raw(0 * px),
                                                               .pad_all = crui::raw(0 * px), .radius = crui::raw(0 * px)})},
  crui::collage({.scale = crui::bind(zoom), .x = crui::bind(moved)}, pictures)
);

constinit std::array<std::uint32_t, across * across> seen{};

void look() {
  lv_refr_now(nullptr);
  lv_draw_buf_t* shot = lv_snapshot_take(lv_screen_active(), LV_COLOR_FORMAT_XRGB8888);
  check(shot != nullptr);
  if (shot == nullptr) return;
  for (int y = 0; y < across; ++y)
    for (int x = 0; x < across; ++x)
      seen[static_cast<std::size_t>(y * across + x)] =
        *reinterpret_cast<const std::uint32_t*>(lv_draw_buf_goto_xy(shot, static_cast<std::uint32_t>(x),
                                                                    static_cast<std::uint32_t>(y))) &
        0xffffffU;
  lv_draw_buf_destroy(shot);
}

std::uint32_t at(int x, int y) { return seen[static_cast<std::size_t>(y * across + x)]; }

void pictures_lie_where_they_are_put(crui::application&) {
  auto root = crui::mount<screen>(crui::screen_active());
  check(root.has_value());
  if (!root) return;
  look();
  check(at(32, 32) == 0x000000);  // an empty collage leaves the background
  pictures.put(0, red, {-tile, -tile});
  pictures.put(1, green, {0, 0});
  look();
  check(at(16, 16) == 0xff0000 && at(31, 31) == 0xff0000 && at(15, 15) == 0x000000);
  check(at(32, 32) == 0x00ff00 && at(47, 47) == 0x00ff00 && at(48, 48) == 0x000000);
  moved = 4 * px;
  look();
  check(at(16, 16) == 0x000000 && at(20, 16) == 0xff0000);
  moved = 0 * px;
  zoom = crui::scale{512};
  look();
  check(at(0, 0) == 0xff0000 && at(63, 63) == 0x00ff00);
  zoom = crui::scale{256};
  pictures.hide(1);
  look();
  check(at(32, 32) == 0x000000 && at(16, 16) == 0xff0000);
  pictures.put_repeated(0, red, {0, 0});
  look();
  check(at(0, 0) == 0xff0000 && at(63, 63) == 0xff0000);
  red.fill(crui::rgb(0x0000ff));
  pictures.changed();
  look();
  check(at(0, 0) == 0x0000ff);
}

void keep(lv_display_t* display, const lv_area_t*, std::uint8_t*) { lv_display_flush_ready(display); }

}  // namespace

int main() {
  crui::application app;
  lv_display_t* display = lv_display_create(across, across);
  if (display == nullptr) return 1;
  static std::uint8_t band[across * across * 4];
  lv_display_set_buffers(display, band, nullptr, sizeof band, LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(display, keep);
  red.fill(crui::rgb(0xff0000));
  green.fill(crui::rgb(0x00ff00));
  pictures_lie_where_they_are_put(app);
  return failures == 0 ? 0 : 1;
}
