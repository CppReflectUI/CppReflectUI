# Tests from the user's side: scenarios, smoothness and a device on the desk

Marks: **[src]** I read the source. **[sum]** a search summary or a subagent's reading of a page. **[rec]** recalled from memory. **[nf]** I looked and found nothing.

## 0. What the notes already answer
- `docs/research/lvgl-upstream.md` (Testing) says `LV_USE_TEST` gives `lv_test_wait`, `lv_test_get_free_mem` and `lv_test_screenshot_compare`. It does not cover frames, timing or the profiler.
- `input-devices.md` section F says a test feeds the `crui::pointer` queue with press, release and `app.step()`, with no waits. The pointer queue is the place to inject input on host.
- `swipe-hold.md` lists the gesture tests to write: thresholds, scroll conflicts, and that `crui::pointer` can drive a whole drag with samples and ticks.
- `web-target.md` shows the replay model that already exists. A script replays in 16 ms steps from a controlled clock, and the host, Node and Chrome builds agree on the last frame's SHA-256.
- `shown-direction.md` and `swipe-hold.md` have no test design for direction, trajectory or smoothness. Nothing in the notes covers perf monitoring, jank metrics, hardware-in-the-loop, or agent-written tests. All of the research below is new and should go into a new topic file.

**Key consequence.** Host tests run on a hand-stepped clock, so wall-clock frame time means nothing there. That splits the owner's examples in two.
- **Deterministic on host:** direction, monotonic progress, duration against spec, no jump back, and heap after N swipes.
- **Needs the device clock:** smoothness, which means real render and flush time.

Note from the lead: today's device reboot is confirmed as LVGL heap exhaustion (an unchecked failed allocation in lv_draw_sw_mask.c). That is a heap-after-N-swipes and reset-detection case, both covered below.

## (a) Tools

