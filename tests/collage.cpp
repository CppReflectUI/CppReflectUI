// editor-check: skip, the test reads the watchers of a state, which the stubs do not declare
// crui::collage: the widget shows the pictures where the program put them, as crui::copy_turned places them.
// The pictures written as its children draw what the same pictures in slots draw.
// Built twice: with no data cache in the settings, and with one so small that a turned collage is copied in
// strips.

#include <crui/crui.hpp>
#include <crui/pixels.hpp>
#include <crui/collage.hpp>

#include "check.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>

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

// ---- the pictures written as its children ----------------------------------------------------------

constinit crui::pixel_room<tile, tile> ground_room, tile_room, marker_room;
constinit crui::pixels ground{ground_room}, corner{tile_room}, marker{marker_room};
constinit crui::state marker_x{0 * px};
constinit crui::state marker_y{0 * px};
constinit crui::state lost{false};
constinit crui::collage_pictures<3> in_slots;

//! [children]
constexpr auto declared_screen = crui::group(
  {.scroll_dir = "none", .size = {across * px, across * px}, .style = bare},
  crui::collage({.scale = crui::bind(zoom), .turn = crui::bind(heading), .x = crui::bind(moved), .y = crui::bind(lowered)},
              crui::image({.inner_align = "tile", .src = crui::bind(ground)}),
              crui::image({.src = crui::bind(corner), .x = -tile * px, .y = -tile * px}),
              crui::image({.hidden = crui::bind(lost), .src = crui::bind(marker), .x = crui::bind(marker_x),
                           .y = crui::bind(marker_y)}))
);
//! [children]
constexpr auto slots_screen = crui::group(
  {.scroll_dir = "none", .size = {across * px, across * px}, .style = bare},
  crui::collage({.scale = crui::bind(zoom), .turn = crui::bind(heading), .x = crui::bind(moved), .y = crui::bind(lowered)},
              in_slots)
);

// Each pixel of each picture another colour, so that one out of place shows.
void paint_the_three() {
  for (int y = 0; y < tile; ++y)
    for (int x = 0; x < tile; ++x) {
      const auto u = static_cast<std::uint32_t>(x * 16), v = static_cast<std::uint32_t>(y * 16);
      ground.put(x, y, crui::rgb(0x400000U | u << 8 | v));
      corner.put(x, y, crui::rgb(0xff0000U | u << 8 | v));
      marker.put(x, y, crui::rgb(u << 16 | 0xff00U | v));
    }
  ground.changed();
  corner.changed();
  marker.changed();
}

void rest() {
  zoom = crui::scale{256};
  heading = crui::decidegrees{0};
  moved = 0 * px;
  lowered = 0 * px;
  marker_x = 0 * px;
  marker_y = 0 * px;
  lost = false;
}

template <const auto& Tree>
std::array<std::uint32_t, across * across> picture_of() {
  auto root = crui::mount<Tree>(crui::screen_active());
  check(root.has_value());
  look();
  return seen;
}

bool declared_is_as_in_slots() {
  in_slots.put_repeated(0, ground, {0, 0});
  in_slots.put(1, corner, {-tile, -tile});
  in_slots.put(2, marker, {marker_x.get().raw(), marker_y.get().raw()});
  if (lost.get()) in_slots.hide(2);
  return picture_of<declared_screen>() == picture_of<slots_screen>();
}

void the_children_draw_what_the_slots_draw() {
  paint_the_three();
  rest();
  check(declared_is_as_in_slots());
  check(seen[0] != 0x000000);  // the ground covers the widget
  marker_x = 5 * px;
  marker_y = -3 * px;
  check(declared_is_as_in_slots());
  moved = 4 * px;
  lowered = -6 * px;
  zoom = crui::scale{384};
  check(declared_is_as_in_slots());
  heading = crui::decidegrees{300};
  check(declared_is_as_in_slots());
  zoom = crui::scale{100};
  heading = crui::decidegrees{900};
  check(declared_is_as_in_slots());
  lost = true;
  check(declared_is_as_in_slots());
  rest();
}

// Draws what was marked, and only that, and says whether the display was then sent what the screen holds. A
// change that marks nothing leaves the display with the picture from before.
bool display_follows(std::array<std::uint32_t, across * across>& before) {
  lv_refr_now(nullptr);
  const auto shown = sent;
  look();
  const bool follows = shown == seen && shown != before;
  before = shown;
  return follows;
}

