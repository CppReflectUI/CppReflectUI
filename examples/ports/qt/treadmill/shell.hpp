#pragma once

// The window: the main screen, and the splash screen over it for the first seconds.

#include "sizes.hpp"

#include <crui/crui.hpp>

namespace treadmill {

// Builds the window on `screen` and starts what follows the state. False if LVGL has no memory.
bool start(crui::obj screen);

}  // namespace treadmill
