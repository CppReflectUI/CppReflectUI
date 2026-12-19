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

}  // namespace watch