void each_change_draws_the_children_again() {
  paint_the_three();
  rest();
  auto root = crui::mount<declared_screen>(crui::screen_active());
  check(root.has_value());
  if (!root) return;
  lv_refr_now(nullptr);
  auto before = sent;
  marker_x = 5 * px;
  check(display_follows(before));
  marker_y = 7 * px;
  check(display_follows(before));
  lost = true;
  check(display_follows(before));
  lost = false;
  check(display_follows(before));
  moved = 4 * px;
  check(display_follows(before));
  lowered = 2 * px;
  check(display_follows(before));
  zoom = crui::scale{512};
  check(display_follows(before));
  heading = crui::decidegrees{300};
  check(display_follows(before));
  for (auto* picture : {&ground, &corner, &marker}) {
    picture->fill(crui::rgb(0x102030));
    picture->changed();
    check(display_follows(before));
  }
  rest();
}

bool pictures_followed_by_nothing() {
  using crui::detail::graph_access;
  return graph_access::watchers(marker_x).empty() && graph_access::watchers(marker_y).empty() &&
         graph_access::watchers(lost).empty() && graph_access::watchers(ground.source()).empty() &&
         graph_access::watchers(corner.source()).empty() && graph_access::watchers(marker.source()).empty();
}

std::size_t heap_used() {
  lv_mem_monitor_t monitor;
  lv_mem_monitor(&monitor);
  return monitor.total_size - monitor.free_size;
}

// The bytes of LVGL's heap that the mounted tree takes.
template <const auto& Tree>
std::size_t heap_of() {
  const std::size_t before = heap_used();
  auto root = crui::mount<Tree>(crui::screen_active());
  check(root.has_value());
  return heap_used() - before;
}

