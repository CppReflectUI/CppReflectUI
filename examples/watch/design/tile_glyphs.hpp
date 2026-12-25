#pragma once

// The icons of the applications: the font that draws them (font_icon_tile.cpp) holds these, and the launcher says so.

#include <crui/icons.hpp>

#include <string_view>

namespace watch {

inline constexpr std::string_view tile_glyphs = crui::glyphs<
  "alarm", "bell", "calculator", "calendar", "cloud-sun", "dice-five", "drop", "flashlight",
  "hourglass", "info", "map-trifold", "music-notes", "timer", "wind">;

}  // namespace watch
