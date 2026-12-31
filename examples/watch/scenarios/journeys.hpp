#pragma once

// What the watch does for its wearer, and the journeys that verify it. The compiler reads both: a case that
// no journey verifies stops the build of the scenarios, and a journey names its cases as objects, so a case
// that is renamed or taken away does not compile.
//
// A feature is a struct here and a file, or two, of scenarios beside it.

#include "scenarios.hpp"

#include <crui/features.hpp>
#include <crui/scenario.hpp>
#include <crui/task.hpp>

namespace watch {

struct features {
  struct launcher {
    static constexpr crui::feature about{
      .title = "The applications",
      .tells =
        "A swipe up from the bottom edge shows the watch's applications on a grid. "
        "The one at the centre is the choice, and a press of the bezel opens it."
    };
    static constexpr crui::use_case opens{
      .says = "A swipe up from the bottom edge shows the applications"
    };
    static constexpr crui::use_case pull{
      .says = "A pull of the grid brings the next application to the centre"
    };
    static constexpr crui::use_case bezel{
      .says = "A step of the bezel brings the next application to the centre"
    };
    static constexpr crui::use_case tap{.says = "A tap on a tile brings it to the centre"};
    static constexpr crui::use_case flick{.says = "A flick carries the grid two applications on"};
    static constexpr crui::use_case follows{
      .says = "The grid stays under the finger that drags it"
    };
    static constexpr crui::use_case press{
      .says = "A press of the bezel opens the application at the centre"
    };
    static constexpr crui::use_case leave{
      .says = "A swipe down from the top edge goes back to the face"
    };
    static constexpr crui::edge_case tile_edge{
      .says = "A tap on the edge of a tile counts for that tile"
    };
    static constexpr crui::edge_case outside{
      .says = "A finger at the top edge, outside the grid, moves nothing"
    };
    static constexpr crui::edge_case resting{
      .says = "A finger that rests on a tile moves and opens nothing"
    };
    static constexpr crui::edge_case turns{
      .says = "A drag that turns goes the way of the finger, not to a side"
    };
    static constexpr crui::edge_case memory{
      .says = "Dragging the grid again and again uses no more memory"
    };
    static constexpr crui::edge_case again{
      .says = "A second swipe up from the bottom edge leaves the applications as they are"
    };
  };
  struct face {
    static constexpr crui::feature about{
      .title = "The watch face",
      .tells =
        "The face shows the time, the date, the weather, the battery and the "
        "steps. Swipes and the bezel reach what lies beside it."
    };
    static constexpr crui::use_case quick_settings{
      .says = "The quick settings come over the face and leave again"
    };
    static constexpr crui::use_case bezel_on_tiles{
      .says = "The bezel reaches the tiles of the quick settings"
    };
    static constexpr crui::use_case torch{.says = "The torch opens from its tile and goes out"};
    static constexpr crui::use_case volume{.says = "The bezel on the face is the volume"};
    static constexpr crui::use_case volume_buttons{.says = "The volume has its two buttons"};
    static constexpr crui::use_case beside{
      .says =
        "Swipes to the side show the notifications beside the face, and come "
        "back"
    };
    static constexpr crui::use_case weather{.says = "The weather on the face opens its screen"};
    static constexpr crui::edge_case battery{
      .says =
        "The face says how full the battery is and that it charges, and shows "
        "no number without a battery"
    };
    static constexpr crui::edge_case steps{
      .says =
        "The face shows the steps: no number when none are counted, and all of "
        "them past the goal"
    };
    static constexpr crui::edge_case unknown{
      .says =
        "A watch that was told nothing says that it knows no time, and shows no "
        "number"
    };
    static constexpr crui::edge_case swipe_back{.says = "A swipe back during a slide is taken"};
  };
  struct map {
    static constexpr crui::feature about{
      .title = "The map",
      .tells =
        "The map shows the wearer's place on the tiles of the town. A finger "
        "moves it, two fingers size and turn it, the bezel zooms, and a held "
        "finger opens its menu."
    };
    static constexpr crui::use_case place{
      .says =
        "The map shows the place, and draws it another way while there is no "
        "fix"
    };
    static constexpr crui::edge_case tiles{.says = "The map says that tiles have not come"};
    static constexpr crui::use_case drag{.says = "A finger moves the map"};
    static constexpr crui::use_case here{.says = "The menu brings the place back"};
    static constexpr crui::use_case zoom{.says = "The bezel zooms the map"};
    static constexpr crui::use_case menu{.says = "The menu of the map opens and closes"};
    static constexpr crui::use_case names{
      .says = "The wearer chooses the size of the street names"
    };
    static constexpr crui::use_case dark{.says = "DARK turns the map and all on it dark"};
    static constexpr crui::edge_case edges{.says = "A swipe from an edge moves no map"};
    static constexpr crui::use_case pinch{.says = "A pinch sizes the map"};
    static constexpr crui::use_case route_moves{.says = "The route moves with the map"};
    static constexpr crui::use_case twist{.says = "A twist turns the map"};
  };
  struct route {
    static constexpr crui::feature about{
      .title = "The route",
      .tells =
        "The watch asks a service for a way from the wearer's place, and guides "
        "along it turn by turn."
    };
    static constexpr crui::use_case on_the_map{
      .says = "The route is drawn on the map, and is paused and stopped from there"
    };
    static constexpr crui::use_case and_back{
      .says = "The navigation and the map lead to each other, and the route goes on"
    };
    static constexpr crui::use_case followed{
      .says =
        "The guidance follows the wearer along the route, and says when the "
        "route is left"
    };
    static constexpr crui::edge_case missing{
      .says = "Without a place, a connection or a way the navigation says so"
    };
    static constexpr crui::use_case choices{
      .says = "The choices over the route go by bike, and stop the route"
    };
    static constexpr crui::edge_case from_kept{
      .says =
        "Without a fix the route starts at the place the watch kept, and is "
        "followed once a fix comes"
    };
  };
  struct messages {
    static constexpr crui::feature about{
      .title = "Messages",
      .tells =
        "A message of the phone comes over the open screen. The wearer closes "
        "it, and the list keeps the newest."
    };
    static constexpr crui::use_case dismiss{.says = "The wearer dismisses a message"};
    static constexpr crui::use_case arrives{.says = "A message arrives over the open screen"};
    static constexpr crui::edge_case list{.says = "The list keeps the newest eight"};
    static constexpr crui::edge_case silent{
      .says = "A watch that blinks without sound takes no chime"
    };
    static constexpr crui::edge_case way_back{
      .says = "A closed message does not come back on the way back"
    };
    static constexpr crui::edge_case long_one{
      .says =
        "A message longer than the screen is shown from its title, and dragged "
        "to its end"
    };
    static constexpr crui::edge_case over_torch{
      .says = "A message over the torch leaves the torch as it was"
    };
  };
  struct buttons {
    static constexpr crui::feature about{
      .title   = "The filled buttons",
      .tells   = "The small applications share one filled button.",
      .chapter = crui::no_chapter<"a look that several screens share, and nothing the wearer does">
    };
    static constexpr crui::use_case readable{
      .says = "The word on a filled button stays readable, also under a finger"
    };
  };
  struct motion {
    static constexpr crui::feature about{
      .title = "How the watch moves",
      .tells =
        "What is under a finger follows it, and the device says how many frames it drew meanwhile.",
      .chapter = crui::no_chapter<"a measure of the device, and nothing the wearer does">
    };
    static constexpr crui::use_case follows{
      .says = "A page, the grid of applications and the map move with the finger"
    };
  };
  struct music {
    static constexpr crui::feature about{
      .title = "The player",
      .tells =
        "The player plays the songs of the card. Swipes change the track, and "
        "the bezel is the volume."
    };
    static constexpr crui::use_case pause_and_next{
      .says = "The wearer pauses, goes on and takes the next track"
    };
    static constexpr crui::use_case previous{.says = "A swipe to the right is the track before"};
    static constexpr crui::use_case volume{
      .says = "The bezel is the volume, and the ring shows it"
    };
    static constexpr crui::use_case goes_on{.says = "The song goes on after the player is left"};
    static constexpr crui::edge_case none{.says = "A card that holds no music is said"};
  };
  struct running {
    static constexpr crui::feature about{
      .title = "What runs",
      .tells =
        "A song, a timer and a stopwatch that run show on the face, and a tap "
        "opens each."
    };
    static constexpr crui::use_case song{
      .says = "A song is on the face, and a tap opens the player"
    };
    static constexpr crui::edge_case paused{.says = "A paused song stays for five minutes"};
    static constexpr crui::edge_case all{
      .says =
        "The song, the timer and the stopwatch show together, each with a tile "
        "of its own"
    };
  };
  struct agenda {
    static constexpr crui::feature about{
      .title = "The agenda",
      .tells =
        "The agenda shows the entries of the wearer's calendar day by day, with "
        "the one of now at the centre."
    };
    static constexpr crui::use_case passes{.says = "The agenda follows the clock"};
    static constexpr crui::edge_case lengths{
      .says = "Days with many entries, with one and with none are shown"
    };
    static constexpr crui::edge_case midnight{
      .says = "At midnight the agenda turns to the next day"
    };
    static constexpr crui::edge_case empty{.says = "An agenda with nothing to show says why"};
    static constexpr crui::edge_case polish{.says = "A calendar in Polish shows its letters"};
    static constexpr crui::use_case now{.says = "The time shows where now stands in the agenda"};
  };
  struct wifi {
    static constexpr crui::feature about{
      .title = "Wi-Fi",
      .tells =
        "The wearer joins a network on the watch, with a password typed on "
        "groups of letters."
    };
    static constexpr crui::use_case join{
      .says = "A new network is joined with a password typed on the watch"
    };
    static constexpr crui::edge_case refused{.says = "A wrong password is said, and typed again"};
    static constexpr crui::edge_case wrong_group{.says = "A wrong group of letters costs one tap"};
    static constexpr crui::use_case open_and_forget{
      .says = "An open network needs no password, and a known one can be forgotten"
    };
    static constexpr crui::edge_case off{.says = "Wi-Fi that did not start says so"};
  };
  struct rest {
    static constexpr crui::feature about{
      .title = "The screen's rest",
      .tells =
        "The screen dims and goes dark when the wearer does not look at it, and "
        "lights again for a wrist, a touch, the bezel and what calls."
    };
    static constexpr crui::use_case arm{
      .says =
        "The screen dims and goes off when the arm goes down, and lights when "
        "it comes up"
    };
    static constexpr crui::edge_case touch{.says = "A touch on a dark screen only lights it"};
    static constexpr crui::edge_case bezel{
      .says = "The bezel lights a dark screen and does nothing else"
    };
    static constexpr crui::use_case message{
      .says = "An arriving mail lights the screen for a while"
    };
    static constexpr crui::edge_case torch{.says = "The torch keeps its light"};
    static constexpr crui::use_case alarm{
      .says = "An alarm lights the screen until it is switched off"
    };
    static constexpr crui::use_case timer{
      .says = "A timer whose time is up lights the screen until it is answered"
    };
    static constexpr crui::use_case pairing{
      .says = "The code of a phone lights the screen until it is typed"
    };
    static constexpr crui::use_case levels{
      .says =
        "The wearer chooses when the screen rests: while the arm is down, also "
        "while it lies still, or never"
    };
  };
  struct settings {
    static constexpr crui::feature about{
      .title   = "What the wearer set",
      .tells   = "What the wearer sets on the watch outlives a restart.",
      .chapter = crui::no_chapter<"the chapter of each setting says that the watch keeps it">
    };
    static constexpr crui::use_case set{.says = "Everything a wearer can set is set"};
    static constexpr crui::use_case kept{.says = "What was set is back after a restart"};
    static constexpr crui::edge_case was_muted{.says = "A watch that was muted stays silent"};
    static constexpr crui::edge_case was_loud{
      .says = "A watch that was not muted calls with sound"
    };
  };
  struct restart {
    static constexpr crui::feature about{
      .title = "The restart",
      .tells = "A full hold on RESTART, or of the bezel, starts the watch anew."
    };
    static constexpr crui::edge_case tap{.says = "A tap on RESTART does nothing"};
    static constexpr crui::edge_case short_hold{.says = "A short hold on RESTART does nothing"};
    static constexpr crui::use_case hold{.says = "A full hold on RESTART asks for a restart once"};
    static constexpr crui::edge_case interrupted{.says = "A message ends a hold on RESTART"};
    static constexpr crui::use_case bezel{.says = "A held bezel asks for a restart too"};
  };
  struct calls {
    static constexpr crui::feature about{
      .title = "How the watch calls",
      .tells =
        "The wearer chooses how an alarm and a timer call: with sound, with a "
        "blinking screen, or with both."
    };
    static constexpr crui::use_case tile{.says = "The tile chooses how a call is made"};
    static constexpr crui::edge_case motor{.says = "A platform with a motor offers vibration"};
    static constexpr crui::use_case alarm_blink{.says = "An alarm that blinks makes no sound"};
    static constexpr crui::use_case alarm_sound{.says = "An alarm that sounds does not blink"};
    static constexpr crui::use_case timer_both{.says = "A timer sounds and blinks"};
  };
};

namespace scenarios {

// The applications (launcher.cpp, launcher_finger.cpp).
crui::task<> an_application_comes_to_the_centre(crui::scenario&, stage);
crui::task<> a_pull(crui::scenario&, stage);
crui::task<> a_flick(crui::scenario&, stage);
crui::task<> open_and_leave(crui::scenario&, stage);
crui::task<> a_resting_finger_moves_nothing(crui::scenario&, stage);
crui::task<> the_grid_follows_the_finger(crui::scenario&, stage);
crui::task<> the_grid_goes_the_way_of_the_finger(crui::scenario&, stage);
crui::task<> a_tap_brings_a_tile_to_the_centre(crui::scenario&, stage);
crui::task<> dragging_keeps_no_memory(crui::scenario&, stage);
crui::task<> a_second_swipe_up_changes_nothing(crui::scenario&, stage);

// The watch face (face.cpp).
crui::task<> the_quick_settings(crui::scenario&, stage);
crui::task<> the_bezel_on_the_tiles(crui::scenario&, stage);
crui::task<> the_torch_from_its_tile(crui::scenario&, stage);
crui::task<> the_bezel_is_the_volume(crui::scenario&, stage);
crui::task<> the_buttons_of_the_volume(crui::scenario&, stage);
crui::task<> the_pages_beside_the_face(crui::scenario&, stage);
crui::task<> the_weather_from_the_face(crui::scenario&, stage);
crui::task<> the_battery_on_the_face(crui::scenario&, stage);
crui::task<> the_steps_on_the_face(crui::scenario&, stage);
crui::task<> the_face_before_anything_is_known(crui::scenario&, stage);
crui::task<> a_swipe_back_during_a_slide(crui::scenario&, stage);

// The map (map.cpp).
crui::task<> the_map_shows_the_place(crui::scenario&, stage);
crui::task<> missing_tiles_are_said(crui::scenario&, stage);
crui::task<> a_finger_moves_the_map(crui::scenario&, stage);
crui::task<> the_menu_brings_the_place_back(crui::scenario&, stage);
crui::task<> the_bezel_zooms(crui::scenario&, stage);
crui::task<> the_menu_opens_and_closes(crui::scenario&, stage);
crui::task<> the_names_are_sized(crui::scenario&, stage);
crui::task<> dark_turns_the_map_and_back(crui::scenario&, stage);
crui::task<> an_edge_swipe_moves_no_map(crui::scenario&, stage);

// The map (map_fingers.cpp).
crui::task<> a_pinch_sizes_the_map(crui::scenario&, stage);
crui::task<> the_route_moves_with_the_map(crui::scenario&, stage);
crui::task<> a_twist_turns_the_map(crui::scenario&, stage);

// The route (route.cpp).
crui::task<> the_route_is_on_the_map(crui::scenario&, stage);
crui::task<> the_route_and_the_way_back(crui::scenario&, stage);
crui::task<> the_route_is_followed(crui::scenario&, stage);
crui::task<> what_keeps_a_route_away(crui::scenario&, stage);
crui::task<> the_choices_over_the_route(crui::scenario&, stage);
crui::task<> a_route_from_the_kept_place(crui::scenario&, stage);

// Messages (messages.cpp).
crui::task<> a_message_is_dismissed(crui::scenario&, stage);
crui::task<> a_message_arrives(crui::scenario&, stage);
crui::task<> the_list_keeps_the_newest(crui::scenario&, stage);
crui::task<> a_silent_watch_takes_no_chime(crui::scenario&, stage);
crui::task<> the_way_back_past_a_message(crui::scenario&, stage);
crui::task<> a_long_message_is_read(crui::scenario&, stage);
crui::task<> the_torch_under_a_message(crui::scenario&, stage);

// How the watch moves (motion.cpp).
crui::task<> what_moves_under_a_finger(crui::scenario&, stage);
// The filled buttons (buttons.cpp).
crui::task<> the_word_under_a_finger(crui::scenario&, stage);

// The player (music.cpp).
crui::task<> pause_and_next(crui::scenario&, stage);
crui::task<> previous(crui::scenario&, stage);
crui::task<> louder(crui::scenario&, stage);
crui::task<> goes_on(crui::scenario&, stage);
crui::task<> none(crui::scenario&, stage);

// What runs (running.cpp).
crui::task<> the_song(crui::scenario&, stage);
crui::task<> a_paused_song(crui::scenario&, stage);
crui::task<> all_at_once(crui::scenario&, stage);

// The agenda (agenda.cpp).
crui::task<> a_day_that_passes(crui::scenario&, stage);
crui::task<> days_of_other_lengths(crui::scenario&, stage);
crui::task<> midnight(crui::scenario&, stage);
crui::task<> nothing_to_show(crui::scenario&, stage);
crui::task<> polish_letters(crui::scenario&, stage);
crui::task<> the_time_marks_now(crui::scenario&, stage);

// Wi-Fi (wifi.cpp).
crui::task<> join_a_new_one(crui::scenario&, stage);
crui::task<> a_wrong_password(crui::scenario&, stage);
crui::task<> a_wrong_group(crui::scenario&, stage);
crui::task<> open_and_forget(crui::scenario&, stage);
crui::task<> the_radio_does_not_run(crui::scenario&, stage);

// The screen's rest (rest.cpp).
crui::task<> the_arm_goes_down_and_up(crui::scenario&, stage);
crui::task<> a_touch_only_wakes(crui::scenario&, stage);
crui::task<> the_bezel_only_wakes(crui::scenario&, stage);
crui::task<> a_message_wakes(crui::scenario&, stage);
crui::task<> the_torch_stays_lit(crui::scenario&, stage);
crui::task<> an_alarm_wakes(crui::scenario&, stage);
crui::task<> a_timer_wakes(crui::scenario&, stage);
crui::task<> a_phone_that_pairs_wakes(crui::scenario&, stage);
crui::task<> each_level_of_the_setting(crui::scenario&, stage);

// What the wearer set (settings.cpp).
crui::task<> everything_is_set(crui::scenario&, stage);
crui::task<> everything_is_back(crui::scenario&, stage);
crui::task<> a_mute_stays_silent(crui::scenario&, stage);
crui::task<> sound_stays_on(crui::scenario&, stage);

// The restart (restart.cpp).
crui::task<> a_tap_does_nothing(crui::scenario&, stage);
crui::task<> a_short_hold_does_nothing(crui::scenario&, stage);
crui::task<> a_hold_asks_once(crui::scenario&, stage);
crui::task<> a_message_ends_the_hold(crui::scenario&, stage);
crui::task<> the_bezel_holds_too(crui::scenario&, stage);

// How the watch calls (calls.cpp).
crui::task<> the_tile_goes_round(crui::scenario&, stage);
crui::task<> a_motor_adds_its_ways(crui::scenario&, stage);
crui::task<> an_alarm_blinks(crui::scenario&, stage);
crui::task<> an_alarm_sounds(crui::scenario&, stage);
crui::task<> a_timer_blinks_and_sounds(crui::scenario&, stage);
}  // namespace scenarios

struct journeys {
  using the = features::launcher;

