#pragma once

// The pages of the watch. Each is defined in its own file, and the shell shows them.

#include "../guidance.hpp"
#include "../state.hpp"
#include "../tiles.hpp"

#include <crui/color_rule.hpp>
#include <crui/crui.hpp>
#include <crui/pixels.hpp>
#include <crui/shown.hpp>

#include <chrono>
#include <cstdint>
#include <optional>
#include <span>

namespace watch {

extern const crui::page face_page;
extern const crui::page quick_settings_page;
extern const crui::page volume_page;
extern const crui::page applications_page;
extern const crui::page map_page;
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
extern const crui::page wifi_page;
extern const crui::page wifi_network_page;
extern const crui::page wifi_password_page;

// The switches of the quick settings, for main's checks.
bool torch_is_on();

// What plays, for main's checks.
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

// What a platform measures: the steps of the day, and the battery's charge in percent. Nothing is what it
// cannot measure or has not measured yet, as a watch with no battery: the face then shows no number.
struct battery_told {
  int percent;
  bool charging;
};
void set_steps(std::optional<int> today);
void set_battery(std::optional<battery_told> told);
// An invented day, for a host that measures nothing.
void set_sample_day();

// The weather a platform has fetched: how warm it is and the day's highest and lowest, in whole
// degrees Celsius, the sky as the code of the World Meteorological Organization (table 4677, as
// weather services give it), and who the data is from, which the page says.
struct weather_told {
  int sky_code;
  int now;
  int highest;
  int lowest;
  const char* from;
};
void set_weather(weather_told told);
// An invented weather, for a host that fetches none.
void set_sample_weather();

//! [player-told]
// What a platform that plays music tells the player's page: what plays, how far it has played and how long it
// is (nothing when that is not known), and whether it plays. The page copies the texts. Until a platform tells
// it something, the page says that there is no music.
struct music_told {
  const char* title;
  const char* artist;  // "" when the track names none
  std::chrono::seconds played;
  std::chrono::seconds length;
  bool playing;
};
void set_music(const music_told& told);
// The platform found no music to play: the page says so.
void set_no_music();

// What the wearer asked of the player since the platform last took it: to play or to pause, and how many
// tracks on, or back when it is negative.
struct music_wishes {
  std::optional<bool> play{};
  int steps = 0;
};
music_wishes take_music_wishes();
//! [player-told]

// The map: nine pictures of one tile each, around the centre of the view. The page owns the centre: it
// starts at the wearer's place, which a platform tells (`set_map_home`), a finger moves it and a double tap
// changes its zoom. A platform
// asks where the centre is (`map_centre`), works out the tiles there (`tiles_at`, which gives each tile its
// slot), writes a tile's pixels into the picture of its slot and says so (`map_holds`). A slot shows
// nothing until it holds the tile the view wants there.
using map_picture = crui::pixels<tile_pixels, tile_pixels>;
map_picture& map_tile(int slot);
// The rule for the colours of the map, light or dark as the wearer has it. A platform writes a tile's pixels
// through it; after a change it writes the tiles of the view again, and the page shows none of the other kind.
inline crui::color_rule map_colours() {
  return kept.map_dark.get() ? crui::lightness_inverted : crui::color_kept;
}
void set_map_home(map_point where);
// What the satellite receiver says: how many satellites it hears, which the page shows as bars and a
// number, and whether it has a fix. Without one the place last told is one that was kept, and the page
// draws its dot hollow. Until a place is told the page says that there is none.
struct signal_told {
  int heard;
  bool fix;
};
void set_map_signal(signal_told told);
map_point map_centre();
// How large the map draws its street names, which are a part of its tiles: as the tiles have them, or
// magnified from one zoom further out. The wearer chooses it on the map; a platform keeps it and tells it
// after a restart.
void set_map_names(map_names chosen);
map_names map_names_chosen();
void map_holds(int slot, tile which);

// Draws the route on the map, muted while it is paused, or none when none is held.
void draw_on_the_map(const route& told, bool paused);

//! [route-told]
// The guidance: the wearer asks for it on the map, a platform with a receiver tells where the wearer stands,
// and one with a network takes the requests and gives each its answer. The page shows what comes of it, and
// keeps the route itself, so the line and the turns may go when the call returns. The streets are drawn as
// they are told: give them in letters that the fonts of the watch have.
void go_to(ground_place where);
void end_the_route();
// The route is kept meanwhile, and nothing is asked for.
void pause_the_route(bool paused);
void choose_travel(travel how);
void set_the_place(ground_place live);  // from the receiver, never one that was kept
// The place kept of an earlier fix, or none: where a route starts while the receiver knows no place.
void set_the_kept_place(std::optional<ground_place> last);
std::optional<route_request> take_a_route_request();
void set_the_route(
  std::span<const ground_place> line, std::span<const route_turn> turns, std::chrono::seconds takes
);
void set_no_route(answer why);  // `no_route` or `nothing`
// Counts the time of the guidance. The frame calls it once.
void follow_the_guidance();
//! [route-told]

// The word the page shows for a sky code.
const char* sky_of(int code);

// What the watch does with its settings before any page is opened: the alarm looks at the clock, and the timer
// stands at the wearer's time. The frame calls them once.
void watch_for_the_alarm();
void set_the_timer();

// What the platform's speaker is asked for. The ring goes on while the alarm rings or the timer
// is up; a chime is asked for once, by a notification that is shown at once. Neither while the
// wearer's choice of a call has no sound.
bool rings_now();
// The motor's part: true while an alarm rings or the timer is up and the wearer's choice has vibration,
// which is never without a motor (has_motor).
bool vibrates_now();
bool take_a_chime();
int breaths_taken();
int glasses_drunk();

// The day it is where the wearer is: the glasses of another day are counted no more.
void set_day(std::chrono::sys_days today);
int dice_face();

// Where the die's row of numbers starts: the platform gives a number that nobody can foresee.
void seed_the_dice(std::uint32_t with);
const char* sums_result();

// Whether the wearer asked, on the page about the watch, to forget the paired phone: true once
// for each time, for the platform to obey.
bool take_a_forgetting();

}  // namespace watch
