# The watch: a manual

This is how the watch of `examples/watch` is used: a round touch screen, and a rim that turns and presses as a bezel.

Every row of screens on this page was taken while a scenario of the watch did what the row says, and passed. The watch in the pictures shows sample data: an invented town, an invented calendar and invented messages. A step that stops working fails its scenario, and the page is then written again or the build's check fails, so the manual cannot describe a watch that is no longer there.

Three things work everywhere:

- **A swipe up from the bottom edge** leaves a screen for the one under it, and in the end for the face.
- **The bezel turns** to choose or to change a number, and **a press of the bezel** takes the choice.
- **A finger that rests** on the screen opens what a tap would not: the menu of the map, and the restart.

## The watch face

<!-- feature: face -->
The face shows the time, the date, the weather, the battery and the steps. Swipes and the bezel reach what lies beside it.
<!-- /feature -->

What the watch does not know it shows without a number, never as a zero: steps that were not counted, a battery that is not there, weather that did not come.

### The quick settings

A swipe down from the top edge brings the quick settings over the face. A tile that is lit is switched on, and a tap switches it. A swipe up from the bottom edge puts them away.

<!-- steps: face_quick_settings 2-5 -->
| 1. Swipe down from the top edge | 2. Tap POP-UPS | 3. Tap POP-UPS again | 4. Swipe up from the bottom edge |
|:-:|:-:|:-:|:-:|
| <img src="pictures/face_quick_settings-2.png" width="176" alt="The screen after step 1: Swipe down from the top edge"> | <img src="pictures/face_quick_settings-3.png" width="176" alt="The screen after step 2: Tap POP-UPS"> | <img src="pictures/face_quick_settings-4.png" width="176" alt="The screen after step 3: Tap POP-UPS again"> | <img src="pictures/face_quick_settings-5.png" width="176" alt="The screen after step 4: Swipe up from the bottom edge"> |
<!-- /steps -->

### The volume

On the face the bezel is the volume. The ring shows it while it changes, and it stops at both ends.

<!-- steps: face_volume 2-4 -->
| 1. Turn the bezel two steps | 2. Turn one step back | 3. Turn far past the end |
|:-:|:-:|:-:|
| <img src="pictures/face_volume-2.png" width="176" alt="The screen after step 1: Turn the bezel two steps"> | <img src="pictures/face_volume-3.png" width="176" alt="The screen after step 2: Turn one step back"> | <img src="pictures/face_volume-4.png" width="176" alt="The screen after step 3: Turn far past the end"> |
<!-- /steps -->

### The torch

The torch is a tile of the quick settings. It lights the whole screen, and it goes out when its screen is left.

<!-- steps: face_torch 2-3 -->
| 1. Swipe down from the top edge and tap the torch's tile | 2. Swipe up from the bottom edge |
|:-:|:-:|
| <img src="pictures/face_torch-2.png" width="176" alt="The screen after step 1: Swipe down from the top edge and tap the torch&#x27;s tile"> | <img src="pictures/face_torch-3.png" width="176" alt="The screen after step 2: Swipe up from the bottom edge"> |
<!-- /steps -->

### The weather

A tap on the weather opens its screen, with the high and the low of the day.

<!-- steps: face_weather 2-3 -->
| 1. Tap the weather | 2. Swipe up from the bottom edge |
|:-:|:-:|
| <img src="pictures/face_weather-2.png" width="176" alt="The screen after step 1: Tap the weather"> | <img src="pictures/face_weather-3.png" width="176" alt="The screen after step 2: Swipe up from the bottom edge"> |
<!-- /steps -->

### Beside the face

A swipe to the right on the face shows the notifications, and a swipe to the left comes back. The volume, which the bezel opens, is left by a swipe to the right.

<!-- steps: face_beside 2-6 -->
| 1. Turn the bezel a step to show the volume | 2. Swipe to the right | 3. Swipe to the right again | 4. Swipe to the right a third time |
|:-:|:-:|:-:|:-:|
| <img src="pictures/face_beside-2.png" width="176" alt="The screen after step 1: Turn the bezel a step to show the volume"> | <img src="pictures/face_beside-3.png" width="176" alt="The screen after step 2: Swipe to the right"> | <img src="pictures/face_beside-4.png" width="176" alt="The screen after step 3: Swipe to the right again"> | <img src="pictures/face_beside-5.png" width="176" alt="The screen after step 4: Swipe to the right a third time"> |

