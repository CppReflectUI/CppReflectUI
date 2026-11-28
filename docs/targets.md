# Targets

Where a program of lvgl26 runs: a desktop, a microcontroller, and, as an experiment, a browser.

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

The nightly run of <!-- number: arm_m4.lvgl26.date -->2026-11-28<!-- /number --> measured this at commit <!-- number: arm_m4.lvgl26.commit -->34a61ac<!-- /number -->, with LVGL's default configuration, where every widget and feature is on:

| What | Size |
|---|---|
| Code of the slice (text) | <!-- number: arm_m4.lvgl26.text -->279,364<!-- /number --> bytes |
| Initialised data (data) | <!-- number: arm_m4.lvgl26.data -->4,224<!-- /number --> bytes |
| Zeroed data (bss) | <!-- number: arm_m4.lvgl26.bss -->73,016<!-- /number --> bytes |
| LVGL's heap for the screen | <!-- number: arm_m4.lvgl26.heap_screen -->988<!-- /number --> bytes |
| LVGL's heap for the task | <!-- number: arm_m4.lvgl26.heap_task -->128<!-- /number --> bytes |

### The same screen in plain C

`tools/arm_slice_c.c` makes the screen of the slice with LVGL's C API alone: the same widgets, the label bound to an LVGL subject, and an LVGL timer that runs three times where the slice runs a task. The preset `arm-m4` builds it with the same LVGL, the same configuration and the same flags, and `tools/arm-run.sh` runs it after the slice. Both columns come from one local build of 2026-11-28 (commit 34a61ac), not from the nightly run above.

<!-- arm-c-baseline: both columns from one build; the nightly table above is a separate measurement -->
| What | lvgl26 (`slice.elf`) | Plain C (`slice_c.elf`) |
|---|---|---|
| `.text` | 279,500 bytes | 244,288 bytes |
| `.data` | 4,224 bytes | 184 bytes |
| `.bss` | 73,016 bytes | 73,020 bytes |
| LVGL's heap for the screen | 988 bytes | 964 bytes |
| LVGL's heap for the task (C: the timer) | 128 bytes | 36 bytes |

What differs, from the object file of the slice and the two link maps:

- The slice's own object file holds 17,156 bytes of strings: the names of the functions whose contracts it checks. Its `.data` holds the records of those 112 contract checks. The C program checks none.
- One run-time `set` of the dial is 6,300 bytes of code; the C program calls one setter.
- LVGL's library adds 4.5 KB more code to the slice than to the C program: functions the slice links and the C program does not.
- The slice follows its state with lvgl26's own watcher list; the C program uses LVGL's subject. The slice's display puts a theme of lvgl26 over LVGL's default theme; the C program has the default theme only.
- The slice's task is a coroutine frame in LVGL's heap that waits on LVGL timers; the C task is one timer.
- Each further widget costs about as much as in C. A pair of a label and an arc with constant properties adds 88 bytes of flash to the slice, and 57 bytes to the C program. A constant property is a call of its setter with the value as an operand, as in C; a text, a style, a handler and a bound value go through one function per property. Measured on 2026-11-28 with 0 and 16 extra pairs.

A program for a device should define `handle_contract_violation` itself, as the example does. The standard library's handler brings the run time of exceptions with it: 12 KB, measured on 2026-11-15.

A program may link with `-flto`. GCC 16 cannot write a structured binding pack into an LTO stream (GCC bug 123970), so lvgl26's run-time code uses none; `tests/lto.cpp` compiles with `-flto` on every pull request. On the slice, full LTO of every file measured 238,192 bytes of code against 279,500 without (2026-11-28, `docs/research/gcc-lto-pack-ice.md`).

## A browser

`examples/wasm` is an interactive application built for WebAssembly every night, by GCC trunk with a third-party back end. It is an experiment, not a supported target.
