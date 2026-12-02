#pragma once

// Editor stub of crui/signal_gesture.hpp: Signal's gesture limits.

#include <crui/signal_tokens.hpp>
#include <crui/tokens.hpp>

namespace crui::signal {

/// The gesture limits of Signal: gesture.swipe_distance (50 px), .swipe_speed (3 px in each read),
/// .scroll_limit (10 px) and .long_press (400 ms). A pointer takes it: crui::pointer mouse{display, crui::signal::gesture}.
inline constexpr crui::stub::signal_gesture_tokens gesture{};

}  // namespace crui::signal