| 5. Swipe to the left |
|:-:|
| <img src="pictures/face_beside-6.png" width="176" alt="The screen after step 5: Swipe to the left"> |
<!-- /steps -->

## The applications

<!-- feature: launcher -->
A swipe up from the bottom edge shows the watch's applications on a grid. The one at the centre is the choice, and a press of the bezel opens it.
<!-- /feature -->

The grid moves in three ways: a finger pulls it, the bezel steps through it, and a tap on a tile brings that tile to the centre. The edge of a tile is enough for a tap.

<!-- steps: launcher_choice 2-5 -->
| 1. Swipe up from the bottom edge | 2. Pull the grid down and to the left | 3. Turn the bezel a step | 4. Turn a step back and tap the edge of the tile on the left |
|:-:|:-:|:-:|:-:|
| <img src="pictures/launcher_choice-2.png" width="176" alt="The screen after step 1: Swipe up from the bottom edge"> | <img src="pictures/launcher_choice-3.png" width="176" alt="The screen after step 2: Pull the grid down and to the left"> | <img src="pictures/launcher_choice-4.png" width="176" alt="The screen after step 3: Turn the bezel a step"> | <img src="pictures/launcher_choice-5.png" width="176" alt="The screen after step 4: Turn a step back and tap the edge of the tile on the left"> |
<!-- /steps -->

A press of the bezel opens the application at the centre. From an application a swipe up from the bottom edge goes back to the face, and from the grid a swipe down from the top edge does.

<!-- steps: launcher_open_and_leave 2-5 -->
| 1. Swipe up from the bottom edge and turn the bezel back to the first application | 2. Press the bezel | 3. Swipe up from the bottom edge, twice | 4. Swipe down from the top edge |
|:-:|:-:|:-:|:-:|
| <img src="pictures/launcher_open_and_leave-2.png" width="176" alt="The screen after step 1: Swipe up from the bottom edge and turn the bezel back to the first application"> | <img src="pictures/launcher_open_and_leave-3.png" width="176" alt="The screen after step 2: Press the bezel"> | <img src="pictures/launcher_open_and_leave-4.png" width="176" alt="The screen after step 3: Swipe up from the bottom edge, twice"> | <img src="pictures/launcher_open_and_leave-5.png" width="176" alt="The screen after step 4: Swipe down from the top edge"> |
<!-- /steps -->

## The map

<!-- feature: map -->
The map shows the wearer's place on the tiles of the town. A finger moves it, two fingers size and turn it, the bezel zooms, and a held finger opens its menu.
<!-- /feature -->

The dot is the wearer's place. While the receiver has no fix it is drawn another way.

### Moving it

One finger moves the map.

<!-- steps: map_drag 4-5 -->
| 1. Drag the map to the left, twice | 2. Drag it back |
|:-:|:-:|
| <img src="pictures/map_drag-4.png" width="176" alt="The screen after step 1: Drag the map to the left, twice"> | <img src="pictures/map_drag-5.png" width="176" alt="The screen after step 2: Drag it back"> |
<!-- /steps -->

### Nearer and further

The bezel zooms by a step, and the map says the zoom it reached. Two fingers size the map freely, and it rests at the nearest zoom when they lift.

<!-- steps: map_zoom 4-6 -->
| 1. Turn the bezel a step back | 2. Turn far back, then far forward | 3. Turn back to where it started |
|:-:|:-:|:-:|
| <img src="pictures/map_zoom-4.png" width="176" alt="The screen after step 1: Turn the bezel a step back"> | <img src="pictures/map_zoom-5.png" width="176" alt="The screen after step 2: Turn far back, then far forward"> | <img src="pictures/map_zoom-6.png" width="176" alt="The screen after step 3: Turn back to where it started"> |
<!-- /steps -->

### Turning it

Two fingers that turn take the map with them. HERE and NORTH in the menu bring the place and the north back.

