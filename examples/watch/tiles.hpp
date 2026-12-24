// Which map tiles show a place, and where: the arithmetic of the "slippy map" that OpenStreetMap's tiles
// follow (Web Mercator, tiles of 256 pixels, 2^zoom of them each way). Nothing here knows a board or a screen
// of the library, so a desk checks it.

#pragma once

#include "route.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>

namespace watch {

inline constexpr int tile_pixels = 256;
// A view is at most two tiles wide, so three tiles each way cover it wherever the place lies in its tile.
inline constexpr int tiles_a_side = 3;

struct tile {
  int zoom;
  std::int32_t x;  // from the west, wrapped around the world
  std::int32_t y;  // from the north
  friend constexpr bool operator==(const tile&, const tile&) = default;
};

// One tile of a view and where its top left corner lies, in pixels from the view's top left corner.
struct placed_tile {
  tile which;
  int left;
  int top;
  bool exists;  // false above the northernmost or below the southernmost row of the world
  friend constexpr bool operator==(const placed_tile&, const placed_tile&) = default;
};

using tile_view = std::array<placed_tile, tiles_a_side * tiles_a_side>;

// The nine tiles around a place, row by row from the north west, placed so that the place is the centre of a
// view of `across` pixels each way. The place is in millionths of a degree.
tile_view tiles_around(std::int32_t latitude, std::int32_t longitude, int zoom, int across);

// A point of the map at one zoom, in pixels from the north west corner of the world.
struct map_point {
  int zoom;
  std::int64_t x;
  std::int64_t y;
  friend constexpr bool operator==(const map_point&, const map_point&) = default;
};

// The point of a place, which is in millionths of a degree.
map_point point_of(std::int32_t latitude, std::int32_t longitude, int zoom);
// The points of many places that lie near one another, as those of a route do: the same as `point_of` to within a
// pixel up to a zoom of 17, at a small part of its cost, which on a small chip is the arithmetic in double.
class points_of_a_way {
 public:
  explicit points_of_a_way(int zoom);
  map_point operator()(ground_place at);

 private:
  void start_at(ground_place at);

  int zoom_;
  double pixels_a_radian_;
  ground_place near_{};
  map_point from_{};
  float first_  = 0;  // of the way north, and of its square: pixels for radians
  float second_ = 0;
  float east_   = 0;  // pixels for a millionth of a degree
  bool started_ = false;
};
// The place of a point: a map that was moved around the world gives the place itself.
ground_place place_of(map_point point);

// The nine tiles around a point, placed so that the point is the centre of a view of `across` pixels each
// way. A tile's slot is its column and its row counted in threes, so a tile keeps its slot while a moving
// view holds it, and a view that moves on by a tile changes three slots.
tile_view tiles_at(map_point centre, int across);

// The same point of the ground at another zoom: each zoom nearer doubles the pixels.
constexpr std::int64_t at_steps(std::int64_t pixels, int nearer) {
  return nearer >= 0 ? pixels * (std::int64_t{1} << nearer) : pixels >> -nearer;
}
constexpr map_point at_zoom(map_point point, int zoom) {
  return {
    .zoom = zoom,
    .x    = at_steps(point.x, zoom - point.zoom),
    .y    = at_steps(point.y, zoom - point.zoom)
  };
}

// Where a tile lies in the tile that shows the same ground `steps` zooms further out: that tile, and the
// square of it, in pixels, that the tile is. A map shows that square enlarged until the tile has come.
struct tile_part {
  tile of;
  int left;
  int top;
  int side;
  friend constexpr bool operator==(const tile_part&, const tile_part&) = default;
};
constexpr tile_part part_of(tile which, int steps) {
  const std::int32_t along = which.x & ((std::int32_t{1} << steps) - 1);
  const std::int32_t down  = which.y & ((std::int32_t{1} << steps) - 1);
  const int wide           = tile_pixels >> steps;
  return {
    .of   = {.zoom = which.zoom - steps, .x = which.x >> steps, .y = which.y >> steps},
    .left = along * wide,
    .top  = down * wide,
    .side = wide,
  };
}

// One of the four tiles a zoom nearer that show the ground of a tile: `along` and `down` are 0 or 1.
constexpr tile quarter_of(tile which, int along, int down) {
  return {.zoom = which.zoom + 1, .x = which.x * 2 + along, .y = which.y * 2 + down};
}

// The tries of a map that did not bring their tile, one after another. When no answer came at all (no
// connection, or one that broke), the map asks again soon and waits longer after each further miss:
// the first wait keeps a connection that fails at once from being tried in a loop. When the server
// answered and refused, the map waits the longest time at once.
inline constexpr std::chrono::milliseconds first_wait{2'000};
inline constexpr std::chrono::milliseconds longest_wait{30'000};
inline constexpr int wait_grows = 2;
struct tile_misses {
  std::chrono::milliseconds next = first_wait;

  // A tile came: the next miss is a first one again.
  constexpr void came() { next = first_wait; }

  // A tile did not come: how long the map waits before it asks again.
  constexpr std::chrono::milliseconds missed(bool an_answer_came) {
    const auto wait = an_answer_came ? longest_wait : next;
    next            = std::min(next * wait_grows, longest_wait);
    return wait;
  }
};

}  // namespace watch
