# The watch

A watch on a round display of 466 px, built from the mock-up in [design/watch](../../design/watch/README.md). A rotary encoder is the bezel.

| Screen | Picture | What the bezel does |
|---|---|---|
| Watch face | ![The watch face](../../docs/media/watch-face.png) | A turn is the volume at once, and shows its ring. While a song, the timer or the stopwatch runs, a tile for each takes the place of the numbers, and a press opens its screen |
| Quick settings | ![The quick settings](../../docs/media/watch-quick-settings.png) | A turn moves the focus among the eight tiles, a press presses the focused one: the link to the phone, whether a notification shows at once, how an alarm and a timer call (SOUND, BLINK or BOTH), the torch, the panel's brightness, the Wi-Fi, when the screen goes dark, RESTART (a hold of 1.5 s) |
| Volume | ![The volume ring](../../docs/media/watch-volume.png) | A turn is one step of the volume, 5 % |
| Launcher | ![The launcher](../../docs/media/watch-applications.png) | A turn brings the next application to the centre, a press opens it |
| Map menu | ![The menu of the map: HERE, NORTH and ROUTE, the three sizes of the street names, and DARK](../../docs/media/watch-map-menu.png) | Nothing |
| Navigation | ![The navigation](../../docs/media/watch-navigation.png) | Nothing |
| Navigation menu | ![The menu of the navigation: the key MAP](../../docs/media/watch-navigation-menu.png) | Nothing |
| Route options | ![The options of the route](../../docs/media/watch-map-options.png) | A turn moves the focus, a press switches the focused choice |
| Messages | ![Three messages in a list](../../docs/media/watch-messages.png) | A tap on a message opens it; DISMISS clears it on the phone too |
| Notification | ![A message](../../docs/media/watch-notification.png) | A turn moves the focus between the two answers |
| Media player | ![The player](../../docs/media/watch-media.png) | A turn is one step of the volume, and the ring shows it; a swipe to the left is the next track, one to the right the track before; a press pauses and plays. On the board it plays the MP3 files of the card |
| Agenda | ![Today's entries](../../docs/media/watch-agenda.png) | A turn brings the next entry to the centre |

The face is home, with the notifications to its left and the volume to its right: a swipe to the side goes from one to the next, and a turn of the bezel on the face is the volume at once. A swipe down that starts at the top edge of any screen brings the quick settings over it, and a swipe up from the bottom edge goes back from every screen (`crui::navigator`). On the face that swipe brings the launcher; over the launcher it does nothing (`.no_back_swipe`), and a swipe down from the top edge sends the launcher back. An application takes the launcher's place, so the way back from it is the face; a message comes over the open screen, so the way back from it is that screen.

## The launcher

Fourteen applications stand like bricks on a grid larger than the face. The one at the centre is the choice: it is filled and shows its name, and the others are drawn smaller the further they are from it. A turn of the bezel brings the next application to the centre, in reading order; a finger drags the grid freely, and when it leaves, the grid comes to rest on the nearest tile, a few tiles further after a flick; a finger on a tile makes it the choice. A press of the bezel, or a finger on the choice, opens it.

![The grid on its way to the next application](../../docs/media/watch-launcher-moving.png)

Every application opens a screen that works: ALERTS shows the notifications the phone still has, the home screen to the left of the face, and a tap on one opens it; MAP is the map, where a finger that stays still opens a menu whose GO HERE asks for a route to the middle of the map and opens the navigation, where a tap shows the options of the route and a long press the key back to the map; MUSIC is the player and AGENDA the days' entries; SKY is the weather, which stands still until a platform tells it what it fetched; TIMER, STOP (the stopwatch) and ALARM keep time while another screen is open, and the timer and the alarm put their screen in front when their time comes; TORCH lights the whole face; BREATH counts breaths of four seconds in and four out; WATER counts glasses against eight; DICE rolls a die; SUMS is a calculator of whole numbers; ABOUT says what the watch is. Each comes down over the launcher, and a swipe up from the bottom edge leaves it for the face.

The grid stands at one place, two states. Where a tile is and how large it is drawn follow them, a drag moves the states with the finger (`crui::dragged`), and an animation moves them to the choice, so a newer move, or a finger, takes over from where the grid stands ([screens/launcher.cpp](screens/launcher.cpp)).

## The navigation

GO HERE on the map asks for a route, and the page counts down to the next turn. `watch::guide` decides when to ask, what an answer means and when the wearer has left the route ([guidance.hpp](guidance.hpp)), over the arithmetic of a place on a line ([route.hpp](route.hpp)). Neither knows a screen, a receiver or a service, so a desk checks both with places and times of its own. On the desk the route is invented; on the board it comes from [Valhalla](https://github.com/valhalla/valhalla).

![A turn to the right in 340 m](../../docs/media/watch-navigation.png)

## The Wi-Fi

WI-FI in the quick settings opens the networks around the watch. A locked one asks for its password, typed with groups of letters: a tap on `pqrs`, then one on `q`. On the desk the networks are invented; on the board they are the ones it hears ([screens/wifi_password.cpp](screens/wifi_password.cpp), [Join a Wi-Fi network](../../docs/watch.md#join-a-wi-fi-network)).

![The keys for a password](../../docs/media/watch-wifi-password.png)

## The agenda

Yesterday, today and tomorrow of the wearer's calendar, up to 16 rows a day; the pictures show invented days. A watch that was told of no calendar says so. The entry at the centre is the choice, and the edge of the face cuts the earlier and the later ones, so there is always more to see. A turn of the bezel brings the next entry to the centre. A finger moves the list freely, and it comes to rest on the nearest entry. A swipe to the left is the next day and one to the right the day before; the day is written along the left edge. A swipe down that starts at the top edge leads back to the launcher.

![Yesterday: every entry is over](../../docs/media/watch-agenda-yesterday.png)

Today shows where the day stands: an entry that is over is an outline, and the one that runs has a strip along its foot, filled as far as it has passed. A row says how long the running entry still takes, when the next one begins, and otherwise where it is or how long it lasts. [The watch's page](../../docs/watch.md) says how a platform tells the entries and how the board gets them from a calendar link.

The list is a `crui::list` shown through a window (`crui::each_visible`): the window keeps the widgets of six rows, the ones the face shows and the two its edges cut, whatever the length of the day. The list stands at one place, a state; a drag moves the state with the finger (`crui::dragged`) and an animation moves it to the choice. A change of the day fills the same list again, and the same six rows show it.

What a device would measure stands still here: the time of day, the distance to the turn, how far a track has played. On the board the player is told what the card's music does ([the music](../../docs/watch.md#the-music)).

Every screen that is no watch face shows the time of day at the top.

The small text is larger than Signal's: 18 px and 22 px where Signal has 13 px and 16 px, so that it can be read on this dense panel (the mock-up's readme has the arithmetic).

Everything a finger uses is 94 px in both directions: 9 mm on the board's panel, the smallest touch target Signal allows. The token `size.target` of `design/tokens.json` holds it and says where the number comes from, and the compiler checks each control against it (`crui::touch_target` in `design/design.hpp`). The keys of the calculator and of the password are smaller, 70 px, because sixteen of them and the result share the round face.

## The files

| File | What it holds |
|---|---|
| `design/tokens.json` | The watch's sizes and looks, read over Signal's dark file |
| `design/font_*.cpp` | One font each, drawn by the compiler with the characters the watch shows |
| `state.hpp` | The screens and their history (`crui::navigator`), how a swipe changes them, and the volume |
| `screens/*.cpp` | One page each |
| `shell.cpp` | The frame that slides a page in when the screen changes |
| `scenarios/*.cpp` | The watch as its wearer meets it, one file for each journey, in [scenarios](../../docs/scenarios.md) |
| `main.cpp` | Writes the pictures, and checks the screens that have no scenario yet |
| `platform/window.cpp` | The same watch in a desktop window: the mouse is the finger, the wheel is the bezel |

## Run it

```sh
cmake --preset host-v96 && cmake --build --preset host-v96 --target watch
ctest --preset host-v96 -R 'example_watch|watch_scenario'
```

To read one journey as a report:

```sh
python3 tools/scenario_report.py --run ./build/host-v96/examples/watch/watch_scenarios route_and_back
```

The window needs SDL2: configure with `-DCPPREFLECTUI_BUILD_WINDOW_EXAMPLES=ON` and build the target `watch_window`. That option changes how LVGL draws in the whole build tree, so the picture tests of that tree fail until it is off again.

It also runs on a board, an ESP32-S3 with a round AMOLED touch display, where a finger that slides along the rim is the bezel: [try it on your desk, or build it on the board](../../docs/watch.md#try-it-on-your-desk).

## What is not here yet

- The other three screens of the mock-up (face gallery, game, animated face): each waits for a feature of the framework that the mock-up's readme names.
- A reply to a message: it can be dismissed and closed, not answered.
- The route drawn on the map.
- The browser page.
- The ring of the volume jumps to its value; in the mock-up it moves there in `duration-enter`.