<!-- steps: map_twist 4-7 -->
| 1. Turn two fingers by a quarter, clockwise | 2. Leave the map and open it again | 3. Drag a finger to the right | 4. Choose HERE, then NORTH |
|:-:|:-:|:-:|:-:|
| <img src="pictures/map_twist-4.png" width="176" alt="The screen after step 1: Turn two fingers by a quarter, clockwise"> | <img src="pictures/map_twist-5.png" width="176" alt="The screen after step 2: Leave the map and open it again"> | <img src="pictures/map_twist-6.png" width="176" alt="The screen after step 3: Drag a finger to the right"> | <img src="pictures/map_twist-7.png" width="176" alt="The screen after step 4: Choose HERE, then NORTH"> |
<!-- /steps -->

### The menu

A single tap does nothing on the map, so that a touch by accident loses no place. A finger that rests on it opens the menu, which closes by a tap beside its keys or by itself.

<!-- steps: map_menu 4-6 -->
| 1. Hold a finger on the map | 2. Tap beside the keys | 3. Open it again and wait |
|:-:|:-:|:-:|
| <img src="pictures/map_menu-4.png" width="176" alt="The screen after step 1: Hold a finger on the map"> | <img src="pictures/map_menu-5.png" width="176" alt="The screen after step 2: Tap beside the keys"> | <img src="pictures/map_menu-6.png" width="176" alt="The screen after step 3: Open it again and wait"> |
<!-- /steps -->

The menu also sets the size of the street names, which the watch keeps.

<!-- steps: map_names 4-7 -->
| 1. Open the menu and choose 2X | 2. Choose 1.5X | 3. Leave the map for the face, and open it again | 4. Choose 1X |
|:-:|:-:|:-:|:-:|
| <img src="pictures/map_names-4.png" width="176" alt="The screen after step 1: Open the menu and choose 2X"> | <img src="pictures/map_names-5.png" width="176" alt="The screen after step 2: Choose 1.5X"> | <img src="pictures/map_names-6.png" width="176" alt="The screen after step 3: Leave the map for the face, and open it again"> | <img src="pictures/map_names-7.png" width="176" alt="The screen after step 4: Choose 1X"> |
<!-- /steps -->

## The route

<!-- feature: route -->
The watch asks a service for a way from the wearer's place, and guides along it turn by turn.
<!-- /feature -->

The route begins at the menu of the map: a finger rests on the map, and a tap on the key of the route asks for the way. The navigation shows the street of the next turn, and the map draws the way. PAUSE and STOP are in the same menu while a route runs; a paused route is drawn grey.

<!-- steps: route_on_the_map 5-7 -->
| 1. The receiver knows the place, and the service answers | 2. Go back to the map | 3. Hold a finger on the map and tap PAUSE |
|:-:|:-:|:-:|
| <img src="pictures/route_on_the_map-5.png" width="176" alt="The screen after step 1: The receiver knows the place, and the service answers"> | <img src="pictures/route_on_the_map-6.png" width="176" alt="The screen after step 2: Go back to the map"> | <img src="pictures/route_on_the_map-7.png" width="176" alt="The screen after step 3: Hold a finger on the map and tap PAUSE"> |
<!-- /steps -->

While the wearer walks, the navigation counts down to the turn and then to the end. It says when the route was left.

<!-- steps: route_followed 6-8 -->
| 1. Walk 140 metres | 2. Walk to the turn and on along the street | 3. Leave the street by 200 metres |
|:-:|:-:|:-:|
| <img src="pictures/route_followed-6.png" width="176" alt="The screen after step 1: Walk 140 metres"> | <img src="pictures/route_followed-7.png" width="176" alt="The screen after step 2: Walk to the turn and on along the street"> | <img src="pictures/route_followed-8.png" width="176" alt="The screen after step 3: Leave the street by 200 metres"> |
<!-- /steps -->

## Messages

<!-- feature: messages -->
A message of the phone comes over the open screen. The wearer closes it, and the list keeps the newest.
<!-- /feature -->

A message that arrives lies over whatever screen is open, and that screen is as it was once the message is put away.

<!-- steps: message_arrives 2-3 -->
| 1. A mail arrives | 2. Put it away |
|:-:|:-:|
| <img src="pictures/message_arrives-2.png" width="176" alt="The screen after step 1: A mail arrives"> | <img src="pictures/message_arrives-3.png" width="176" alt="The screen after step 2: Put it away"> |
<!-- /steps -->

