# The watch

Three screens of a watch on a round display of 466 px, built from the mock-up in [design/watch](../../design/watch/README.md): the watch face, the quick settings and the volume ring. A rotary encoder is the bezel.

| Screen | Picture | What the bezel does |
|---|---|---|
| Watch face | ![The watch face](../../docs/media/watch-face.png) | A turn shows the next screen, or the one before |
| Quick settings | ![The quick settings](../../docs/media/watch-quick-settings.png) | A turn moves the focus among the four tiles, a press switches the focused one |
| Volume | ![The volume ring](../../docs/media/watch-volume.png) | A turn is one step of the volume, 5 % |

A swipe to the left or to the right changes the screen too.

The quick settings and the volume show the time of day at the top, as every screen of the watch that is no watch face does.

The small text is larger than Signal's: 22 px and 26 px where Signal has 13 px and 16 px, so that it can be read on this dense panel (the mock-up's readme has the arithmetic).

Everything a finger uses is 116 px in both directions: 9 mm on the board's panel, the smallest touch target Signal allows. The token `size.target` of `design/tokens.json` holds it and says where the number comes from.

## The files

| File | What it holds |
|---|---|
| `design/tokens.json` | The watch's sizes and looks, read over Signal's dark file |
| `design/font_*.cpp` | One font each, drawn by the compiler with the characters the watch shows |
| `state.hpp` | Which screen is shown, and the volume |
| `screens/*.cpp` | One page each |
| `shell.cpp` | The frame that slides a page in when the screen changes |
| `main.cpp` | The checks: it turns a knob and swipes a finger, and writes the three pictures |
| `platform/window.cpp` | The same watch in a desktop window: the mouse is the finger, the wheel is the bezel |

## Run it

```sh
cmake --preset host-v96 && cmake --build --preset host-v96 --target watch
ctest --preset host-v96 -R example_watch
```

The window needs SDL2: configure with `-DCPPREFLECTUI_BUILD_WINDOW_EXAMPLES=ON` and build the target `watch_window`.

## What is not here yet

- The other nine screens of the mock-up: each waits for a feature of the framework that the mock-up's readme names.
- The browser page and the board (Waveshare ESP32-S3-Touch-AMOLED-1.43), where a finger drawn along the edge of the face will be the bezel.
- The ring of the volume jumps to its value; in the mock-up it moves there in `duration-enter`.
