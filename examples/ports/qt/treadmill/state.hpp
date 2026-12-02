#pragma once

// What the pages read and write. Each is one object for the whole program: a page binds to it,
// and the buttons change it. The rules of the original (how the numbers move) are in logic.cpp.

#include "ui.hpp"

#include <crui/crui.hpp>

#include <mp-units/systems/international.h>
#include <mp-units/systems/si.h>

namespace treadmill {

// The speed counts in tenths of a mile an hour, as the original's buttons step it.
inline constexpr struct tenth_mph final
    : mp_units::named_unit<
        "0.1 mi/h",
        mp_units::mag_ratio<1, 10> * mp_units::international::mile / mp_units::si::hour> {
} tenth_mph;

using speed_t   = mp_units::quantity<tenth_mph, int>;
using seconds_t = mp_units::quantity<mp_units::si::second, int>;

enum class look { light, dark, sporty };

extern crui::state<look> active_look;

// The readings.
extern crui::state<crui::counter> heart_rate;
extern crui::state<crui::counter> elevation;
extern crui::state<crui::counter> incline;  // percent
extern crui::state<speed_t> speed;
extern crui::state<seconds_t> elapsed;
extern crui::state<seconds_t> pace;  // for one mile

// What the machine is doing.
extern crui::state<bool> clock_running;  // the readings count
extern crui::state<bool> auto_mode;      // the switch is on "auto"
extern crui::state<bool> paused;
extern crui::state<bool> runner_moving;  // the dot goes round the track
extern crui::state<crui::counter> runner_frame;

// The readings as text, which the labels show.
extern crui::state<const char*> time_text;
extern crui::state<const char*> pace_text;
extern crui::state<const char*> speed_text;

// What the buttons do.
void start();
void pause();
void stop();
void toggle_mode();
void flatter();
void steeper();
void slower();
void faster();
template <look L>
void choose_look() {
  active_look = L;
}

// The switch shows "manual" while auto mode is off.
constexpr bool is_manual(bool automatic) { return !automatic; }
using manual_mode_t = decltype(crui::computed{&is_manual, auto_mode});
extern manual_mode_t manual_mode;  // defined in logic.cpp, so that its address is known

// Where the dot is for a frame of the track's timeline.
struct spot {
  int x;
  int y;
};
spot runner_at(int frame);

// The frames of one lap, and how many the dot passes in a tick of its task.
inline constexpr int lap_frames = 1000;

// Starts the effects that write the text states. False if LVGL has no memory.
bool start_readouts();

// The clocks of the machine: the counting of the readings, and the automatic mode. Both tick once a second.
crui::task<> run_clock();
crui::task<> run_auto();

// Moves a dot along the track while the machine runs; a page spawns it for its own dot.
crui::task<> follow_runner(crui::view<"image"> runner);

}  // namespace treadmill
