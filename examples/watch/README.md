# The watch

Eight screens of a watch on a round display of 466 px, built from the mock-up in [design/watch](../../design/watch/README.md). A rotary encoder is the bezel.

| Screen | Picture | What the bezel does |
|---|---|---|
| Watch face | ![The watch face](../../docs/media/watch-face.png) | A turn shows the next screen, or the one before |
| Quick settings | ![The quick settings](../../docs/media/watch-quick-settings.png) | A turn moves the focus among the four tiles, a press switches the focused one |
| Volume | ![The volume ring](../../docs/media/watch-volume.png) | A turn is one step of the volume, 5 % |
| Applications | ![The applications](../../docs/media/watch-applications.png) | A turn moves the focus among the four tiles, a press opens the focused one |
| Navigation | ![The navigation](../../docs/media/watch-navigation.png) | Nothing |
| Map options | ![The options of the route](../../docs/media/watch-map-options.png) | A turn moves the focus, a press switches the focused choice |
| Notification | ![A message](../../docs/media/watch-notification.png) | A turn moves the focus between the two answers |
| Media player | ![The player](../../docs/media/watch-media.png) | A turn is the next track, or the one before |

The first four lie side by side: a swipe to the left or to the right changes the screen too. The other four are opened from the applications; each comes up from below, and a swipe down sends it back.

The applications stand in for the mock-up's launcher, which waits for a feature of the framework. What a device would measure stands still here: the time of day, the distance to the turn, how far a track has played.

Every screen that is no watch face shows the time of day at the top.

The small text is larger than Signal's: 22 px and 26 px where Signal has 13 px and 16 px, so that it can be read on this dense panel (the mock-up's readme has the arithmetic).

Everything a finger uses is 116 px in both directions: 9 mm on the board's panel, the smallest touch target Signal allows. The token `size.target` of `design/tokens.json` holds it and says where the number comes from.

## The files

| File | What it holds |
|---|---|
| `design/tokens.json` | The watch's sizes and looks, read over Signal's dark file |
| `design/font_*.cpp` | One font each, drawn by the compiler with the characters the watch shows |
| `state.hpp` | Which screen is shown, how a swipe changes it, and the volume |
| `screens/*.cpp` | One page each |
| `shell.cpp` | The frame that slides a page in when the screen changes |
| `main.cpp` | The checks: it turns a knob and swipes a finger, and writes the pictures |
| `platform/window.cpp` | The same watch in a desktop window: the mouse is the finger, the wheel is the bezel |

## Run it

```sh
cmake --preset host-v96 && cmake --build --preset host-v96 --target watch
ctest --preset host-v96 -R example_watch
```

The window needs SDL2: configure with `-DCPPREFLECTUI_BUILD_WINDOW_EXAMPLES=ON` and build the target `watch_window`.

## What is not here yet

- The other five screens of the mock-up (launcher, face gallery, agenda, game, animated face): each waits for a feature of the framework that the mock-up's readme names.
- A reply to a message: REPLY puts the message away, as DISMISS does.
- The browser page and the board (Waveshare ESP32-S3-Touch-AMOLED-1.43), where a finger drawn along the edge of the face will be the bezel.
- The ring of the volume jumps to its value; in the mock-up it moves there in `duration-enter`.
