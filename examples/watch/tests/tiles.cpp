// A desk check of the tile arithmetic, against values worked out apart from it (the formulas of the
// OpenStreetMap wiki's "Slippy map tilenames", in another language). The places are public ones.
#include "../tiles.hpp"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace {

using watch::placed_tile;
using watch::tile;

constexpr int across = 466;
constexpr int middle = 4;  // of the nine, row by row

// The observatory at Greenwich, at zoom 15: 221 pixels into tile 16383 from the west, 130 into 10900.
int greenwich() {
  const auto view = watch::tiles_around(51'477'900, -1'500, 15, across);
  if (view[middle] != placed_tile{{15, 16383, 10900}, across / 2 - 221, across / 2 - 130, true})
    return 1;
  if (view[0] !=
      placed_tile{{15, 16382, 10899}, across / 2 - 221 - 256, across / 2 - 130 - 256, true})
    return 2;
  if (view[8].which != tile{15, 16384, 10901}) return 3;
  return 0;
}

// Where the equator meets the first meridian, at zoom 1: the world is two tiles each way, so the tile to the
// east is the first again, and there is none in a third row.
int the_world_goes_round() {
  const auto view = watch::tiles_around(0, 0, 1, across);
  if (view[middle] != placed_tile{{1, 1, 1}, across / 2, across / 2, true}) return 4;
  if (view[middle + 1].which.x != 0 || view[middle - 1].which.x != 0) return 5;
  if (!view[1].exists || view[7].exists) return 6;
  return 0;
}

// Wherever the place lies in its tile, the nine tiles cover the whole view.
int the_view_is_covered() {
  constexpr int places[][2]{
    {51'477'900, -1'500},
    {-33'500'000, 18'500'000},
    {40'000'000, 179'999'900},
    {0, 0},
    {89'000'000, 10'000'000},
    {-89'000'000, -179'999'999}
  };
  for (const auto& place : places)
    for (int zoom = 1; zoom <= 18; ++zoom) {
      const auto view = watch::tiles_around(place[0], place[1], zoom, across);
      if (view[0].left > 0 || view[0].top > 0) return 7;
      if (view[8].left + watch::tile_pixels < across || view[8].top + watch::tile_pixels < across)
        return 8;
    }
  return 0;
}

// The same place as a point: 16383 tiles and 221 pixels from the west, 10900 tiles and 130 from the north.
int a_point_is_the_place_in_pixels() {
  const auto point = watch::point_of(51'477'900, -1'500, 15);
  if (point != watch::map_point{15, 16383 * 256 + 221, 10900 * 256 + 130}) return 9;
  return 0;
}

// The tiles of a point are the tiles of its place, each in the slot of its column and row in threes.
int a_tile_has_a_slot_of_its_own() {
  const auto point  = watch::point_of(51'477'900, -1'500, 15);
  const auto around = watch::tiles_around(51'477'900, -1'500, 15, across);
  const auto view   = watch::tiles_at(point, across);
  for (const placed_tile& one : around) {
    const auto slot = static_cast<std::size_t>(one.which.y % 3 * 3 + one.which.x % 3);
    if (view[slot] != one) return 10;
  }
  return 0;
}

// A view that moves one tile to the east keeps six tiles where they were and changes three slots.
int a_move_by_a_tile_changes_three_slots() {
  auto point        = watch::point_of(51'477'900, -1'500, 15);
  const auto before = watch::tiles_at(point, across);
  point.x += watch::tile_pixels;
  const auto after = watch::tiles_at(point, across);
  int kept = 0, changed = 0;
  for (std::size_t slot = 0; slot < before.size(); ++slot) {
    if (after[slot].which == before[slot].which) {
      if (after[slot].left != before[slot].left - watch::tile_pixels) return 11;
      ++kept;
    } else {
      ++changed;
    }
  }
  return kept == 6 && changed == 3 ? 0 : 12;
}

// A view that moves a few pixels moves every tile by as much and changes none.
int a_small_move_changes_no_tile() {
  auto point        = watch::point_of(51'477'900, -1'500, 15);
  const auto before = watch::tiles_at(point, across);
  point.x += 20, point.y -= 30;
  const auto after = watch::tiles_at(point, across);
  for (std::size_t slot = 0; slot < before.size(); ++slot)
    if (after[slot] !=
        placed_tile{before[slot].which, before[slot].left - 20, before[slot].top + 30, true})
      return 13;
  return 0;
}

// A zoom nearer doubles a point's pixels, and a zoom further halves them, also left of the first tile.
static_assert(watch::at_zoom({15, 1000, -6}, 17) == watch::map_point{17, 4000, -24});
static_assert(watch::at_zoom({17, 4001, -23}, 15) == watch::map_point{15, 1000, -6});
static_assert(watch::at_zoom({15, 7, 9}, 15) == watch::map_point{15, 7, 9});

// Tile 16383, 10900 of zoom 15 is the right lower quarter of tile 8191, 5450 of zoom 14, a square of 128
// pixels, and a sixteenth of tile 4095, 2725 of zoom 13. A tile's quarter is a part of it again.
static_assert(
  watch::part_of({15, 16383, 10900}, 1) == watch::tile_part{{14, 8191, 5450}, 128, 0, 128}
);
static_assert(
  watch::part_of({15, 16383, 10900}, 2) == watch::tile_part{{13, 4095, 2725}, 192, 0, 64}
);
static_assert(watch::part_of({15, 5, 7}, 0) == watch::tile_part{{15, 5, 7}, 0, 0, 256});
static_assert(
  watch::part_of(watch::quarter_of({14, 8191, 5450}, 1, 0), 1) ==
  watch::tile_part{{14, 8191, 5450}, 128, 0, 128}
);
static_assert(watch::quarter_of({14, 3, 9}, 0, 1) == watch::tile{15, 6, 19});

// A point gives its place back to within a pixel, which at zoom 15 is 43 millionths of a degree from west to
// east. Around the world it is the same place, and beyond the last row it is the edge of the map.
int a_point_gives_its_place_back() {
  constexpr int a_pixel  = 43;
  constexpr int map_edge = 85'051'129;
  const auto is_near     = [](std::int32_t a, std::int32_t b) {
    return std::abs(a - b) <= a_pixel;
  };
  constexpr int places[][2]{{51'477'900, -1'500}, {-33'500'000, 18'500'000}, {0, 0}};
  for (const auto& place : places) {
    auto point      = watch::point_of(place[0], place[1], 15);
    const auto back = watch::place_of(point);
    if (!is_near(back.latitude, place[0]) || !is_near(back.longitude, place[1])) return 50;
    point.x += std::int64_t{watch::tile_pixels} << 15;
    if (watch::place_of(point) != back) return 51;
    point.y = -1;
    if (!is_near(watch::place_of(point).latitude, map_edge)) return 52;
    point.y = std::int64_t{watch::tile_pixels} << 16;
    if (!is_near(watch::place_of(point).latitude, -map_edge)) return 53;
  }
  return 0;
}

// A way of steps from a metre to some kilometres lies where each of its places does, at both ends of the latitudes
// that people live at, and across the equator and Greenwich.
int a_way_lies_where_its_places_do() {
  constexpr int zoom = 17;
  constexpr int starts[][2]{
    {69'650'000, 18'950'000}, {51'477'900, -1'500}, {200, 100}, {-54'800'000, -68'300'000}
  };
  for (const auto& start : starts) {
    watch::points_of_a_way points{zoom};
    watch::ground_place at{start[0], start[1]};
    for (int step = 0; step < 4000; ++step) {
      const watch::map_point quick = points(at),
                             exact = watch::point_of(at.latitude, at.longitude, zoom);
      if (quick.zoom != zoom || std::abs(quick.x - exact.x) > 1 || std::abs(quick.y - exact.y) > 1)
        return 60;
      const int far = step % 100 == 0 ? 30'000 : 10 + step % 90;
      at.latitude += step % 3 == 0 ? -far : far;
      at.longitude += step % 5 == 0 ? -far : far;
    }
  }
  return 0;
}

}  // namespace

// A tile that did not come because nothing answered is asked for again after two seconds, then after twice
// as long each time, up to half a minute. A tile that came makes the next miss a first one. A miss the server
// answered waits half a minute at once.
int a_miss_is_asked_again_soon() {
  using namespace std::chrono_literals;
  watch::tile_misses misses;
  for (const std::chrono::milliseconds wait : {2s, 4s, 8s, 16s, 30s, 30s})
    if (misses.missed(false) != wait) return 40;
  misses.came();
  if (misses.missed(false) != 2s) return 41;
  misses.came();
  return misses.missed(true) == 30s ? 0 : 42;
}

int main() {
  for (const auto check :
       {&greenwich,
        &the_world_goes_round,
        &the_view_is_covered,
        &a_point_is_the_place_in_pixels,
        &a_point_gives_its_place_back,
        &a_way_lies_where_its_places_do,
        &a_tile_has_a_slot_of_its_own,
        &a_move_by_a_tile_changes_three_slots,
        &a_small_move_changes_no_tile,
        &a_miss_is_asked_again_soon})
    if (const int failed = check(); failed != 0) return failed;
  std::puts("ok");
  return 0;
}
