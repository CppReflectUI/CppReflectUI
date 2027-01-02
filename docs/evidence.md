# What is checked, and where

CppReflectUI is meant to show that C++26, reflection above all, can build user interface software that the compiler and end-to-end tests check. This page lists each check behind that claim, the file that holds it and the job that runs it, so that you can open them and judge.

Header: none of its own.

The jobs named below are in [ci.yml](../.github/workflows/ci.yml), which runs on a pull request and on a push to main, and in [nightly.yml](../.github/workflows/nightly.yml), which runs every night. This page does not say whether the last run passed: see the runs of [ci](https://github.com/CppReflectUI/CppReflectUI/actions/workflows/ci.yml) and of [nightly](https://github.com/CppReflectUI/CppReflectUI/actions/workflows/nightly.yml). A pull request that changes only `site/` or Markdown skips the jobs of `ci.yml`.

## Checked by the compiler, in your program

| What | How it is proved | Where it runs |
|---|---|---|
| A mistake stops the build with a message that says the fix | More than <!-- number: compile_fail.more_than -->600<!-- /number --> compile-fail tests in [tests/fail](../tests/fail), each a file that must not compile and the text its error must contain, registered in [tests/CMakeLists.txt](../tests/CMakeLists.txt) | `ci.yml` job `compile-errors`: on both LVGL versions and with the sanitizers' flags |
| A misspelled widget id or LVGL value name | [unknown_id.cpp](../tests/fail/unknown_id.cpp), [enumerator_unknown_name.cpp](../tests/fail/enumerator_unknown_name.cpp) | `compile-errors` |
| A `crui::match` with a case missing | [match_missing_case.cpp](../tests/fail/match_missing_case.cpp) | `compile-errors` |

These rules are strict unless the program's [settings file](settings.md) relaxes them:

| Rule | Test of the refusal | Key that turns it off |
|---|---|---|
| A state says what its number is: a quantity, a counter or a named type, not a plain integer | [state_plain_int.cpp](../tests/fail/state_plain_int.cpp) | `rules.raw_integer_state` |
| A style takes a design token, or a value marked `crui::raw` | [style_needs_token.cpp](../tests/fail/style_needs_token.cpp) | `rules.raw_style_values` |
| Text of a mounted tree has the contrast of WCAG 2.2; what the compiler cannot judge needs a statement. It reads constant trees only: [what it does not check](contrast.md#what-it-does-not-check) | [contrast_low.cpp](../tests/fail/contrast_low.cpp) and the other `contrast_*` tests | `rules.unreadable_text` |
| What a finger presses in a mounted tree is at least `crui::touch_target` wide and high (48 px unless the program names its own); what the compiler cannot work out needs a size or a stated reason. It reads constant trees only: [what it does not see](touch-size.md) | [touch_low.cpp](../tests/fail/touch_low.cpp) and the other `touch_*` tests; [touch_size.cpp](../tests/touch_size.cpp) compares the result with a running LVGL | `rules.small_touch_targets` |
| The font of a fixed text in a mounted tree has a glyph for each of its characters; a font that the compiler does not know needs a statement. It reads constant trees only: [what it does not check](glyphs.md#what-it-does-not-check) | [glyphs_missing.cpp](../tests/fail/glyphs_missing.cpp) and the other `glyphs_*` tests; [glyphs.cpp](../tests/glyphs.cpp) compares the result with a running LVGL | `rules.undrawn_text` |

A way back is checked for a program whose screens are a [`crui::navigator`](navigation.md): `crui::shown` of a navigator without the gesture that goes back does not compile ([navigator_no_back.cpp](../tests/fail/navigator_no_back.cpp)). A program that switches pages from a `crui::state` gets no such check. **"The text fits its widget" is not built in the compiler**: [the research note](https://github.com/CppReflectUI/CppReflectUI/blob/main/docs/research/app-rules.md) keeps it. For a text that changes, the compiler cannot look its characters up: at run time a scenario fails when a label on the screen holds a character its font cannot draw ([`crui::undrawn_text`](scenarios.md#what-must-hold-all-the-way)); the watch's scenarios all watch for it.

| What | How it is proved | Where it runs |
|---|---|---|
| A product can forbid allocation, threads, files or floating point in CppReflectUI's parts ([Settings](settings.md)). It does not see your own `malloc` or `std::thread` | [restrict_from_file.cpp](../tests/fail/restrict_from_file.cpp) and the other `restrict_*` tests; the test `settings_zero_cost` compares the objects with and without the restrictions | `compile-errors`; `host` |
| A precondition on a value the compiler knows fails the build | [units_negative_time.cpp](../tests/fail/units_negative_time.cpp), and [the same call inside an expression](../tests/fail/units_negative_time_folded.cpp), which GCC 16.2 would otherwise fold without its contract | `compile-errors` |
| A precondition broken while the program runs stops it | Tests that expect the violation ([expect_violation.cmake](../tests/expect_violation.cmake)), such as `lists_violation_*`; on Arm, [arm_violation.cpp](../tools/arm_violation.cpp) | `ci.yml` job `host`; `nightly.yml` job `arm` |

## Checked by running

| What | How it is proved | Where it runs |
|---|---|---|
| Warnings are errors (`-Wall -Wextra -Wpedantic -Werror`) | [cmake/quality.cmake](../cmake/quality.cmake) | the targets that link `cppreflectui_warnings`, such as the run-time tests, in every job that builds them |
| Memory errors and undefined behaviour | AddressSanitizer and UndefinedBehaviorSanitizer, presets in [CMakePresets.json](../CMakePresets.json) | `ci.yml` job `host` (`host-v96-asan`); `nightly.yml` job `host` (`host-v10-asan`) |
| Data races, on Linux | ThreadSanitizer | `ci.yml` job `tsan-threads`, two tests (`ui_scheduler`, `task`); `nightly.yml` job `host`, every test but the compile-fail ones |
| Static analysis | GCC's `-fanalyzer`. It leaves out the two ports of other frameworks, the Signal font library, the examples `bounce`, `coffee` and `watch`, and some test files | `ci.yml` job `host` (`host-v96-analyze`) |
| Both LVGL versions | The same tests on v9.6.1 and on a pinned commit of v10 | `ci.yml` job `host` |
| No exceptions, no RTTI | [no_exceptions.cpp](../tests/no_exceptions.cpp) is built with `-fno-exceptions -fno-rtti` | `ci.yml` job `host` |
| Complexity 8 or less for every function, CRAP 8 or less for those that run | [tools/crap.py](../tools/crap.py) over a coverage build | `ci.yml` job `crap` |
| Fuzzing | libFuzzer on the [JSON reader](../fuzz/json_reader.cpp) for one minute on a pull request. At night half an hour on it, and five minutes each on the [MP3 reader](../fuzz/mp3_file.cpp), the [calendar reader](../fuzz/ical.cpp), the [route answer](../fuzz/route_answer.cpp), the [weather's answer](../fuzz/weather_answer.cpp) and the [satellite receiver's text](../fuzz/place_text.cpp) | `fuzz-json` in both workflows |
| Inputs of earlier fuzzing stay handled | The corpora of documents, JSON, MCP messages, MCP streams and the rows of the watch's [map tiles](../fuzz/tile_rows.cpp) are replayed as tests (`fuzz_corpus_*`). The AFL++ targets themselves ([fuzz/afl.sh](../fuzz/afl.sh)) are run by hand | `ci.yml` job `host` |
| The tests notice a changed line | Mutation testing of the lines of `include/crui` changed since the last night that judged every mutant ([tools/mutation.py](../tools/mutation.py)). A surviving mutant is listed on an issue and fails nothing; for the largest headers only mutants that swap an operator or a number are judged ([tools/mutation_tests.json](../tools/mutation_tests.json)) | `nightly.yml` jobs `mutation`, `mutation-report` |
| Compile cost does not creep up | Valgrind counts the compiler's instructions for <!-- number: count.cost_probes -->15<!-- /number --> probe files ([probes.json](../tools/metrics/probes.json)); a rise past the limit fails the night | `nightly.yml` jobs `cost`, `cost-collect` |

End-to-end tests drive the program as its user does:

| What | How it is proved | Where it runs |
|---|---|---|
| [Scenarios](scenarios.md): a test moves a finger and a bezel, and says each step and expectation as a sentence | The watch runs <!-- number: count.watch_scenarios -->90<!-- /number --> of them from [examples/watch/scenarios](../examples/watch/scenarios), one test each, listed in [its CMakeLists.txt](../examples/watch/CMakeLists.txt). The clock is moved by the test, on a host | `ci.yml` job `host`; the report is on the page of the `host-v96` run |
| What is drawn does not change unnoticed | <!-- number: count.reference_pictures -->35<!-- /number --> reference pictures in [tests/ref](../tests/ref), and pictures of the watch and of the documentation compared byte for byte with [docs/media](https://github.com/CppReflectUI/CppReflectUI/tree/main/docs/media). Some, the watch's among them, are compared on LVGL v9.6.1 only | `ci.yml` job `host` |
| The logic of the watch and of its board port that needs no screen or no board, such as the route, the calendar reader and the MP3 reader | Tests built for the host by [the watch's CMakeLists.txt](../examples/watch/CMakeLists.txt) | `ci.yml` job `host` |

## Checked for a device

| What | How it is proved | Where it runs |
|---|---|---|
| A slice of the library runs on an Arm Cortex-M4, **emulated by QEMU**, with contracts on and no exception run time linked | [slice.cpp](../examples/mcu/slice.cpp), [tools/arm-run.sh](../tools/arm-run.sh) | `nightly.yml` job `arm` |
| Its flash, static RAM and LVGL heap do not grow unnoticed | Probes of kind `size` in [probes.json](../tools/metrics/probes.json), judged in bytes ([Targets](targets.md#the-size-budget)) | `nightly.yml` job `cost-collect` |
| The stack of one run-time `set` stays within 4 KB, and a pull request may not raise it past the limit of its probe | [tools/stack_pr.sh](../tools/stack_pr.sh), [tools/stack_budget.py](../tools/stack_budget.py) | `ci.yml` job `set-stack`; `nightly.yml` job `arm` |
| The watch builds for the ESP32-S3 with ESP-IDF at one commit, and its flash, RAM and extra RAM are judged in bytes | [tools/esp32s3-run.sh](../tools/esp32s3-run.sh), [ports/esp32s3_amoled_175](../ports/esp32s3_amoled_175) | `nightly.yml` jobs `esp32s3`, `cost-collect` |
| The watch's scenarios pass on the real board, each on a watch that just started | [tools/scenario_report.py](../tools/scenario_report.py) `--each` drives a test image over the board's USB console: the watch's pages with sample data, and a finger that the test moves in place of the touch chip. Of the <!-- number: proof.watch.scenarios -->85<!-- /number --> scenarios that run on a board, <!-- number: proof.watch.passed -->85<!-- /number --> passed in their newest run, with <!-- number: proof.watch.expectations -->686<!-- /number --> expectations held; the newest run is of <!-- number: proof.watch.newest -->2027-01-01<!-- /number -->. The run documents are in [the port's proof folder](../ports/esp32s3_amoled_175/watch/proof) | By hand, at a desk with the board: no CI job has one |

**Nothing in CI runs on a real board.** The ESP32-S3 port is built, not run, and not built at all for a pull request. The board runs of the row above are started by hand, and so is a look at one screen over the USB console with [tools/board_screen.py](../tools/board_screen.py). The sizes are judged the night after a change, not before its merge. See [Targets](targets.md).

## C++26 in use

| Feature | What it buys you | Where to read it |
|---|---|---|
| Reflection over LVGL's C declarations | Properties and their setters are found, not written by hand, so what LVGL declares is what you can set. The test `reference_data` fails when the committed [reference](https://github.com/CppReflectUI/CppReflectUI/tree/main/docs/reference) differs | [detail/api.hpp](../include/crui/detail/api.hpp), [props.hpp](../include/crui/props.hpp) |
| `std::meta::define_aggregate` | The property list of a widget is a real struct: you write designated initializers and a wrong member does not compile | [props.hpp](../include/crui/props.hpp) |
| Reflection over your enumerators | A `crui::match` that leaves a case out is a compile error that names the case | [match.hpp](../include/crui/match.hpp) |
| Expansion statements (`template for`) | Code for each member of your token file or look, with no registration | [tokens.hpp](../include/crui/tokens.hpp), [look.hpp](../include/crui/look.hpp) |
| Contracts (`pre`, `contract_assert`) | A broken precondition is a build error or a stop, not silent behaviour | [navigator.hpp](../include/crui/navigator.hpp) |
| `#embed` | Your token files, typefaces and pictures go into the compiler as they are, with no generator step | [signal.hpp](../include/crui/signal.hpp), [examples/theme](../examples/theme/main.cpp), [examples/images](../examples/images/main.cpp) |
| `std::meta::substitute`, with `consteval` of C++20 | Glyphs and pictures are drawn and decoded while the program compiles, each in an evaluation of its own | [font.hpp](../include/crui/font.hpp), [image.hpp](../include/crui/image.hpp) |
| Annotations (`[[=...]]`) | A row type and the settings struct carry their own captions and descriptions | [repeat.hpp](../include/crui/repeat.hpp), [config.hpp](../include/crui/config.hpp) |
| `= delete("reason")` | A call without its header says which `#include` to add | [detail/missing.hpp](../include/crui/detail/missing.hpp) |

## Known limits

- **GCC 16.2 or newer only**, with `-std=c++26 -freflection`. Upstream Clang cannot compile the code, so clang-tidy does not run on it. Editors read [stub headers](editor-support.md), which are not the implementation.
- **No precompiled header** that holds CppReflectUI's headers: with GCC 16.2 it silently drops the precondition checks of templates ([GCC bug 128909](https://gcc.gnu.org/bugzilla/show_bug.cgi?id=128909)). No check in a user's build finds this.
- **Work-arounds for GCC bugs** are in the code: 128870 (the Arm build turns one optimisation off, [toolchain.cmake](../cmake/arm/toolchain.cmake)), 123970 (no structured binding pack in run-time code, held by [lto.cpp](../tests/lto.cpp)) and 128871 (a coroutine header of the browser build, [fix-coroutine.sh](../tools/wasm/fix-coroutine.sh)). CppReflectUI's [CLAUDE.md](../CLAUDE.md) says when each is used.
- **A consteval function has no run-time coverage.** It is tested by `static_assert` and compile-fail tests, and its CRAP is not measured.
- **Early**: a 0.x preview whose names can change ([Stability and versions](stability.md)).
- **What a check does not cover is not proved.** A green build says nothing about a text changed at run time, a panel in sunlight, or behaviour on a board.