ALERTS in the applications keeps the newest eight. A tap opens one, and DISMISS takes it off the list.

<!-- steps: message_dismiss 3-6 -->
| 1. Tap ALERTS | 2. Tap the second message | 3. Tap DISMISS | 4. Swipe up from the bottom edge |
|:-:|:-:|:-:|:-:|
| <img src="pictures/message_dismiss-3.png" width="176" alt="The screen after step 1: Tap ALERTS"> | <img src="pictures/message_dismiss-4.png" width="176" alt="The screen after step 2: Tap the second message"> | <img src="pictures/message_dismiss-5.png" width="176" alt="The screen after step 3: Tap DISMISS"> | <img src="pictures/message_dismiss-6.png" width="176" alt="The screen after step 4: Swipe up from the bottom edge"> |
<!-- /steps -->

## The player

<!-- feature: music -->
The player plays the songs of the card. Swipes change the track, and the bezel is the volume.
<!-- /feature -->

A swipe to the left is the next track and one to the right the track before.

<!-- steps: music_pause_and_next 3-5 -->
| 1. Press pause | 2. Press play | 3. Swipe to the left |
|:-:|:-:|:-:|
| <img src="pictures/music_pause_and_next-3.png" width="176" alt="The screen after step 1: Press pause"> | <img src="pictures/music_pause_and_next-4.png" width="176" alt="The screen after step 2: Press play"> | <img src="pictures/music_pause_and_next-5.png" width="176" alt="The screen after step 3: Swipe to the left"> |
<!-- /steps -->

<!-- steps: music_volume 3-4 -->
| 1. Turn the bezel two steps | 2. Turn it back |
|:-:|:-:|
| <img src="pictures/music_volume-3.png" width="176" alt="The screen after step 1: Turn the bezel two steps"> | <img src="pictures/music_volume-4.png" width="176" alt="The screen after step 2: Turn it back"> |
<!-- /steps -->

## What runs

<!-- feature: running -->
A song, a timer and a stopwatch that run show on the face, and a tap opens each.
<!-- /feature -->

A song that plays has a tile on the face, and so have a timer and a stopwatch that run. A tap on the tile opens what it stands for.

<!-- steps: running_song 3-6 -->
| 1. A song plays | 2. Swipe to the left over the song's tile | 3. Tap the song's tile | 4. Swipe up from the bottom edge |
|:-:|:-:|:-:|:-:|
| <img src="pictures/running_song-3.png" width="176" alt="The screen after step 1: A song plays"> | <img src="pictures/running_song-4.png" width="176" alt="The screen after step 2: Swipe to the left over the song&#x27;s tile"> | <img src="pictures/running_song-5.png" width="176" alt="The screen after step 3: Tap the song&#x27;s tile"> | <img src="pictures/running_song-6.png" width="176" alt="The screen after step 4: Swipe up from the bottom edge"> |
<!-- /steps -->

## The agenda

<!-- feature: agenda -->
The agenda shows the entries of the wearer's calendar day by day, with the one of now at the centre.
<!-- /feature -->

The bezel moves through the entries, a swipe to the side through the days, and a tap on the time comes back to now.

<!-- steps: agenda_now 4-7 -->
| 1. Turn the bezel one step | 2. Turn the bezel two steps on | 3. Tap the time | 4. Swipe to tomorrow, and tap the time |
|:-:|:-:|:-:|:-:|
| <img src="pictures/agenda_now-4.png" width="176" alt="The screen after step 1: Turn the bezel one step"> | <img src="pictures/agenda_now-5.png" width="176" alt="The screen after step 2: Turn the bezel two steps on"> | <img src="pictures/agenda_now-6.png" width="176" alt="The screen after step 3: Tap the time"> | <img src="pictures/agenda_now-7.png" width="176" alt="The screen after step 4: Swipe to tomorrow, and tap the time"> |
<!-- /steps -->

## Wi-Fi

<!-- feature: wifi -->
The wearer joins a network on the watch, with a password typed on groups of letters.
<!-- /feature -->

A password is typed on groups of letters: a tap on a group opens it, and a tap on a letter takes it. SHOW shows what was typed before it is sent.