| Tool | What to borrow | Source | Read? |
|---|---|---|---|
| LVGL `lv_test_indev` (`lv_test_mouse_move_to`, `_press`, `_release`, `_click_at`, `lv_test_encoder_*`, `lv_test_key_*`, `lv_test_indev_gesture`) | Input injection exists and we already have an equivalent in `crui::pointer`. Our queue is better because it needs no waits. | `build/_src/lvgl-v9.6.0/include/lvgl/debugging/test/lv_test_indev.h` | **[src]** |
| LVGL `lv_test_wait`, `lv_test_fast_forward`, `lv_test_get_free_mem`, `lv_test_get_allocation_count` | Heap and allocation counters give the leak check for "N swipes, then heap back to baseline". | `lv_test_helpers.h`, same tree | **[src]** |
| LVGL `lv_test_screenshot_compare` | Reference PNG, `_err.png` on failure; missing references are created automatically unless that is disabled. | `lv_test_screenshot_compare.h` and [docs](https://docs.lvgl.io/9.5/debugging/test.html) | **[src]** header, **[sum]** docs |
| LVGL events `LV_EVENT_REFR_START/READY`, `RENDER_START/READY`, `FLUSH_START/FINISH` | Per-frame hooks, usable from our code. REFR_START and REFR_READY fire even with nothing to redraw, so count frames with the render events. | `include/lvgl/core/lv_event.h:113-118` | **[src]** |
| LVGL sysmon (`LV_USE_PERF_MONITOR`, `lv_sysmon_performance_dump`) | Tracks FPS, CPU%, refresh, render and flush averages. Its struct also holds sums and counts for refresh, render and flush intervals. Averages over 300 ms windows only, so it cannot give percentiles or per-frame data. | `src/debugging/sysmon/lv_sysmon_private.h`; [docs](https://docs.lvgl.io/master/debugging/sysmon.html) | **[src]** struct, **[sum]** docs |
| LVGL builtin profiler (`LV_PROFILER_BEGIN/END`, `lv_profiler_builtin_init`) | Per-function begin/end trace for finding where a slow frame went. | `src/misc/lv_profiler_builtin.h` | **[src]** |
| Slint testing backend | Mock time (`init_integration_test_with_mock_time`, `mock_elapsed_time`). Elements are found by accessible label or element id and act through `invoke_accessible_default_action` or `single_click`. A headless backend renders no pixels. Internal and preliminary, so the crate must be pinned. | [testing README](https://github.com/slint-ui/slint/tree/master/internal/backends/testing) | **[sum]** (subagent read it) |
| Slint MCP server (`--features slint/mcp`, `SLINT_BACKEND=headless`) | JSON-RPC tools: list windows, screenshot, click, drag, type. This is a ready-made shape for agents to drive a UI. | [mcp-server.md](https://github.com/slint-ui/slint/blob/master/docs/development/mcp-server.md) | **[sum]** |
| Qt Quick Test | `tryCompare` retries until a timeout (default 5 s); `grabImage`; `waitForRendering`; `-platform offscreen`; `touchEvent` returns a `TouchEventSequence`. | [qtquicktest](https://doc.qt.io/qt-6/qtquicktest-index.html), [TestCase](https://doc.qt.io/qt-6/qml-qttest-testcase.html) | **[sum]** (second page truncated) |
| qmlbench, `frameSwapped`, Squish | **[nf]** | n/a | n/a |
| Embedded Wizard Test Framework | Paid add-on. Records touches and keystrokes and compares screenshots. Also has a text "GUI status comparison", which is state-string assertion. | [page](https://www.embedded-wizard.de/products/test-framework/) | **[sum]** |
| TouchGFX, Crank Storyboard | **[nf]**: the pages timed out or were rate-limited. | n/a | n/a |
| Flutter `FrameTimingSummarizer` | The summary has average, p90, p99 and worst of the build and raster times, plus missed-budget counts against a 16 ms budget. It does not assert anything. Asserting is left to the test, and the cookbook shows no thresholds. | [source](https://raw.githubusercontent.com/flutter/flutter/master/packages/flutter_test/lib/src/frame_timing_summarizer.dart), [cookbook](https://docs.flutter.dev/cookbook/testing/integration/profiling) | **[src]** summarizer (via subagent fetch), **[sum]** cookbook |
| Android Macrobenchmark `FrameTimingMetric` | `frameOverrunMs` (API 31+) and `frameDurationCpuMs`, each reported at p50/p90/p95/p99. Positive overrun means a dropped frame. | [metrics page](https://developer.android.com/topic/performance/benchmarking/macrobenchmark-metrics) | **[sum]** (subagent read it) |
| Android JankStats | `isJank` per frame, true by default when a frame takes twice the refresh period. The `jankHeuristicMultiplier` property changes this. | [jankstats](https://developer.android.com/topic/performance/jankstats) | **[sum]** (subagent read it) |
| iOS `XCTOSSignpostMetric` and hitch time ratio | A per-animation metric measured from signposts, with a defined unit and thresholds (section b). | [WWDC20 10077](https://developer.apple.com/videos/play/wwdc2020/10077/) | **[sum]** (subagent read it) |
| Chrome Long Animation Frames | `PerformanceObserver` on `long-animation-frame`, flagged past 50 ms. `blockingDuration` is only the part of task time beyond 50 ms. Buffer holds 200 entries. Chrome 123+. | [Chrome docs](https://developer.chrome.com/docs/web-platform/long-animation-frames), [MDN](https://developer.mozilla.org/en-US/docs/Web/API/Performance_API/Long_animation_frame_timing) | **[sum]** (the web.dev page was 404) |
| Playwright trace viewer | A GUI for exploring recorded traces after the run. Borrow the idea of a trace artifact attached to a failing test. | [docs](https://playwright.dev/docs/trace-viewer) | **[sum]** |
| Wokwi CI | ESP32-S3 simulated (CPU, GPIO, UART, SPI, I2C, PSRAM, DMA). Scenario steps include `wait-serial`, `take-screenshot` with `compare-with`, and `touch`, `touch-press/move/release`. CLI flags `--expect-text`, `--fail-text`, `--timeout`, `--heap-min-free`. Displays are limited: examples show ILI9341, SSD1306 and an ILI9341+FT6206 touch pair. I found no SH8601 or QSPI AMOLED. The scenario format is alpha. Free tier is 50 simulation minutes per 30 days and 5 minutes per session, and firmware is uploaded to their cloud. | [automation-scenarios](https://docs.wokwi.com/wokwi-ci/automation-scenarios), [cli-usage](https://docs.wokwi.com/wokwi-ci/cli-usage), [guides/esp32](https://docs.wokwi.com/guides/esp32), [getting-started](https://docs.wokwi.com/wokwi-ci/getting-started) | **[sum]** (subagent read them) |
| Wokwi agent skill `test-lvgl-ui` | Described as an LVGL UI regression test in CI, with taps, swipes and pixel-exact screenshot comparison. Needs the Wokwi CLI 0.29 or newer. I did not read the skill file itself. | [agent-skills](https://docs.wokwi.com/wokwi-ci/agent-skills) | **[sum]** |
| Espressif blog on an AI-agent loop with Wokwi screenshots | An agent builds, runs Wokwi, captures a screenshot triggered by a log line, and checks it. This is an agent-friendly pattern. | [blog](https://developer.espressif.com/blog/2025/10/debugging-embedded-graphics-with-wokwi-and-ai/) | **[sum]** (title and gist only) |
| Espressif QEMU fork | ESP32-S3 is emulated for CPU, UART, flash and PSRAM. The only display is a pseudo "RGB framebuffer" for GUI testing. SPI LCD, touch and I2C are not emulated, and Espressif gives no support. This cannot run our AMOLED target. | [esp-toolchain-docs/qemu](https://github.com/espressif/esp-toolchain-docs/blob/main/qemu/README.md) | **[sum]** (subagent read it) |
| pytest-embedded | `dut.expect(regex)` with a timeout. Services are serial, esp, idf, qemu and wokwi. I found no documented reboot or crash detector, so we would write one. | [docs](https://docs.espressif.com/projects/pytest-embedded/en/latest/) | **[sum]**, index page only |
| ESP-IDF `esp_reset_reason()` | Reports `ESP_RST_PANIC`, `_INT_WDT`, `_TASK_WDT`, `_WDT` and `_CPU_LOCKUP`. It is the reliable reboot detector. The panic handler prints "Guru Meditation Error" before it reboots. | [misc_system_api](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-reference/system/misc_system_api.html), [fatal-errors](https://docs.espressif.com/projects/esp-idf/en/latest/api-guides/fatal-errors.html) | **[sum]** |
| Renode | Has Robot Framework integration (`renode-test`). ESP32-S3 support is **[nf]**: only a blog title mentions Xtensa ESP32 platforms, and display and touch emulation are unconfirmed. | [product page](https://antmicro.com/platforms/renode/) | **[sum]** |
| Zephyr `display_capture` twister harness | The camera-in-the-loop precedent. It compares captured video against reference fingerprints with a 0.65 match threshold, and it needs a hardware map. | [docs](https://docs.zephyrproject.org/latest/develop/twister/harness/display_capture.html) | **[sum]** |
| Espressif `esp_lcd_screenshot` | Component with an LVGL example, for reading the screen back over the board's own link. I did not read it. | [component](https://components.espressif.com/components/espressif/esp_lcd_screenshot/examples/lvgl_screenshot) | **[sum]** (title only) |
| Maestro | Declarative YAML flow: an `appId`, then a list like `launchApp`, `tapOn: <label>`, `inputText`, `takeScreenshot`. Its docs also list an MCP server. | [docs](https://docs.maestro.dev/) | **[sum]** |
| Published evidence that LLMs write declarative scenarios better than page objects | **[nf]** | n/a | n/a |

## (b) Metrics and thresholds

| Metric | Definition and threshold | Source |
|---|---|---|
| Apple hitch time ratio | Total hitch time in ms divided by test duration in seconds. A hitch is a frame that appears later than expected. Under 5 ms/s is good, 5 to 10 ms/s is noticeable, and 10 ms/s or more is "quite distracting". Target is zero. | **[sum]** [WWDC20 10077](https://developer.apple.com/videos/play/wwdc2020/10077/) |
| Android slow and frozen frames | Slow is 16 to 700 ms. Frozen is 700 ms to 5 s, described as "UI frames that take longer than 700ms to render". | **[sum]** [vitals/render](https://developer.android.com/topic/performance/vitals/render) |
| Android JankStats jank | A frame takes twice the current refresh period (default). | **[sum]** [jankstats](https://developer.android.com/topic/performance/jankstats) |
| Android `frameOverrunMs` | Time past the frame deadline. Positive means a missed frame. Reported at p50/p90/p95/p99. | **[sum]** [macrobenchmark-metrics](https://developer.android.com/topic/performance/benchmarking/macrobenchmark-metrics) |
| Flutter missed budget | A frame counts as missed when its build or raster time exceeds 16 ms, plus p90, p99 and worst. | **[src]** [summarizer](https://raw.githubusercontent.com/flutter/flutter/master/packages/flutter_test/lib/src/frame_timing_summarizer.dart) |
| Chrome long animation frame | A frame longer than 50 ms. | **[sum]** [Chrome docs](https://developer.chrome.com/docs/web-platform/long-animation-frames) |

**Trajectory assertions.** I found no widely used published standard, so this is my own design **[rec]**. Record `(t, x, y, opacity)` of an element per tick, then assert:
- **Direction:** the sign of the net displacement, and that the entering page's start lies on the correct side. For a left swipe, the new page starts to the right.
- **Monotonic:** no sample moves against the direction beyond a small tolerance. That catches a jump back.
- **Duration:** the first to last moving sample is within a tolerance of the specified transition time.
- **Endpoints:** it ends exactly at the final position, and the old page has left (deleted, or hidden when kept).
- **Smoothness on a fixed clock:** the largest per-tick step is below N pixels. A single 466 px jump in one tick is visible even with a perfect clock.

## (c) Architecture options

| Option | Cost | Direction | Smoothness | Reset / heap exhaustion | Main risk |
|---|---|---|---|---|---|
| **A. In-process recorder with C++ assertions** (host and device). Subscribe to the LVGL render events, plus a sampler on the host tick or the widget's own tick. Record frames, per-frame render and flush time, an element's `(t, x, y, opa)`, and `lv_mem` stats. Tests are C++ in the existing ctest layout. | Low to medium. Reuses `crui::pointer` and the stepped clock. | Yes, deterministic. | Not on host. On device, yes, using real render and flush time per frame. | Yes on host: assert heap back to baseline after N swipes. On device, it dies with the reset. | An on-device recorder needs memory, so buffer size and its own heap use must be bounded. |
| **B. Declarative scenario file with one runner on host and device.** The same YAML or JSON (swipe, wait, expect page, expect trajectory, expect heap) is run by a host runner and by a device runner. The device is driven over serial or USB: it pulls the scenario and replies with the recorder's results. | Medium to high. Needs a wire protocol, an on-device interpreter and a runner. | Yes. | Yes on device. | Yes: the runner owns the connection, so it sees the reset. | Protocol and interpreter code on the MCU. Needs a reason for the footprint to be acceptable (own flash, own heap). |
| **C. pytest-embedded driving the device** (serial, `dut.expect`, flashing), with the device-side recorder from A printing results as lines. Add a custom check for reset reason or boot banner on the serial stream. | Medium. Mostly host-side Python plus a small print-out on the device. | Yes, via recorded results. | Yes. | Yes, by watching for panic text and boot banner. | pytest-embedded has no built-in reboot detector **[nf]**. We would write one, and Python tests are less natural for agents than option B. |
| **D. Camera in the loop** (or screenshot over the link) | High. Hardware rig, lighting, sync. | Only if frames are compared as a time series. | Yes, and it is the only option that measures what the eye sees. | Yes: the screen goes black. | Slow, flaky, expensive. Use only as an occasional audit. |
| **E. Wokwi or QEMU in CI** | Low to try. | Not on our AMOLED: the display controller and QSPI path are not confirmed in Wokwi **[sum]**, and the QEMU fork has no SPI LCD or touch **[sum]**. | No: simulated timing is not device timing. | Heap yes, in the simulator. | Does not model our hardware. Use only if a generic display is acceptable for logic tests. |

**Recommendation.** Build A first, because it covers the deterministic part of all three examples on host. Make its recorder output a plain text or JSON trace so B or C can reuse it later. Add an on-device heartbeat and reset-reason check from day one, because the reboot you hit today is invisible to any test that does not watch for it.

## (d) Open questions for the owner
1. **Clock on device.** Should smoothness be judged on real frame times only on the device? On host there is no real frame time, so a host "smoothness" test would really be a per-tick step-size check.
2. **Budget.** What flash and heap cost is acceptable on the device for the recorder and its buffers?
3. **Thresholds.** Do you want a fixed rule such as "no frame over 2x the refresh period and a hitch ratio under 5 ms/s", or per-transition budgets in the design tokens?
4. **Scenario format.** Do agents write C++ tests (option A), or a declarative file (option B)? I found no evidence either way, so it is your call.
5. **Reset policy.** Should any reset during a test always fail it, and should the device keep a persistent reset counter?
6. **Camera rig.** Is a camera worth building, or is a serial screenshot readback (`esp_lcd_screenshot`, unread) enough for periodic audits?
7. **Wokwi.** Do you accept a generic simulated display for logic-only tests, given the 50-minute free tier and cloud upload of firmware?


## What the owner decided

Decided 2026-12-15, in an interview over the questions above.

| # | Decision |
|---|---|
| 1 | A scenario is C++: a task whose steps each carry a plain sentence. One source runs on the host with a stepped clock and on the board with the real clock. No interpreter on the chip. |
| 2 | An expectation looks at a widget on the screen, by its id, as the main way, and at a state of the program where no widget shows it. |
| 3 | A run gives a Markdown summary and a self-contained HTML page. Nothing is published. |
| 4 | The device leg is a runner on the owner's desk over the serial console: it flashes the test build, reads the lines, and fails on a panic, a second boot banner or a bad reset reason. CI only builds it. |
| 5 | Smoothness is a budget for each kind of transition: a run fails when the 90th percentile frame is over the budget or any frame is over twice the budget. The numbers are named in one place. |
| 6 | Agents get a skill, a line in the definition of done, a reminder hook that does not block, and input and time tools in the MCP server. |
| 7 | Scenarios live beside their program, `examples/<name>/scenarios/`. |

Slices: the recorder and steps on the host with the Markdown report (built: `include/crui/scenario.hpp`, `tools/scenario_report.py`); the board's trace, the serial runner, reset detection and frame budgets; the HTML report; the skill, the definition of done and the hook; the MCP tools.
