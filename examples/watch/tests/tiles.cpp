// A desk check of the tile arithmetic, against values worked out apart from it (the formulas of the
// OpenStreetMap wiki's "Slippy map tilenames", in another language). The places are public ones.
#include "../tiles.hpp"

#include <cstdio>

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

}  // namespace

int main() {
  for (const auto check : {&greenwich, &the_world_goes_round, &the_view_is_covered})
    if (const int failed = check(); failed != 0) return failed;
  std::puts("ok");
  return 0;
}
