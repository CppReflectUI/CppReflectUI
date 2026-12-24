#include "tiles.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace watch {
namespace {

constexpr double millionths  = 1'000'000.0;
constexpr double half_a_turn = 180.0;
constexpr double whole_turn  = 360.0;
// Web Mercator ends where the world is a square: further north or south there is no tile.
constexpr double furthest_north = 85.05112878;

struct spot {
  double x;  // in tiles from the west
  double y;  // in tiles from the north
};

spot spot_of(std::int32_t latitude, std::int32_t longitude, int zoom) {
  const double tiles = std::ldexp(1.0, zoom);
  const double north = std::clamp(latitude / millionths, -furthest_north, furthest_north);
  const double angle = north * std::numbers::pi / half_a_turn;
  return {
    .x = (longitude / millionths + half_a_turn) / whole_turn * tiles,
    .y = (1.0 - std::asinh(std::tan(angle)) / std::numbers::pi) / 2.0 * tiles,
  };
}

// The column `x` of a world that is `tiles` wide and goes round.
std::int32_t wrapped(std::int32_t x, std::int32_t tiles) { return ((x % tiles) + tiles) % tiles; }

}  // namespace

tile_view tiles_around(std::int32_t latitude, std::int32_t longitude, int zoom, int across) {
  const spot here             = spot_of(latitude, longitude, zoom);
  const std::int32_t tiles    = std::int32_t{1} << zoom;
  const std::int32_t middle_x = static_cast<std::int32_t>(std::floor(here.x));
  const std::int32_t middle_y = static_cast<std::int32_t>(std::floor(here.y));
  // Where the middle tile's corner lies when the place is the centre of the view.
  const int left = across / 2 - static_cast<int>(std::lround((here.x - middle_x) * tile_pixels));
  const int top  = across / 2 - static_cast<int>(std::lround((here.y - middle_y) * tile_pixels));
  tile_view view{};
  for (int row = 0; row < tiles_a_side; ++row)
    for (int column = 0; column < tiles_a_side; ++column) {
      const std::int32_t y                                        = middle_y + row - 1;
      view[static_cast<std::size_t>(row * tiles_a_side + column)] = {
        .which  = {.zoom = zoom, .x = wrapped(middle_x + column - 1, tiles), .y = y},
        .left   = left + (column - 1) * tile_pixels,
        .top    = top + (row - 1) * tile_pixels,
        .exists = y >= 0 && y < tiles,
      };
    }
  return view;
}

map_point point_of(std::int32_t latitude, std::int32_t longitude, int zoom) {
  const spot here = spot_of(latitude, longitude, zoom);
  return {
    .zoom = zoom,
    .x    = std::llround(here.x * tile_pixels),
    .y    = std::llround(here.y * tile_pixels),
  };
}

points_of_a_way::points_of_a_way(int zoom)
    : zoom_(zoom),
      pixels_a_radian_(std::ldexp(1.0 * tile_pixels, zoom) / (2 * std::numbers::pi)),
      east_(static_cast<float>(pixels_a_radian_ * std::numbers::pi / (half_a_turn * millionths))) {}

void points_of_a_way::start_at(ground_place at) {
  const double latitude = at.latitude / millionths * std::numbers::pi / half_a_turn;
  const double secant   = 1 / std::cos(latitude);
  near_                 = at;
  from_                 = point_of(at.latitude, at.longitude, zoom_);
  first_                = static_cast<float>(pixels_a_radian_ * secant);
  second_               = static_cast<float>(pixels_a_radian_ * secant * std::tan(latitude) / 2);
  started_              = true;
}

map_point points_of_a_way::operator()(ground_place at) {
  constexpr std::int32_t near =
    10'000;  // millionths: about a kilometre, over which a parabola is the curve
  if (!started_ || std::abs(at.latitude - near_.latitude) > near ||
      std::abs(at.longitude - near_.longitude) > near)
    start_at(at);
  constexpr float radian = static_cast<float>(std::numbers::pi / (half_a_turn * millionths));
  const float north      = static_cast<float>(at.latitude - near_.latitude) * radian;
  const float east       = static_cast<float>(at.longitude - near_.longitude) * east_;
  return {
    .zoom = zoom_,
    .x    = from_.x + std::lround(east),
    .y    = from_.y - std::lround(north * (first_ + second_ * north)),
  };
}

ground_place place_of(map_point point) {
  const double pixels = std::ldexp(1.0 * tile_pixels, point.zoom);
  const double east   = static_cast<double>(point.x) / pixels;
  const double across = east - std::floor(east);
  const double down   = std::clamp(static_cast<double>(point.y) / pixels, 0.0, 1.0);
  const double north  = std::atan(std::sinh((1.0 - 2.0 * down) * std::numbers::pi));
  return {
    static_cast<std::int32_t>(std::lround(north * half_a_turn / std::numbers::pi * millionths)),
    static_cast<std::int32_t>(std::lround((across * whole_turn - half_a_turn) * millionths)),
  };
}

namespace {

// The whole part of `a / b` towards the lower number, and what is left, which is never negative.
constexpr std::int64_t floored(std::int64_t a, std::int64_t b) {
  return a / b - (a % b < 0 ? 1 : 0);
}
constexpr int left_over(std::int64_t a, std::int64_t b) {
  return static_cast<int>(a - floored(a, b) * b);
}

}  // namespace

tile_view tiles_at(map_point centre, int across) {
  const std::int32_t tiles    = std::int32_t{1} << centre.zoom;
  const std::int64_t middle_x = floored(centre.x, tile_pixels);
  const std::int64_t middle_y = floored(centre.y, tile_pixels);
  const int left              = across / 2 - left_over(centre.x, tile_pixels);
  const int top               = across / 2 - left_over(centre.y, tile_pixels);
  tile_view view{};
  for (int down = -1; down <= 1; ++down)
    for (int along = -1; along <= 1; ++along) {
      const std::int64_t x = middle_x + along, y = middle_y + down;
      const int slot = left_over(y, tiles_a_side) * tiles_a_side + left_over(x, tiles_a_side);
      view[static_cast<std::size_t>(slot)] = {
        .which =
          {.zoom = centre.zoom,
           .x    = wrapped(static_cast<std::int32_t>(x % tiles), tiles),
           .y    = static_cast<std::int32_t>(y)},
        .left   = left + along * tile_pixels,
        .top    = top + down * tile_pixels,
        .exists = y >= 0 && y < tiles,
      };
    }
  return view;
}

}  // namespace watch
