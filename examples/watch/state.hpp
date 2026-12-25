#pragma once

// What several screens share: which screen the watch shows, and what the wearer has set.
// A value that one screen alone uses lives in that screen's file.

#include "design/design.hpp"
#include "guidance.hpp"

#include <crui/crui.hpp>
#include <crui/keep.hpp>
#include <crui/navigator.hpp>
#include <crui/screen_rest.hpp>

#include <iterator>
#include <utility>

namespace watch {

//! [screens]
// The screens. The quick settings come down over any screen and the applications come up over the
// home screens, so they are the first and the last: a screen that is earlier in this list comes
// from above, and a later one from below.
enum class screen {
  quick_settings,
  map,
  navigation,
  map_options,
  notification,
  media,
  agenda,
  weather,
  timer,
  stopwatch,
  alarm,
  torch,
  breath,
  water,
  dice,
  sums,
  about,
  wifi,
  wifi_network,
  wifi_password,
  home,
  applications
};

// The screen the watch shows and the ones it goes back to. The home screens lie under all others.
inline constinit crui::navigator nav{screen::home};

// The home screens lie side by side: the notifications to the left of the face, the volume to its
// right. A swipe to the side goes from one to the next.
enum class beside { notifications, face, volume };

inline constinit crui::state<beside> side{beside::face};

// Goes `by` home screens on, or back when it is negative, and stays at the first and the last.
inline void go_on(int by) {
  const int last = std::to_underlying(beside::volume);
  const int to   = std::to_underlying(side.get()) + by;
  side           = static_cast<beside>(to < 0 ? 0 : to > last ? last : to);
}

// A swipe to the left shows the next home screen, as a page that is pushed away; one to the right
// the one before.
inline void swiped(crui::swipe way) {
  if (way == crui::swipe::left) go_on(1);
  if (way == crui::swipe::right) go_on(-1);
}

// A finger that swipes over a screen taps nothing on it: a page that takes the swipes, and does
// nothing with them, keeps the click of the release from what lies under the finger.
inline void not_a_tap(crui::swipe) {}

// The torch: a tile of the quick settings opens it, and it lights the whole face.
inline constinit crui::state torch_on{false};

inline void show_the_face() {
  side = beside::face;
  nav.home();
}

// A swipe down that starts at the top edge, on any screen: the quick settings come down over it.
// The applications came up from below, so over them it is the way back.
inline void from_the_top() {
  if (nav.current() == screen::applications) return nav.back();
  nav.go(screen::quick_settings);
}

// A swipe up that starts at the bottom edge goes back from every screen. On the home screens
// nothing is before, and it brings the applications.
inline void open_the_applications() { nav.go(screen::applications); }
//! [screens]

//! [state]
// The time of day and the date, as the watch shows them. The platform's clock writes them:
// until it knows the time, the watch says so.
inline constinit crui::state<const char*> clock{"--:--"};
inline constinit crui::state<const char*> date{"NO TIME YET"};

// Whether the wearer asked for a route and has not ended it.
inline constinit crui::state guided{false};
// The guidance is paused: the route is kept, and nothing is asked or said until it goes on.
inline constinit crui::state route_paused{false};

// The code a phone asks the wearer to type while the two pair, or nothing: the platform writes it.
inline constinit crui::state<const char*> pairing_code{""};

// The volume and the light in percent and in levels, the alarm in minutes after midnight.
inline constexpr crui::counter loudest{100};
inline constexpr crui::counter volume_step{5};
inline constexpr crui::counter brightest{3};
inline constexpr int minutes_a_day = 24 * 60;
inline constexpr crui::counter longest_timer{60};  // minutes
inline constexpr crui::counter most_glasses{12};
inline constexpr int last_day = 100'000;  // in days since 1970: past the year 2200

// How many times the wearer has asked for the watch to start anew: the platform follows it and restarts
// what it runs on. The settings stay, so a platform with a store saves them first.
inline constinit crui::state restarts_asked{crui::counter{0}};

// Asks for the restart, and shows the face, as a watch that has just started does.
inline void ask_for_a_restart() {
  restarts_asked.update([](crui::counter n) { return crui::counter{n.value + 1}; });
  show_the_face();
}

// How large the map writes the names of its streets, as a multiple of how the tiles have them.
enum class map_names { as_drawn, half_again, twice };

// What the wearer has set, and what outlives a restart: a platform with a store gives it to a crui::keeper
// before the watch starts. A value that starts anew each time (the torch, a stopwatch that runs, the breaths)
// is a state elsewhere. The platform follows some of them: the link to the phone, how bright the panel is, and
// the speaker, which is silent while `muted` is on.
struct settings {
  crui::state_between<crui::counter, 0, loudest.value> volume{crui::counter{40}};
  crui::state<bool> muted{false};
  crui::state<bool> popups{true};  // a new notification shows at once
  crui::state<bool> phone{true};
  crui::state_between<crui::counter, 1, brightest.value> brightness{brightest};
  crui::state<crui::rest_when> rests{crui::rest_when::away};  // when the screen goes dark
  crui::state_between<crui::counter, 0, minutes_a_day - 1> alarm{crui::counter{7 * 60}};
  crui::state<bool> alarm_on{false};
  crui::state_between<crui::counter, 1, longest_timer.value> timer{crui::counter{5}};
  crui::state_between<crui::counter, 0, most_glasses.value> glasses{crui::counter{0}};
  // The day the glasses were drunk on, in days since 1970; 0 while the watch knew no day.
  crui::state_between<crui::counter, 0, last_day> glasses_day{crui::counter{0}};
  crui::state<map_names> street_names{map_names::as_drawn};
  crui::state<travel> goes{travel::on_foot};  // how the wearer goes on a route
  crui::state<bool> map_dark{false};          // the map is drawn with its lightness inverted
};
inline constinit settings kept;

// A notification that is shown at once asks for a chime, which the platform takes.
inline constinit bool chime_waits = false;

// One level brighter, and from the brightest to the dimmest.
inline void next_brightness() {
  kept.brightness.update([](crui::counter level) {
    return crui::counter{level.value >= brightest.value ? 1 : level.value + 1};
  });
}

// Never, while the arm is down, and also while the watch lies still: one tap goes on to the next.
inline void next_rest() {
  kept.rests.update([](crui::rest_when now) {
    if (now == crui::rest_when::never) return crui::rest_when::away;
    if (now == crui::rest_when::away) return crui::rest_when::away_or_still;
    return crui::rest_when::never;
  });
}

// The screen rests while nobody looks at the watch. The platform tells it what its motion sensor sees:
// rest.set_attention(crui::attention::away). Only the torch and a
// call that waits for the wearer (light_the_calls in shell.cpp) keep the light.
inline constinit crui::screen_rest rest{{
  .when      = kept.rests,
  .lit_while = torch_on,
  .lit_for   = *tok.duration.rest_lit,
  .still_for = *tok.duration.rest_still,
  .off_after = *tok.duration.rest_off,
}};

// How bright the panel is, in percent: the level of the wearer, all it has while the torch is lit, the
// dimmest level while the screen begins to rest, and nothing once it is off.
inline constexpr crui::percent light_of_level[] = {
  crui::percent{static_cast<int>(*tok.brightness.low)},
  crui::percent{static_cast<int>(*tok.brightness.middle)},
  crui::percent{static_cast<int>(*tok.brightness.full)}
};
static_assert(std::size(light_of_level) == brightest.value, "each level has its light");
inline constinit crui::computed panel_light{
  [](crui::counter level, bool torch, crui::screen_light light) {
    if (light == crui::screen_light::off) return crui::percent{0};
    if (light == crui::screen_light::dim) return light_of_level[0];
    return torch ? light_of_level[brightest.value - 1] : light_of_level[level.value - 1];
  },
  kept.brightness,
  torch_on,
  rest.level()
};

// Louder by `steps` steps, or quieter when it is negative, between silence and the loudest.
inline void turn_volume(crui::counter steps) {
  kept.volume.update([&](crui::counter v) {
    const int to = v.value + steps.value * volume_step.value;
    return crui::counter{to < 0 ? 0 : to > loudest.value ? loudest.value : to};
  });
}
//! [state]

}  // namespace watch
