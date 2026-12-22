// editor-check: skip, the test reads the watchers of a state, which the stubs do not declare
// crui::collage: the widget shows the pictures where the program put them, as crui::copy_turned places them.
// Built twice: with no data cache in the settings, and with one so small that a turned collage is copied in
// strips.

#include <crui/crui.hpp>
#include <crui/pixels.hpp>
#include <crui/collage.hpp>

#include "check.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace {

using namespace crui::units;

constexpr int band_lines = 8;  // of the display: a collage is drawn in several bands
constexpr auto bare = crui::style(
  {.bg_color = crui::raw(crui::rgb(0x000000)), .bg_opa = crui::raw(100 * pct), .border_width = crui::raw(0 * px),
   .pad_all = crui::raw(0 * px), .radius = crui::raw(0 * px)}
);
//! [collage]
constexpr int across = 64, tile = 16;

constinit crui::pixel_room<tile, tile> red_room, green_room;
constinit crui::pixels red{red_room}, green{green_room};
constinit crui::collage_pictures<2> pictures;
constinit crui::state moved{0 * px};
constinit crui::state zoom{crui::scale{256}};
constinit crui::state lowered{0 * px};
constinit crui::state heading{crui::decidegrees{0}};

constexpr auto screen = crui::group(
  {.scroll_dir = "none", .size = {across * px, across * px}, .style = bare},
  crui::collage({.scale = crui::bind(zoom), .turn = crui::bind(heading), .x = crui::bind(moved), .y = crui::bind(lowered)},
              pictures)
);
//! [collage]
constinit crui::state times{crui::counter{1}};
constexpr crui::scale times_the_size(crui::counter n) { return {256 * n.value}; }
constinit crui::computed grown{&times_the_size, times};
constexpr auto computed_screen = crui::group(
  {.scroll_dir = "none", .size = {across * px, across * px}, .style = bare},
  crui::collage({.scale = crui::bind(grown)}, pictures)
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

// What the display was sent, band by band.
constinit std::array<std::uint32_t, across * across> sent{};

// The display's bands hold the pixels a snapshot holds.
bool display_is_the_snapshot() {
  lv_obj_invalidate(lv_screen_active());
  lv_refr_now(nullptr);
  look();
  return sent == seen;
}

//! [put]
// Red above and left of the collage's point (0, 0), green below and right of it.
void put_the_two() {
  red.fill(crui::rgb(0xff0000));
  pictures.put(0, red, {-tile, -tile});
  pictures.put(1, green, {0, 0});
}
//! [put]

void pictures_lie_where_they_are_put() {
  look();
  check(at(32, 32) == 0x000000);  // an empty collage leaves the background
  put_the_two();
  look();
  check(at(16, 16) == 0xff0000);
  check(at(31, 31) == 0xff0000 && at(15, 15) == 0x000000);
  check(at(32, 32) == 0x00ff00);
  check(at(47, 47) == 0x00ff00 && at(48, 48) == 0x000000);
}

void the_collage_is_moved_and_sized() {
  put_the_two();
  moved = 4 * px;
  lowered = 2 * px;
  look();
  check(at(16, 18) == 0x000000);
  check(at(20, 18) == 0xff0000);
  moved = 0 * px;
  lowered = 0 * px;
  zoom = crui::scale{512};
  look();
  check(at(0, 0) == 0xff0000 && at(63, 63) == 0x00ff00);
  zoom = crui::scale{256};
}

// A quarter turn clockwise takes what was above and left of the point to above and right of it.
void the_collage_is_turned() {
  put_the_two();
  heading = crui::decidegrees{900};
  look();
  check(at(47, 16) == 0xff0000);
  check(at(16, 47) == 0x00ff00);
  check(at(16, 16) == 0x000000);
  check(display_is_the_snapshot());
  heading = crui::decidegrees{300};
  check(display_is_the_snapshot());
  heading = crui::decidegrees{0};
}

void a_change_of_the_pictures_draws_again() {
  put_the_two();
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
  pictures.hide(0);
}

void a_computed_size_is_followed() {
  auto root = crui::mount<computed_screen>(crui::screen_active());
  check(root.has_value());
  if (!root) return;
  put_the_two();
  look();
  check(at(0, 0) == 0x000000);
  times = crui::counter{2};
  look();
  check(at(0, 0) == 0xff0000);
  times = crui::counter{1};
}

bool followed_by_nothing() {
  using crui::detail::graph_access;
  return graph_access::watchers(moved).empty() && graph_access::watchers(lowered).empty() &&
         graph_access::watchers(zoom).empty() && graph_access::watchers(heading).empty() &&
         graph_access::watchers(pictures.revision()).empty();
}

void an_unmounted_collage_follows_nothing() {
  auto root = crui::mount<screen>(crui::screen_active());
  check(root.has_value());
  if (!root) return;
  check(!followed_by_nothing());
  root->unmount();
  check(followed_by_nothing());
}

void with_the_screen_mounted() {
  auto root = crui::mount<screen>(crui::screen_active());
  check(root.has_value());
  if (!root) return;
  pictures_lie_where_they_are_put();
  the_collage_is_moved_and_sized();
  the_collage_is_turned();
  a_change_of_the_pictures_draws_again();
}

void keep(lv_display_t* display, const lv_area_t* area, std::uint8_t* band) {
  const std::uint32_t stride =
    lv_draw_buf_width_to_stride(static_cast<std::uint32_t>(lv_area_get_width(area)), LV_COLOR_FORMAT_XRGB8888);
  for (std::int32_t y = area->y1; y <= area->y2; ++y, band += stride)
    for (std::int32_t x = area->x1; x <= area->x2; ++x)
      sent[static_cast<std::size_t>(y * across + x)] =
        reinterpret_cast<const std::uint32_t*>(band)[x - area->x1] & 0xffffffU;
  lv_display_flush_ready(display);
}

}  // namespace

int main() {
  crui::application app;
  lv_display_t* display = lv_display_create(across, across);
  if (display == nullptr) return 1;
  lv_display_set_color_format(display, LV_COLOR_FORMAT_XRGB8888);
  alignas(LV_DRAW_BUF_ALIGN) static std::uint8_t band[across * band_lines * 4];
  lv_display_set_buffers(display, band, nullptr, sizeof band, LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(display, keep);
  red.fill(crui::rgb(0xff0000));
  green.fill(crui::rgb(0x00ff00));
  with_the_screen_mounted();
  a_computed_size_is_followed();
  an_unmounted_collage_follows_nothing();
  return failures == 0 ? 0 : 1;
}