  static constexpr crui::journey<
    &scenarios::an_application_comes_to_the_centre, the::opens, the::pull, the::bezel,
    the::tile_edge>
    launcher_choice{.title = "An application comes to the centre"};
  static constexpr crui::journey<&scenarios::a_pull, the::pull, the::outside> launcher_pull{
    .title = "A pull of the grid"
  };
  static constexpr crui::journey<&scenarios::a_flick, the::flick> launcher_flick{
    .title = "A flick of the grid",
    .place = crui::on_desk<"the flick lasts 50 ms, and a frame of the board takes 30 to 45 ms">
  };
  static constexpr crui::journey<&scenarios::open_and_leave, the::press, the::opens, the::leave>
    launcher_open_and_leave{.title = "A press opens the choice and swipes leave"};
  static constexpr crui::journey<
    &scenarios::a_resting_finger_moves_nothing, the::resting, the::follows>
    launcher_resting_finger{.title = "A resting finger moves nothing"};
  static constexpr crui::journey<&scenarios::the_grid_follows_the_finger, the::follows>
    launcher_follows_finger{.title = "The grid follows the finger"};
  static constexpr crui::journey<&scenarios::the_grid_goes_the_way_of_the_finger, the::turns>
    launcher_finger_way{.title = "The grid goes the way of the finger"};
  static constexpr crui::journey<&scenarios::a_tap_brings_a_tile_to_the_centre, the::tap>
    launcher_tap{.title = "A tap brings a tile to the centre"};
  static constexpr crui::journey<&scenarios::dragging_keeps_no_memory, the::memory> launcher_memory{
    .title = "Dragging keeps no memory"
  };
  static constexpr crui::journey<
    &scenarios::a_second_swipe_up_changes_nothing, the::again, the::leave>
    launcher_second_swipe{.title = "A second swipe up changes nothing"};

