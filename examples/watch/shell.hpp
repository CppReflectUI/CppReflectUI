#pragma once

// The frame of the watch: the place where its pages are shown.

#include "design/design.hpp"

#include <crui/crui.hpp>

namespace watch {

// The face across, from the token file.
inline constexpr int across = tok.size.face->raw();

// Builds the frame on `screen`, with the page of the current screen in it. False if LVGL has no
// memory for it.
bool start(crui::obj screen);

}  // namespace watch
