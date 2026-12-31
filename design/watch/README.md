# The watch: the design the example will build

`mockup.html` is the specification of the watch in `examples/watch`: sixteen screens on a round face in Signal's dark theme. Open the page in a browser. It loads Barlow and Barlow Condensed from Google Fonts.

Each face plays a script of turns and presses, again and again, to show how the screen behaves. `mockup.html#t=2.5` shows every face as it stands 2.5 seconds into its script, and with reduced motion set in the system each face stands still at its first state.

The face is 466 px across: the round AMOLED panel of the board the watch is built for, Waveshare's ESP32-S3-Touch-AMOLED-1.75, a panel of 1.75 inches (`docs/research/targets-and-safety.md`, "The watch's board"). The layout is formulas of tokens, so another size changes one value.

## The screens

| # | Screen | State | What it shows | What it waits for |
|---|---|---|---|---|
| 1 | Watch face | Final | The time, the date, three complications (the steps, the weather, which opens its screen, and the battery), the day's steps against their goal as the ring; a value that nothing has measured shows `--`, and the battery's caption says CHARGING on a charger; while a song, the timer or the stopwatch runs, a tile for each takes the place of the complications and opens its screen | Nothing |
| 2 | Quick settings | Built | Eight tiles for the whole watch (the phone's link, pop-ups of notifications, how an alarm and a timer call (SOUND, BLINK, BOTH: a panel that blinks holds each of its lights for `duration.blink`; BUZZ and its mixes only with a motor), the torch, brightness, the Wi-Fi, when the screen goes dark, RESTART), in rows of three, three and two; RESTART acts only on a hold of 1.5 s (`duration.restart-hold`) while the ring of the face fills; they come down over any screen by a swipe from the top edge; the bezel moves the focus, a press presses | Nothing |
| 3 | Volume ring | Final | The volume as the ring and as the one number; the ring takes the turns of the bezel | Nothing |
| 4 | Launcher | Built, moved a tile at a time | Fourteen applications laid like bricks on a grid larger than the face, in rows of five, four and five, each of which opens a screen that works; a turn or a drag moves the grid, and the tile at the centre is the choice; each application has an icon | A page that follows the finger, for the drag: a swipe moves the grid by one tile until then |
| 5 | Face gallery | Wireframe | Four faces of our own (Meridian with hands, Grid with the day's ring, Pulse with the heart's line, Orbit with three marks), one at a time, with the progress of its install | A page that follows the finger; a drawing surface |
| 6 | Agenda | Built | The day before, today and the next day of the wearer's calendar, up to 16 rows each. A day's entries over the whole height of the face, the one at the centre chosen, the earlier and later ones cut by the edge; a turn or a finger moves the list, and a swipe to the side changes the day; today shows what is over and how far the running entry is, and the time of day stands at the right edge at the height of now | Nothing |
| 7 | Navigation | Built, without the map | The distance to the next turn, its street or what the turn is, when the wearer arrives and how far it still is, and the way done as the ring; off the route it says so | A drawing surface, for the map |
| 8 | Route options | Built | On foot or by bike, the end of the route, and whose data the route is made of | Nothing |
| 9 | Notification | Built, with a list the mock-up does not draw yet | A list of the messages the phone still has, newest first, and one message with what can be done about it | Nothing |
| 10 | Media player | Built | The track, its progress, one control, and the volume as the ring, which takes the turns of the bezel; a swipe to the left is the next track, one to the right the track before | Nothing |
| 11 | Game | Wireframe | A falling block and a catcher that the bezel moves along the ring; each catch makes the catcher shorter, a miss ends the run | A drawing surface that takes events |
| 12 | Animated face | Wireframe | Sixty marks on the ring, filled by the seconds | A drawing surface, or a ring with marks |
| 13 | Wi-Fi | Built | The networks around the watch, the strongest first; a tap joins one, or asks for its password | Nothing |
| 14 | Wi-Fi password | Built | Eight keys of three or four letters each, and four large tiles for the letters of the key that was tapped | Nothing |
| 15 | Agenda with no entries | Built | Why the day is empty, and one line that says what helps | Nothing |
| 16 | No route yet | Built | What stands in the place of the guidance: no route, no place, a route from the last place while there is no fix, asking, no connection, no route found | Nothing |

The first three are the first cut of the example. The others are built after it, each once the framework has the feature it waits for.

The example also has a map, which the mock-up does not draw: nine tiles under the face, with the time of day and the satellites at the top. That place says the zoom for a moment after it changed. While a tile of the view has not come, NO TILES YET stands on a line of its own under it (`layout.map-cue-top`). The menu a long press opens has DARK alone in a third row. It turns the lightness of every colour of the map round and keeps the hue, so blue water stays blue: the tiles where they are decoded, the ground of missing tiles, the route and the bars of the signal where they are drawn, and the plates, the keys, the centre mark and the credit through the `alt` layers of their looks (`color.map-ground-dark`, `map-ink-dark`, `map-ink-muted-dark`). DARK is filled while it is on, and it is kept over a restart.

## The rules

**Tokens for everything.** Every size, space, colour, font and stroke of a face is a token of Signal or a formula of tokens. The block `.face` of the page holds them.

| What | Formula | At 466 px |
|---|---|---|
| Where text may be | the middle 70 % of the face (Signal's rule for a round display) | 326 px |
| Ring at the edge | `stroke-ring` | 16 px |
| A touch target | `target`: 9 mm on the panel (Signal's rule), at the panel's 10.48 px a millimetre | 94 px |
| Tile of a switch, tile of the launcher, row of a list, button | `target` | 94 px |
| Step of the launcher's grid | `target + space-3` | 106 px |
| Gap between tiles | `space-3` | 12 px |
| The focus | a border of `stroke-bar` in `reading` | 4 px |

- **One number first.** The time, the volume, the distance: one reading in `numeral-xl` or `numeral-l`, and nothing competes with it.
- **One loud colour.** `active` marks what is on, what is chosen, and progress.
- **A finger along the edge is the bezel on the board.** The board has no encoder: a finger drawn along the edge of the face gives the turns there. In the desktop window and in the browser the mouse wheel does.
- **The bezel is the encoder.** On a screen with switches or a list it moves the focus, and a press acts. A screen with one value (the volume, the game) takes the turns itself.
- **The agenda's day is written along the left edge**, turned a quarter. With the time at the right edge it is one of the two texts outside the middle 70 %: a label of a few letters that says which day the list is, never a reading. It leaves the whole height to the entries.
- **The time is on every screen.** It is a watch: every screen that is not a watch face shows the time of day at the top centre, in `label` and `muted`, `space-2` below the ring's width, clear of a ring at the edge. It lies over what scrolls under it, on a patch of `ground`.
- **In the agenda the time marks now.** The entries take the whole height, so the time leaves the top: it stands at the right edge, in `active`, at the height of now among the entries, with a tick towards them. Beside an entry that runs it stands at that entry; between two entries a line crosses the gap. Further than 80 px from the middle the round edge would cut it, so there, and on a day that has no now, it waits at the middle of the right edge, with a caret towards now when today is shown. A tap on it brings now back to the centre. The owner chose this on 2026-12-25 over a band for the clock and over the time beside the day (`docs/research/agenda-now.md`).
- **The agenda shows where today stands.** An entry that is over is an outline in `line` with no fill. The entry that runs has a bar of `stroke-bar` along its foot, filled in `active` as far as it has passed. Another day has neither.
- **The agenda says why it is empty.** `NO CALENDAR`, `NOT READ YET`, `NOT A CALENDAR` and `NOTHING PLANNED` stand in the middle in `label` and `muted`, with one line in `caption` that says what helps. Entries that do not fit, or that the watch cannot read, are counted in the last row: `3 MORE`, `not shown on the watch`.
- **What can be pressed has an icon** of Phosphor (MIT), the icon set the framework ships, drawn in its text colour at `space-12`, as the outline of the font's glyph, so that the page loads no font file for it: a switch, a choice of the route, a button, an application. A switch shows its icon and its name, and says that it is on by being filled. A message names its kind with a small icon in its chip. A launcher tile at the centre shows icon and name; a tile away from it shows the icon alone, since a name at that size cannot be read. No picture is used: an icon takes the colour of its tile, and a font of 35 icons is drawn by the compiler from the file the framework already has.
- **Text is sized for the eye, on this panel.** Signal's small sizes are made for coarser screens: at this panel's 10.48 px a millimetre and 300 mm from the eye, its `label` of 16 px has capitals of 1.07 mm, which is 12 minutes of arc, and its `caption` of 13 px has capitals of 0.87 mm, which is 10 minutes of arc. The watch raises them until nothing is under 12 minutes of arc and what is read at a glance has 16 or more (the thresholds and the method are in `docs/research/device-ui.md`, "Text size by viewing distance"; the distance is an assumption):

  | Text | Signal | The watch | Capitals | Angle at 300 mm |
  |---|---|---|---|---|
  | `caption` | 13 px | 18 px | 1.20 mm | 13.8 min |
  | `message` (what a notification says) | 16 px | 26 px | 1.74 mm | 19.9 min |
  | `label`, `body` | 16 px | 22 px | 1.47 mm | 16.8 min |
  | `title`, a unit | 24 px | 26 px | 1.74 mm | 19.9 min |
  | `numeral-m` | 40 px | 40 px | 2.67 mm | 30.6 min |
  | `numeral-xl` | 104 px | 104 px | 6.95 mm | 79.6 min |

- **Every text has contrast to spare.** The lowest pair is `muted` on `surface`, 8.5 to 1; `reading` on `ground` is 19.8 to 1 and `on-active` on `active` 17.1 to 1. WCAG asks 4.5 to 1.
- **The edges lead home.** A swipe down that starts at the top edge of any screen brings the quick settings over it, and a swipe up from the bottom edge takes them away. A swipe up that starts at the bottom edge of an application shows the face, and on the face it brings the launcher; a swipe down from the top edge sends the launcher back, and the swipe up made again over the launcher does nothing. The notifications lie to the left of the face and the volume to its right. A screen may use a swipe to the side for itself, as the agenda does for the day.
- **Dark while nobody looks.** The arm goes down and the screen dims to the lowest brightness at once, and goes off 10 s later (`rest-off`). The wrist, a touch, the bezel, its button and a notification that pops up bring it back; the first touch or turn on a dark screen only lights it. A notification lights it for 10 s (`rest-message`), and so does a touch while the arm stays down (`rest-lit`). An alarm, a timer whose time is up and the code of a phone that pairs light it too, for as long as they wait for the wearer. The tile RAISE chooses: REST OFF, RAISE (a new watch starts here) and + STILL, where the screen also dims after 60 s in which the watch lay still (`rest-still`). Only the torch and such a call keep the light.
- **Square and solid.** Only the face and its rings are round.
- **A touch target is 9 mm.** Signal's `target` is 48 px, and its rule is to raise it on a dense screen until it is 9 mm on the real panel. The board's panel is 466 px across 1.75 inches (44.45 mm), which is 10.48 px a millimetre, so `target` is 94 px here, in both directions. The agenda shows three entries and the edges of two more. Three targets fit side by side in the middle 70 %: the quick settings keep eight tiles in rows of three, three and two: the heading moves the rows down, so the narrow row is the lowest, where the round face would cut a third tile's corners, and the media player one button for now.

## Motion

| What moves | How | Token |
|---|---|---|
| A number (volume, steps, distance) | Changes at once | - |
| A ring or a bar that follows a number | Moves to its place, fast at first | `duration-enter`, `ease-out` |
| The focus | Jumps to the next control at each step of the bezel | - |
| The agenda under its centre | Moves by one entry | `duration-enter`, `ease-out` |
| A day of the agenda | Slides in from the side it lies on, as the day before it slides out | `duration-enter`, `ease-out` |
| A message | Slides in from below, leaves upward | `duration-enter`, `ease-out` |
| The grid of the launcher, a face of the gallery | Moves to the next tile or face and comes to rest | `duration-settle`, `ease-out` |
| The grid of the launcher under a finger | Follows the finger; when it leaves, runs on at its speed for the example's `duration.carry` (160 ms) and comes to rest on the nearest tile | `duration-settle`, `ease-out` |

- **The launcher.** The grid is larger than the face, and every second row stands half a tile aside, as bricks do, so that a tile has six neighbours at nearly one distance. Every tile keeps a touch area of `target`, wherever it stands. Only its drawing changes: full size at the centre, shrinking with its distance from it, down to `0.6 x` at the edge. The tile nearest the centre is the choice and is filled. New tiles come in from the edge as the grid moves.
- **The game.** The catcher starts at 12 % of the ring. Each catch counts one and takes 1 % off it, down to 3 %; a miss ends the run, and the next run starts with the long catcher and a count of zero.
- Nothing loops on the device. The loop is the mock-up's script, so that the behaviour can be seen without a hand on it.
- The page's script approximates `ease-out` with a cubic curve.

## Whose design this is

The screens are our own, drawn in Signal. A product video suggested which kinds of screen a watch has; nothing of that product is copied: no screen, face, icon, artwork or name.