  static constexpr crui::journey<&scenarios::the_quick_settings, features::face::quick_settings>
    face_quick_settings{.title = "The quick settings come over the face and leave"};
  static constexpr crui::journey<&scenarios::the_bezel_on_the_tiles, features::face::bezel_on_tiles>
    face_bezel_quick_settings{.title = "The bezel reaches the tiles"};
  static constexpr crui::journey<&scenarios::the_torch_from_its_tile, features::face::torch>
    face_torch{.title = "The torch opens from its tile and goes out"};
  static constexpr crui::journey<&scenarios::the_bezel_is_the_volume, features::face::volume>
    face_volume{.title = "The bezel on the face is the volume"};
  static constexpr crui::journey<
    &scenarios::the_buttons_of_the_volume, features::face::volume_buttons>
    face_volume_buttons{.title = "The two buttons of the volume"};
  static constexpr crui::journey<&scenarios::the_pages_beside_the_face, features::face::beside>
    face_beside{.title = "The pages beside the face"};
  static constexpr crui::journey<&scenarios::the_weather_from_the_face, features::face::weather>
    face_weather{.title = "The weather on the face opens its screen"};
  static constexpr crui::journey<&scenarios::the_battery_on_the_face, features::face::battery>
    face_battery{.title = "The battery on the face, charging and absent"};
  static constexpr crui::journey<&scenarios::the_steps_on_the_face, features::face::steps>
    face_steps{.title = "The steps on the face, unknown and past the goal"};
  static constexpr crui::journey<
    &scenarios::the_face_before_anything_is_known, features::face::unknown>
    face_unknown{.title = "The face before anything is known"};
  static constexpr crui::journey<
    &scenarios::a_swipe_back_during_a_slide, features::face::swipe_back>
    face_swipe_back{.title = "A swipe back during a slide is taken"};
  static constexpr crui::journey<&scenarios::the_map_shows_the_place, features::map::place>
    map_place{.title = "The map shows the place"};
  static constexpr crui::journey<&scenarios::missing_tiles_are_said, features::map::tiles>
    map_tiles{.title = "The map says that tiles have not come"};
  static constexpr crui::journey<&scenarios::a_finger_moves_the_map, features::map::drag> map_drag{
    .title = "A finger moves the map"
  };
  static constexpr crui::journey<&scenarios::the_menu_brings_the_place_back, features::map::here>
    map_here{.title = "The menu brings the place back"};
  static constexpr crui::journey<&scenarios::the_bezel_zooms, features::map::zoom> map_zoom{
    .title = "The bezel zooms the map"
  };
  static constexpr crui::journey<&scenarios::the_menu_opens_and_closes, features::map::menu>
    map_menu{.title = "The menu of the map opens and closes"};
  static constexpr crui::journey<&scenarios::the_names_are_sized, features::map::names> map_names{
    .title = "The wearer chooses the size of the street names"
  };
  static constexpr crui::journey<&scenarios::dark_turns_the_map_and_back, features::map::dark>
    map_dark{.title = "DARK turns the map and all on it dark"};
  static constexpr crui::journey<&scenarios::an_edge_swipe_moves_no_map, features::map::edges>
    map_edges{.title = "A swipe from an edge moves no map"};
  static constexpr crui::journey<&scenarios::a_pinch_sizes_the_map, features::map::pinch> map_pinch{
    .title = "A pinch sizes the map"
  };
  static constexpr crui::journey<
    &scenarios::the_route_moves_with_the_map, features::map::route_moves>
    map_route{.title = "The route moves with the map"};
  static constexpr crui::journey<&scenarios::a_twist_turns_the_map, features::map::twist> map_twist{
    .title = "A twist turns the map"
  };
  static constexpr crui::journey<&scenarios::the_route_is_on_the_map, features::route::on_the_map>
    route_on_the_map{.title = "The route on the map, paused and stopped there"};
  static constexpr crui::journey<&scenarios::the_route_and_the_way_back, features::route::and_back>
    route_and_back{.title = "To the route and back to the map"};
  static constexpr crui::journey<&scenarios::the_route_is_followed, features::route::followed>
    route_followed{.title = "The route is followed, and left"};
  static constexpr crui::journey<&scenarios::what_keeps_a_route_away, features::route::missing>
    route_missing{.title = "What keeps a route away"};
  static constexpr crui::journey<&scenarios::the_choices_over_the_route, features::route::choices>
    route_choices{.title = "The choices over the route end it"};
  static constexpr crui::journey<
    &scenarios::a_route_from_the_kept_place, features::route::from_kept>
    route_from_kept_place{.title = "A route from the kept place, with no fix"};
  static constexpr crui::journey<&scenarios::a_message_is_dismissed, features::messages::dismiss>
    message_dismiss{.title = "The wearer dismisses a message"};
  static constexpr crui::journey<&scenarios::a_message_arrives, features::messages::arrives>
    message_arrives{.title = "A message arrives over the open screen"};
  static constexpr crui::journey<&scenarios::the_list_keeps_the_newest, features::messages::list>
    message_list{.title = "The list keeps the newest eight"};
  static constexpr crui::journey<
    &scenarios::a_silent_watch_takes_no_chime, features::messages::silent>
    message_silent{.title = "A watch that blinks without sound takes no chime"};
  static constexpr crui::journey<
    &scenarios::the_way_back_past_a_message, features::messages::way_back>
    message_way_back{.title = "The way back past a message"};
  static constexpr crui::journey<&scenarios::a_long_message_is_read, features::messages::long_one>
    message_long{.title = "A message longer than the screen"};
  static constexpr crui::journey<
    &scenarios::the_torch_under_a_message, features::messages::over_torch>
    message_over_torch{.title = "A message over the torch"};
  static constexpr crui::journey<&scenarios::the_word_under_a_finger, features::buttons::readable>
    button_readable{.title = "The word on a filled button stays readable"};
  static constexpr crui::journey<&scenarios::what_moves_under_a_finger, features::motion::follows>
    motion_follows{.title = "What moves under a finger"};
  static constexpr crui::journey<&scenarios::pause_and_next, features::music::pause_and_next>
    music_pause_and_next{.title = "The wearer pauses, goes on and takes the next track"};
  static constexpr crui::journey<&scenarios::previous, features::music::previous> music_previous{
    .title = "A swipe to the right is the track before"
  };
  static constexpr crui::journey<&scenarios::louder, features::music::volume> music_volume{
    .title = "The bezel is the volume, and the ring shows it"
  };
  static constexpr crui::journey<&scenarios::goes_on, features::music::goes_on> music_goes_on{
    .title = "The song goes on after the player is left"
  };
  static constexpr crui::journey<&scenarios::none, features::music::none> music_none{
    .title = "The card holds no music"
  };
  static constexpr crui::journey<&scenarios::the_song, features::running::song> running_song{
    .title = "A song is on the face, and a tap opens the player"
  };
  static constexpr crui::journey<&scenarios::a_paused_song, features::running::paused>
    running_paused{.title = "A paused song stays for five minutes"};
  static constexpr crui::journey<&scenarios::all_at_once, features::running::all> running_all{
    .title = "The song, the timer and the stopwatch together"
  };
  static constexpr crui::journey<&scenarios::a_day_that_passes, features::agenda::passes>
    agenda_passes{.title = "The agenda follows the clock"};
  static constexpr crui::journey<&scenarios::days_of_other_lengths, features::agenda::lengths>
    agenda_lengths{.title = "Days with many entries, one and none"};
  static constexpr crui::journey<&scenarios::midnight, features::agenda::midnight> agenda_midnight{
    .title = "The agenda at midnight"
  };
  static constexpr crui::journey<&scenarios::nothing_to_show, features::agenda::empty> agenda_empty{
    .title = "An agenda with nothing to show says why"
  };
  static constexpr crui::journey<&scenarios::polish_letters, features::agenda::polish>
    agenda_polish{.title = "A calendar in Polish shows its letters"};
  static constexpr crui::journey<&scenarios::the_time_marks_now, features::agenda::now> agenda_now{
    .title = "The time shows where now stands in the agenda"
  };
  static constexpr crui::journey<&scenarios::join_a_new_one, features::wifi::join> wifi_join{
    .title = "A new network is joined with a password typed on the watch"
  };
  static constexpr crui::journey<&scenarios::a_wrong_password, features::wifi::refused>
    wifi_refused{.title = "A wrong password is said, and typed again"};
  static constexpr crui::journey<&scenarios::a_wrong_group, features::wifi::wrong_group>
    wifi_wrong_group{.title = "A wrong group of letters costs one tap"};
  static constexpr crui::journey<&scenarios::open_and_forget, features::wifi::open_and_forget>
    wifi_open_and_forget{
      .title = "An open network needs no password, and a known one can be forgotten"
    };
  static constexpr crui::journey<&scenarios::the_radio_does_not_run, features::wifi::off> wifi_off{
    .title = "Wi-Fi that did not start says so"
  };
  static constexpr crui::journey<&scenarios::the_arm_goes_down_and_up, features::rest::arm>
    rest_arm{.title = "The arm goes down and comes up"};
  static constexpr crui::journey<&scenarios::a_touch_only_wakes, features::rest::touch> rest_touch{
    .title = "A touch on a dark screen only lights it"
  };
  static constexpr crui::journey<&scenarios::the_bezel_only_wakes, features::rest::bezel>
    rest_bezel{.title = "The bezel lights a dark screen and does nothing else"};
  static constexpr crui::journey<&scenarios::a_message_wakes, features::rest::message> rest_message{
    .title = "An arriving mail lights the screen for a while"
  };
  static constexpr crui::journey<&scenarios::the_torch_stays_lit, features::rest::torch> rest_torch{
    .title = "The torch keeps its light"
  };
  static constexpr crui::journey<&scenarios::an_alarm_wakes, features::rest::alarm> rest_alarm{
    .title = "An alarm lights the screen until it is switched off"
  };
  static constexpr crui::journey<&scenarios::a_timer_wakes, features::rest::timer> rest_timer{
    .title = "A timer whose time is up lights the screen until it is answered"
  };
  static constexpr crui::journey<&scenarios::a_phone_that_pairs_wakes, features::rest::pairing>
    rest_pairing{.title = "The code of a phone lights the screen until it is typed"};
  static constexpr crui::journey<&scenarios::each_level_of_the_setting, features::rest::levels>
    rest_levels{.title = "Each level of the setting"};
  static constexpr crui::journey<&scenarios::everything_is_set, features::settings::set>
    settings_set{
      .title = "Everything a wearer can set, set",
      .place =
        crui::on_desk<"the test image keeps no setting: it shares its flash with the watch's "
                      "own">
    };
  static constexpr crui::journey<&scenarios::everything_is_back, features::settings::kept>
    settings_kept{
      .title = "What was set is back after a restart",
      .place =
        crui::on_desk<"the test image keeps no setting: it shares its flash with the watch's "
                      "own">
    };
  static constexpr crui::journey<&scenarios::a_mute_stays_silent, features::settings::was_muted>
    settings_was_muted{
      .title = "A watch that was muted stays silent",
      .place =
        crui::on_desk<"the test image keeps no setting: it shares its flash with the watch's "
                      "own">
    };
  static constexpr crui::journey<&scenarios::sound_stays_on, features::settings::was_loud>
    settings_was_loud{
      .title = "A watch that was not muted calls with sound",
      .place =
        crui::on_desk<"the test image keeps no setting: it shares its flash with the watch's "
                      "own">
    };
  static constexpr crui::journey<&scenarios::a_tap_does_nothing, features::restart::tap>
    restart_tap{.title = "A tap on RESTART does nothing"};
  static constexpr crui::journey<
    &scenarios::a_short_hold_does_nothing, features::restart::short_hold>
    restart_short_hold{.title = "A short hold on RESTART does nothing"};
  static constexpr crui::journey<&scenarios::a_hold_asks_once, features::restart::hold>
    restart_hold{.title = "A full hold on RESTART asks for a restart once"};
  static constexpr crui::journey<
    &scenarios::a_message_ends_the_hold, features::restart::interrupted>
    restart_interrupted{.title = "A message ends a hold on RESTART"};
  static constexpr crui::journey<&scenarios::the_bezel_holds_too, features::restart::bezel>
    restart_bezel{.title = "A held bezel asks for a restart too"};
  static constexpr crui::journey<&scenarios::the_tile_goes_round, features::calls::tile> call_tile{
    .title = "The tile chooses how a call is made"
  };
  static constexpr crui::journey<&scenarios::a_motor_adds_its_ways, features::calls::motor>
    call_motor{.title = "A platform with a motor offers vibration"};
  static constexpr crui::journey<&scenarios::an_alarm_blinks, features::calls::alarm_blink>
    call_alarm_blink{.title = "An alarm that blinks and makes no sound"};
  static constexpr crui::journey<&scenarios::an_alarm_sounds, features::calls::alarm_sound>
    call_alarm_sound{.title = "An alarm that sounds and does not blink"};
  static constexpr crui::journey<&scenarios::a_timer_blinks_and_sounds, features::calls::timer_both>
    call_timer_both{.title = "A timer that sounds and blinks"};
};

}  // namespace watch
