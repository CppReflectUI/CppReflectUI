#pragma once

// An invented town for the map's tiles: what the checks and the scenarios write where a board writes
// the tiles it fetched.

#include "screens/pages.hpp"
#include "shell.hpp"

#include <crui/crui.hpp>

#include <cstddef>

namespace watch {

// Streets in a grid, blocks of two kinds between them, and water in one tile of five. What a tile shows
// follows from its number, so the town goes on wherever the map is moved.
inline constexpr int street_every   = 64;
inline constexpr int street_wide    = 6;
inline constexpr int block_side     = 32;
inline constexpr int water_every    = 5;
inline constexpr auto street_colour = crui::rgb(0xffffff);
inline constexpr auto ground_colour = crui::rgb(0xf2efe9);
inline constexpr auto block_colour  = crui::rgb(0xd9d0c9);
inline constexpr auto water_colour  = crui::rgb(0xaad3df);

inline auto town_at(tile which, int x, int y) {
  if (x % street_every < street_wide || y % street_every < street_wide) return street_colour;
  if ((which.x + 2 * which.y) % water_every == 0) return water_colour;
  return (x / block_side + y / block_side + which.x + which.y) % 2 == 0 ? block_colour
                                                                        : ground_colour;
}

inline void draw_a_tile(map_picture& picture, tile which) {
  const crui::color_rule rule = map_colours();
  for (int y = 0; y < tile_pixels; ++y)
    for (int x = 0; x < tile_pixels; ++x) picture.put(x, y, rule(town_at(which, x, y)));
  picture.changed();
}

// What a platform does when the map rests: it writes the tiles the view wants into their slots.
inline void draw_the_town() {
  const tile_view view = tiles_at(map_centre(), across);
  for (std::size_t slot = 0; slot < view.size(); ++slot) {
    draw_a_tile(map_tile(static_cast<int>(slot)), view[slot].which);
    map_holds(static_cast<int>(slot), view[slot].which);
  }
}

// The observatory of Greenwich, in millionths of a degree, and a zoom at which streets show.
inline constexpr std::int32_t shown_latitude  = 51'477'928;
inline constexpr std::int32_t shown_longitude = -1'545;
inline constexpr int shown_zoom               = 15;

}  // namespace watch
