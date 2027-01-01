# A watch on a round display

A whole application to read before you start your own: a watch on a round display, turned by a bezel and moved by a finger.
It lives in [examples/watch](../examples/watch/README.md), and every picture on this page is written by its test.

Header: none of its own. It uses `<crui/crui.hpp>`, `<crui/keep.hpp>`, `<crui/look.hpp>`, `<crui/navigator.hpp>`, `<crui/screen_rest.hpp>`, `<crui/shown.hpp>`, `<crui/list.hpp>`, `<crui/icons.hpp>`, `<crui/gesture.hpp>`, `<crui/collage.hpp>`, `<crui/color_rule.hpp>`, `<crui/painted.hpp>` and `<crui/pixels.hpp>` in the code of this page.

![The watch face: the time, the date and three complications](media/watch-face.png)

![The launcher: fourteen applications on a grid, the one at the centre chosen](media/watch-applications.png)

## What it shows

The watch is built from a mock-up in Signal, the built-in design system ([design/watch](../design/watch/README.md)).
A rotary encoder is the bezel, and a pointer is the finger.

| Screen | Picture | What the bezel does |
|---|---|---|
| Watch face | ![The watch face](media/watch-face.png) | A turn is the volume at once, and shows its ring |
| Quick settings | ![The quick settings](media/watch-quick-settings.png) | A turn moves the focus among the tiles, a press presses the focused one; RESTART takes a hold |
| Volume | ![The volume ring](media/watch-volume.png) | A turn is one step of the volume |
| Launcher | ![The launcher](media/watch-applications.png) | A turn brings the next application to the centre, a press opens it |
| Map | ![A map of a town, a dot at its centre](media/watch-map.png) | Nothing; a finger moves the map, two fingers size and turn it, a double tap brings it nearer, the bezel changes the zoom, and a finger that stays still opens the map's menu |
| Map menu | ![The menu of the map: HERE, NORTH and GO HERE, the three sizes of the street names, and DARK](media/watch-map-menu.png) | Nothing |
| Dark map | ![The same map dark, with the same blue water, dark plates and a dark credit](media/watch-map-dark.png) | As the map; DARK in the menu turns it back, and the choice is kept over a restart |
| Map with a route | ![The route as a blue line from the dot at the wearer's place](media/watch-map-way.png) | Nothing |
| Map menu with a route | ![The menu of the map with PAUSE and STOP above the other keys](media/watch-map-way-menu.png) | Nothing |
| Navigation | ![The navigation: a turn to the right in 340 m, into King Street](media/watch-navigation.png) | Nothing |
| Navigation menu | ![The menu of the navigation: PAUSE, MAP and STOP](media/watch-navigation-menu.png) | Nothing |
| Route options | ![The options of the route: on foot, by bike, and its end](media/watch-map-options.png) | A turn moves the focus, a press switches the focused choice |
| Notifications | ![Three notifications in a list](media/watch-messages.png) | A tap on one opens it; DISMISS clears it on the phone too |
| Notification | ![A message](media/watch-notification.png) | A turn moves the focus between the two answers |
| Media player | ![The player](media/watch-media.png) | A turn is one step of the volume, and the ring shows it. A swipe to the left is the next track, one to the right the track before |
| Agenda | ![Today's entries](media/watch-agenda.png) | A turn brings the next entry to the centre |
| Weather | ![The weather](media/watch-weather.png) | Nothing |
| Timer | ![The timer at five minutes](media/watch-timer.png) | A turn is a minute more or less, while it stands |
| Stopwatch | ![The stopwatch, stopped](media/watch-stopwatch.png) | Nothing |
| Alarm | ![The alarm rings](media/watch-alarm.png) | A turn is an hour, or five minutes, of its time |
| Torch | ![The torch, lit](media/watch-torch.png) | Nothing |
| Breathing | ![A breath in](media/watch-breath.png) | Nothing |
| Water | ![Four glasses of eight](media/watch-water.png) | A turn is a glass more or less |
| Dice | ![A die](media/watch-dice.png) | A turn rolls it |
| Calculator | ![12 x 3](media/watch-sums.png) | Nothing |
| About | ![About the watch](media/watch-about.png) | Nothing; FORGET PHONE, tapped twice, gives up the paired phone |
| Wi-Fi | ![The networks around the watch](media/watch-wifi.png) | Nothing |
| Wi-Fi password | ![Keys of three or four letters each](media/watch-wifi-password.png) | Nothing |

The face is home, with the notifications to its left and the volume to its right: a swipe to the side goes from one to the next.
A swipe down that starts at the top edge of any screen brings the quick settings over it, and a swipe up from the bottom edge goes back from every screen but the applications, which that swipe brought: over them it does nothing, and a swipe down from the top edge sends them back.
On the face that swipe brings the launcher, which a swipe down from the top edge sends back too. An application takes the launcher's place, so the way back from it is the face; a message comes over the open screen, so the way back from it is that screen.
The quick settings hold what acts for the whole watch: the link to the phone, whether a new notification shows at once, how an alarm and a timer call, the torch, how bright the panel is, the Wi-Fi, when the screen goes dark, and RESTART.

RESTART does nothing on a tap. A finger, or the button of the bezel, stays on it for 1.5 s while the ring of the face fills (`crui::hold`), and lifting it earlier empties the ring. The pages then count the request in `watch::restarts_asked` and show the face; the platform follows the state. The ESP32-S3 board writes the changed settings and takes the power off the whole board and gives it back, or restarts the processor alone when the power chip does not take it. On the desk nothing restarts: the state and the face are what shows it.
While the arm is down the screen rests: it dims to the lowest brightness at once, and ten seconds later it is off. It comes back when the wrist turns up, on a touch, a turn or a press of the bezel, which do nothing else on a dark screen, and for a notification that pops up. An alarm, a timer whose time is up and the code of a phone that pairs bring it back too, and it stays lit until the wearer has answered. The tile says RAISE for that, + STILL when the screen also rests after a minute in which the watch lay still, and REST OFF when it never does. The open page stays, and besides these three only the torch keeps its light. [A screen that rests](screen-rest.md) says how. On the desk's window the keys A, S and L stand for the sensor: the arm is down, the watch lies still, the wearer looks. On the board the motion chip says it, read five times a second, and a tool that drives the board says it over the console (`wrist:looked` of `tools/board_screen.py`)
The pages make no sound themselves: they say that the alarm rings, that the timer is up, or that a notification wants a chime, and a platform with a speaker plays it, unless the wearer's way of a call has no sound.

The third tile of the quick settings chooses that way, one tap on to the next, and the choice outlives a restart. A new watch calls with sound. A watch that was muted before this tile came starts at BLINK and stays silent; one that was not starts at SOUND.

| The tile says | An alarm that rings, a timer whose time is up | A notification that pops up |
|---|---|---|
| SOUND | The platform rings | A chime |
| BLINK | The panel changes between all its light and its dimmest, once a second, until the answer | Silent |
| BOTH | It rings and the panel blinks | A chime |

Without sound the speaker is quiet altogether, the card's song too, as it was with the mute before. The page stays readable while the panel blinks, and the answer gives it back the light it had.

A platform with a vibration motor says so in the state `has_motor`, and the tile then goes on to BUZZ (vibration), S + BUZZ, B + BUZZ and ALL; while an alarm or a timer calls in one of those ways, `vibrates_now()` asks the platform to vibrate. No platform of the repository has a motor, so the board shows the three ways of the table; only a scenario on the desk says that it has one. Without a motor a kept vibration is left out, and vibration alone is SOUND.
The weather page shows what it is told: a platform that fetched the weather calls `set_weather` with the sky's code, the temperatures and the name of the source, and the page names the sky, draws its picture and says the source. The face shows the temperature and the sky's name too, and a press there opens the page. Until a platform calls it, both say that no weather is known; on the desk `set_sample_weather` tells an invented one.
The steps and the battery work the same way: a platform that measures them calls `set_steps` and `set_battery`, and the face shows `--` for what no platform has told, or for a battery that is not there. The ring is the steps against a goal of 10,000 a day. Until a platform writes the time the face says NO TIME YET. `set_sample_day` tells an invented day on the desk.

![The face before anything is known: no time, no steps, no weather, no battery](media/watch-face-unknown.png)

The map page shows what it is told too: nine tiles of 256 px that a platform fills with the tiles around the centre of the view (`map_centre`, `map_tile`, `map_holds`), a dot at the wearer's place, and the credit of the map's source. Beside the clock stand four bars and the number of satellites the watch hears (`set_map_signal`). Without a fix the map stays at the last place the board kept and its dot is hollow; before any place was ever kept the page says NO PLACE YET. While a tile of the view has not come the page says NO TILES YET on a line of its own under the time of day, or under the zoom while that is said. A finger moves the map, two fingers size and turn it (on release it glides to the nearest zoom), a double tap brings it a zoom nearer, the bezel changes the zoom both ways (the map says its zoom for a moment after each change), and a finger that stays still for half a second opens a menu, while one tap does nothing. The menu's HERE brings the map back to the wearer's place, NORTH turns north up, and GO HERE asks for a route to the middle of the map, where a mark stands once the map was moved. While a route is held the map draws it, the key says ROUTE and opens the navigation, where the same hold shows the key MAP that leads back. Both menus then have PAUSE and STOP too. PAUSE keeps the goal and the way, which the map draws grey, and asks the service for nothing; the key then says GO ON, and the guidance goes on from where the wearer stands. STOP ends the route. Its second row chooses how large the street names are: as the tiles draw them, half as large again (where the watch starts) or twice as large, from tiles one or more zooms further out. The board keeps the choice in flash.
The navigation says how far the next turn is, which way it goes and into which street, when the wearer arrives and how far that is, and the ring fills with the way done. It knows no service and no receiver: a platform tells it where the wearer stands (`set_the_place`), takes its requests (`take_a_route_request`) and gives each its answer (`set_the_route`, `set_no_route`). The guidance decides the rest without them: when to ask, how long to wait after an answer that did not come, and that a wearer who has been off the route for 15 seconds needs another one. Without a route the page says why: no route, no place, asking, no connection, or no way there. A tap opens the options: on foot or by bike, which asks anew, and STOP ROUTE. A route does not survive a restart.

Every application of the launcher opens a screen that works.

What a device would measure stands still here: the time of day, the steps, the battery, the way along an invented route, how far a track has played, the weather.

## The screens are an enum and a navigator

Which screen the watch shows, and which it goes back to, is one `crui::navigator` over an enum.
A swipe, a tap, an alarm and a message all ask it to go somewhere, and nothing writes the screen.

<!-- snippet: examples/watch/state.hpp screens -->
```cpp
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

// A swipe up that starts at the bottom edge goes back from every screen but the applications. On
// the home screens nothing is before, and it brings the applications; made again over them it
// does nothing, and they are left the way they came, downward.
inline void open_the_applications() { nav.go(screen::applications); }
```

[Screens with a way back](navigation.md) explains the navigator, [State and bindings](state.md) a state, and [Swipes, holds and drags](gestures.md) the swipe that `swiped` takes.

## Pages that follow the state

The frame of the watch is one `crui::shown` over that navigator.
Each arm names a page that is defined in a file of its own, so the frame compiles none of their trees.
The order of the enumerators is the direction: a later screen comes up from below, and an earlier one down from above.
So the quick settings, the first, always come down over a screen, and the launcher, the last, always comes up; no screen names a transition of its own.
The three home screens are one page with a `crui::shown` of its own, which slides them to the side.
The strip along the bottom edge, where the way back starts, is the navigator's. The watch has one of its own along the top, for the quick settings, and no page knows of either:

<!-- snippet: examples/watch/shell.cpp edges -->
```cpp
// The top edge lies over every screen: a swipe down that starts there brings the quick settings.
// The bottom edge, where the way back starts, is the navigator's own.
constexpr auto top_edge = crui::group({
  .scroll_dir = "none",
  .style      = crui::look<"edge">,
  .on_swiped  = [](crui::swipe way) {
    if (way == crui::swipe::down) from_the_top();
  },
});
```

<!-- snippet: examples/watch/shell.cpp pages -->
```cpp
// The home screens lie side by side. Going on, the new one slides in from the right and the old
// one out to the left; going back, the other way. The time and the curve are the token file's.
constexpr auto slide_in =
  crui::transition({.x = {across * px, 0 * px}}, *tok.duration.enter, *tok.ease.out);
constexpr auto slide_out =
  crui::transition({.x = {0 * px, -across * px}}, *tok.duration.enter, *tok.ease.out);
constexpr auto back_in =
  crui::transition({.x = {-across * px, 0 * px}}, *tok.duration.enter, *tok.ease.out);
constexpr auto back_out =
  crui::transition({.x = {0 * px, across * px}}, *tok.duration.enter, *tok.ease.out);

constexpr auto home = crui::group(
  {.scroll_dir = "none", .style = crui::look<"page">},
  crui::shown(
    side, {.enter = slide_in, .leave = slide_out, .enter_back = back_in, .leave_back = back_out},
    crui::is<beside::notifications>(messages_page), crui::is<beside::face>(face_page),
    crui::is<beside::volume>(volume_page)
  )
);

// Every other change is up or down. A later screen of the enum comes up from below and pushes
// the old one away upward; an earlier one comes down from above. So the quick settings, the
// first, always come down, and the applications, the last, always come up.
constexpr auto from_below =
  crui::transition({.y = {across * px, 0 * px}}, *tok.duration.enter, *tok.ease.out);
constexpr auto to_above =
  crui::transition({.y = {0 * px, -across * px}}, *tok.duration.enter, *tok.ease.out);
constexpr auto from_above =
  crui::transition({.y = {-across * px, 0 * px}}, *tok.duration.enter, *tok.ease.out);
constexpr auto to_below =
  crui::transition({.y = {0 * px, across * px}}, *tok.duration.enter, *tok.ease.out);

constexpr auto ui = crui::group(
  crui::shown(
    nav,
    {
      .back            = crui::swipe_from("bottom", tok.layout.edge),
      .enter           = from_below,
      .leave           = to_above,
      .enter_back      = from_above,
      .leave_back      = to_below,
      .on_back_at_home = &open_the_applications,
    },
    crui::is<screen::quick_settings>(quick_settings_page), crui::is<screen::map>(map_page),
    crui::is<screen::navigation>(navigation_page), crui::is<screen::map_options>(map_options_page),
    crui::is<screen::notification>(notification_page), crui::is<screen::media>(media_page),
    crui::is<screen::agenda>(agenda_page), crui::is<screen::weather>(weather_page),
    crui::is<screen::timer>(timer_page), crui::is<screen::stopwatch>(stopwatch_page),
    crui::is<screen::alarm>(alarm_page), crui::is<screen::torch>(torch_page),
    crui::is<screen::breath>(breath_page), crui::is<screen::water>(water_page),
    crui::is<screen::dice>(dice_page), crui::is<screen::sums>(sums_page),
    crui::is<screen::about>(about_page), crui::is<screen::wifi>(wifi_page),
    crui::is<screen::wifi_network>(wifi_network_page),
    crui::is<screen::wifi_password>(wifi_password_page), crui::is<screen::home>(home),
    crui::is<screen::applications>(applications_page, {.no_back_swipe = true})
  )
);
```

[Where a tree lives](mounting.md) has the details of `crui::shown`, its pages and its transitions.

## One screen: the volume

A screen is a constant tree, and its look comes from the token file by name.
The ring follows the volume, and the page takes the turns of the bezel with `.on_turned`: one step of the volume for each.
The two buttons call the same function, so touch and bezel cannot disagree.

![The volume: a ring, the number and two buttons](media/watch-volume.png)

<!-- snippet: examples/watch/screens/volume.cpp volume -->
```cpp
// A square with an icon: one step of the volume.
constexpr auto square(crui::tree_node auto icon, crui::tree_handler auto pressed) {
  return crui::button({.style = crui::look<"square">, .on_clicked = pressed}, icon);
}

constexpr auto volume_screen = crui::group(
  {
    .scroll_dir = "none",
    .style      = crui::look<"page">,
    .on_swiped  = &swiped,
    .on_turned  = &turn_volume,
  },
  crui::arc({
    .id        = "ring",
    .bg_angles = {0 * crui::deg, 360 * crui::deg},
    .clickable = false,
    .range     = {0, loudest.value},
    .rotation  = 270 * crui::deg,
    .value     = crui::bind(kept.volume),
    .style     = crui::look<"ring"> | crui::style({.arc_rounded = false}) |
             crui::on("indicator", {.arc_rounded = false}),
  }),
  now,
  crui::group(
    {.style = crui::look<"safe">},
    crui::label({.text = "VOLUME", .style = crui::look<"muted"> | label_text}),
    crui::group(
      {.size = {crui::size_content, crui::size_content}, .style = crui::look<"reading-row">},
      crui::label({.id = "value", .text = crui::bind(kept.volume, "{}"), .style = reading_text}),
      crui::label({.text = "%", .style = crui::look<"unit"> | unit_text})
    ),
    crui::group(
      {.size = {crui::size_content, crui::size_content}, .style = crui::look<"buttons">},
      square(crui::icon<"minus">({.style = control_icons}), [] { turn_volume(crui::counter{-1}); }),
      square(crui::icon<"plus">({.style = control_icons}), [] { turn_volume(crui::counter{1}); })
    )
  )
);
```

What the turn changes is ordinary state:

<!-- snippet: examples/watch/state.hpp state -->
```cpp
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

// How an alarm, or a timer whose time is up, calls the wearer. The numbers are bits (sound 1, blink 2,
// vibration 4), and what a store keeps. The ways with vibration are offered only on a platform with a motor.
enum class call_by {
  sound               = 1,
  blink               = 2,
  sound_and_blink     = 3,
  vibration           = 4,
  sound_and_vibration = 5,
  blink_and_vibration = 6,
  everything          = 7
};

inline constexpr bool calls_by(call_by way, call_by part) {
  return (std::to_underlying(way) & std::to_underlying(part)) != 0;
}

// What the wearer's choice means on a platform: without a motor its vibration is left out, and a choice
// that was vibration alone is sound.
inline constexpr call_by offered(call_by chosen, bool motor) {
  if (motor) return chosen;
  const int left = std::to_underlying(chosen) & std::to_underlying(call_by::sound_and_blink);
  return left == 0 ? call_by::sound : static_cast<call_by>(left);
}

// Whether the platform has a motor that vibrates: it says so before the watch starts.
inline constinit crui::state has_motor{false};

// What the wearer has set, and what outlives a restart: a platform with a store gives it to a crui::keeper
// before the watch starts. A value that starts anew each time (the torch, a stopwatch that runs, the breaths)
// is a state elsewhere. The platform follows some of them: the link to the phone, how bright the panel is, and
// the speaker, which speaker_silent() says to keep quiet.
struct settings {
  crui::state_between<crui::counter, 0, loudest.value> volume{crui::counter{40}};
  crui::state<call_by> call{call_by::sound};  // how an alarm and a timer call
  crui::state<bool> popups{true};             // a new notification shows at once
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
  crui::state<bool> muted{false};             // of an earlier watch: read once, see keep_the_mute()
  crui::state<bool> map_dark{false};          // the map is drawn with its lightness inverted
};
inline constinit settings kept;

// How the watch calls now: the wearer's choice, as far as the platform can do it.
inline constinit crui::computed call_way{&offered, kept.call, has_motor};

// A watch that calls without sound keeps its speaker quiet: no chime either, and no song.
inline bool speaker_silent() { return !calls_by(call_way.get(), call_by::sound); }

// The next way the platform can do, round.
inline void next_call() {
  const call_by last = has_motor.get() ? call_by::everything : call_by::sound_and_blink;
  const call_by now  = call_way.get();
  kept.call = now == last ? call_by::sound : static_cast<call_by>(std::to_underlying(now) + 1);
}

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

// What the panel does for a call that blinks: nothing, or one of its two lights.
enum class blink_light { none, full, low };
inline constinit crui::state blink{blink_light::none};

// How bright the panel is, in percent: the level of the wearer, all it has while the torch is lit, the
// dimmest level while the screen begins to rest, and nothing once it is off. While a call blinks it is all
// it has and the dimmest in turn.
inline constexpr crui::percent light_of_level[] = {
  crui::percent{static_cast<int>(*tok.brightness.low)},
  crui::percent{static_cast<int>(*tok.brightness.middle)},
  crui::percent{static_cast<int>(*tok.brightness.full)}
};
static_assert(std::size(light_of_level) == brightest.value, "each level has its light");
inline constinit crui::computed panel_light{
  [](crui::counter level, bool torch, crui::screen_light light, blink_light flashes) {
    if (light == crui::screen_light::off) return crui::percent{0};
    if (light == crui::screen_light::dim || flashes == blink_light::low) return light_of_level[0];
    const bool all = torch || flashes == blink_light::full;
    return all ? light_of_level[brightest.value - 1] : light_of_level[level.value - 1];
  },
  kept.brightness,
  torch_on,
  rest.level(),
  blink
};

// Louder by `steps` steps, or quieter when it is negative, between silence and the loudest.
inline void turn_volume(crui::counter steps) {
  kept.volume.update([&](crui::counter v) {
    const int to = v.value + steps.value * volume_step.value;
    return crui::counter{to < 0 ? 0 : to > loudest.value ? loudest.value : to};
  });
}
```

[A rotary encoder](encoder.md) explains which widget takes a turn, and [Looks](looks.md) a look.

## The launcher: positions that follow a state

Fourteen applications stand like bricks on a grid larger than the face: a row of five, a row of four half a tile aside, and a row of five.
Where each stands and the screen it opens are one table, which the launcher and the example's checks read.

<!-- snippet: examples/watch/screens/apps.hpp apps -->
```cpp
// The applications in reading order: a row of five, a row of four that stands half a tile aside, as
// bricks do, and a row of five again. Every one opens a screen.
enum app : int {
  alerts,
  map,
  music,
  dates,
  sky,
  timer,
  stopwatch,
  alarm,
  torch,
  breath,
  water,
  dice,
  sums,
  about
};

inline constexpr std::array opens{
  screen::home,
  screen::map,
  screen::media,
  screen::agenda,
  screen::weather,
  screen::timer,
  screen::stopwatch,
  screen::alarm,
  screen::torch,
  screen::breath,
  screen::water,
  screen::dice,
  screen::sums,
  screen::about,
};

inline constexpr int last_app = static_cast<int>(opens.size()) - 1;

// The launcher opens with this one at the centre: it stands in the middle row.
inline constexpr int first_choice = stopwatch;

inline constexpr int long_row  = 5;
inline constexpr int short_row = long_row - 1;
inline constexpr int row_pair  = long_row + short_row;

constexpr int app_row(int at) { return at / row_pair * 2 + (at % row_pair >= long_row ? 1 : 0); }
constexpr int app_column(int at) {
  const int in_pair = at % row_pair;
  return in_pair >= long_row ? in_pair - long_row : in_pair;
}

// Where an application stands on the grid, in pixels from the first one. A short row stands half
// a tile aside, so that a tile has six neighbours at nearly one distance.
inline constexpr int pitch = tok.layout.pitch->raw();
constexpr int grid_x(int at) { return app_column(at) * pitch + app_row(at) % 2 * pitch / 2; }
constexpr int grid_y(int at) { return app_row(at) * pitch; }
```

The grid stands at one place, held by two states, and where a tile is and how large it is drawn are computed from them.
A finger drags the grid: the two states follow it (`crui::dragged`), and on release the grid comes to rest on the nearest tile.
An animation moves the two states to the choice, so a newer move, or a finger, takes over from where the grid stands.

![The grid on its way to the next application](media/watch-launcher-moving.png)

<!-- snippet: examples/watch/screens/launcher.cpp move -->
```cpp
// The grid comes to rest with the choice at the centre. A newer move takes over from where the
// grid stands. Both belong to the whole program: they end when the grid is there.
crui::task<> rest_x(int to) {
  co_await crui::animate(pan_x, to * px, *tok.duration.settle, *tok.ease.out);
}
crui::task<> rest_y(int to) {
  co_await crui::animate(pan_y, to * px, *tok.duration.settle, *tok.ease.out);
}

void choose(int at) {
  if (at < 0 || at > last) return;
  heading = application{at};
  crui::spawn(rest_x(grid_x(at)));
  crui::spawn(rest_y(grid_y(at)));
}

// A turn of the bezel goes to the next application, in reading order.
void turned(crui::counter steps) {
  const int to = heading.get().value + steps.value;
  choose(to < 0 ? 0 : to > last ? last : to);
}
```

The tiles themselves are in [screens/launcher.cpp](../examples/watch/screens/launcher.cpp): `.x` and `.y` of a tile are bound to its computed place.
[Animation](animation.md) explains an animation that moves a state, and [Swipes, holds and drags](gestures.md) a drag.

## The agenda: a long list through a window

The agenda shows three days of the wearer's calendar, up to 16 rows a day, and builds the widgets of six rows.
`crui::each_visible` shows the rows that a window covers; the list stands where a state says, and a turn or a finger moves that state.
A swipe to the left is the next day, and one to the right the day before.

![Today's entries, the next one at the centre](media/watch-agenda.png)

The platform tells the entries and the time, and the screen does the rest:

<!-- snippet: examples/watch/calendar.hpp told -->
```cpp
inline constexpr std::size_t calendar_text_bytes = 64;

// An entry of the calendar, in the time of the wearer's wall. One of whole days ends at the midnight
// after its last day.
struct appointment {
  std::chrono::local_seconds from{};
  std::chrono::local_seconds to{};
  bool whole_days = false;
  char title[calendar_text_bytes]{};
  char place[calendar_text_bytes]{};
};

enum class calendar_is {
  missing,            // the watch was told of no calendar
  awaited,            // there is one, and it was not read yet
  no_calendar_there,  // the link was asked, and gave none
  read
};

// The entries are copied, in the order of their start, and those that do not fit are counted with the
// `not_shown`: entries the platform had no room for or could not read. The agenda shows the day before
// today, today and the day after; a platform that tells a day more has tomorrow ready at midnight.
inline constexpr std::size_t most_appointments = 40;
void set_calendar(calendar_is is, std::span<const appointment> entries = {}, int not_shown = 0);

// The time on the wearer's wall. It may be told often: the agenda changes with the minute.
void set_wall_time(std::chrono::local_seconds now);

// Three invented days (sample_calendar.cpp), for a watch with no calendar.
void set_sample_calendar();
```

What a row says changes with the minute: how long the running entry still takes, when the next one begins, and otherwise where it is or how long it lasts.
`write_the_rows` in [calendar.cpp](../examples/watch/calendar.cpp) works that out with no screen, so its test needs none.
Entries that do not fit, and entries the platform could not read, are counted in the last row of today, so nothing is missing in silence.

A watch with nothing to show says why:

![The agenda of a watch with no calendar](media/watch-agenda-none.png)

On the ESP32-S3 board the entries come from a calendar link in the iCalendar format, over Wi-Fi and HTTPS, twice an hour.
Send the link once with `python3 tools/board_calendar.py <port>`; in Google Calendar it is the "Secret address in iCal format" of a calendar's settings.
A link that gives no calendar is asked again every minute, and the agenda says so.
The link is a secret, since whoever has it reads the calendar: the watch keeps it in its flash, not encrypted, and the console never shows it or a word of an entry.
The reader ([ical.cpp](../ports/esp32s3_amoled_175/watch/main/ical.cpp)) takes the file in pieces and keeps only the days it needs, so an export of many years fits.
It follows repeated entries, their exceptions and the time zones the file explains; it counts, and does not show, the rare rules it cannot follow, such as the nth week of a year.

The screen is [screens/agenda.cpp](../examples/watch/screens/agenda.cpp), and [Lists](lists.md) explains the window.

## The notifications: a list the phone fills

The messages the phone still has are a `crui::list` of eight rows, newest first. The platform adds a message when the phone tells of it and takes it away when the phone clears it; a ninth pushes the oldest out.

<!-- snippet: examples/watch/messages.hpp messages -->
```cpp
// The phone's number of a message. No message has 0.
struct message_id {
  std::uint32_t value;
};

inline constexpr std::size_t message_kind_bytes = 25;
inline constexpr std::size_t message_text_bytes = 241;

struct message {
  message_id id;  // names the row
  char kind[message_kind_bytes];
  char title[message_text_bytes];
  char text[message_text_bytes];
};

// The watch keeps the newest eight: a ninth pushes the oldest out.
inline constexpr std::size_t most_messages = 8;
inline constinit crui::list<message, most_messages> messages;
```

The list's page shows a row for each message with `crui::each`. A row is a button, and a task that belongs to the row opens its message at each tap: `.on_row` starts it, and it ends when the row goes.

<!-- snippet: examples/watch/screens/messages.cpp list -->
```cpp
constinit crui::computed has_messages{
  [](crui::counter n) { return n.value > 0; }, messages.count()
};

// One message: which app sent it, and its title on one line.
constexpr auto message_row = crui::button(
  {.width = 100 * pct, .style = crui::look<"message-row">},
  crui::label({.text = crui::bind(&message::kind), .style = crui::look<"advice"> | label_text}),
  crui::label({
    .long_mode = "dots",
    .text      = crui::bind(&message::title),
    .width     = 100 * pct,
    .style     = title_text,
  })
);

// A tap on a row opens its message, each time. The task ends with the row.
crui::task<> open_on_tap(crui::obj row, message_id id) {
  for (;;) {
    co_await row.next().clicked;
    open_message(id);
  }
}

void start_row(crui::obj row, const message& m) { crui::spawn(open_on_tap(row, m.id), row); }

constexpr auto list = crui::group(
  {.scroll_dir = "none", .style = crui::look<"page">, .on_swiped = &swiped},
  crui::group(
    {.scroll_dir = "ver", .style = crui::look<"message-page">},
    crui::label({.text = "NOTIFICATIONS", .style = crui::look<"muted"> | label_text}),
    crui::label({
      .hidden = crui::bind(has_messages),
      .text   = "Nothing waits on the phone.",
      .style  = message_body,
    }),
    crui::each(messages, &message::id, {.on_row = &start_row}, message_row)
  ),
  now
);
```

A message that arrives is shown at once, over whatever screen is open (unless POP-UPS is switched off in the quick settings, when it only joins the list), and stays in the list when it is closed. DISMISS takes it off the list and the platform tells the phone, which clears it there. The board's side of this is `ports/esp32s3_amoled_175`: Apple's notification service over Bluetooth LE.

## The map: a collage of its tiles

The map is one collage ([Images](images.md#pictures-in-one-collage)) from nine tiles, each a `crui::pixels` ([Images](images.md#a-picture-the-program-writes)), so that two fingers size and turn it as one thing.
The page knows no network and no file format, and it owns the centre of the view: a platform tells it where the wearer is, asks where the centre is now, decodes each tile there into the picture of its slot and says so.

![A map of an invented town, a dot at its centre, the time and the satellite signal above and the credit below](media/watch-map.png)

<!-- snippet: examples/watch/screens/map.cpp map -->
```cpp
constexpr int tile_count = tiles_a_side * tiles_a_side;
constexpr int across     = tok.size.face->raw();

// The pixels of the tiles are nothing but zeros until a tile is written, so a device keeps them where
// its zeroed data lies.
constinit crui::pixel_room<tile_pixels, tile_pixels> rooms[tile_count];
constinit map_picture tiles[tile_count]{
  map_picture{rooms[0]},
  map_picture{rooms[1]},
  map_picture{rooms[2]},
  map_picture{rooms[3]},
  map_picture{rooms[4]},
  map_picture{rooms[5]},
  map_picture{rooms[6]},
  map_picture{rooms[7]},
  map_picture{rooms[8]},
};

// Where the wearer is, and how the collage of the map lies on the face: the point `anchor` of the map stands
// `at_x`, `at_y` from the middle, and the collage is sized and turned about it. While no finger is on the map
// the offset is nothing and the anchor is what the middle of the face shows.
constinit map_point told{};  // the place as the platform told it, at the platform's zoom
constinit map_point home{};  // the same place at the zoom shown
constinit map_point anchor{};
constinit bool placed = false;  // whether a place was told
constinit crui::state at_x{crui::length{0 * px}};
constinit crui::state at_y{crui::length{0 * px}};
constinit crui::state<crui::scale> size{crui::scale{}};
constinit crui::state<crui::decidegrees> heading{crui::decidegrees{0}};
constexpr int own_size = crui::scale{}.count;  // of a collage drawn as large as it is
// The collage as it is drawn: its size and the magnification of the names together.
constinit crui::state<crui::scale> drawn_size{crui::scale{}};
// How many zooms nearer than the platform's the map is: a step of the bezel is a zoom, and a double tap
// one zoom nearer. From streets (15) that is from a whole town to single houses.
constexpr int nearest  = 2;
constexpr int farthest = -3;
constinit int nearer   = 0;

constinit map_names names = map_names::as_drawn;
constinit crui::state names_as_drawn{true};
constinit crui::state names_half_again{false};
constinit crui::state names_twice{false};

// Larger names come from tiles one zoom further out, magnified.
int coarser() { return names == map_names::as_drawn ? 0 : 1; }
constexpr int magnified(map_names chosen) {
  switch (chosen) {
    case map_names::half_again:
      return own_size * 3 / 2;
    case map_names::twice:
      return own_size * 2;
    default:
      return own_size;
  }
}
crui::scale as_drawn_on_the_face() { return {size.get().count * magnified(names) / own_size}; }
constexpr int furthest =
  8 * tile_pixels;  // from home each way: a walk of a few kilometres at the zoom of streets

struct written {
  tile which;
  bool any;
  bool dark;  // the mode the pixels were written in: a tile of the other one is not shown
};
constinit written held[tile_count]{};
// Where a tile has not come the map shows squares of two of its own colours, as maps do: one small
// picture, repeated over the face, that moves with the map.
constexpr int check  = tok.size.map_check->raw();
constexpr int checks = 2 * check;  // the picture: two squares by two
constinit crui::pixel_room<checks, checks> ground_room;
constinit crui::pixels<checks, checks> ground{ground_room};

// A dark colour of the tokens is the rule's own: the plates then lie on the dark map as the light ones on
// the light.
constexpr bool is_dark_form(const auto& dark, const auto& light) {
  const auto ruled = crui::lightness_inverted(*light);
  return (*dark).red == ruled.red && (*dark).green == ruled.green && (*dark).blue == ruled.blue;
}
static_assert(is_dark_form(tok.color.map_ground_dark, tok.color.map_ground));
static_assert(is_dark_form(tok.color.map_ink_dark, tok.color.map_ink));
static_assert(is_dark_form(tok.color.map_ink_muted_dark, tok.color.map_ink_muted));

// A colour of a token as the map draws it now.
auto in_map_colours(const auto& colour) { return map_colours()(*colour); }

// The collage of the map: the ground under all, then each tile that the platform has written and the view
// wants, where it lies from the anchor.
constinit crui::collage_pictures<1 + tile_count> pictures;

// The route on the map. Its points are told once, at one zoom, from its first point; a move of the map or
// another zoom only lays the line anew.
constexpr int way_zoom = 17;
constinit crui::collage_line<most_route_points> way;
constinit map_point way_starts{};
constinit bool way_is_muted = false;  // while the route is paused

// The line's colours, as the map's are now.
void colour_the_way() {
  way.draw_as({
    .color      = in_map_colours(way_is_muted ? tok.color.map_ink_muted : tok.color.map_way),
    .width      = tok.size.map_way,
    .edge_color = in_map_colours(tok.color.map_ground),
    .edge_width = tok.size.map_way_edge,
  });
}

void lay_the_way() {
  const map_point start = at_zoom(way_starts, home.zoom);
  const int nearer_by   = home.zoom - way_zoom;
  way.place(
    {static_cast<std::int32_t>(start.x - anchor.x), static_cast<std::int32_t>(start.y - anchor.y)},
    {nearer_by >= 0 ? own_size << nearer_by : own_size >> -nearer_by}
  );
}

void draw_the_ground() {
  const auto plain   = in_map_colours(tok.color.map_ground);
  const auto checked = in_map_colours(tok.color.map_check);
  for (int y = 0; y < checks; ++y)
    for (int x = 0; x < checks; ++x)
      ground.put(x, y, (x / check + y / check) % 2 == 0 ? plain : checked);
  ground.changed();
}

// The dot stays on the wearer's place while the map moves under the face.
constinit crui::state dot_x{crui::length{0 * px}};
constinit crui::state dot_y{crui::length{0 * px}};

// What the page knows of the place: none told yet, one that was kept, or where the wearer is now.
constinit bool fixed = false;
constinit crui::state place_is_told{false};
constinit crui::state live_is_hidden{true};
constinit crui::state kept_is_hidden{true};
constinit crui::state heard{crui::counter{}};
constinit crui::state aim_is_hidden{true};
// Whether no tile of the view is missing: where one is, the ground shows in its place.
constinit crui::state tiles_are_there{true};

void mark_the_place() {
  place_is_told  = placed;
  live_is_hidden = !(placed && fixed);
  kept_is_hidden = !(placed && !fixed);
}

// Four bars, one more for each of these counts of satellites heard: a place takes four, and from there
// each three more.
constexpr int bar_counts[] = {1, 4, 7, 10};
constexpr int bar_wide     = tok.size.map_bar_wide->raw();
constexpr int bar_step     = bar_wide + tok.size.map_bar_gap->raw();
constexpr int bar_low      = tok.size.map_bar_low->raw();
constexpr int bar_rise     = tok.size.map_bar_rise->raw();
constexpr int bar_tallest  = bar_low + bar_rise * (static_cast<int>(std::size(bar_counts)) - 1);
constexpr int bars_wide =
  bar_step * static_cast<int>(std::size(bar_counts)) - tok.size.map_bar_gap->raw();

// It follows kept.map_dark too, so that the bars are drawn again in the other colours.
void paint_the_bars(crui::painted_line& line, crui::counter count, bool) {
  const auto lit = in_map_colours(tok.color.map_ink), unlit = in_map_colours(tok.color.map_ink_off);
  for (int x = line.left(); x < line.right(); ++x) {
    const auto bar = static_cast<std::size_t>(x / bar_step);
    if (bar >= std::size(bar_counts) || x % bar_step >= bar_wide) continue;
    if (line.y() < bar_tallest - bar_low - static_cast<int>(bar) * bar_rise) continue;
    line.put(x, count.value >= bar_counts[bar] ? lit : unlit);
  }
}

// The collage's turn and size as the numbers that take a place of the map to the face.
struct turned_by {
  double cos;
  double sin;
  double grown;  // pixels of the face for one of the map
};
turned_by turned_now() {
  const double angle = heading.get().tenths * std::numbers::pi / (180.0 * 10);
  return {
    .cos   = std::cos(angle),
    .sin   = std::sin(angle),
    .grown = as_drawn_on_the_face().count * 1.0 / own_size
  };
}

// The point of the map at the middle of the face.
map_point centre_now() {
  const turned_by by = turned_now();
  const double x = at_x.get().raw() / by.grown, y = at_y.get().raw() / by.grown;
  return {
    .zoom = home.zoom,
    .x    = anchor.x - std::llround(by.cos * x + by.sin * y),
    .y    = anchor.y - std::llround(by.cos * y - by.sin * x),
  };
}

// Where a point of the map lies, from the middle of the face.
crui::point on_the_face(map_point where) {
  const turned_by by = turned_now();
  const double x     = static_cast<double>(where.x - anchor.x) * by.grown;
  const double y     = static_cast<double>(where.y - anchor.y) * by.grown;
  return {
    static_cast<std::int32_t>(at_x.get().raw() + std::lround(by.cos * x - by.sin * y)),
    static_cast<std::int32_t>(at_y.get().raw() + std::lround(by.sin * x + by.cos * y)),
  };
}

// The pixel of the repeated ground that lies at a point of the map.
int in_the_ground(std::int64_t at) { return static_cast<int>(((at % checks) + checks) % checks); }

// Puts the tile of `slot` on the collage, if it has come. True when it did.
bool lay(std::size_t slot, const placed_tile& wanted, map_point centre) {
  const bool there =
    held[slot].any && held[slot].which == wanted.which && held[slot].dark == kept.map_dark.get();
  if (!wanted.exists || !there) {
    pictures.hide(1 + slot);
    return false;
  }
  pictures.put(
    1 + slot,
    tiles[slot],
    {static_cast<std::int32_t>(centre.x - across / 2 + wanted.left - anchor.x),
     static_cast<std::int32_t>(centre.y - across / 2 + wanted.top - anchor.y)}
  );
  return true;
}

void place() {
  drawn_size = as_drawn_on_the_face();
  lay_the_way();
  const map_point centre = centre_now();
  const tile_view view   = tiles_at(centre, across);
  int laid               = 0;
  bool missing           = false;
  for (std::size_t slot = 0; slot < view.size(); ++slot) {
    const bool there = lay(slot, view[slot], centre);
    laid += there ? 1 : 0;
    missing |= view[slot].exists && !there;  // beyond the world's edge no tile ever comes
  }
  tiles_are_there = !placed || !missing;  // with no place told the page says that instead
  // No ground where the tiles cover the face: all there and not drawn smaller, they reach beyond the round
  // face however it is turned.
  if (drawn_size.get().count < own_size || laid < tile_count)
    pictures.put_repeated(0, ground, {-in_the_ground(anchor.x), -in_the_ground(anchor.y)});
  else
    pictures.hide(0);
  const crui::point dot = on_the_face(home);
  dot_x                 = crui::length{dot.x * px};
  dot_y                 = crui::length{dot.y * px};
  // A mark says what the middle is once the map was moved off the wearer's place.
  constexpr int near_home = tok.size.target->raw() / 2;
  aim_is_hidden           = !placed || std::hypot(dot.x, dot.y) < near_home;
}

// Makes what the middle of the face shows the anchor, no further from home than `furthest` each way.
void rest_on(map_point centre) {
  anchor = {
    .zoom = home.zoom,
    .x    = home.x + std::clamp<std::int64_t>(centre.x - home.x, -furthest, furthest),
    .y    = home.y + std::clamp<std::int64_t>(centre.y - home.y, -furthest, furthest),
  };
  at_x = crui::length{0 * px};
  at_y = crui::length{0 * px};
  place();
}

// The middle of the face stays on its ground while the zoom changes.
// The zoom is said for a moment after it changed. The task belongs to the whole program: it only sets
// states.
char zoom_reading[sizeof "ZOOM 00"];
constinit crui::state<const char*> zoom_said{""};

// The credit is written along the bottom of the face, 22 degrees to each side of the lowest point: the
// width of its words at that radius and a letter of air at each end. An angle counts from the right, with
// the clock.
constexpr int lowest       = 90;
constexpr int credit_half  = 22;
constexpr auto credit_from = (lowest - credit_half) * crui::deg;
constexpr auto credit_to   = (lowest + credit_half) * crui::deg;
constexpr auto credit_size = (2 * credit_half) * crui::deg;
constinit crui::state zoom_unsaid{true};
constinit crui::state zoom_is_said{false};
constinit int zooms_said = 0;
crui::task<> say_the_zoom() {
  const int mine = ++zooms_said;
  std::snprintf(zoom_reading, sizeof zoom_reading, "ZOOM %d", home.zoom + coarser());
  zoom_said   = zoom_reading;
  zoom_unsaid = false, zoom_is_said = true;
  co_await crui::sleep(*tok.duration.map_zoom);
  if (mine == zooms_said) zoom_unsaid = true, zoom_is_said = false;
}

// Shows the same ground from tiles `steps` zooms nearer than the collage's, after the zoom or the names changed.
void show_from(int steps, map_point before, map_point from) {
  home = at_zoom(
    told, told.zoom + nearer - coarser()
  );  // from what was told: a zoom further out forgets pixels
  rest_on({
    .zoom = home.zoom,
    .x    = home.x + at_steps(before.x - from.x, steps),
    .y    = home.y + at_steps(before.y - from.y, steps),
  });
  place();
}

void zoom_by(int asked) {
  if (!placed) return;
  const map_point before = centre_now();
  const map_point from   = home;
  const int steps        = std::clamp(nearer + asked, farthest, nearest) - nearer;
  nearer += steps;
  show_from(steps, before, from);
  if (steps != 0) crui::spawn(say_the_zoom());
}

void zoom_in() { zoom_by(1); }
void turned(crui::counter steps) { zoom_by(steps.value); }

constinit crui::state menu_is_hidden{true};
using menu_of_the_map = held_menu<menu_is_hidden>;
void close_the_menu() { menu_of_the_map::close(); }

void tapped_twice() { zoom_in(); }

void show_my_place() {
  close_the_menu();
  size = crui::scale{};
  rest_on(home);
}
void turn_dark_or_light() {
  close_the_menu();
  kept.map_dark = !kept.map_dark.get();
}
void turn_north_up() {
  close_the_menu();
  heading = crui::decidegrees{0};
}
// The middle of the map is where the wearer goes; while a route is held the key shows it.
void show_the_route() {
  close_the_menu();
  if (!guided.get()) go_to(place_of(centre_now()));
  nav.replace(screen::navigation);
}
template <map_names Chosen>
void choose_names() {
  close_the_menu();
  set_map_names(Chosen);
}

constinit crui::computed route_word{
  [](bool on_a_route) { return on_a_route ? "ROUTE" : "GO HERE"; }, guided
};

constexpr auto menu_key(crui::tree_node auto art, const char* name, crui::tree_handler auto then) {
  return crui::button(
    {.alt = crui::bind(kept.map_dark), .style = crui::look<"map-key">, .on_clicked = then},
    art,
    crui::label({.text = name, .style = label_text})
  );
}
template <auto& On>
constexpr auto names_key(crui::tree_node auto art, const char* name, crui::tree_handler auto then) {
  return crui::button(
    {.alt        = crui::bind(kept.map_dark),
     .checked    = crui::bind(On),
     .style      = crui::look<"map-key">,
     .on_clicked = then},
    art,
    crui::label({.text = name, .style = label_text})
  );
}

constexpr auto menu = crui::column(
  {
    .hidden     = crui::bind(menu_is_hidden),
    .scrollable = false,
    .style      = crui::look<"map-menu">,
    .on_clicked = &close_the_menu,
  },
  crui::row(
    {.clickable  = false,
     .hidden     = crui::bind(no_route),
     .scrollable = false,
     .size       = {crui::size_content, crui::size_content},
     .style      = crui::look<"map-keys">},
    pause_key<&close_the_menu>(crui::look<"map-key">),
    stop_key<&close_the_menu>(crui::look<"map-key">)
  ),
  crui::row(
    {.clickable  = false,
     .scrollable = false,
     .size       = {crui::size_content, crui::size_content},
     .style      = crui::look<"map-keys">},
    menu_key(crui::icon<"crosshair">({.style = control_icons}), "HERE", &show_my_place),
    menu_key(crui::icon<"navigation-arrow">({.style = control_icons}), "NORTH", &turn_north_up),
    crui::button(
      {.alt        = crui::bind(kept.map_dark),
       .style      = crui::look<"map-key">,
       .on_clicked = &show_the_route},
      crui::icon<"signpost">({.style = control_icons}),
      crui::label({.text = crui::bind(route_word), .style = label_text})
    )
  ),
  crui::row(
    {.clickable  = false,
     .scrollable = false,
     .size       = {crui::size_content, crui::size_content},
     .style      = crui::look<"map-keys">},
    names_key<names_as_drawn>(
      crui::label({.text = "Aa", .style = caption_text}), "1X", &choose_names<map_names::as_drawn>
    ),
    names_key<names_half_again>(
      crui::label({.text = "Aa", .style = label_text}), "1.5X", &choose_names<map_names::half_again>
    ),
    names_key<names_twice>(
      crui::label({.text = "Aa", .style = title_text}), "2X", &choose_names<map_names::twice>
    )
  ),
  crui::row(
    {.clickable  = false,
     .scrollable = false,
     .size       = {crui::size_content, crui::size_content},
     .style      = crui::look<"map-keys">},
    names_key<kept.map_dark>(
      crui::icon<"moon">({.style = control_icons}), "DARK", &turn_dark_or_light
    )
  )
);

void moved(crui::length, crui::length, crui::scale, crui::decidegrees) { place(); }
constinit crui::effect view_follows{&moved, at_x, at_y, size, heading};

// What the page draws itself follows DARK; the tiles of the other mode hide until the platform writes them.
void colour_the_map(bool) {
  draw_the_ground();
  colour_the_way();
  place();
}
constinit crui::effect colours_follow{&colour_the_map, kept.map_dark};

constexpr auto map = crui::group(
  {
    .id                = "map",
    .scroll_dir        = "none",
    .style             = crui::look<"page">,
    .on_double_clicked = &tapped_twice,
    .on_swiped         = &not_a_tap,
    .on_turned         = &turned,
  },
  crui::group(
    {
      .id            = "collage",
      .clickable     = false,
      .ignore_layout = true,
      .scrollable    = false,
      .size          = {across * px, across * px},
      .style         = crui::look<"map-grid">,
    },
    crui::collage(
      {.scale = crui::bind(drawn_size),
       .turn  = crui::bind(heading),
       .x     = crui::bind(at_x),
       .y     = crui::bind(at_y)},
      pictures, way
    )
  ),
  crui::group({
    .clickable  = false,
    .hidden     = crui::bind(live_is_hidden),
    .scrollable = false,
    .x          = crui::bind(dot_x),
    .y          = crui::bind(dot_y),
    .style      = crui::look<"map-place">,
  }),
  crui::group({
    .clickable  = false,
    .hidden     = crui::bind(kept_is_hidden),
    .scrollable = false,
    .x          = crui::bind(dot_x),
    .y          = crui::bind(dot_y),
    .style      = crui::look<"map-place-kept">,
  }),
  crui::label({
    .alt    = crui::bind(kept.map_dark),
    .hidden = crui::bind(aim_is_hidden),
    .text   = crui::glyph<"plus">,
    .style  = crui::look<"map-aim"> | control_icons | crui::text_ground(tok.color.map_ground) |
             crui::on("alt", crui::text_ground(tok.color.map_ground_dark)),
  }),
  crui::row(
    {
      .alt        = crui::bind(kept.map_dark),
      .clickable  = false,
      .hidden     = crui::bind(zoom_is_said),
      .scrollable = false,
      .size       = {crui::size_content, crui::size_content},
      .style      = crui::look<"map-now">,
    },
    crui::label({.text = crui::bind(clock), .style = label_text}),
    crui::group(
      {
        .clickable  = false,
        .scrollable = false,
        .size       = {bars_wide * px, bar_tallest * px},
        .style      = crui::look<"map-grid">,
      },
      crui::painted(&paint_the_bars, heard, kept.map_dark)
    ),
    crui::label({.text = crui::bind(heard, "{}"), .style = label_text})
  ),
  crui::label({
    .alt    = crui::bind(kept.map_dark),
    .hidden = crui::bind(zoom_unsaid),
    .text   = crui::bind(zoom_said),
    .style  = crui::look<"map-zoom"> | label_text,
  }),
  crui::label({
    .alt    = crui::bind(kept.map_dark),
    .hidden = crui::bind(tiles_are_there),
    .text   = "NO TILES YET",
    .style  = crui::look<"map-cue"> | label_text,
  }),
  crui::column(
    {
      .clickable  = false,
      .hidden     = crui::bind(place_is_told),
      .scrollable = false,
      .size       = {crui::size_content, crui::size_content},
      .style      = crui::look<"map-none">,
    },
    crui::label(
      {.alt   = crui::bind(kept.map_dark),
       .text  = "NO PLACE YET",
       .style = crui::look<"map-note"> | label_text}
    ),
    crui::label(
      {.alt   = crui::bind(kept.map_dark),
       .text  = "Looking for satellites",
       .style = crui::look<"map-note-muted"> | caption_text}
    )
  ),
  crui::arc({
    .alt       = crui::bind(kept.map_dark),
    .bg_angles = {credit_from, credit_to},
    .clickable = false,
    .style     = crui::look<"map-rim"> | crui::style({.arc_rounded = false}),
  }),
  crui::widget<"arclabel">({
    .alt                   = crui::bind(kept.map_dark),
    .angle_size            = credit_size,
    .angle_start           = credit_from,
    .dir                   = "counter_clockwise",
    .radius                = tok.size.map_credit_radius->raw(),
    .text                  = "© OpenStreetMap",
    .text_horizontal_align = "center",
    .style = crui::look<"map-credit"> | caption_text | crui::text_ground(tok.color.map_ground) |
             crui::on("alt", crui::text_ground(tok.color.map_ground_dark)),
  }),
  menu
);
```

- A finger moves two states (`crui::dragged`), and each picture's place follows from them, so moving the map builds nothing.
- A tile keeps its slot while the view passes over it (`tiles_at`): a move by one tile empties three slots, which show the ground until the platform has written them.
- The ground is one picture of two squares by two, drawn once from two colour tokens and repeated over the face (`.inner_align = "tile"`); its offset follows the centre, so the squares move with the map.
- Which tiles lie around a point is plain arithmetic in `tiles.hpp`, checked on the desk by `watch_tiles`.
- On the board the nine rooms lie in external memory, and the tiles come from OpenStreetMap over Wi-Fi, where the map shows its credit.

## What runs, on the face

A song, the timer and the stopwatch go on when the wearer leaves their screens. While one of them runs, the face shows a tile for it in place of the three numbers, with the time that counts: how far the song is, what the timer has left, how long the stopwatch has run. A press on a tile opens its screen. The numbers come back when nothing runs. A paused song keeps its tile for five minutes.

![The face with a song, the timer and the stopwatch running](media/watch-face-running.png)

<!-- snippet: examples/watch/screens/running.hpp running -->
```cpp
// The song: whether it plays, how far it is, and whether the face shows it. A song that is paused stays there
// for a while.
inline constinit crui::state song_plays{false};
inline constinit crui::state<const char*> song_played{"0:00"};
inline constinit crui::state song_on_the_face{false};

// The timer: whether it runs down, and the time left.
inline constinit crui::state timer_runs{false};
inline constinit crui::state<const char*> timer_left{"05:00"};

// What calls the wearer until it is answered: the timer whose time is up, and the alarm.
inline constinit crui::state timer_calls{false};
inline constinit crui::state alarm_calls{false};

// The stopwatch: whether it runs, and the minutes and seconds so far.
inline constinit crui::state stopwatch_on{false};
inline constinit crui::state<const char*> stopwatch_ran{"00:00"};
```

<!-- snippet: examples/watch/screens/face.cpp face-running -->
```cpp
// What runs takes the place of the complications: a tile for each, which opens its screen.
constexpr auto is_off = [](bool on) {
  return !on;
};
constinit crui::computed no_song{is_off, song_on_the_face};
constinit crui::computed no_timer{is_off, timer_runs};
constinit crui::computed no_stopwatch{is_off, stopwatch_on};
constinit crui::computed song_rests{is_off, song_plays};
constinit crui::computed something_runs{
  [](bool song, bool timer, bool stopwatch) { return song || timer || stopwatch; },
  song_on_the_face,
  timer_runs,
  stopwatch_on
};
constinit crui::computed nothing_runs{is_off, something_runs};

template <screen Opens, auto& Hidden, auto& Reading>
  requires crui::dependency<std::remove_cvref_t<decltype(Hidden)>> &&
           crui::dependency<std::remove_cvref_t<decltype(Reading)>>
constexpr auto running(crui::tree_node auto... icons) {
  return crui::button(
    {
      .hidden     = crui::bind(Hidden),
      .style      = crui::look<"tile tile-running">,
      .on_clicked = [] { nav.go(Opens); },
    },
    icons...,
    crui::label({.text = crui::bind(Reading), .style = label_text})
  );
}

constexpr auto lit = crui::look<"lit"> | control_icons;

constexpr auto what_runs = crui::group(
  {
    .hidden = crui::bind(nothing_runs),
    .size   = {crui::size_content, crui::size_content},
    .style  = crui::look<"tile-row">,
  },
  running<screen::media, no_song, song_played>(
    crui::icon<"music-notes">({.hidden = crui::bind(song_rests), .style = lit}),
    crui::icon<"pause">({.hidden = crui::bind(song_plays), .style = lit})
  ),
  running<screen::timer, no_timer, timer_left>(crui::icon<"hourglass">({.style = lit})),
  running<screen::stopwatch, no_stopwatch, stopwatch_ran>(crui::icon<"timer">({.style = lit}))
);
```

The screens write the states and the face follows them, so neither knows the other. The scenario `running_all` starts all three, reads the face and opens the timer and the stopwatch from it.

## The music

The player shows the track, its artist, how far it has played and how long it is. A press pauses and plays. A swipe to the left is the next track and one to the right the track before. The ring is the volume, and a turn of the bezel changes it. The page knows no board: a platform tells it what plays and takes what the wearer asked for, and until one tells it a track the page says NO MUSIC.

<!-- snippet: examples/watch/screens/pages.hpp player-told -->
```cpp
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
```

On the board the music is the card's: the MP3 files of its `music` folder, in the order of their names. The title and the artist come from the file's ID3 tag, else from its name, and only the letters the watch's fonts draw are shown: ASCII and the Polish letters. A ring, a chime or an alarm pauses the song, and the song goes on where it was. The song keeps playing when the player is left. The watch only reads the card.

The decoder is [micro-mp3](https://github.com/esphome-libs/micro-mp3), which the board's build downloads.

## The design

The watch has one token file, `design/tokens.json`, read over Signal's dark file: its looks name Signal's colours, so the file holds none of its own.
Every size, distance and time on a screen is a token, and a screen names a look, never a number.
Each font is drawn by the compiler in one file of its own, with only the characters the watch shows ([Fonts](fonts.md)).

## How it is checked

`examples/watch/scenarios/` tells the watch as its wearer meets it, in [scenarios](scenarios.md): the face and its swipes, the launcher, the map and its menu, the route and the way back, a message that arrives, the agenda as its day passes, and the player with a scenario in the platform's place.
Each step is a sentence and so is each expectation, and each scenario is a test of its own, `watch_scenario_<name>`.

What the watch promises its wearer is written down beside them, in `examples/watch/scenarios/journeys.hpp`: each [feature](features.md) with its use cases and edge cases, and each scenario as a journey that names the cases it verifies. A case that no journey verifies stops the build of the scenarios. The applications are declared so far (eight use cases, five edge cases, nine journeys); the other scenarios follow feature by feature.
The job's page on CI shows the report of a run.

The same journeys run on the board, in a test image of their own (`-DWATCH_SCENARIOS=ON` in `ports/esp32s3_amoled_175/watch`): the scenario sources are the ones of the desk, the clock is real, and the sentences come over the console into the same report.
For the journeys the test image starts no network, no phone link and no sound and keeps no setting, and it waits for the console line `g`, so the image a watch ships holds no test and no image starts one by itself.
It runs them with a finger and a bezel of its own in place of the touch chip, on sample data; `ports/esp32s3_amoled_175/watch/proof` holds the runs and names the few journeys that stay on the desk, each with its reason.
The console line `g hardware` checks the board's own parts instead, each as a scenario in the same report: the power chip and the motion chip answer, the card keeps a file of the check's own name (written, read back and deleted), the satellite receiver talks, the board gets an address on the network it keeps, and the link to a phone starts. It makes no sound, and says of the network only whether the board joined and how long that took.
A flick stays on the desk as well: it lasts 50 ms from the press to the release, and the board takes 30 to 45 ms for one frame of the launcher while the grid is dragged.

`examples/watch/main.cpp` is the test `example_watch`: it turns a knob and swipes a finger through the screens and writes the pictures, and it checks the screens that have no scenario yet (the small applications).
A second test for each picture compares it with the one on this page, so a page cannot show what the program no longer draws.
The same pages run in a desktop window, where the mouse is the finger and the wheel is the bezel (`platform/window.cpp`).

## The small applications: time that runs as an animation

The stopwatch and the timer keep time while their screens are away, so their tasks belong to the whole program.
The time moves as an animation of its state, a minute at a time: an animation follows the clock, so a slow frame loses nothing, and a stop ends the minute that runs.

<!-- snippet: examples/watch/screens/stopwatch.cpp stopwatch -->
```cpp
// How long the watch has run, in tenths of a second.
constinit crui::state ran{crui::counter{0}};
constinit crui::computed stopped{[](bool runs) { return !runs; }, stopwatch_on};

constexpr unsigned tenths_a_second  = 10;
constexpr unsigned seconds_a_minute = 60;
constexpr unsigned minutes_shown    = 100;  // two digits of minutes
constexpr crui::counter a_minute{static_cast<int>(seconds_a_minute * tenths_a_second)};

// The face shows no tenths, so its text changes once a second.
char face_reading[sizeof "00:00"]{"00:00"};
void show_on_the_face(unsigned seconds) {
  char next[sizeof face_reading];
  std::snprintf(
    next,
    sizeof next,
    "%02u:%02u",
    seconds / seconds_a_minute % minutes_shown,
    seconds % seconds_a_minute
  );
  if (std::strcmp(next, face_reading) == 0) return;
  std::memcpy(face_reading, next, sizeof next);
  stopwatch_ran = face_reading;
}

char reading[sizeof "00:00.0"];
constinit crui::state<const char*> shown{"00:00.0"};

void show(crui::counter t) {
  const auto tenths = static_cast<unsigned>(t.value);
  std::snprintf(
    reading,
    sizeof reading,
    "%02u:%02u.%u",
    tenths / (seconds_a_minute * tenths_a_second) % minutes_shown,
    tenths / tenths_a_second % seconds_a_minute,
    tenths % tenths_a_second
  );
  shown = reading;
  show_on_the_face(tenths / tenths_a_second);
}
constinit crui::effect reading_follows{&show, ran};

// The time moves as an animation of its state, a minute at a time: an animation follows the
// clock, so no tenth is lost between two frames. A stop ends the minute that runs. The task
// belongs to the whole program: the watch runs on while its page is away.
crui::task<> run() {
  while (stopwatch_on.get()) {
    const crui::counter a_minute_on{ran.get().value + a_minute.value};
    co_await crui::first(
      crui::animate(ran, a_minute_on, static_cast<int>(seconds_a_minute) * crui::sec),
      crui::changed(stopwatch_on)
    );
  }
}

void start_or_stop() {
  stopwatch_on = !stopwatch_on.get();
  if (stopwatch_on.get()) crui::spawn(run());
}

void set_back() {
  stopwatch_on = false;
  ran          = crui::counter{0};
}

constexpr auto stopwatch = crui::group(
  {.scroll_dir = "none", .style = crui::look<"page">, .on_swiped = &not_a_tap}, now,
  crui::group(
    {.style = crui::look<"safe">},
    crui::label({.text = "STOPWATCH", .style = crui::look<"muted"> | label_text}),
    crui::label({.text = crui::bind(shown), .style = distance_text}),
    crui::group(
      {.size = {crui::size_content, crui::size_content}, .style = crui::look<"buttons">},
      crui::button(
        {.style = crui::look<"square">, .on_clicked = &set_back},
        crui::icon<"arrow-counter-clockwise">({.style = control_icons})
      ),
      crui::button(
        {.style = crui::look<"square-fill">, .on_clicked = &start_or_stop},
        crui::icon<"play">({.hidden = crui::bind(stopwatch_on), .style = control_icons}),
        crui::icon<"pause">({.hidden = crui::bind(stopped), .style = control_icons})
      )
    )
  )
);
```

The timer runs down the same way and puts its screen in front when the time is up; the alarm does so when the watch's clock shows its time.
Breathing is a task its ring owns: it ends when the page goes.
The others are the [timer](../examples/watch/screens/timer.cpp), the [alarm](../examples/watch/screens/alarm.cpp), the [torch](../examples/watch/screens/torch.cpp), the [weather](../examples/watch/screens/weather.cpp), [breathing](../examples/watch/screens/breath.cpp), the [water](../examples/watch/screens/water.cpp), the [die](../examples/watch/screens/dice.cpp), the [calculator](../examples/watch/screens/sums.cpp) and [about](../examples/watch/screens/about.cpp).

## Try it on your desk

You need GCC 16.2 or newer (the preset calls it `gcc-16` and `g++-16`), CMake 3.30 or newer, Ninja, and SDL2 for the window. CMake fetches LVGL. The watch is in release 0.3.0 and later; the commands below build `main`.

```sh
git clone https://github.com/CppReflectUI/CppReflectUI && cd CppReflectUI
cmake -DCPPREFLECTUI_BUILD_WINDOW_EXAMPLES=ON --preset host-v96
cmake --build --preset host-v96 --target watch_window
./build/host-v96/examples/watch/watch_window
```

The mouse is the finger and the mouse wheel is the bezel.

Without SDL2, the watch runs with no window: its test turns the knob, swipes through the screens and writes their pictures to `build/host-v96/examples/watch/watch_out/`.

```sh
cmake --preset host-v96 && cmake --build --preset host-v96 --target watch
ctest --preset host-v96 -R example_watch
```

## Join a Wi-Fi network

The tile WI-FI of the quick settings is filled while the watch is on a network, and opens the list of the networks around it, the strongest first.
A tap on an open network joins it, and a tap on a locked one asks for its password.

![The keys for a password: abc, def, ghi and so on, with DEL, ABC, 123, #+=, SHOW and JOIN](media/watch-wifi-password.png) ![The key pqrs, open: four large tiles, one for each letter](media/watch-wifi-letters.png)

A round face has no room for twenty-six keys that a finger can hit, so a letter takes two taps: the key of its group, then the letter on a tile of its own. A wrong group costs one tap, BACK.
Only the newest character is shown, until SHOW shows them all. JOIN waits for the eighth character, the fewest a WPA password has.
When the network refuses the password, its page says so, and AGAIN asks for it once more.

The watch keeps the five networks it joined last and joins the strongest one it hears. FORGET, tapped twice, takes one off.
A network that had a password is never joined without one, so an open network that bears its name gets nothing.
A platform tells the networks with `set_wifi` and takes what the wearer wants with `take_wifi_wishes`:

<!-- snippet: examples/watch/wifi.hpp wifi -->
```cpp
// The platform's number of a network. No network has 0.
struct wifi_id {
  std::uint32_t value;
};

enum class wifi_is {
  joined,
  joining,
  known,       // joined before, and in reach
  open,        // new, with no password
  locked,      // new, with a password
  away,        // joined before, and out of reach
  refused,     // it did not take the password
  not_found,   // it was to be joined, and did not answer
  unsupported  // the platform cannot join its kind
};

// What the platform tells of one network. `bars` is how well it is heard, from 0 to 3, and `known`
// whether the platform keeps its password.
struct wifi_told {
  wifi_id id;
  const char* name;
  wifi_is is;
  int bars;
  bool known;
  bool open;  // it is heard, and asks for no password
};

void set_wifi(std::span<const wifi_told> networks, bool looking);
// Wi-Fi did not start: nothing will be looked for until the next start of the watch.
void set_no_wifi();

// What the wearer wants of the platform since it last took it.
struct wifi_join {
  wifi_id id;
  const char* password;  // "" for one that is open or known; it is wiped at the next call
};
struct wifi_wishes {
  bool look = false;
  std::optional<wifi_join> join{};
  std::optional<wifi_id> forget{};
};
wifi_wishes take_wifi_wishes();
```

What it does not do:

- The board keeps the passwords in its flash, not encrypted. They never reach the console.
- It joins no network that asks for a user name too, nor one of the old kinds of lock (WEP, the first WPA), and does not notice one that wants a login page.
- A network that hides its name is not in the list: `tools/board_wifi.py` can send it.

## Build it on this board

The board is the [Waveshare ESP32-S3-Touch-AMOLED-1.75](https://www.waveshare.com/wiki/ESP32-S3-Touch-AMOLED-1.75): a round touch AMOLED of 466 by 466 pixels. It has no encoder, so a finger that slides along the rim of the face is the bezel. Flashing replaces the program the board holds.

You need ESP-IDF at commit `5b795ce66ff460733a2b44a0c0dae1172a8222a3`, whose tools include GCC 16.2 for the chip, and Git, Python 3, CMake 3.30 or newer and Ninja. These are the steps of the image the nightly build uses ([its Dockerfile](../.github/ci-image/esp32s3/Dockerfile) also lists the Linux packages). Run them once, outside the CppReflectUI checkout:

```sh
git init esp-idf && cd esp-idf
git remote add origin https://github.com/espressif/esp-idf.git
git fetch --depth 1 origin 5b795ce66ff460733a2b44a0c0dae1172a8222a3
git checkout --detach FETCH_HEAD
git submodule update --init --recursive --depth 1
export IDF_PATH="$PWD"
"$IDF_PATH/tools/idf_tools.py" --non-interactive install required --targets=esp32s3
"$IDF_PATH/tools/idf_tools.py" --non-interactive install-python-env
```

Then, in the CppReflectUI checkout, with the board on USB:

```sh
. "$IDF_PATH/export.sh"
idf.py -C ports/esp32s3_amoled_175/watch -B build/esp32s3-watch build flash monitor
```

The build downloads LVGL, at the release CppReflectUI pins, and the board's drivers, at the versions the project's `dependencies.lock` pins. `idf.py` takes `-p <port>` when it does not find the board by itself. `tools/esp32s3-run.sh` builds without flashing and prints the sizes of the program. The build fails when the image holds a sample text of the desk's watch that is not listed as known ([Text that must not ship](shipped-text.md)). It also fails when its component or the board's starts to allocate at a place that is not listed ([Where a program allocates](allocation-sites.md)).

What the board fills in needs something beside it:

- The music comes from the card: format it as FAT32 and put MP3 files into a folder named `music` at its top, or send them to the card in the watch with `python3 tools/board_music.py <port> song.mp3` and restart it.
- The time of day comes from a time server over Wi-Fi or from an iPhone, whichever answers first. A server knows no time zone: the watch takes it from the iPhone or from the weather's answer for the wearer's place, and keeps it for the next start. Until it knows both, the clock stands still.
- What the wearer sets is kept in the chip's flash by one `crui::keeper` over the struct of settings above: it comes back after a restart. [Settings that outlive a restart](keeping-settings.md) says how. The player goes on with its song where it was, paused. The glasses of water belong to their day and start from 0 on the next.
- LIGHT sets the brightness of the panel, in three levels; a lit torch takes all of it. PHONE ends the link to the iPhone and allows it again, and the pairing stays.
- The screen rests while the motion chip sees the arm down; a raised wrist, a touch or the bezel brings it back, and a tile of the quick settings turns the rest off ([A screen that rests](screen-rest.md)).
- The button BOOT is the press of the bezel, since the rim of the glass can be turned by a finger but not pressed.
- The notifications come from an iPhone: pair it with `ReflectWatch` in Settings, Bluetooth, and type the code the watch shows.
- The agenda needs the link of a calendar: `python3 tools/board_calendar.py <port>` asks for it and sends it to the watch.
- The weather, the map and the agenda need Wi-Fi: join a network on the watch ([Join a Wi-Fi network](#join-a-wi-fi-network)), or let `python3 tools/board_wifi.py <port>` (it needs pyserial) ask for one and send it to the watch.
- The routes come from the [Valhalla](https://github.com/valhalla/valhalla) server that FOSSGIS runs for everyone, over Wi-Fi. A route needs the exact place of the wearer and of the goal, so these two leave the watch, and only after GO HERE: the first time, when the wearer changes between walking and cycling, and again when the wearer has left the route. The server allows one request a second and promises nothing; `idf.py menuconfig` names another one under Watch.
- They also need a place, which comes from the satellite receiver that only the -G version of the board has.

[Targets](targets.md#a-real-board) says more about the port.

## What is not here yet

- Three screens of the mock-up are not built: the gallery of faces, the game and the animated face.
- A reply to a message: it can be dismissed and closed, not answered.
- On the desk the weather stands still, and the alarm and the timer show their screen without a sound. The board fetches the weather, plays the sound and plays the card's music.
- The calculator's keys are 70 px, below the 94 px a finger gets elsewhere: sixteen keys and the result do not fit the round face otherwise.
- Nothing speaks: the watch shows the turns and the way.
- A browser page.

The [status page](https://cppreflectui.github.io/status.html) lists what is planned, and the example's [readme](../examples/watch/README.md) what each missing screen waits for.
