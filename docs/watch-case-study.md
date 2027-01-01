# What it took to build a watch

The record of one product built with CppReflectUI, for a team that chooses a UI stack for a small device: what runs, what it takes of the board, how it is proved, and what is not done.

The product is the [watch of examples/watch](watch.md) on the [Waveshare ESP32-S3-Touch-AMOLED-1.75](https://www.waveshare.com/wiki/ESP32-S3-Touch-AMOLED-1.75): a round display of 466 by 466 pixels, a touch panel, 8 MB of extra RAM, 16 MB of flash, and no graphics processor. The numbers on this page are kept in one file, each with where it comes from, and a tool writes them into the page: the counts are counted from the code, the sizes are read from the nightly build, and the frames a second and the gains are entered from a board run or a changelog entry. A test fails when the page and the file differ ([What is checked, and where](evidence.md)).

![The watch face: the time, the date and three complications](media/watch-face.png)

## What runs

<!-- number: count.watch_screens -->24<!-- /number --> screens and <!-- number: count.watch_apps -->14<!-- /number --> applications, turned by a bezel and moved by a finger. The program declares what it does as <!-- number: count.watch_features -->15<!-- /number --> features with <!-- number: count.watch_cases -->94<!-- /number --> cases, and the compiler refuses a case that no test verifies ([Features](features.md)).

- A face with the time, the date, the weather of the wearer's place, the battery and the steps.
- A map of the town on tiles of OpenStreetMap: one finger moves it, two fingers size and turn it, and it draws dark on request.
- A route from a routing service, with guidance turn by turn.
- Messages of a phone over Bluetooth, over whatever screen is open.
- A player for the songs of a memory card, with the bezel as its volume.
- An agenda from a calendar, Wi-Fi joined on the watch with a typed password, a timer, a stopwatch and an alarm.
- A screen that dims and goes dark when nobody looks at it, and settings that outlive a restart.

The same pages run in a desktop window, in a test and on the board, unchanged. [The watch's manual](../examples/watch/manual/README.md) shows each feature with its screens; a tool writes it from the scenarios that passed ([A manual](manual.md)).

![The launcher: the applications on a grid, the one at the centre chosen](media/watch-applications.png)

## What it takes of the board

| | The board has | The watch takes |
|---|---|---|
| Flash | 16 MB | <!-- number: watch.image.flash -->2,773,885<!-- /number --> bytes: the whole image, fonts and pictures included |
| The chip's own RAM | what the radios, the card and the sound also live in | <!-- number: watch.image.ram -->193,884<!-- /number --> bytes, code included |
| Extra RAM | 8 MB | <!-- number: watch.image.psram -->3,323,864<!-- /number --> bytes held from the start, LVGL's heap among them |

These are the sizes of the night of <!-- number: watch.image.date -->2027-01-01<!-- /number -->. The nightly build judges each of them in bytes and fails when one grows past its limit, so a change that costs memory is seen the next morning ([Targets](targets.md#a-real-board)). [The resource report](resources.md) says how the memory is used by each screen, by each part the screens share, by each part of the platform and, approximately, by each library feature.

## How it moves without a graphics processor

LVGL draws with the processor alone. The journey `motion_follows` drives a finger on the board and counts the frames that the panel was handed meanwhile:

| What moves | Frames a second |
|---|---|
| A page that slides to the side | <!-- number: watch.frames.slide -->52<!-- /number --> |
| The applications coming up | <!-- number: watch.frames.page_up -->54<!-- /number --> |
| The grid of applications under a finger | <!-- number: watch.frames.grid -->26<!-- /number --> |
| The map under a finger | <!-- number: watch.frames.map -->17<!-- /number --> |

The slide was at <!-- number: watch.frames.slide_before -->21<!-- /number --> frames a second while LVGL redrew both pages for every frame. Now the library takes one picture of each page when the slide begins and the panel lays the two pictures side by side, so a frame costs a copy and no drawing ([Application and loop](application.md#what-you-can-do)). The program did not change for it: it says which page is shown, and the library chooses the way. The map is the slowest thing the watch does, and it is open work.

## What the framework learned from it

The watch was built to find out what a product needs from the library. Each row is a part of the library that exists because the watch needed it, and that any program can use.

| The watch needed | The library has | Page |
|---|---|---|
| A bezel that turns and presses | `crui::encoder`, with a focus order and turns that a widget takes | [A rotary encoder](encoder.md) |
| Swipes, a hold with progress, a page that follows the finger, two fingers that size and turn | `.on_swiped`, `crui::hold`, `crui::dragged`, `crui::touch` | [Swipes, holds and drags](gestures.md) |
| A way back through its screens | `crui::navigator`, with a history and one gesture for back | [Screens with a way back](navigation.md) |
| Pages that slide smoothly | pages of `crui::shown` slide as pictures on a display that was given room | [Application and loop](application.md#what-you-can-do) |
| A heap that pages coming and going leave whole | page memory: each page is built in a block that the compiler sized | [Page memory](page-memory.md) |
| No allocation that nobody looked at | the build reads the watch's object files and fails for a direct allocation call that its list does not name | [Where a program allocates](allocation-sites.md) |
| A long list on a small heap | `crui::each_visible`: a window of kept rows over the list | [Lists](lists.md) |
| A map: tiles that arrive, a route over them, a dark form | `crui::pixels`, `crui::collage`, `crui::painted` and a colour rule applied where a picture is decoded | [Images](images.md) |
| A screen that rests | `crui::screen_rest` | [A screen that rests](screen-rest.md) |
| Settings that outlive a restart | `crui::keeper`: a struct of states read from a store at the start and written after a change | [Settings that outlive a restart](keeping-settings.md) |
| Text that can be read, on every ground | the compiler works out the contrast of a text on its ground | [Text that can be read](contrast.md) |
| Targets a finger can hit | the compiler checks the size of what is pressed | [Large enough for a finger](touch-size.md) |
| Letters that the fonts can draw | the compiler checks each text against the letters of its font | [Text that its font can draw](glyphs.md) |
| No sample text in the image that ships | the build fails when the program holds a forbidden text | [Text that must not ship](shipped-text.md) |
| Proof that a person can read | scenarios in sentences with a picture after each step, features as data, a manual from the runs | [Scenarios](scenarios.md), [Features](features.md), [A manual](manual.md) |

## What kept it small

- **The design is not in the image.** The watch's token file is read by the compiler. A program that read one token at run time used to keep the whole file: the map carried <!-- number: watch.gains.token_file_kb -->61<!-- /number --> KB of JSON. Each text of the file is now an object of its own ([Design tokens](tokens.md)).
- **Memory is decided before the program runs.** The watch declares the map's index, its tiles and its room for an arriving tile as static storage, <!-- number: watch.gains.map_static_mb -->1.1<!-- /number --> MB that was taken from the heap at start. The tasks, queues and buffers of the port are static too: <!-- number: watch.gains.allocation_sites -->18<!-- /number --> allocation sites left the lists that the build checks.
- **The chip's own RAM is kept for what needs it.** The watch keeps about <!-- number: watch.gains.own_ram_free_kb -->39<!-- /number --> KB of it free in use, where it kept <!-- number: watch.gains.own_ram_free_before_kb -->4<!-- /number --> KB: Bluetooth's controller, the radio's calibration and the flash driver run from flash or the chip's ROM, and the buffers of the map and the weather lie in the extra RAM.
- **A page gives its memory back whole.** With page memory each page is built in one block whose size the compiler summed from the page's tree, so pages that come and go leave no holes in LVGL's heap.

The token file and the page blocks are the library's work and ask nothing of a screen. The static buffers and what runs from flash are choices of the watch's code and its port: the library works in the room a program gives it, and does not move a program's buffers there by itself.

## How it is proved

| Where | What |
|---|---|
| In the compiler | A mistake is a compile error with a message that says how to fix it: more than <!-- number: compile_fail.more_than -->600<!-- /number --> tests pin those messages. The watch's own rules are among them: contrast, touch size, letters, a case with no scenario |
| On a desk | <!-- number: count.watch_scenarios -->90<!-- /number --> scenarios drive the watch as its wearer does, each a test of every pull request. A scenario says each step and expectation as a sentence, and takes a picture after each step |
| On the board | Of the <!-- number: proof.watch.scenarios -->85<!-- /number --> scenarios that run on a board, <!-- number: proof.watch.passed -->85<!-- /number --> passed in their newest run, with <!-- number: proof.watch.expectations -->686<!-- /number --> expectations held; the newest run is of <!-- number: proof.watch.newest -->2027-01-01<!-- /number -->. The run documents are [in the repository](../ports/esp32s3_amoled_175/watch/proof) |
| Against bad input | Fuzz targets for five things the watch reads from outside: a calendar, a route answer, an MP3 file, JSON and a map tile's picture. Three more have none yet (below). Sanitizers, a static analyzer and mutation testing run on the library ([What is checked, and where](evidence.md)) |

What the board runs are, and are not: they run a test image, which is the watch's own pages with sample data, and the test moves the finger in place of the touch chip. Each scenario starts on a watch that was just restarted. Somebody starts them at a desk; no CI job has a board. The nightly run is not always green either: from 25 to 30 December 2026 it failed every night, each failure opened an issue, and it has passed since.

## What C++26 did here

The watch is also a test of the language. Reflection reads LVGL's own declarations, so a property of a widget is found and not written by hand, and it reads the program's settings, its token file and its features the same way. Contracts state what a call needs and stop the program on the board when it is broken. `#embed` brings a font, a picture and the token file into the compiler, which draws the glyphs and decodes the pictures before the program exists. [C++26 in use](evidence.md#c26-in-use) names each feature and the file to read.

It costs one compiler: GCC 16.2 or newer, and nothing else builds the library today.

## Not done yet

- **It is a preview.** Version 1.0 is not released, and names can still change ([Stability and versions](stability.md)).
- **The board runs are started by hand**, with sample data and a driven finger. The touch chip, the radios and the sensors are checked by a test of the board's parts and by use.
- **Not every outside input is fuzzed.** The weather's answer, the sentences of the satellite receiver and a phone's notifications have no fuzz target yet.
- **One board scenario compared the screen a frame too early**, about once in 30 to 80 runs; no input was lost. The scenarios now wait until the display shows what was built, and that change has not run on the board yet.
- **Some cases cannot be proved by a scenario on a board**, such as a setting that outlives a restart of the test image. They are listed for a check by hand, and no check is on record yet.
- **The map draws <!-- number: watch.frames.map -->17<!-- /number --> frames a second** under a finger.
- **The watch has run from USB power only.** Nothing is measured on a battery.
- **The board's secure boot and flash encryption are off.** A product turns them on.
- **Applications and faces that a watch installs later** are planned after 1.0.

## Read and build it

CppReflectUI and the watch are under the MIT licence, as LVGL is: no royalty for a device and no licence for a seat.

```sh
cmake --preset host-v96 && cmake --build --preset host-v96
ctest --preset host-v96 -R '^watch_scenario' -j 8
```

[A watch on a round display](watch.md) walks through its code, and [Targets](targets.md#a-real-board) says how to build it for the board.
