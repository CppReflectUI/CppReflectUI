#pragma once

// Editor stub of crui/signal_motion.hpp: Signal's durations and easings.

#include <crui/signal_tokens.hpp>
#include <crui/tokens.hpp>

namespace crui::signal {

/// The motion of Signal, the same in every theme: motion.duration.press, .enter and .settle
/// (120, 220 and 480 ms), and the curves motion.ease.out, .in_out and .back (which overshoots).
inline constexpr crui::stub::signal_motion_tokens motion{};

}  // namespace crui::signal
