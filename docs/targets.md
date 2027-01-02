# Targets

Where a program of CppReflectUI runs: a desktop, a microcontroller, and, as an experiment, a browser.

Header: none of its own.

## A desktop

A window on the desktop is a platform object that feeds the display and the pointer. `examples/window` opens one with SDL: [A pointer](input.md).

## A microcontroller

The library builds with `-fno-exceptions -fno-rtti`. `examples/mcu/slice.cpp` runs on an Arm Cortex-M4 in QEMU every night: a compile-time tree, a label bound to a state, and a task.

```sh
brew install arm-none-eabi-binutils arm-none-eabi-gcc qemu   # GCC 16.2, without its libraries
tools/arm-toolchain.sh build/_tools/arm                      # builds newlib and libstdc++, once
tools/arm-run.sh                                             # builds the slice, runs it in QEMU
```

The nightly run of <!-- number: arm_m4.cppreflectui.date -->2027-01-01<!-- /number --> measured this at commit <!-- number: arm_m4.cppreflectui.commit -->8114939<!-- /number -->, with LVGL's default configuration, where every widget and feature is on:

| What | Size |
|---|---|
| Code of the slice (text) | <!-- number: arm_m4.cppreflectui.text -->249,636<!-- /number --> bytes |
| Initialised data (data) | <!-- number: arm_m4.cppreflectui.data -->192<!-- /number --> bytes |
| Zeroed data (bss) | <!-- number: arm_m4.cppreflectui.bss -->73,024<!-- /number --> bytes |
| LVGL's heap for the screen | <!-- number: arm_m4.cppreflectui.heap_screen -->1,000<!-- /number --> bytes |
| LVGL's heap for the task | <!-- number: arm_m4.cppreflectui.heap_task -->128<!-- /number --> bytes |

### The size budget

The nightly run judges five sizes of this build in bytes, and fails when one grows past its limit (`tools/metrics/probes.json`, kind `size`):

| Size | Fails the night above its baseline by |
|---|---|
| Flash of the slice (text and data) | 1,024 bytes |
| Static RAM of the slice (data and bss) | 1,024 bytes |
| Flash of the slice minus flash of the same screen in plain C | 512 bytes |
| LVGL's heap for the screen | any rise |
| LVGL's heap for the task | any rise |

The limits are bytes, not percent, because the build is deterministic: one percent of the slice is 2.4 KB. The distance to the C program keeps a change of LVGL or of the toolchain out of the account, since both programs take it. A flash or RAM size that fell by more than 256 bytes becomes the new baseline, and a heap size that fell at all, so a gain cannot be spent again without notice. The baseline never rises by itself: a rise that the owner accepts is recorded with its reason.

### The same screen in plain C

`tools/arm_slice_c.c` makes the screen of the slice with LVGL's C API alone: the same widgets, the label bound to an LVGL subject, and an LVGL timer that runs three times where the slice runs a task. The preset `arm-m4` builds it with the same LVGL, the same configuration and the same flags, and `tools/arm-run.sh` runs it after the slice. Both columns come from the nightly run of <!-- number: arm_m4.c_baseline.date -->2027-01-01<!-- /number --> at commit <!-- number: arm_m4.c_baseline.commit -->8114939<!-- /number -->.

| What | CppReflectUI (`slice.elf`) | Plain C (`slice_c.elf`) |
|---|---|---|
| `.text` | <!-- number: arm_m4.cppreflectui.text -->249,636<!-- /number --> bytes | <!-- number: arm_m4.c_baseline.text -->246,676<!-- /number --> bytes |
| `.data` | <!-- number: arm_m4.cppreflectui.data -->192<!-- /number --> bytes | <!-- number: arm_m4.c_baseline.data -->184<!-- /number --> bytes |
| `.bss` | <!-- number: arm_m4.cppreflectui.bss -->73,024<!-- /number --> bytes | <!-- number: arm_m4.c_baseline.bss -->73,020<!-- /number --> bytes |
| LVGL's heap for the screen | <!-- number: arm_m4.cppreflectui.heap_screen -->1,000<!-- /number --> bytes | <!-- number: arm_m4.c_baseline.heap_screen -->964<!-- /number --> bytes |
| LVGL's heap for the task (C: the timer) | <!-- number: arm_m4.cppreflectui.heap_task -->128<!-- /number --> bytes | <!-- number: arm_m4.c_baseline.heap_task -->36<!-- /number --> bytes |

