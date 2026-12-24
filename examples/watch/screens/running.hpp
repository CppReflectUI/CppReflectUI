#pragma once

// What goes on while its own screen is away: a song, the timer, the stopwatch. Each screen writes its part,
// and the face shows it as a tile that opens the screen.

#include <crui/crui.hpp>

namespace watch {

//! [running]
// The song: whether it plays, how far it is, and whether the face shows it. A song that is paused stays there
// for a while.
inline constinit crui::state song_plays{false};
// sample: begin
inline constinit crui::state<const char*> song_played{"1:44"};
// sample: end
inline constinit crui::state song_on_the_face{false};

// The timer: whether it runs down, and the time left.
inline constinit crui::state timer_runs{false};
inline constinit crui::state<const char*> timer_left{"05:00"};

// The stopwatch: whether it runs, and the minutes and seconds so far.
inline constinit crui::state stopwatch_on{false};
inline constinit crui::state<const char*> stopwatch_ran{"00:00"};
//! [running]

}  // namespace watch
