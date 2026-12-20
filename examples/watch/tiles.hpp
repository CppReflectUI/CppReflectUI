// Which map tiles show a place, and where: the arithmetic of the "slippy map" that OpenStreetMap's tiles
// follow (Web Mercator, tiles of 256 pixels, 2^zoom of them each way). Nothing here knows a board or a screen
// of the library, so a desk checks it.

#pragma once

#include <array>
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
  const int side           = tile_pixels >> steps;
  return {
    .of   = {.zoom = which.zoom - steps, .x = which.x >> steps, .y = which.y >> steps},
    .left = along * side,
    .top  = down * side,
    .side = side,
  };
}

// One of the four tiles a zoom nearer that show the ground of a tile: `along` and `down` are 0 or 1.
constexpr tile quarter_of(tile which, int along, int down) {
  return {.zoom = which.zoom + 1, .x = which.x * 2 + along, .y = which.y * 2 + down};
}

}  // namespace watch