What differs, from the object file of the slice and the two link maps of a local build of 2026-11-28 (a4b254d):

- The slice checks its contracts and the C program does not. The Arm toolchain file checks them with `quick_enforce`: a violated precondition stops the program at once, with no message and no record in memory, so the checks cost a few hundred bytes of code and no data (`docs/research/size-vs-c.md`). Under the default `enforce` each check keeps a record with the name of its function in `.data`: 16 records in the slice, 113 before the checks of `bind_member` left the template.
- One run-time `set({.value = v})` of the dial was 6,300 bytes of code; the slice now writes `dial.set<"value">(v)`, which links the one setter that the C program calls.
- LVGL's library adds 4.5 KB more code to the slice than to the C program: functions the slice links and the C program does not.
- The slice follows its state with CppReflectUI's own watcher list; the C program uses LVGL's subject. The slice's display puts a theme of CppReflectUI over LVGL's default theme; the C program has the default theme only.
- The slice's task is a coroutine frame in LVGL's heap that waits on LVGL timers; the C task is one timer.
- Each further widget costs about as much as in C. A pair of a label and an arc with constant properties adds 88 bytes of flash to the slice, and 57 bytes to the C program. A constant property is a call of its setter with the value as an operand, as in C; a text, a style, a handler and a bound value go through one function per property. Measured on 2026-11-28 with 0 and 16 extra pairs.

On the device the contracts stop the program: `cmake/arm/toolchain.cmake` sets `-fcontract-evaluation-semantic=quick_enforce`, and links `std::terminate` to newlib's `abort` (`-Wl,--defsym=_ZSt9terminatev=abort`), because `quick_enforce` calls `std::terminate`, and libstdc++'s brings the run time of exceptions with it (10 KB). `tools/arm-run.sh` runs `tools/arm_violation.cpp`, which violates a precondition, and fails if the program goes on or links the exception run time. A build that keeps `enforce` (to print what was violated) defines `handle_contract_violation` itself, as the slice does: the standard library's handler also brings the run time of exceptions with it.

The firmware names CppReflectUI's headers `cppreflectui/include/crui/...`, not by the directory they were built in: the target `cppreflectui` maps that path with `-fmacro-prefix-map` (a contract check keeps the file it is written in). Two builds of the slice from one commit in two directories gave the same `slice.elf`, byte for byte (2026-11-28), and 352 bytes less code than with the paths.

A program may link with `-flto`. GCC 16 cannot write a structured binding pack into an LTO stream (GCC bug 123970), so CppReflectUI's run-time code uses none; `tests/lto.cpp` compiles with `-flto` on every pull request. On the slice, full LTO of every file measured 238,192 bytes of code against 279,500 without (2026-11-28, `docs/research/gcc-lto-pack-ice.md`).

CppReflectUI builds with LVGL's flex left out (`LV_USE_FLEX 0`, with LVGL's list and menu, which need it): only `crui::row` and `crui::column` need flex, and they say so at compile time. `tests/no_flex.cpp` is the check.

## A real board

