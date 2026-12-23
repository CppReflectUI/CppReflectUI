#pragma once

// The weather that two screens show: the face in a few letters, the weather's own screen in full.

#include <crui/crui.hpp>

namespace watch {

//! [sky]
// Nothing is known until a platform tells it: the screens then say so instead of a number.
inline constinit crui::state weather_known{false};
inline constinit crui::state<const char*> sky_now{"NO WEATHER YET"};
inline constinit crui::state warmth{crui::counter{0}};  // in degrees Celsius
//! [sky]

}  // namespace watch
