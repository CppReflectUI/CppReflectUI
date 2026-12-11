#pragma once

// The pages of the watch. Each is defined in its own file, and the shell shows them.

#include <crui/crui.hpp>
#include <crui/shown.hpp>

namespace watch {

extern const crui::page face_page;
extern const crui::page quick_settings_page;
extern const crui::page volume_page;

// The switches of the quick settings, for main's checks.
bool torch_is_on();

}  // namespace watch
