#pragma once

// The pages of the watch. Each is defined in its own file, and the shell shows them.

#include <crui/crui.hpp>
#include <crui/shown.hpp>

namespace watch {

extern const crui::page face_page;
extern const crui::page quick_settings_page;
extern const crui::page volume_page;
extern const crui::page applications_page;
extern const crui::page navigation_page;
extern const crui::page map_options_page;
extern const crui::page messages_page;
extern const crui::page notification_page;
extern const crui::page media_page;
extern const crui::page agenda_page;
extern const crui::page weather_page;
extern const crui::page timer_page;
extern const crui::page stopwatch_page;
extern const crui::page alarm_page;
extern const crui::page torch_page;
extern const crui::page breath_page;
extern const crui::page water_page;
extern const crui::page dice_page;
extern const crui::page sums_page;
extern const crui::page about_page;

// The switches of the quick settings, for main's checks.
bool torch_is_on();

// What the route avoids and what plays, for main's checks.
bool tolls_are_avoided();
bool music_plays();
const char* track_title();

// The day the agenda shows, counted from the first of its three, and the entry at its centre, for
// main's checks.
int agenda_day();
int agenda_entry();
// The application nearest to the centre of the launcher, counted from the first, and the one the
// grid is on its way to, for main's checks and the scenarios.
int chosen_application();
int heading_application();

// What the small applications hold, for main's checks.
int stopwatch_tenths();
bool stopwatch_runs();
int timer_seconds();
bool timer_is_up();
int alarm_minutes();
bool alarm_is_set();
bool alarm_rings();

// What the platform's speaker is asked for. The ring goes on while the alarm rings or the timer
// is up; a chime is asked for once, by a notification that is shown at once. Neither while the
// watch is muted.
bool rings_now();
bool take_a_chime();
int breaths_taken();
int glasses_drunk();
int dice_face();
const char* sums_result();

}  // namespace watch
