#pragma once

// The frame of the machine: the place where its pages are shown.

#include "design/design.hpp"

#include <lv/lv.hpp>

namespace coffee {

// The machine's screen, from the token file.
inline constexpr int width  = tok.size.screen_width->raw();
inline constexpr int height = tok.size.screen_height->raw();

// Builds the frame on `screen`, with the page of the current screen in it. False if LVGL has no
// memory for it.
bool start(lv::obj screen);

}  // namespace coffee
