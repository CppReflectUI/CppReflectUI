# Size: CppReflectUI against the same screen in plain C

Can the C++ version of a screen be smaller than the C version? This note measures where the flash, RAM and heap of the Cortex-M4 slice go, against `tools/arm_slice_c.c`, and ranks what would close the gap. Research of 2026-11-28. Marks follow [README.md](README.md). Every `measured` row is dated 2026-11-28.

How the work was done.

- The builds are from `03496b8` (branch `feat/arm-c-baseline`, the plain-C baseline of PR #279), in a scratch worktree. Each variant changed a file or a flag, was built, run, and put back. The appendix lists every change.
- The tools: arm-none-eabi GCC 16.2.0, preset `arm-m4` (`-Os`, `MinSizeRel`), LVGL v9.6.0 in its default configuration unless a row says otherwise, QEMU `mps2-an386`.
- Flash is `text + data` from `arm-none-eabi-size`; RAM is `data + bss`. Heap is what each program prints: LVGL's heap used by the screen and by the task, measured after the display exists. The default theme's 2,532 bytes are taken at display creation and are not in it ([memory.md](memory.md)).
- Every variant printed `ok` in both programs. `ok` checks the counter and the dial; it does not check the pixels.
- The time of a layout is SysTick ticks under `qemu-system-arm -icount shift=0`. Two runs gave the same count to the tick.
- The raw data (logs, ELFs, maps, what each program printed) is in a local scratch directory, `ab/<variant>/`. It is not part of the repository.

## Short answers

| Question | Answer | Mark |
|---|---|---|
| Is CppReflectUI smaller than C today? | No. 283,724 against 244,472 bytes of flash: +39,252. | `measured` |
| After the four accepted fixes? | +2,736 (`set<"value">`, contracts quick_enforce at +364 over none, `-ffile-prefix-map`). | `measured` |
| With everything, full LTO included? | +1,972 with checks off, +2,672 with checks on: within 1.2 % of C. It matches C; it does not beat it. | `measured` |
| What is left? | The mount unrolled in `main` (3,232 bytes against C's calls), the task, watch and subject run time (~1.3 KB). | `measured` (nm), split `estimate` |
| Where does CppReflectUI beat C? | Heap per widget against C as usually written: 453 against 468 bytes per label and arc, 476 against 564 with styles. A constant theme against LVGL's default theme: 63.5 KB less flash, 2.5 KB less heap. | `measured` |
| Does it beat careful C? | No. C with static text and a shared style is within 10 bytes per widget pair. C with `LV_USE_THEME_DEFAULT 0` and a hand-written constant theme would match the theme numbers. | `measured`, theme `estimate` |
| The largest single lever? | LVGL's configuration, not CppReflectUI: the default theme off is −70 KB in both programs, unused draw formats −44 KB. CppReflectUI knows from the tree what a program uses. | `measured` |

## 1. The run-time set links every setter

`dial.set({.value = 60 * (i + 1)})` costs 34 KB. The same line as `dial.set<"value">(60 * (i + 1))` does not.

| Task line (all else as `03496b8`) | Slice flash | Δ | data (RAM) | Heap screen / task | Mark |
|---|---|---|---|---|---|
| `dial.set({.value = v})` | 283,724 | 0 | 4,224 | 988 / 128 | `measured` |
| `dial.set<"value">(v)` | 249,700 | −34,024 | 624 | 988 / 128 | `measured` |
| The dial follows a state, `.value = crui::bind(speed)` | 249,868 | −33,856 | 604 | 1,060 / 128 | `measured` |
| C, `lv_arc_set_value(dial, v)` | 244,472 | | 184 | 964 / 36 | `measured` |

Why. `view::set` takes `set_props<W>`, an aggregate with one member for each property of the widget. Which members the caller wrote is known only at run time, so `apply_set_props` (`include/crui/props.hpp`) visits every member with `if (is_set(p.[:m:]))`. Each branch names its setter, so every arc and object setter, the local style setters (`apply_style_local`, 139 members) and the bind path of every member are linked. `--gc-sections` cannot drop a function that a live branch names.

| Removed by `set<"value">` | Bytes | Mark |
|---|---|---|
| 262 symbols, in all | 15,222 | `measured` (nm diff) |
| `apply_set_props<"arc">` | 6,298 | `measured` |
| `apply_style_local<style_of<void>>` | 2,788 | `measured` |
| Contract records and their strings, in the slice object (see 2) | 18,759 | `measured` (object sections) |

The slice object goes from 13,704 text, 17,156 strings and 4,040 data to 2,774, 1,997 and 440.

API forms for the owner. None is built yet.

| Form | Sketch | What it costs | Mark |
|---|---|---|---|
| A. One property by name | `dial.set<"value">(v)` (exists) | Links one setter. Several properties need several calls. | `measured` |
| B. Props whose members are types | `dial.set({.value = v})` deduces a struct whose unwritten members have an empty type: `set(auto&& p)` and `if constexpr` on the member type. Needs a designated-initializer target that is deduced, which C++26 does not have; a factory such as `crui::with<"value", "range">(v, r)` gives the same. | Links only what is written. | `estimate` |
| C. Split by kind | Keep `set({...})`, but test the members of a kind (style, bind, handler) only when the struct holds one of that kind, with a flag set by the constructor of the member type. | Keeps the API. The plain setters of the widget stay linked: ~6 KB of the 15 KB. | `estimate` |
| D. A list of names checked at compile time | `dial.set<"value", "range">(v, {0, 240})` | Like A, several at once. | `estimate` |

Recommendation: A for one value, D for several, and keep `set({...})` for code that is not size-bound, documented as linking every setter of the widget. A is measured; B to D are not.

## 2. Contracts on in a release build, at near-zero cost

### Why the records cost so much, and why they sit in RAM

| Fact | Mark |
|---|---|
| Contracts are on by default in `gnu++26` with GCC 16.2. The default semantic is enforce. | `source` (`g++ --help=c++`), `measured` |
| GCC emits one record for each check of each instantiation: a 20-byte `.Lcontract_violation` and a 16-byte `.Lsrc_loc`. Both are in sections marked `"aw"` (writable), so they are RAM. They hold only constants and addresses. | `measured` (`-S` of `slice.cpp`) |
| The base slice has 112 records. 98 of them come from two `contract_assert` in `bind_member<W, I, A>` (`props.hpp:678`, `:690`), once for each member index that the generic set instantiates. | `measured` |
| The function name in each record is the pretty name with every template argument: 97 distinct names, 16,448 bytes, the longest 279 characters. | `measured` |
| No GCC 16.2 option shortens the names or moves the records to flash. `-fcontract-checks-outlined` and `observe` gave the same size as enforce. | `measured` |

### The semantic for each build

| Source | Semantic | Slice flash | RAM `data` | Checks | Mark |
|---|---|---|---|---|---|
| generic set | enforce (default) | 283,724 | 4,224 | message, then stop | `measured` |
| generic set | quick_enforce | 273,612 | 204, bss +52 | stop; links the exception run-time | `measured` |
| generic set | quick_enforce, `terminate` = `abort` | 262,600 | 192 | stop | `measured` |
| generic set | ignore | 260,940 | 192 | none | `measured` |
| `set<"value">` | enforce | 249,700 | 624 | message, then stop | `measured` |
| `set<"value">` | observe | 249,700 | 624 | message, go on | `measured` |
| `set<"value">` | quick_enforce | 258,204 | 204, bss +52 | stop; links the exception run-time | `measured` |
| `set<"value">` | quick_enforce, `terminate` = `abort` | 247,208 | 192 | stop | `measured` |
| `set<"value">` | ignore | 246,844 | 192 | none | `measured` |
| C | | 244,472 | 184 | | `measured` |

With `set<"value">`, checks that stop the program cost 364 bytes of flash and no RAM over no checks at all.

### quick_enforce links the exception run-time

GCC 16.2's quick_enforce calls `__tu_terminate_wrapper`, which calls `std::terminate()`. Under `-fno-exceptions` that still pulls in `eh_terminate.o` from libstdc++. The map shows the chain: `eh_terminate.o` → `eh_catch.o`, `eh_personality.o`, `eh_globals.o` → `eh_call.o`, `eh_throw.o`, `eh_alloc.o` → `functexcept.o` → the `std::string`, `random_device` and `system_error` objects. That is 196 symbols, 10,023 bytes, and `__cxa_throw` in the ELF, which `tools/arm-run.sh` refuses.

The fix, measured: the link option `-Wl,--defsym=_ZSt9terminatev=abort`. `std::terminate` becomes newlib's `abort`, nothing of the exception run-time is linked (`nm`: no `__cxa_throw`, `__cxa_allocate_exception` or `__gxx_personality_v0`), and a violated `pre` stops the program: variant A4 prints `violating` and never `not stopped`. Replacing `std::terminate` this way is outside the standard (it is not a replaceable function), so it belongs in the bare-metal toolchain file, not in the library. newlib-nano was not tried: the sysroot of `tools/arm-toolchain.sh` has `nano.specs` but no `libc_nano.a`.

## 3. LVGL configured from the tree

Both programs link the same LVGL, so a smaller configuration helps both. CppReflectUI can write the configuration from what the tree uses, which a C project writes by hand. Built with the accepted fixes on the CppReflectUI side.

| LVGL configuration | CppReflectUI flash | C flash | Gap | Heap screen CppReflectUI / C | Mark |
|---|---|---|---|---|---|
| Default | 247,208 | 244,472 | +2,736 | 988 / 964 | `measured` |
| `LV_USE_THEME_DEFAULT 0` (and simple, mono) | 177,428 | 174,520 | +2,908 | 912 / 900 | `measured` |
| and the 30 unused widgets off, grid off | 174,596 | 171,672 | +2,924 | 912 / 900 | `measured` |
| and the unused draw formats off (RGB565 kept) | 130,304 | 127,396 | +2,908 | 912 / 900 | `measured` |
| and `LV_USE_FLEX 0` | does not compile | 125,472 (−3,008, layout absolute) | | | `measured` |

- The default theme alone is 70 KB of flash. It checks the class of every widget it styles, so it links the classes, and with them the code, of widgets the program never makes (chart, scale, textarea, table). `measured` (map)
- The widget and draw-format lists are the ceiling of a configuration written by reflection: −117 KB in both programs. The draw formats were chosen by hand; a program that draws an image or a layer in ARGB8888 needs that format back. `measured`, the choice `estimate`
- `LV_USE_FLEX 0` fails in CppReflectUI: `include/crui/style.hpp:661` names `LV_LAYOUT_FLEX` and `LV_FLEX_FLOW_*` without a guard. `measured`

This matches C with the same hand work; it does not beat it.

## 4. Flash for each widget

Slope over N extra label and arc pairs, built the same way in both programs. All CppReflectUI rows use the generic `set` of the base slice; the slope is the same either way.

| Program | Flash N = 0 / 4 / 16 | Flash per pair | Heap per pair | Mark |
|---|---|---|---|---|
| CppReflectUI | 283,724 / 285,096 / 287,356 | 188 | 453 | `measured` |
| C, `lv_label_set_text` | 244,472 / 244,692 / 245,380 | 57 | 468 | `measured` |
| C, from a table of descriptors (appendix A9) | 244,868 at 4, 245,812 at 16 | 79 | 456 | `measured` |

Where the 188 bytes go, from the slice object at N = 4 and 16: 141 bytes of code in `main`, into which the mount is inlined, and 47.5 bytes of constants. For each property the code copies a `crui::arg<...>` constant of 20 to 24 bytes from flash to the stack (`ldmia`/`stmia`), calls an out-of-line `apply_member<W, I>` with its address, and tests each new widget for null. C does `movs r1, #value; bl setter`. `measured` (objdump of `main`)

A table-driven mount does not win: the C prototype with one descriptor for each widget and one for each property is 79 bytes per pair, more than C's direct calls. The cheaper fix is in the code the mount emits: pass a scalar property as a scalar (`apply_member<W, I>(o, 120)`), or pass the address of the constant in flash instead of a copy. Expected: about 60 bytes per pair, close to C. `estimate`

## 5. Layout at compile time

C, 16 pairs, a flex column against the same children placed with `lv_obj_set_pos`. Ticks are SysTick at the CPU clock under `-icount shift=0`, for `lv_obj_update_layout(column)` and then `lv_refr_now(display)`.

| Variant | C flash | Heap screen | Layout ticks | Draw ticks | Mark |
|---|---|---|---|---|---|
| Flex, default configuration | 245,544 | 8,436 | 39,715 | 69,916 | `measured` |
| Absolute, default configuration | 245,608 | 9,200 | 54,986 | 73,504 | `measured` |
| Flex, minimal configuration (3) | 128,480 | 7,680 | 34,518 | 44,511 | `measured` |
| Absolute, minimal configuration, `LV_USE_FLEX 0` | 125,472 | 8,432 | 42,516 | 44,131 | `measured` |

- Absolute positions are slower and take more heap in LVGL: `lv_obj_set_pos` writes two local style properties on each child (+21 bytes each), and the layout pass still runs for the sizes of the content and the scroll extent.
- The only gain is flex's 3,008 bytes of flash, when no widget uses flex. A layout computed by the compiler would have to set positions through constant styles to save heap, and it would still pay LVGL's layout pass.
- CppReflectUI itself was not timed. Its column is a flex column, so it runs the first row.

## 6. Text, task frames, watchers

| Item | CppReflectUI | C as usually written | C, careful | Mark |
|---|---|---|---|---|
| Constant label text | Static: `lv_label_set_text_static` (`static_text_of`, `props.hpp`) | `lv_label_set_text` copies it: 964 heap | `_static`: 952 heap (−12 per label) | `source`, `measured` |
| The repeating task | A coroutine frame from LVGL's heap: 128 | `lv_timer`: 36 | | `measured` |
| A value that follows a state | A watch node: +72 heap (section 1, bound dial) | `lv_arc_bind_value` allocates an observer | | `measured`; C side not measured |

- CppReflectUI's lower heap per widget pair in section 4 is the static text: careful C has 456 against CppReflectUI's 453.
- A coroutine frame cannot be sized by the compiler ([memory.md](memory.md), [memory-region.md](memory-region.md)), so the +92 bytes of the task stay. A task that only repeats could be a timer node of the tree instead. `estimate`

## 7. Constant styles and themes

Styled pair: four style properties on every widget (background colour, padding, radius, text colour). CppReflectUI uses one constant `crui::style`; C uses `lv_obj_set_style_*`, or one shared `lv_style_t`.

| Program | Flash N = 0 / 16 | Heap N = 0 / 16 | Per pair flash / heap | Mark |
|---|---|---|---|---|
| CppReflectUI, one constant style | 283,848 / 287,864 | 1,020 / 8,636 | 251 / 476 | `measured` |
| C, local styles | 244,848 / 247,084 | 1,116 / 10,140 | 140 / 564 | `measured` |
| C, one shared `lv_style_t` | 244,592 / 245,868 | 1,032 / 8,836 | 80 / 488 | `measured` |

Themes, with the accepted fixes:

| Display theme | Flash | Heap screen | Theme heap | Mark |
|---|---|---|---|---|
| CppReflectUI, LVGL's default theme | 247,208 | 988 | 2,532 | `measured`, theme heap from [memory.md](memory.md) |
| CppReflectUI, Signal (constant) on top of the default theme | 248,620 | 1,048 | 2,532 | `measured` |
| CppReflectUI, Signal, `LV_USE_THEME_DEFAULT 0` | 180,944 | 952 | none from LVGL | `measured` |
| C, LVGL's default theme | 244,472 | 964 | 2,532 | `measured` |

- With the default theme the theme adds about 21 bytes of heap to each widget (the C program at 16 pairs: 8,436 against 7,680 with the theme off, 36 widgets). `measured`
- CppReflectUI with Signal is 63,528 bytes smaller than C with LVGL's default theme, and saves the 2,532 bytes of theme heap. A C program can match that with a hand-written constant theme (`LV_STYLE_CONST_INIT`); few do. So this beats C as usually written and matches careful C. `measured`, the C theme `estimate`

## 8. A size gate in the nightly Arm job

The nightly job already sends one measurement of the Arm build, the stack of one set (`set_stack`, kind `stack`), to the compile-cost collector, which judges it against a baseline (`tools/metrics/probes.json`, `tools/cost_history.py`). A size gate is three more kinds in the same place.

| Probe | Read from | Limit | Why |
|---|---|---|---|
| `slice_flash`, `slice_ram` | `arm-none-eabi-size` of `slice.elf` | Bytes, not percent: warn at +256, block at +1,024 | Size is deterministic, so a percent of 250 KB (625 bytes at 0.25 %) is too loose |
| `slice_over_c` | Flash of `slice.elf` minus `slice_c.elf`, the same build | Block above the recorded gap +512 | Keeps an LVGL or toolchain change out of CppReflectUI's account |
| `slice_heap_screen`, `slice_heap_task` | What the program prints | Exact: any rise warns | Heap does not move without a change of ours or of LVGL |
| `contract_records` | Count of `.Lcontract_violation` in the map | Warn on a rise | A new check in a template multiplies (section 2) |

- Built on 2026-12-10, without `contract_records` (the map is not kept by the build): the probes of kind `size` in `tools/metrics/probes.json`, read from what `tools/arm-run.sh` prints rather than from a JSON file of its own, so that the gate and `tools/page_numbers.py` read one text. `decided`
- `tools/arm-run.sh` would write the numbers as JSON next to the stack report, and the collector would read them as it reads `set_stack`. A pull request does not build the Arm slice today, so the gate is nightly; `docs/targets.md` would read its numbers from the baseline, as the cost page does.
- `docs/targets.md` line 29 ("1.6 KB of the code") went stale with no check catching it: the slice object is now ~37 KB. `measured`

## Ranked proposal

Gains are for the slice with LVGL v9.6.0, measured against the row before unless marked.

| # | Change | Flash | RAM | Heap | Effort | Risk | Against C | Mark |
|---|---|---|---|---|---|---|---|---|
| 1 | A run-time set that links only what it sets (`set<"value">` now; form D) | −34,024 | −3,600 | 0 | M: API and docs | Low | Closes 87 % of the gap | `measured` |
| 2 | Contracts: quick_enforce and `terminate` = `abort` in the Arm toolchain file | −2,492 after 1 (−21,124 without 1) | −432 after 1 (−4,032) | 0 | S | Low: any `terminate` stops at once, as it must without exceptions | Checks on for +364 over none | `measured` |
| 3 | Write LVGL's configuration from the tree: themes, widgets, draw formats | −117 KB in both programs | −100 (data −80, bss −20) | −2,532 theme, −21 per widget | L: reflection over the tree, plus what LVGL needs inside | Medium: a draw format turned off is a blank widget, not an error | Matches C with a hand-tuned `lv_conf.h` | `measured` ceiling |
| 4 | Signal or a project theme with `CPPREFLECTUI_NO_DEFAULT_THEME` by default on the Arm preset | −66,264 against the default theme | 0 | −2,532 | S | Widgets the theme does not cover lose LVGL's look | Beats C as usually written; matches careful C | `measured` |
| 5 | Full LTO, with the structured-binding pack workaround of [gcc-lto-pack-ice.md](gcc-lto-pack-ice.md) | −12,108 after 1 and 2 | −80 | 0 | S once the workaround is in | Low | Gap +1,972 (checks off), +2,672 (checks on) | `measured` |
| 6 | Mount code: pass scalars, not copies of `crui::arg` | ~−130 per widget pair | 0 | 0 | M | Low | Toward C's 57 bytes per pair | `estimate` |
| 7 | `-ffile-prefix-map=<source>=.` | −272 without 1; 0 after 1 (the paths go with the records) | 0 | 0 | S | None; removes the home path from the firmware | Reproducible builds | `measured` |
| 8 | Guard flex in `style.hpp` so `LV_USE_FLEX 0` builds | −3,008 for a program with no flex | 0 | 0 | S | Low | Matches C | `measured` (C) |
| 9 | The size gate of section 8 | none | none | none | M | None | Keeps the gap from coming back | |

The best case measured, 1 + 2 + 5 + 7 with patch B: CppReflectUI 235,100 against C with full LTO 232,428, +2,672 (1.1 %), checks on. With the minimal configuration of 3 both drop by more than 110 KB and the gap stays +2,652. Of the remaining gap, about 2.8 KB is the mount in `main` (3,232 bytes, inlined) and about 1.3 KB the task, watch and subject run time. `measured` (nm), split `estimate`. CppReflectUI beats C on heap per widget and on themes as C is usually written; on flash it ends about 1 % above C, not under it.

## Appendix: the scratch variants

The flag variants changed no file. They added to `CMAKE_<LANG>_FLAGS_MINSIZEREL` (`-Os -DNDEBUG` kept) or to the link flags:

| Variant | Flags |
|---|---|
| ignore, observe, quick_enforce | `-fcontract-evaluation-semantic=<semantic>` (C++) |
| outlined | `-fcontract-checks-outlined` (C++) |
| `terminate` = `abort` | link: `-Wl,--defsym=_ZSt9terminatev=abort` |
| file paths | `-ffile-prefix-map=<worktree>=.` (C and C++) |
| LTO of LVGL and C | `-flto` (C), link `-flto -Os`, `CMAKE_AR=arm-none-eabi-gcc-ar`, `CMAKE_RANLIB=arm-none-eabi-gcc-ranlib` |
| full LTO | the same plus `-flto` (C++), with `patch-no-sb-pack.diff` of [gcc-lto-pack-ice.md](gcc-lto-pack-ice.md) applied |
| no default theme | `-DCPPREFLECTUI_NO_DEFAULT_THEME=ON` |
| minimal widgets | `-DCPPREFLECTUI_LVGL_DEFINITIONS=` `LV_USE_<W>=0` for animimg, arclabel, bar, button, buttonmatrix, calendar, canvas, chart, checkbox, dropdown, imagebutton, keyboard, led, line, list, menu, msgbox, roller, scale, slider, span, spinbox, spinner, switch, textarea, table, tabview, tileview, win, 3dtexture; `LV_USE_GRID=0` |
| minimal draw | and `LV_DRAW_SW_SUPPORT_<F>=0` for RGB565_SWAPPED, RGB565A8, RGB888, XRGB8888, ARGB8888_PREMULTIPLIED, L8, AL88, A8, I1 |

The slope and styled variants come from a generator: N pairs of `crui::label({.text = "Item i"})` and `crui::arc({.range = {0, 240}, .size = {40 * px, 40 * px}, .value = i})`, and the same calls in C. A5 and A6 show N = 4 with styles.

#### A1. One property: set<"value">
```diff
--- examples/mcu/slice.cpp
+++ examples/mcu/slice.cpp
@@ -39,7 +39,7 @@
   for (int i = 0; i < 3; ++i) {
     co_await crui::sleep(100 * ms);
     ++ticks;
-    dial.set({.value = 60 * (i + 1)});
+    dial.set<"value">(60 * (i + 1));
   }
 }
 
```

#### A2. The dial follows a state
```diff
--- examples/mcu/slice.cpp
+++ examples/mcu/slice.cpp
@@ -22,6 +22,10 @@
 using namespace crui::units;
 
 constinit crui::state ticks{crui::counter{}};
+struct speed {
+  int value;
+};
+constinit crui::state dial_speed{speed{120}};
 
 constexpr auto ui = crui::column(
   {.size = {320 * px, 240 * px}}, crui::label({.id = "title", .text = "Speed"}),
@@ -29,17 +33,17 @@
     .id    = "speedo",
     .range = {0, 240},
     .size  = {110 * px, 110 * px},
-    .value = 120,
+    .value = crui::bind(dial_speed),
   }),
   crui::label({.id = "count", .text = crui::bind(ticks, "{} ticks")})
 );
 
 // A task: wait, count, and move the dial, three times.
-crui::task<> run(crui::view<"arc"> dial) {
+crui::task<> run(crui::view<"arc">) {
   for (int i = 0; i < 3; ++i) {
     co_await crui::sleep(100 * ms);
     ++ticks;
-    dial.set({.value = 60 * (i + 1)});
+    dial_speed = speed{60 * (i + 1)};
   }
 }
 
@@ -80,5 +84,6 @@
   const bool ok = ticks.get().value == 3 && root->get<"speedo">().get<"value">() == 180;
   std::printf(ok ? "ok\n" : "FAILED\n");
   ticks.reset();
+  dial_speed.reset();
   return ok ? 0 : 1;
 }
```

#### A3. Signal's constant theme (on A1)
```diff
--- examples/mcu/slice.cpp
+++ examples/mcu/slice.cpp
@@ -2,6 +2,7 @@
 // It mounts a compile-time tree, runs a task that waits and counts, binds a label to a
 // state, and prints what it did and what it cost through the debugger's console.
 #include <crui/crui.hpp>
+#include <crui/signal.hpp>
 
 #include <contracts>
 #include <cstddef>
@@ -51,7 +52,7 @@
 
 int main() {
   crui::application app;
-  crui::display display{app, band, &discard};
+  crui::display display{app, band, &discard, crui::signal::dark};
 
   const std::size_t before = app.heap().used;
   auto root                = crui::mount<ui>(display.screen());
```

#### A4. A violated precondition (on A1)
```diff
--- examples/mcu/slice.cpp
+++ examples/mcu/slice.cpp
@@ -79,6 +79,12 @@
   std::printf("label:  %s\n", root->get<"count">().get<"text">());
   const bool ok = ticks.get().value == 3 && root->get<"speedo">().get<"value">() == 180;
   std::printf(ok ? "ok\n" : "FAILED\n");
+  volatile bool trip = true;
+  if (trip) {
+    std::printf("violating\n");
+    (void)crui::view<"label">::create(crui::view<"obj">{nullptr});
+    std::printf("not stopped\n");
+  }
   ticks.reset();
   return ok ? 0 : 1;
 }
```

#### A5. Four more pairs, styled (gen.py 4 1 local)
```diff
--- examples/mcu/slice.cpp
+++ examples/mcu/slice.cpp
@@ -23,15 +23,33 @@
 
 constinit crui::state ticks{crui::counter{}};
 
+constexpr lv_color_t ink{.blue = 40, .green = 40, .red = 40};
+constexpr lv_color_t paper{.blue = 230, .green = 240, .red = 250};  // C API
+constexpr auto card = crui::style({
+  .bg_color   = crui::raw(paper),
+  .pad_all    = crui::raw(4 * px),
+  .radius     = crui::raw(6 * px),
+  .text_color = crui::raw(ink),
+});
+
 constexpr auto ui = crui::column(
-  {.size = {320 * px, 240 * px}}, crui::label({.id = "title", .text = "Speed"}),
+  {.size = {320 * px, 240 * px}}, crui::label({.id = "title", .text = "Speed", .style = card}),
   crui::arc({
     .id    = "speedo",
     .range = {0, 240},
     .size  = {110 * px, 110 * px},
     .value = 120,
+    .style = card,
   }),
-  crui::label({.id = "count", .text = crui::bind(ticks, "{} ticks")})
+  crui::label({.id = "count", .text = crui::bind(ticks, "{} ticks"), .style = card}),
+  crui::label({.text = "Item 0", .style = card}),
+  crui::arc({.range = {0, 240}, .size = {40 * px, 40 * px}, .value = 0, .style = card}),
+  crui::label({.text = "Item 1", .style = card}),
+  crui::arc({.range = {0, 240}, .size = {40 * px, 40 * px}, .value = 1, .style = card}),
+  crui::label({.text = "Item 2", .style = card}),
+  crui::arc({.range = {0, 240}, .size = {40 * px, 40 * px}, .value = 2, .style = card}),
+  crui::label({.text = "Item 3", .style = card}),
+  crui::arc({.range = {0, 240}, .size = {40 * px, 40 * px}, .value = 3, .style = card})
 );
 
 // A task: wait, count, and move the dial, three times.
```

#### A6. The same in C, local styles
```diff
--- tools/arm_slice_c.c
+++ tools/arm_slice_c.c
@@ -9,6 +9,8 @@
 #include <stdint.h>
 #include <stdio.h>
 
+static const lv_color_t ink = {.blue = 40, .green = 40, .red = 40};
+static const lv_color_t paper = {.blue = 230, .green = 240, .red = 250};
 /* The state: a subject, as LVGL's observer gives it. */
 static lv_subject_t ticks;
 
@@ -48,15 +50,91 @@
   lv_obj_set_flex_flow(column, LV_FLEX_FLOW_COLUMN);
   lv_obj_t* title = lv_label_create(column);
   lv_label_set_text(title, "Speed");
+  lv_obj_set_style_bg_color(title, paper, 0);
+  lv_obj_set_style_pad_all(title, 4, 0);
+  lv_obj_set_style_radius(title, 6, 0);
+  lv_obj_set_style_text_color(title, ink, 0);
   lv_obj_t* dial = lv_arc_create(column);
   lv_arc_set_range(dial, 0, 240);
   lv_obj_set_size(dial, 110, 110);
   lv_arc_set_value(dial, 120);
+  lv_obj_set_style_bg_color(dial, paper, 0);
+  lv_obj_set_style_pad_all(dial, 4, 0);
+  lv_obj_set_style_radius(dial, 6, 0);
+  lv_obj_set_style_text_color(dial, ink, 0);
   lv_obj_t* count = lv_label_create(column);
   if (lv_label_bind_text(count, &ticks, "%d ticks") == NULL) {
     printf("mount failed\n");
     return 1;
   }
+  lv_obj_set_style_bg_color(count, paper, 0);
+  lv_obj_set_style_pad_all(count, 4, 0);
+  lv_obj_set_style_radius(count, 6, 0);
+  lv_obj_set_style_text_color(count, ink, 0);
+  {
+    lv_obj_t* l = lv_label_create(column);
+    lv_label_set_text(l, "Item 0");
+    lv_obj_set_style_bg_color(l, paper, 0);
+    lv_obj_set_style_pad_all(l, 4, 0);
+    lv_obj_set_style_radius(l, 6, 0);
+    lv_obj_set_style_text_color(l, ink, 0);
+    lv_obj_t* a = lv_arc_create(column);
+    lv_arc_set_range(a, 0, 240);
+    lv_obj_set_size(a, 40, 40);
+    lv_arc_set_value(a, 0);
+    lv_obj_set_style_bg_color(a, paper, 0);
+    lv_obj_set_style_pad_all(a, 4, 0);
+    lv_obj_set_style_radius(a, 6, 0);
+    lv_obj_set_style_text_color(a, ink, 0);
+  }
+  {
+    lv_obj_t* l = lv_label_create(column);
+    lv_label_set_text(l, "Item 1");
+    lv_obj_set_style_bg_color(l, paper, 0);
+    lv_obj_set_style_pad_all(l, 4, 0);
+    lv_obj_set_style_radius(l, 6, 0);
+    lv_obj_set_style_text_color(l, ink, 0);
+    lv_obj_t* a = lv_arc_create(column);
+    lv_arc_set_range(a, 0, 240);
+    lv_obj_set_size(a, 40, 40);
+    lv_arc_set_value(a, 1);
+    lv_obj_set_style_bg_color(a, paper, 0);
+    lv_obj_set_style_pad_all(a, 4, 0);
+    lv_obj_set_style_radius(a, 6, 0);
+    lv_obj_set_style_text_color(a, ink, 0);
+  }
+  {
+    lv_obj_t* l = lv_label_create(column);
+    lv_label_set_text(l, "Item 2");
+    lv_obj_set_style_bg_color(l, paper, 0);
+    lv_obj_set_style_pad_all(l, 4, 0);
+    lv_obj_set_style_radius(l, 6, 0);
+    lv_obj_set_style_text_color(l, ink, 0);
+    lv_obj_t* a = lv_arc_create(column);
+    lv_arc_set_range(a, 0, 240);
+    lv_obj_set_size(a, 40, 40);
+    lv_arc_set_value(a, 2);
+    lv_obj_set_style_bg_color(a, paper, 0);
+    lv_obj_set_style_pad_all(a, 4, 0);
+    lv_obj_set_style_radius(a, 6, 0);
+    lv_obj_set_style_text_color(a, ink, 0);
+  }
+  {
+    lv_obj_t* l = lv_label_create(column);
+    lv_label_set_text(l, "Item 3");
+    lv_obj_set_style_bg_color(l, paper, 0);
+    lv_obj_set_style_pad_all(l, 4, 0);
+    lv_obj_set_style_radius(l, 6, 0);
+    lv_obj_set_style_text_color(l, ink, 0);
+    lv_obj_t* a = lv_arc_create(column);
+    lv_arc_set_range(a, 0, 240);
+    lv_obj_set_size(a, 40, 40);
+    lv_arc_set_value(a, 3);
+    lv_obj_set_style_bg_color(a, paper, 0);
+    lv_obj_set_style_pad_all(a, 4, 0);
+    lv_obj_set_style_radius(a, 6, 0);
+    lv_obj_set_style_text_color(a, ink, 0);
+  }
   const size_t with_screen = heap_used();
   lv_timer_t* task = lv_timer_create(run, 100, dial);
   if (task == NULL) {
```

#### A7. C with one shared style instead
```diff
--- tools/arm_slice_c.c
+++ tools/arm_slice_c.c
@@ -11,6 +11,7 @@
 
 static const lv_color_t ink = {.blue = 40, .green = 40, .red = 40};
 static const lv_color_t paper = {.blue = 230, .green = 240, .red = 250};
+static lv_style_t card;
 /* The state: a subject, as LVGL's observer gives it. */
 static lv_subject_t ticks;
 
@@ -44,96 +45,68 @@
   lv_display_set_flush_cb(display, discard);
 
   const size_t before = heap_used();
+  lv_style_init(&card);
+  lv_style_set_bg_color(&card, paper);
+  lv_style_set_pad_all(&card, 4);
+  lv_style_set_radius(&card, 6);
+  lv_style_set_text_color(&card, ink);
   lv_subject_init_int(&ticks, 0);
   lv_obj_t* column = lv_obj_create(lv_display_get_screen_active(display));
   lv_obj_set_size(column, 320, 240);
   lv_obj_set_flex_flow(column, LV_FLEX_FLOW_COLUMN);
   lv_obj_t* title = lv_label_create(column);
   lv_label_set_text(title, "Speed");
-  lv_obj_set_style_bg_color(title, paper, 0);
-  lv_obj_set_style_pad_all(title, 4, 0);
-  lv_obj_set_style_radius(title, 6, 0);
-  lv_obj_set_style_text_color(title, ink, 0);
+  lv_obj_add_style(title, &card, 0);
   lv_obj_t* dial = lv_arc_create(column);
   lv_arc_set_range(dial, 0, 240);
   lv_obj_set_size(dial, 110, 110);
   lv_arc_set_value(dial, 120);
-  lv_obj_set_style_bg_color(dial, paper, 0);
-  lv_obj_set_style_pad_all(dial, 4, 0);
-  lv_obj_set_style_radius(dial, 6, 0);
-  lv_obj_set_style_text_color(dial, ink, 0);
+  lv_obj_add_style(dial, &card, 0);
   lv_obj_t* count = lv_label_create(column);
   if (lv_label_bind_text(count, &ticks, "%d ticks") == NULL) {
     printf("mount failed\n");
     return 1;
   }
-  lv_obj_set_style_bg_color(count, paper, 0);
-  lv_obj_set_style_pad_all(count, 4, 0);
-  lv_obj_set_style_radius(count, 6, 0);
-  lv_obj_set_style_text_color(count, ink, 0);
+  lv_obj_add_style(count, &card, 0);
   {
     lv_obj_t* l = lv_label_create(column);
     lv_label_set_text(l, "Item 0");
-    lv_obj_set_style_bg_color(l, paper, 0);
-    lv_obj_set_style_pad_all(l, 4, 0);
-    lv_obj_set_style_radius(l, 6, 0);
-    lv_obj_set_style_text_color(l, ink, 0);
+    lv_obj_add_style(l, &card, 0);
     lv_obj_t* a = lv_arc_create(column);
     lv_arc_set_range(a, 0, 240);
     lv_obj_set_size(a, 40, 40);
     lv_arc_set_value(a, 0);
-    lv_obj_set_style_bg_color(a, paper, 0);
-    lv_obj_set_style_pad_all(a, 4, 0);
-    lv_obj_set_style_radius(a, 6, 0);
-    lv_obj_set_style_text_color(a, ink, 0);
+    lv_obj_add_style(a, &card, 0);
   }
   {
     lv_obj_t* l = lv_label_create(column);
     lv_label_set_text(l, "Item 1");
-    lv_obj_set_style_bg_color(l, paper, 0);
-    lv_obj_set_style_pad_all(l, 4, 0);
-    lv_obj_set_style_radius(l, 6, 0);
-    lv_obj_set_style_text_color(l, ink, 0);
+    lv_obj_add_style(l, &card, 0);
     lv_obj_t* a = lv_arc_create(column);
     lv_arc_set_range(a, 0, 240);
     lv_obj_set_size(a, 40, 40);
     lv_arc_set_value(a, 1);
-    lv_obj_set_style_bg_color(a, paper, 0);
-    lv_obj_set_style_pad_all(a, 4, 0);
-    lv_obj_set_style_radius(a, 6, 0);
-    lv_obj_set_style_text_color(a, ink, 0);
+    lv_obj_add_style(a, &card, 0);
   }
   {
     lv_obj_t* l = lv_label_create(column);
     lv_label_set_text(l, "Item 2");
-    lv_obj_set_style_bg_color(l, paper, 0);
-    lv_obj_set_style_pad_all(l, 4, 0);
-    lv_obj_set_style_radius(l, 6, 0);
-    lv_obj_set_style_text_color(l, ink, 0);
+    lv_obj_add_style(l, &card, 0);
     lv_obj_t* a = lv_arc_create(column);
     lv_arc_set_range(a, 0, 240);
     lv_obj_set_size(a, 40, 40);
     lv_arc_set_value(a, 2);
-    lv_obj_set_style_bg_color(a, paper, 0);
-    lv_obj_set_style_pad_all(a, 4, 0);
-    lv_obj_set_style_radius(a, 6, 0);
-    lv_obj_set_style_text_color(a, ink, 0);
+    lv_obj_add_style(a, &card, 0);
   }
   {
     lv_obj_t* l = lv_label_create(column);
     lv_label_set_text(l, "Item 3");
-    lv_obj_set_style_bg_color(l, paper, 0);
-    lv_obj_set_style_pad_all(l, 4, 0);
-    lv_obj_set_style_radius(l, 6, 0);
-    lv_obj_set_style_text_color(l, ink, 0);
+    lv_obj_add_style(l, &card, 0);
     lv_obj_t* a = lv_arc_create(column);
     lv_arc_set_range(a, 0, 240);
     lv_obj_set_size(a, 40, 40);
     lv_arc_set_value(a, 3);
-    lv_obj_set_style_bg_color(a, paper, 0);
-    lv_obj_set_style_pad_all(a, 4, 0);
-    lv_obj_set_style_radius(a, 6, 0);
-    lv_obj_set_style_text_color(a, ink, 0);
+    lv_obj_add_style(a, &card, 0);
   }
   const size_t with_screen = heap_used();
   lv_timer_t* task = lv_timer_create(run, 100, dial);
```

#### A8. C with static text
```diff
--- tools/arm_slice_c.c
+++ tools/arm_slice_c.c
@@ -47,7 +47,7 @@
   lv_obj_set_size(column, 320, 240);
   lv_obj_set_flex_flow(column, LV_FLEX_FLOW_COLUMN);
   lv_obj_t* title = lv_label_create(column);
-  lv_label_set_text(title, "Speed");
+  lv_label_set_text_static(title, "Speed");
   lv_obj_t* dial = lv_arc_create(column);
   lv_arc_set_range(dial, 0, 240);
   lv_obj_set_size(dial, 110, 110);
```

#### A9. C mounted from a table (4 pairs)
```diff
--- tools/arm_slice_c.c
+++ tools/arm_slice_c.c
@@ -9,6 +9,34 @@
 #include <stdint.h>
 #include <stdio.h>
 
+
+/* A table-driven mount: one descriptor per widget in flash, read by one loop. Setters are
+   called through one pointer type (AAPCS passes the extra argument in a register). */
+typedef void (*setter_t)(lv_obj_t*, intptr_t, intptr_t);
+struct prop { setter_t set; intptr_t a, b; };
+struct node { lv_obj_t* (*create)(lv_obj_t*); uint8_t count; const struct prop* props; };
+static void set_size(lv_obj_t* o, intptr_t w, intptr_t h) { lv_obj_set_size(o, w, h); }
+static void set_range(lv_obj_t* o, intptr_t a, intptr_t b) { lv_arc_set_range(o, a, b); }
+static void set_value(lv_obj_t* o, intptr_t v, intptr_t u) { (void)u; lv_arc_set_value(o, v); }
+static void set_text(lv_obj_t* o, intptr_t t, intptr_t u) { (void)u; lv_label_set_text_static(o, (const char*)t); }
+static const struct prop p0l[] = {{set_text, (intptr_t)"Item 0", 0}};
+static const struct prop p0a[] = {{set_range, 0, 240}, {set_size, 40, 40}, {set_value, 0, 0}};
+static const struct prop p1l[] = {{set_text, (intptr_t)"Item 1", 0}};
+static const struct prop p1a[] = {{set_range, 0, 240}, {set_size, 40, 40}, {set_value, 1, 0}};
+static const struct prop p2l[] = {{set_text, (intptr_t)"Item 2", 0}};
+static const struct prop p2a[] = {{set_range, 0, 240}, {set_size, 40, 40}, {set_value, 2, 0}};
+static const struct prop p3l[] = {{set_text, (intptr_t)"Item 3", 0}};
+static const struct prop p3a[] = {{set_range, 0, 240}, {set_size, 40, 40}, {set_value, 3, 0}};
+static const struct node nodes[] = {
+  {lv_label_create, 1, p0l},
+  {lv_arc_create, 3, p0a},
+  {lv_label_create, 1, p1l},
+  {lv_arc_create, 3, p1a},
+  {lv_label_create, 1, p2l},
+  {lv_arc_create, 3, p2a},
+  {lv_label_create, 1, p3l},
+  {lv_arc_create, 3, p3a},
+};
 /* The state: a subject, as LVGL's observer gives it. */
 static lv_subject_t ticks;
 
@@ -57,6 +85,11 @@
     printf("mount failed\n");
     return 1;
   }
+  for (size_t i = 0; i < sizeof nodes / sizeof nodes[0]; ++i) {
+    lv_obj_t* o = nodes[i].create(column);
+    if (o == NULL) return 1;
+    for (uint8_t k = 0; k < nodes[i].count; ++k) nodes[i].props[k].set(o, nodes[i].props[k].a, nodes[i].props[k].b);
+  }
   const size_t with_screen = heap_used();
   lv_timer_t* task = lv_timer_create(run, 100, dial);
   if (task == NULL) {
```

#### A10. C, 16 pairs, timed (flex)
```diff
--- tools/arm_slice_c.c
+++ tools/arm_slice_c.c
@@ -9,6 +9,12 @@
 #include <stdint.h>
 #include <stdio.h>
 
+
+/* SysTick of the Cortex-M4 as a counter of virtual time (run QEMU with -icount shift=0). */
+#define SYST_CSR (*(volatile uint32_t*)0xE000E010u)
+#define SYST_RVR (*(volatile uint32_t*)0xE000E014u)
+#define SYST_CVR (*(volatile uint32_t*)0xE000E018u)
+static uint32_t ticks_now(void) { return SYST_CVR; }
 /* The state: a subject, as LVGL's observer gives it. */
 static lv_subject_t ticks;
 
@@ -36,6 +42,9 @@
 }
 
 int main(void) {
+  SYST_RVR = 0xFFFFFFu;
+  SYST_CVR = 0;
+  SYST_CSR = 5;
   lv_init();
   lv_display_t* display = lv_display_create(320, 240);
   lv_display_set_buffers(display, band, NULL, sizeof band, LV_DISPLAY_RENDER_MODE_PARTIAL);
@@ -193,6 +202,13 @@
   }
   lv_timer_set_repeat_count(task, 3);
   const size_t with_task = heap_used();
+  const uint32_t t0 = ticks_now();
+  lv_obj_update_layout(column);
+  const uint32_t t1 = ticks_now();
+  lv_refr_now(display);
+  const uint32_t t2 = ticks_now();
+  printf("layout: %u ticks\n", (unsigned)((t0 - t1) & 0xFFFFFFu));
+  printf("draw:   %u ticks\n", (unsigned)((t1 - t2) & 0xFFFFFFu));
 
   for (int ms_passed = 0; ms_passed < 500; ms_passed += 5) {
     lv_tick_inc(5);
```

#### A11. C, 16 pairs, absolute positions
```diff
--- tools/arm_slice_c.c
+++ tools/arm_slice_c.c
@@ -54,7 +54,6 @@
   lv_subject_init_int(&ticks, 0);
   lv_obj_t* column = lv_obj_create(lv_display_get_screen_active(display));
   lv_obj_set_size(column, 320, 240);
-  lv_obj_set_flex_flow(column, LV_FLEX_FLOW_COLUMN);
   lv_obj_t* title = lv_label_create(column);
   lv_label_set_text(title, "Speed");
   lv_obj_t* dial = lv_arc_create(column);
@@ -194,6 +193,14 @@
     lv_obj_set_size(a, 40, 40);
     lv_arc_set_value(a, 15);
   }
+  {
+    int32_t y = 0;
+    for (uint32_t i = 0; i < lv_obj_get_child_count(column); ++i) {
+      lv_obj_t* child = lv_obj_get_child(column, (int32_t)i);
+      lv_obj_set_pos(child, 0, y);
+      y += i == 1 ? 110 : i < 3 ? 16 : (i - 3) % 2 == 0 ? 16 : 40;
+    }
+  }
   const size_t with_screen = heap_used();
   lv_timer_t* task = lv_timer_create(run, 100, dial);
   if (task == NULL) {
```