// No widget for a picture, nothing on the heap beyond what the slots take, and nothing followed afterwards.
void the_children_cost_no_widget_and_let_go() {
  rest();
  heap_of<declared_screen>();  // the first mount makes what LVGL keeps
  heap_of<slots_screen>();
  check(heap_of<declared_screen>() == heap_of<slots_screen>());
  auto root = crui::mount<declared_screen>(crui::screen_active());
  check(root.has_value());
  if (!root) return;
  check(lv_obj_get_child_count(root->root().raw()) == 0);
  check(!pictures_followed_by_nothing() && !followed_by_nothing());
  root->unmount();
  check(pictures_followed_by_nothing() && followed_by_nothing());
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

// ---- a line over the pictures ---------------------------------------------------------------------------

//! [line]
constexpr std::size_t most_points = 200;
constinit crui::collage_pictures<1> none;
constinit crui::collage_line<most_points> way;
constexpr auto lined_screen = crui::group(
  {.scroll_dir = "none", .size = {across * px, across * px}, .style = bare},
  crui::collage({.scale = crui::bind(zoom), .turn = crui::bind(heading), .x = crui::bind(moved)}, none, way)
);
//! [line]
constexpr std::uint32_t lime = 0x00ff00, blue = 0x0000ff, black = 0x000000;

int count_of(std::uint32_t color) { return static_cast<int>(std::ranges::count(seen, color)); }

// A line that has not been put is zeros from end to end, so that a device can keep its room in slow memory with no
// copy of it in flash.
void a_line_with_no_points_is_all_zeros() {
  const auto bytes = std::as_bytes(std::span{&way, 1});
  check(std::ranges::all_of(bytes, [](std::byte b) { return b == std::byte{0}; }));
}

void a_line_goes_through_its_points() {
  look();
  check(count_of(black) == across * across);  // no points yet
  way.draw_as({.color = crui::rgb(lime), .width = 4 * px});
  check(way.put(std::array<crui::point, 3>{{{-20, 0}, {0, 0}, {0, 20}}}));
  look();
  // Two pixels to each side of the middle, and past each end by a round end.
  check(at(20, 30) == lime && at(20, 33) == lime && at(20, 29) == black && at(20, 34) == black);
  check(at(30, 45) == lime && at(33, 45) == lime && at(29, 45) == black && at(34, 45) == black);
  check(at(11, 32) == lime && at(9, 32) == black && at(32, 53) == lime && at(32, 54) == black);
  check(at(33, 31) == lime);  // the corner is closed
  check(display_is_the_snapshot());
}

void a_line_has_an_edge_on_both_sides() {
  way.draw_as({.color = crui::rgb(lime), .width = 4 * px, .edge_color = crui::rgb(blue), .edge_width = 2 * px});
  look();
  check(at(20, 30) == lime && at(20, 29) == blue && at(20, 28) == blue && at(20, 27) == black);
  check(at(20, 34) == blue && at(20, 35) == blue && at(20, 36) == black);
  check(at(31, 40) == lime);  // the edge of one piece never lies on another
  way.draw_as({.color = crui::rgb(lime), .width = 4 * px});
}

void a_line_moves_with_the_collage_and_keeps_its_width() {
  zoom = crui::scale{128};
  look();
  check(at(24, 30) == lime && at(24, 33) == lime && at(24, 29) == black && at(24, 34) == black);
  check(at(18, 32) == black && at(32, 45) == black);
  zoom = crui::scale{256};
  heading = crui::decidegrees{900};
  look();
  check(at(30, 20) == lime && at(33, 20) == lime && at(29, 20) == black);  // to the left is now up
  check(at(20, 32) == lime && at(45, 32) == black);
  heading = crui::decidegrees{0};
  moved = 5 * px;
  look();
  check(at(16, 32) == lime && at(14, 32) == black && at(38, 45) == lime);
  moved = 0 * px;
}

void a_line_is_placed_and_sized_on_its_own() {
  way.place({10, -10}, crui::scale{128});
  look();
  check(at(32, 22) == lime && at(42, 32) == lime && at(29, 22) == black && at(42, 36) == black);
  const int drawn = none.revision().get().value + way.revision().get().value;
  way.place({10, -10}, crui::scale{128});
  check(none.revision().get().value + way.revision().get().value == drawn);  // the same place draws nothing again
  way.place({0, 0});
  way.hide();
  look();
  check(count_of(black) == across * across);
}

// A line of many points is drawn as its points one by one are, whatever block they lie in, also where most of
// it lies far outside, turned and sized.
void a_long_line_is_all_there() {
  std::array<crui::point, most_points + 1> points{};
  for (int i = 0; i <= static_cast<int>(most_points); ++i)
    points[static_cast<std::size_t>(i)] = {(i - 100) * 4, i % 2 == 0 ? 0 : 3};
  check(!way.put(points));  // one more than the line has room for
  check(way.seen().points.size() == most_points);
  check(way.put(std::span{points}.first(most_points)));
  for (const int turn : {0, 300, 900, 2150}) {
    heading = crui::decidegrees{turn};
    check(display_is_the_snapshot());
    // On both sides of the middle, out to the rim.
    const double angle = turn * 3.14159265358979 / 1800;
    for (int out = -30; out <= 30; out += 3) {
      const double x = out, y = 1.5;
      check(at(static_cast<int>(32 + std::cos(angle) * x - std::sin(angle) * y),
               static_cast<int>(32 + std::sin(angle) * x + std::cos(angle) * y)) == lime);
    }
  }
  heading = crui::decidegrees{0};
}

void a_line_of_one_point_or_none_is_nothing() {
  check(way.put(std::array<crui::point, 1>{{{0, 0}}}));
  look();
  check(count_of(black) == across * across);
  check(way.put(std::span<const crui::point>{}));
  look();
  check(count_of(black) == across * across);
  // Two points at one place are a dot.
  check(way.put(std::array<crui::point, 2>{{{0, 0}, {0, 0}}}));
  look();
  check(at(32, 32) == lime && at(30, 32) == lime && at(28, 32) == black && at(36, 32) == black);
}

// Changed after its screen is gone, the line touches nothing that was let go.
void a_line_over_the_pictures() {
  a_line_with_no_points_is_all_zeros();
  {
    crui::mounted<lined_screen> page;
    check(page.mount(crui::screen_active()).has_value());
    for (const auto part : {&a_line_goes_through_its_points, &a_line_has_an_edge_on_both_sides,
                            &a_line_moves_with_the_collage_and_keeps_its_width, &a_line_is_placed_and_sized_on_its_own,
                            &a_long_line_is_all_there, &a_line_of_one_point_or_none_is_nothing})
      part();
  }
  look();
  const auto before = seen;
  way.hide();
  look();
  check(std::ranges::equal(seen, before));
}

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
  the_children_draw_what_the_slots_draw();
  each_change_draws_the_children_again();
  the_children_cost_no_widget_and_let_go();
  a_line_over_the_pictures();
  return failures == 0 ? 0 : 1;
}