`ports/esp32s3_amoled_175` runs the watch of `examples/watch`, its pages unchanged, on the [Waveshare ESP32-S3-Touch-AMOLED-1.75](https://www.waveshare.com/wiki/ESP32-S3-Touch-AMOLED-1.75): a round AMOLED of 466 by 466 pixels with a touch panel, 8 MB of extra RAM and 16 MB of flash. `board/` is an ESP-IDF component that holds all the code that knows the chip. `watch/` is the ESP-IDF project, whose `main` is a page long. The watch is worn with USB-C at 6 o'clock and the two buttons at 12.

It needs ESP-IDF 6 with GCC 16.2; it was built and run with ESP-IDF `master` at `5b795ce6` (2026-12-14). With ESP-IDF's environment loaded:

```sh
idf.py -C ports/esp32s3_amoled_175/watch -B build/esp32s3-watch build flash monitor
```

`tools/esp32s3-install.sh <serial port>` builds, installs and checks in one step. Before it writes, the program's data must fit the budget of the chip's own RAM (`watch/own_ram_budget`, judged by `tools/section_budget.py`), because the radios take their memory from what is left. After it, the watch says how it started as a [scenario](scenarios.md) named `start` on its console: one expectation for each part (the phone's link, the speaker, Wi-Fi, the clock, the receiver of the place, the battery, the steps) and one for the free RAM. `tools/scenario_report.py --check --port <serial port> --restart --until start` reads it and fails for a part that did not start and for a watch that never said its result.

LVGL's heap lies in the extra RAM, which keeps the chip's own RAM free for radios and audio; the pages slid no slower for it on the board (2026-12-16).

The nightly run builds this port in an image with ESP-IDF at that commit, with the components that `dependencies.lock` pins, and fails when the build fails, changes the lock or is over the budget of the chip's own RAM (`tools/esp32s3-run.sh`). It runs nothing, and a pull request does not build the port. It judges three sizes of the program in bytes (`tools/metrics/probes.json`, kind `size`). The second column is what the night of <!-- number: watch.image.date -->2027-01-01<!-- /number --> measured:

| Size | Bytes | Fails the night above its baseline by |
|---|---|---|
| Flash: what the application image holds | <!-- number: watch.image.flash -->2,773,885<!-- /number --> | 4,096 bytes |
| The chip's own RAM, code included | <!-- number: watch.image.ram -->193,884<!-- /number --> | 1,024 bytes |
| The extra RAM, where LVGL's heap lies | <!-- number: watch.image.psram -->3,323,864<!-- /number --> | 1,024 bytes |

Beside the face, the pages and touch, the port links to an iPhone over Bluetooth, plays the ring and the chime through the board's codec, reads its place from the satellite receiver of the board's -G version, and joins a Wi-Fi network to fetch the weather of that place.

The network's name and password are typed once, over USB, with `python3 tools/board_wifi.py <port>`: the watch keeps them in its flash, not encrypted, and the console never shows them. The place leaves the watch in three ways, and the console says whether the receiver has a fix, never where:

- Made coarse to about a kilometre, in the request for the weather to [Open-Meteo](https://open-meteo.com/).
- As the map tiles in view, which the watch asks of [OpenStreetMap](https://www.openstreetmap.org/).
- Exact, together with the goal, when the wearer asks for a route, to the [Valhalla](https://github.com/valhalla/valhalla) server of [FOSSGIS](https://www.fossgis.de/). `idf.py menuconfig` names another server.

The agenda reads a calendar through its link, which `python3 tools/board_calendar.py <port>` sends to the board once. The link is a secret and is kept as the password is: in the flash, not encrypted, and never shown on the console. The watch asks the link's own server for the calendar twice an hour, and sends it nothing.

A board that must run for hours is left running and watched: `python3 tools/board_soak.py <port> --minutes 30 swipe:400,233,60,233,150 swipe:60,233,400,233,150 --least "own RAM: (\d+) free"` reads the console for that time, moves a finger across the screen every quarter of a minute, and fails when the chip restarted, the program crashed or the console fell silent. It follows one number of the console, here the free memory, and says the least it saw, so a leak shows as a falling number. The watch says that number once a minute: it counts the part of the chip's own RAM that the radios and the card can use, which is about 8 KB less than all of its free RAM. `--refuse "sdmmc|diskio|not enough mem"` fails the run on a line with that pattern, here the errors of the card's driver: a driver that fails and goes on restarts nothing. Name the lines that must not come; every error of ESP-IDF (`"E \(\d+\)"`) would also refuse a line this board prints at each start. It prints counts and never a line of the console.

Wi-Fi beside Bluetooth needs the chip's own RAM, so the display sends its pieces from two buffers of 20 lines each and Wi-Fi runs as a station with few buffers. A connection takes all but about 50 bytes of the part a bus can use, so the port keeps the one sector the card is read through from the start; `docs/research/watch-live-data.md` has the measurements.

## A browser

`examples/wasm` is an interactive application built for WebAssembly every night, by GCC trunk with a third-party back end. It is an experiment, not a supported target.