<!-- steps: wifi_join 2-7 -->
| 1. Pull the quick settings down and tap WI-FI | 2. Tap the new network | 3. Type kqz7-K\~ and a space, with groups of letters | 4. Tap SHOW |
|:-:|:-:|:-:|:-:|
| <img src="pictures/wifi_join-2.png" width="176" alt="The screen after step 1: Pull the quick settings down and tap WI-FI"> | <img src="pictures/wifi_join-3.png" width="176" alt="The screen after step 2: Tap the new network"> | <img src="pictures/wifi_join-4.png" width="176" alt="The screen after step 3: Type kqz7-K~ and a space, with groups of letters"> | <img src="pictures/wifi_join-5.png" width="176" alt="The screen after step 4: Tap SHOW"> |

| 5. Tap JOIN | 6. The network lets the watch in |
|:-:|:-:|
| <img src="pictures/wifi_join-6.png" width="176" alt="The screen after step 5: Tap JOIN"> | <img src="pictures/wifi_join-7.png" width="176" alt="The screen after step 6: The network lets the watch in"> |
<!-- /steps -->

## The screen's rest

<!-- feature: rest -->
The screen dims and goes dark when the wearer does not look at it, and lights again for a wrist, a touch, the bezel and what calls.
<!-- /feature -->

A touch on a dark screen only lights it: the tap that woke the watch opens nothing. An alarm, a timer whose time is up and the code of a phone keep the screen lit until they are answered.

The tile RAISE in the quick settings chooses when the screen rests: while the arm is down, also while the watch lies still, or never.

<!-- steps: rest_levels 2-7 -->
| 1. Open the quick settings | 2. Lay the watch down for two minutes | 3. Tap RAISE | 4. Tap to light it, and tap + STILL |
|:-:|:-:|:-:|:-:|
| <img src="pictures/rest_levels-2.png" width="176" alt="The screen after step 1: Open the quick settings"> | <img src="pictures/rest_levels-3.png" width="176" alt="The screen after step 2: Lay the watch down for two minutes"> | <img src="pictures/rest_levels-4.png" width="176" alt="The screen after step 3: Tap RAISE"> | <img src="pictures/rest_levels-5.png" width="176" alt="The screen after step 4: Tap to light it, and tap + STILL"> |

| 5. Lower the arm for two minutes | 6. Tap REST OFF |
|:-:|:-:|
| <img src="pictures/rest_levels-6.png" width="176" alt="The screen after step 5: Lower the arm for two minutes"> | <img src="pictures/rest_levels-7.png" width="176" alt="The screen after step 6: Tap REST OFF"> |
<!-- /steps -->

## How the watch calls

<!-- feature: calls -->
The wearer chooses how an alarm and a timer call: with sound, with a blinking screen, or with both.
<!-- /feature -->

<!-- steps: call_tile 2-4 -->
| 1. Open the quick settings | 2. Tap the tile through its ways | 3. Tap it once, and look, and go round again |
|:-:|:-:|:-:|
| <img src="pictures/call_tile-2.png" width="176" alt="The screen after step 1: Open the quick settings"> | <img src="pictures/call_tile-3.png" width="176" alt="The screen after step 2: Tap the tile through its ways"> | <img src="pictures/call_tile-4.png" width="176" alt="The screen after step 3: Tap it once, and look, and go round again"> |
<!-- /steps -->

## The restart

<!-- feature: restart -->
A full hold on RESTART, or of the bezel, starts the watch anew.
<!-- /feature -->

A tap and a short hold do nothing, so the watch does not restart by accident. The ring round the tile fills while the finger rests.

<!-- steps: restart_hold 2-4 -->
| 1. Pull the quick settings down | 2. Rest a finger on RESTART until the ring is full | 3. Leave the finger there twice as long, and lift it |
|:-:|:-:|:-:|
| <img src="pictures/restart_hold-2.png" width="176" alt="The screen after step 1: Pull the quick settings down"> | <img src="pictures/restart_hold-3.png" width="176" alt="The screen after step 2: Rest a finger on RESTART until the ring is full"> | <img src="pictures/restart_hold-4.png" width="176" alt="The screen after step 3: Leave the finger there twice as long, and lift it"> |
<!-- /steps -->
