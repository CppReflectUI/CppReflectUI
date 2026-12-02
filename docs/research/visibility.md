# Work that nobody sees: what to pause, and what must go on

Research of 2026-11-19, against `origin/main` at `fcd093f`.
Marks follow `docs/research/README.md`.
Every mark is dated 2026-11-19 unless its row says otherwise.
No library code was written. The probe was compiled outside the tree and thrown away.

The owner's question: when a widget runs an animation and is hidden, nobody sees it, so why process it?
The saving is rendering time. The situation changes when audio is attached: a podcast video need not be visible to be useful.
This note widens the question from "a window is hidden" to "something is not visible", at every level, and asks what must keep going anyway.

The owner decided all eight points on 2026-11-19. See "What the owner decided" at the end, and "The order of the work".

It builds on `docs/research/task-handles.md`. Decided there: `crui::run<fn>` pauses while its display is hidden, `crui::run<fn, crui::always>` keeps running, time keeps counting, a task "wakes once, at once", and `crui::display` carries a visible state.

## Short answers

- **LVGL already stops rendering for most hidden things, and the saving is large.**
  A widget hidden by its flag or an ancestor's costs 0.6 to 0.9 M instructions a second.
  So does one scrolled out, clipped, or on a screen that is not active.
  That is for 24 animated arcs. The same arcs visible cost 438 M. `measured`
- **LVGL does not stop the callbacks.** Every `lv_anim` of a hidden widget keeps calling its `exec_cb`, and every timer and observer keeps firing. That is the 0.6 to 1.0 M, about 570 instructions per call. `measured`
- **Two cases LVGL does not detect.**
  A widget covered by an opaque sibling makes the display flush the same pixels, and costs 42.5 M a second.
  A widget at opacity 0 costs 74.9 M and flushes the same pixels. `measured`
- **A hidden window is the big one, and LVGL cannot know it.** LVGL keeps rendering into a frame nobody sees: 438 M a second. Stopping invalidation takes it to 15 M. Hiding the screen object takes it to 1.1 M. `measured`
- **The pattern in the toolkits read:** visibility is a state that the toolkit reports and the program acts on. Drawing stops by itself. Logic stops only by an explicit act or a declared policy. Work with an effect outside the screen, such as audio, is exempt by declaration. `source`
- **Recommendation.** Build the display level only, as decided: a visible state that stops invalidation and pauses `crui::run` tasks.
  Leave widget-level visibility to LVGL. Do not track it, because its callbacks cost 0.1% of the visible cost.
  A task, an animation or a binding whose only effect is pixels may pause. A task with an effect elsewhere says `crui::always`. For the podcast, split the task.
- **Animations keep their clock.** They are not paused separately. On show, they are where they would be now, as a sleeping task wakes at once. `measured` for the cost, `reasoned` for the rule.

## What LVGL does today

### How it was measured

- A probe in plain C against the C API, with no CppReflectUI. It was built twice, against LVGL v9.6.0 and against the v10 pin, with GCC 16.2 on an arm64 host.
- 24 animated widgets of 70 by 70 pixels on a 480 by 320 display, in partial render mode with a 480 by 40 buffer. A flush callback counts calls and pixels.
- Three kinds of widget: an arc moved by an `lv_anim` with a 1 second period, and a label whose text a timer sets every 100 ms.
  The third is a label bound to a subject that a timer changes every 100 ms.
- Ten and then twenty simulated seconds, in steps of 5 ms. The cost is `/usr/bin/time -l` "instructions retired" of the whole process.
  The cost of a second is the difference between the 20 s run and a 0 s run, divided by 20. It leaves out start-up and the first draw.
- The two pins agree within 0.3% on every row. The table gives v9.6.0, and the text names a difference where there is one. `measured`

### What happens to a widget nobody sees

Arcs, instructions in millions for one simulated second, and what the display flushed.

| Condition | Cost a second | Against visible | `exec_cb` calls a second | Pixels flushed in 20 s |
|---|---|---|---|---|
| Visible | 438.3 M | 100% | 686 | 79.4 M |
| Hidden by its own flag | 0.61 M | 0.14% | 686 | 0 |
| Hidden by its parent's flag | 0.92 M | 0.21% | 686 | 0 |
| Scrolled out of its container | 1.02 M | 0.23% | 686 | 0 |
| Outside its parent's bounds (clipped) | 1.02 M | 0.23% | 686 | 0 |
| On a screen that is not active | 0.84 M | 0.19% | 686 | 0 |
| Covered by an opaque sibling | 42.5 M | 9.7% | 686 | 79.4 M |
| Opacity 0 | 74.9 M | 17.1% | 686 | 79.4 M |
| Hidden, and its animations paused | 0.22 M | 0.05% | 0 | 0 |

- A hidden, scrolled, clipped or off-screen widget is not invalidated, so nothing is rendered or flushed. The `exec_cb` still runs. The anim list and the timers are not told. `measured`
- LVGL's rule is in `lv_obj_area_is_visible`. Invalidation stops there.
  It returns false for a hidden widget, a hidden ancestor, and a screen that is not the active, previous or a layer screen.
  It also returns false for an area outside the widget and an area clipped away by a parent. `source` (`src/core/lv_obj_pos.c`)
- Covered by an opaque sibling: the draw skips what is under the cover, which saves 90% of the instructions. The covered widget still invalidates, so the display flushes the same 4 M pixels a second. On a device that is the SPI or DMA traffic. `measured`
- Opacity 0 is a style. LVGL invalidates and renders the widget, and the pixels are the same as when visible. `measured`
- The idle machinery of 24 anims and the refresh timer, with nothing to do, costs 0.22 M a second. So 24 hidden animations add about 0.39 M a second for 686 calls: about 570 instructions a call. `measured`
- A label whose text a timer sets, 24 widgets at 10 Hz: visible 33.4 M a second, hidden 1.0 to 1.2 M, covered 13.7 M, at opacity 0 22.5 M. A bound label behaves the same, at 33.9 M visible and 1.05 to 1.3 M hidden.
  A hidden widget still gets its text set. 240 `lv_label_set_text` calls a second still run: the text of the widget is right when it is shown. `measured`
- Timers fire whatever is visible. An observer of a subject fires and sets the property of a hidden widget. `measured`

### What LVGL offers to stop the work

| Tool | Where | What the probe showed |
|---|---|---|
| `lv_obj_set_hidden`, the hidden flag | v9.6.0 and v10 | Drops invalidation of the widget and its children at once: 0.61 M a second |
| `lv_display_enable_invalidation(disp, false)` | v9.6.0 and v10 | No widget is invalidated: 15.0 M a second. It is more than a hidden widget because each property setter does its work up to the gate in `lv_inv_area` |
| Hiding the screen object | Same flag on the screen | 1.09 M a second, and one full redraw when it happens (4 flushes, 153,600 pixels) |
| `lv_anim_pause`, `lv_anim_resume`, `lv_anim_pause_for` | v9.6.0 and v10 | `exec_cb` stops: 0 calls. The clock freezes: `act_time` is not advanced while paused, and a resumed animation goes on from where it stopped. `source` (`lv_anim.c`) |
| Pausing the refresh timer of the display | `lv_display_get_refr_timer` | No effect: 438.7 M a second. LVGL pauses that timer after each refresh and resumes it on the next invalidation. `source` (`lv_refr.c`, `lv_display.c`) |
| `lv_timer_pause`, `lv_timer_resume` | v9.6.0 and v10 | Resume does not change the timer's last run: time spent paused still counts |
| `lv_obj_is_visible(obj)` | v9.6.0 and v10 | A pull query, not an event. 115 to 905 instructions a call (below) |
| `LV_EVENT_COVER_CHECK` | v9.6.0 and v10 | Asked at draw time for the opaque cover. It does not stop the flush |
| `LV_EVENT_SCREEN_LOAD_START`, `SCREEN_LOADED`, `SCREEN_UNLOAD_START`, `SCREEN_UNLOADED` | v9.6.0 and v10 | Tell a screen's objects that it became active or not |

- There is no LVGL event for "this widget became hidden or visible". Neither pin has one: the flags and scrolling send none that says so. `source` (`lv_event.h`)
- The cost of `lv_obj_is_visible` in instructions a call: visible 905, hidden by its flag 115, hidden by its parent 555, scrolled 711, clipped 706, on another screen 444. `measured` (v9.6.0 only)
- It answers "visible" for a covered widget and a widget at opacity 0 (905 for both). LVGL's notion is geometric. `measured`
- The v10 pin allocates a subject with `lv_subject_create(type)`, where v9.6.0 initialises one in place with `lv_subject_init_int`. It binds with `lv_obj_bind_int` and a callback, where v9.6.0 has `lv_label_bind_text`. That is the one API difference the probe met outside the hidden flag.

### What a Cortex-M4 would differ in

- The instruction counts come from the same C code, software rendering included, so the ratios carry over. `reasoned`
- The absolute numbers do not: the visible scene costs 438 M a second, which a 150 MHz Cortex-M4 could not run in real time. A device draws less, and the visible side of every ratio shrinks with it. `reasoned`
- The flush side is worse on a device. Covered and opacity-0 widgets flush 4 M pixels a second, which is 8 MB a second at 16 bits and has to cross a bus. `reasoned`
- Nothing here was run on a target. The ARM nightly could carry the probe (see the check below).

## What CppReflectUI adds on top

- **`crui::animate`** starts an `lv_anim` and keeps its pointer (`running`) while it runs. A pause is possible with `lv_anim_pause(running)`. It is the same animation as the arcs: its cost when hidden is the 570 instructions a call above. `source` (`include/crui/animate.hpp`)
- **Bindings** follow a state through a `detail::watch_node` and set a property of the widget. They do not look at visibility, so a bound label of a hidden widget gets its text set: the 4,000 instructions a set that the label rows show. `source` (`CLAUDE.md`, `include/crui/detail/watch.hpp`), `measured` for LVGL's side
- **Tasks that sleep and set properties** wake on an LVGL timer and set a property. A hidden widget makes the set cheap, but the wake and the coroutine step are paid. `source`
- **`crui::each` rows off screen.** `docs/research/lists.md` plans recycling of rows. A row that is not built costs nothing, which is the better answer than a hidden one. Not measured here.
- **A page of `crui::shown`** does not exist while it is not shown: its tree is not built, its storage is not made, and a `crui::run` in it has ended. It comes back when the page is shown, and starts again. `source` (`CLAUDE.md`, `one_of_region`)
  That is "ended and restarted", not "paused and resumed", so the state of such a task must live in an `crui::state`.

## What others do

All pages were read through a fetch tool unless a row says otherwise. Marks: `source` is a primary page read, `summary` is a secondary one.

| System | What stops when it is not visible | What goes on | Who decides |
|---|---|---|---|
| Browser, `requestAnimationFrame` | "paused in most browsers when running in background tabs or hidden iframes" | Timers, throttled | The browser |
| Browser timers | Throttled to once a second in a background tab; Chrome 88 checks a hidden tab's chained timers once a minute after 5 minutes | "Tabs which are playing audio are considered foreground and aren't throttled"; WebSocket, WebRTC, IndexedDB are exempt | The browser, with exemptions for live effects |
| `IntersectionObserver` | Nothing; it reports | With `trackVisibility: true` it also reports "hasn't been covered by other elements", conservatively and with a delay of at least 100 ms | The page |
| CSS `content-visibility: auto` | Rendering work of off-screen content is skipped "until it is needed"; the event `contentvisibilityautostatechange` says when | Layout size is kept | The page, by declaring it |
| CSS `display: none` | "terminate any running animation applied to the element and its descendants"; it starts again on return | | The browser |
| CSS `animation-play-state: paused` | "Resuming a paused animation will start the animation from where it left off" | | The page |
| Browser media | Audible tabs count as foreground. Media Session gives controls "even when not looking at the web page". Whether video decoding stops when hidden: not confirmed | Audio | The page, through Media Session |
| Android, Lifecycle | Flow collection "begins when the lifecycle is `STARTED` and stops when the lifecycle is `STOPPED`" | A `LaunchedEffect` "can run even if the composable is not currently visible"; a foreground service and audio focus keep playback | The program, by scope |
| Jetpack Compose lists | Lazy lists "only compose and lay out items which are visible" | | The toolkit |
| SwiftUI | `scenePhase` inactive: "should pause its work". `AnimationTimelineSchedule` is "pausable" | The playback audio category with the background audio mode keeps sound | The program |
| Flutter | `TickerMode` "Enables or disables tickers (and thus animation controllers) in the widget subtree" | `Offstage`: "Animations continue to run in offstage children". `Visibility.maintainAnimation` says to keep them | The program, with a subtree switch |
| Qt Quick | A hidden window "will stop rendering"; `visible` is what the application wants and `isExposed` what the system gives. `Loader.active` false releases the item | Whether animations of an invisible item run: not confirmed. Qt Multimedia: not confirmed | The program |
| Slint | `visible: false` stops drawing and mouse input of an element and its children | The element keeps its layout space. A `Timer` runs whatever is visible | The program |
| Unity | `Application.runInBackground` false: "the application pauses when it is in the background" | `OnApplicationPause` tells the objects | The engine, by default |
| SDL3 | Reports: "Window has been hidden", "minimized", "occluded", "about to enter the background" | | The program |
| Game loops | "the renderer produces time and the simulation consumes it in discrete dt sized steps" (Gaffer On Games) | | The program |

Sources:

- The browser rows: MDN pages on [`requestAnimationFrame`](https://developer.mozilla.org/en-US/docs/Web/API/Window/requestAnimationFrame), the [Page Visibility API](https://developer.mozilla.org/en-US/docs/Web/API/Page_Visibility_API), [Intersection Observer](https://developer.mozilla.org/en-US/docs/Web/API/Intersection_Observer_API), [`content-visibility`](https://developer.mozilla.org/en-US/docs/Web/CSS/content-visibility), [`animation-play-state`](https://developer.mozilla.org/en-US/docs/Web/CSS/animation-play-state), the [Media Session API](https://developer.mozilla.org/en-US/docs/Web/API/Media_Session_API); the [CSS Animations spec](https://www.w3.org/TR/css-animations-1/); [Chrome 88 timer throttling](https://developer.chrome.com/blog/timer-throttling-in-chrome-88). `source`
- Android: the pages on [coroutines with architecture components](https://developer.android.com/topic/libraries/architecture/coroutines), [side effects](https://developer.android.com/develop/ui/compose/side-effects), [lists](https://developer.android.com/develop/ui/compose/lists) and [foreground services](https://developer.android.com/develop/background-work/services/fgs). `source`
- Apple: the pages on `ScenePhase`, `AnimationTimelineSchedule`, `TimelineView` and `AVAudioSession`. `source`
- Flutter: [`TickerMode`](https://api.flutter.dev/flutter/widgets/TickerMode-class.html), `Offstage`, `Visibility`, `AppLifecycleState` and `ListView.builder` at api.flutter.dev. `source`
- Qt: [`QQuickWindow`](https://doc.qt.io/qt-6/qquickwindow.html), [`QWindow`](https://doc.qt.io/qt-6/qwindow.html), [`Item`](https://doc.qt.io/qt-6/qml-qtquick-item.html), [`Animation`](https://doc.qt.io/qt-6/qml-qtquick-animation.html), [`Loader`](https://doc.qt.io/qt-6/qml-qtquick-loader.html). `source`
- Slint: the reference pages for [`Timer`](https://docs.slint.dev/latest/docs/slint/reference/timer/) and the [common element properties](https://docs.slint.dev/latest/docs/slint/reference/common/). `source`
- Unity: `Application.runInBackground` and `MonoBehaviour.OnApplicationPause`. SDL3: the [event list](https://wiki.libsdl.org/SDL3/SDL_EventType). Gaffer: [Fix Your Timestep](https://gafferongames.com/post/fix_your_timestep/). `source`
- Not read: LVGL's documentation site, which did not serve. The headers and sources of the two pins were read instead.
- Not read: TouchGFX, Embedded Wizard, Crank, Core Animation off screen, `ValueAnimator` on an invisible view, `View.onVisibilityChanged` and `withFrameNanos`.
- Not read: whether a browser decodes a hidden video.

### The common pattern

1. **Visibility is a state that the toolkit reports.** The program, or a subtree, decides what to do with it. Browsers report it with an event, Qt as `visible` against `isExposed`, SDL as events, Flutter as a `TickerMode` that flows down a subtree.
2. **What produces pixels stops, by itself.** `requestAnimationFrame`, a hidden window's rendering, `display: none` animations, lazy lists, a hidden Slint element's drawing.
3. **Logic stops only by an explicit act or a declared policy.** `Loader.active`, `Timer.running`, `repeatOnLifecycle`, `runInBackground`, `TickerMode`. Slint's timers and Flutter's `Offstage` animations go on.
4. **Work with an effect elsewhere is exempt by declaration.** Audible tabs, WebRTC, foreground services, audio focus, the background audio mode.

### Where they disagree

- **The default.** Unity and Apple's `inactive` say pause; Flutter's `Offstage`, Slint's timers and Compose effects say go on; browsers throttle but do not cancel.
- **The unit.** Flutter switches a subtree (`TickerMode`). Browsers decide a tab. Qt decides a window. Android decides a lifecycle scope.
- **What "visible" means.** A browser may report "visible" for a window that is fully covered, and its `IntersectionObserver` can say "covered" only conservatively. LVGL's `lv_obj_is_visible` also ignores a cover.

The closest design to the owner's question is Flutter's `TickerMode`: a switch that flows down a subtree and turns animations off, with a way to keep some.
The model below uses the same shape at the unit CppReflectUI already owns, the display and the mounted tree.

## The model for CppReflectUI

### Levels of "not visible"

| Level | LVGL knows it | How CppReflectUI would learn it | Cost of learning | What pauses |
|---|---|---|---|---|
| 1. The display or window is hidden | No: it keeps rendering | The platform writes `display.set_visible(false)` (decided) | An event, no cost between changes | Everything below, for every tree of the display |
| 2. The screen is not the active one | Yes: `SCREEN_LOADED` and `SCREEN_UNLOADED`; no invalidation | A callback on the screen events, once for each display | One LVGL event descriptor for each display | Drawing already; tasks and bindings of its trees if CppReflectUI follows it (below) |
| 3. A page of `crui::shown` that is not the current arm | Not applicable: it is not built | It does not exist, so nothing to learn | None | Nothing to pause: its tasks ended and start again when it is shown |
| 4. A widget hidden by its flag or an ancestor's | The flag, with no event | Through CppReflectUI's own setters only; a flag set through the C API is unseen. Or a pull with `lv_obj_is_visible` | 115 to 555 instructions a pull | Drawing already |
| 5. A widget outside the visible area (scrolled, clipped) | Geometry, with no event but `SCROLL` | A pull only | 706 to 711 instructions a pull | Drawing already |
| 6. A widget fully covered or at opacity 0 | No: it renders and flushes | A program that knows what it covers | None | Nothing, unless the program says so |

What the measurements say about the levels:

- **Levels 4 and 5 are already cheap.** LVGL stops rendering.
  The callbacks that remain cost 0.4 to 1 M instructions a second for 24 widgets, which is 0.1% to 0.2% of the visible cost.
  Tracking them would cost more than it saves.
- **Level 1 is the large one, and only the platform knows it.** 438 M a second against 1 to 15 M.
- **Level 6 is the real waste after level 1.** It costs 10% to 17% of the visible cost and 100% of the flush. LVGL has no event for it, and neither has a browser.
- **Level 2 is nearly level 1.** A screen that is not active already costs 0.84 M. What CppReflectUI can add is pausing the tasks of its trees, which would be useful for a program of several screens.

### What pauses

| What | Pauses when | How | Saved |
|---|---|---|---|
| Drawing | Levels 2 to 5: by LVGL. Level 1: by CppReflectUI, by the setting `hidden_display` | `stop_marking` (the default): `lv_display_enable_invalidation(disp, false)` while hidden, and an invalidation of the screen on show. `hide_screen`: the screen object's hidden flag | 96.6% of the visible cost for arcs with `stop_marking`; 99.8% with `hide_screen` |
| `crui::run<fn>` tasks | The display is hidden (decided) | The gate in `resume_task`, "wakes once, at once" | The coroutine steps |
| `crui::run<fn, crui::always>` | Never | | |
| `crui::animate` of a paused task | With its task | An animation follows its task, see below | |
| Free `crui::animate`, not awaited by a task | Nothing, in the first build | They keep their clock; invalidation is off, so nothing is drawn | The rest is 0.39 M a second for 24 animations. Not worth the machinery |
| A binding that sets a widget's property | Its display is hidden | It sets nothing and marks itself dirty. On show it applies the state's latest value. See "The rule for followers of a state" | 4,000 instructions a text set. Needs a dirty mark and a walk on show |
| An effect, `crui::changed`, and a computed that one of them reads | Never | They may change something outside the screen | |
| Tasks under a `crui::run` deeper than the root | The display is hidden. Not the node's own parent | The gate follows the display only | See the question below |
| List rows off screen | Not built, by the list design | | All of it |

**A `crui::run` on a sub-tree.** Does it pause with that sub-tree being hidden?

- Option A: only with the display. One flag, event driven, nothing to learn at levels 4 and 5.
- Option B: with its parent widget, by a pull at each wake-up: `lv_obj_is_visible(parent)` costs 115 to 905 instructions on every wake. A held wake-up then needs something to resume it, and there is no LVGL event for "became visible". A poll timer would do, at 36 bytes and a wake for each held task.
- Option C: B with a draw event on the widget to resume. It needs an LVGL event descriptor for each task.

**Recommendation: A.** A task that wants to skip work for a hidden widget asks itself: `crui::is_visible(view)` is a thin call of `lv_obj_is_visible`.
That is the pattern of Android and Flutter: the toolkit reports, the program decides. Cost: one function, no machinery.

### What must keep going, and how the program says so

The rule: **work whose only effect is pixels may pause. Work with an effect outside the screen does not.**

- An effect outside the screen is sound, a network transfer, a motor, a measurement, a timer the user set, a log.
- A task is the unit of program logic, so the program says it: `crui::always` on the task (decided).
- An animation of a widget property and a binding to a widget property have no effect but pixels, by what they are. They need no `always`.
- An animation awaited by an `crui::always` task is part of that task. It keeps running, because the task needs it to end. It draws nothing while invisible.
- So the rule "split the task: one for the sound with `crui::always`, one for the picture without" is enough, and the state is what joins them.

The decided rule for tasks makes the split natural: logic writes an `crui::state`, and the pixels follow the state. A hidden tree's bindings catch up when it is shown, at the latest value.

### The rule for followers of a state

The owner's rule: code that sets only pixels may skip while its display is hidden. Code that may change something outside the screen is never skipped.
The skipped code applies the latest value on show.
A state's list holds `detail::watch_node`s, and the kinds below are all of what follows a state in the headers. `source` (`watch.hpp`, `props.hpp`, `computed.hpp`, `task.hpp`, `state.hpp`)

| Follower | What its watcher does | Side | Why |
|---|---|---|---|
| A binding of a property, `crui::bind(state)`, and of a text, `crui::bind(state, "{} rpm")` (`bound_node`, `show_value`, `show_text` in `props.hpp`) | Sets one property of one widget | Pixels. **Skips** | It reads the state when it shows, so the latest value is what it sets. A hidden `.hidden` or `.checked` is also a property of a widget |
| A style value that follows a state (`docs/research/node-storage.md`) | Sets a style property of a widget | Pixels. **Skips** | The same |
| The write-back of a bound widget the user changes (`write_back`) | Writes the widget's value to the state, on a widget event | Not a follower | A hidden window gets no input. It is not changed |
| `crui::computed` bound by a widget (`dependency_node`) | Runs its function and tells the bound widgets if the result changed | Follows its followers: skips only if every follower of it skips | `get()` always evaluates and never needs the watcher, so a read by an effect or a task is right either way. An effect that depends on a computed makes it follow, so the computed must run |
| `crui::effect` | Runs its body on each change | Outside. **Never skips** | The body is any code: it can write a file or a database, or call a service |
| `crui::changed(state)`, the wait of a task (`change_source` in `task.hpp`) | Wakes the task | The watcher never skips. The task decides | A paused `crui::run` task holds the wake-up and reads the latest value on resume (decided). An `crui::always` task, a `crui::start` job and a `crui::spawn` task run |
| LVGL's own binder, kept where `keeps_lvgl_binder` says (`checked`, an animation started after the first draw) | An LVGL observer of the state's subject | LVGL's. Not gated | It is not a watcher of ours, and it costs little |
| An observer of `raw()`, the subject for C code | The program's callback | The program's | The program may do anything in it |
| `crui::shown` and `crui::one_of`, which choose a tree by a state (planned) | Mounts and unmounts a tree | Outside. **Never skips** | A tree may hold `crui::run` tasks, which start and end with it, and a storage that holds effects. Skipping would start the sound of a page late |
| Rows of `crui::each` | Follow a list model, not a state | Not read for this note | Treat as a binding when the list is built |

What the table settles:

- **A binding is pixels only by what it is.** The state is the carrier. The widget is where it ends. So a binding needs no mark.
- **`crui::effect` is the safe default, and stays always on.** The cost is that an effect that only sets a widget is not skipped.
  The way to write a pixel-only reaction to a state is a binding, with a `crui::computed` for the function: `.text = crui::bind(label_of_speed)`.
  So there is no marker on `crui::effect`. Add one (`crui::effect` with `crui::while_hidden::skip`) only for a use that a binding cannot say, such as a chart that takes a point for each change.
- **A computed's side is the AND of its followers.** A counter of followers that do not skip gives it in one read.
  The counter changes as followers are added and removed. If it is 0, the computed does not run while the display is hidden.
- **A property set can send a widget event.** A handler on `LV_EVENT_VALUE_CHANGED` runs when the binding applies.
  It runs once with the latest value, not for each change that was skipped.
  A program must not carry an outside effect in a handler that only a binding triggers. That is what `crui::effect` is for.
- **What the skip costs.** A hidden label's text set costs about 4,000 instructions. A skipped binding costs the visibility check at the notification, and on show a walk over the dirty bindings.
  Each bound node needs a pointer to its display and a link for the dirty list: about 16 bytes on LVGL's heap. Measure it in the build. `reasoned`

### The podcast video, under this proposal

The sound must go on when the window is hidden. The picture and the progress ring need not.

```cpp
constinit crui::state progress{crui::counter{}};    // seconds played
constinit crui::state title{std::string_view{"Episode 12"}};

// Logic with an effect outside the screen: it plays the sound and keeps the position.
crui::task<> play_audio() {
  for (;;) {
    co_await crui::sleep(1000 * crui::ms);
    ++progress;                       // the pixels follow this state
  }
}

// Pixels only: it moves the artwork. It pauses with the display.
crui::task<> drift_artwork(crui::view<"artwork"> artwork) {
  for (;;) {
    co_await crui::animate(artwork, {.x = {0 * crui::px, 12 * crui::px}}, 4000 * crui::ms);
    co_await crui::animate(artwork, {.x = {12 * crui::px, 0 * crui::px}}, 4000 * crui::ms);
  }
}

constexpr auto player = crui::column({...})[
    crui::image({.id = "artwork", .src = cover}),
    crui::label({.text = crui::bind(title)}),
    crui::arc({.value = crui::bind(progress)}),
    crui::run<play_audio, crui::always>,          // keeps running with the window hidden
    crui::run<drift_artwork, "artwork">];       // pauses with it
```

- While the window is hidden: `play_audio` goes on and sets `progress` each second. Nothing is drawn, since invalidation is off. The arc's binding marks itself dirty and sets nothing.
- `drift_artwork` is held at its `co_await`. When the window is shown it resumes once, at once, and the artwork is where the animation would be now.
- The arc then shows the latest `progress`, not the first change that happened while hidden.
- A real player would call the platform's audio from `play_audio`. That call is the effect that makes the task `always`.
- The task could ask for the window itself: `crui::display_of(artwork).show()` on a notification, which the decided design allows.

### Resuming an animation

When the display is shown again, what should an animation do?

- **Option 1: jump to where it would be now.** It keeps its clock while hidden, and nothing is drawn. This is what the decided rule gives a task that awaits it: time keeps counting, the wait ends while hidden, the task wakes once at once.
  Cost: the 0.39 M a second for 24 animations, and nothing else. No LVGL pointer is kept.
- **Option 2: freeze, and continue from where it stopped.** `lv_anim_pause` does this. It stops the callbacks too: 0.22 M a second instead of 0.61 M.
  Cost: the pointer of each running animation, a pause and a resume call for each, and a rule that differs from a sleeping task's. A transition frozen after one of its two seconds would delay its task by the hidden time.
  A `crui::sleep` does not.
- **Option 3: restart.** The animation begins again on show. It loses the position and cannot be awaited consistently.

**Recommendation: option 1.** It follows the clock rule that the owner decided for tasks. The saving of option 2 is 0.39 M a second for 24 animations, which is 15 thousand instructions a second for each. Option 2 stays open for an infinite decorative animation, as `crui::animate(..., crui::paused_when_hidden)` if a use appears.

### Defaults and the opt-out

Decided: two settings in the project settings.

- **Where.** `docs/research/settings.md` was not on `main` or on any remote branch on 2026-11-19.
  The place and the names are proposals to align with it.
  A section for behaviour in `cppreflectui.json`, read into `crui::config` as `CLAUDE.md` asks:

```json
{
  "behaviour": {
    "hidden_display": "stop_marking",
    "pause_when_hidden": true
  }
}
```

- **`pause_when_hidden`**: a bool, default true. With it false, `crui::run<fn>` means `crui::run<fn, crui::always>`, bindings never skip, and `hidden_display` still decides drawing.
- **`hidden_display`**: how a hidden display stops drawing. It has two values.

| Value | What it does | Cost a second, 24 arcs | Other costs |
|---|---|---|---|
| `"stop_marking"` (the default) | `lv_display_enable_invalidation(disp, false)` while hidden. On show, invalidate the screen | 15.0 M | No widget state is touched. One full redraw on show |
| `"hide_screen"` | The screen object gets the hidden flag. On show, clear it | 1.09 M | One full redraw when hiding (4 flushes, 153,600 pixels, measured) and one on show. The screen's flag is changed, which a program that reads it sees. `lv_layer_top` and `lv_layer_sys` are separate objects and keep drawing |

- A per-task opt-out already exists: `crui::always`. There is no per-display opt-out. Add it only for a use.

### A check that it works

A hidden widget costs nothing only if a test says so, or the saving will regress.

- **A ctest test with counters.** Hide a display whose panel counts the pixels of every `area` it is told. Run animations, a task, a bound label and a sleeping loop for 5 simulated seconds. Assert that no pixels are flushed after the hide.
  Assert that the loop's counter did not move and the `always` task's did.
  Assert that the label's text is the latest on show.
  It needs no instruction counter, so it runs under every preset. `reasoned`
- **A run-time probe for the nightly metrics job.** The probe is 150 lines of C against LVGL's C API, with no CppReflectUI.
  Where it lives: `tools/probes/visibility.cpp`, built by CMake against the LVGL of each preset, and not part of the library. Its first form was thrown away with this note.
  What it reports: one JSON row for each pin, kind and scenario, with `exec_cb` calls, flushes, pixels and instructions a second.
  The nightly metrics job can carry it. Another agent is designing that job, and its note is not on `main`, with a threshold on the ratio of hidden to visible: today 0.2% for a hidden widget and 3.4% for invalidation off. The ratio is stable to 0.3%, so a regression of 10% in the hidden cost shows. `reasoned`
- The same probe on the Cortex-M4 nightly would give the numbers this note could not. `reasoned`

## Options for the owner

### 1. The unit of visibility

| Option | What it is | Cost |
|---|---|---|
| A. The display | One visible state, decided. Trees follow it | An event on the platform change. Nothing a widget pays |
| B. The display and a tree | A tree may also be hidden by the program: `tree.hide()` hides its root widget and pauses its `crui::run`, its animations and its bindings. It is Flutter's `TickerMode` at the tree. It is how a page covered by a modal would stop | A bool and a watch list for each tree, and the walk on show |
| C. Every widget | Visibility derived for each widget and followed | No LVGL event exists. A pull costs 115 to 905 instructions and needs a poll timer to resume |

**Recommendation: A now.** B when a covered page appears, and A already gives the hook. C: no.
Level 6 costs 10% to 17% of the visible cost and all the flush.

### 2. How a hidden display stops drawing

| Option | Cost a second, 24 arcs | What it touches |
|---|---|---|
| Invalidation off | 15.0 M | Nothing of a widget |
| Hide the screen object | 1.09 M, and one redraw when hiding | The screen's flag, which the program may also set |
| Invalidation off and CppReflectUI's animations paused | 0.24 M | The pointers of running animations |

**Decided: a setting, `hidden_display`.** The default is `"stop_marking"` (invalidation off): one call, and it touches no widget state.
`"hide_screen"` is the other value. It is 14 times cheaper for animations that CppReflectUI does not own, and it costs one redraw when hiding and one when showing.

### 3. Pausing animations

**Recommendation: do not pause animations by themselves** (option 1 above). They follow the clock, and their paused task stops with the display.

### 4. Bindings of a hidden tree

**Decided: skip and apply the latest on show, for a binding that sets a widget's property.**
Code that may change something outside the screen is never skipped.
The rule and every kind of follower are in "The rule for followers of a state".
Cost: a mark and a link for each binding, and a walk of the marked ones on show.
Measure it before building: the 4,000 instructions a set are small beside the walk if few bindings change. `reasoned`

## Not confirmed

- Nothing here ran on a Cortex-M4 or with CppReflectUI. The probe used LVGL's C API. The numbers for `crui::animate`, bindings and tasks are reasoned from it.
- Why `lv_display_enable_invalidation(false)` leaves 15 M a second for arcs while hidden labels cost 1.0 M. The probe did not look into `lv_arc_set_value`.
- `lv_obj_is_visible` was measured on v9.6.0 only.
- The first full redraw on show was not timed. LVGL redraws what was invalidated, and an invalidation of the whole screen on show would cost one full frame.
- Whether a platform window hidden by minimize or by occlusion should count as hidden. SDL has `hidden`, `minimized` and `occluded` events, and the adapter of pull request #132 is not read here.
- Qt: whether animations of an invisible item run, and whether Qt Multimedia plays on with its video output hidden. Core Animation off screen. A browser's video decoding when hidden. Not confirmed by any page read.
- `docs/research/settings.md` was not found, so the opt-out follows `CLAUDE.md`.
- The cost of an LVGL event descriptor for the screen events of level 2 was not measured.

## Decisions for the owner

1. **Unit of visibility.**
   Options: the display; the display and a tree; every widget.
   Recommendation: the display now, a tree when a covered page appears, never every widget.
   Cost: see the table above.
2. **How a hidden display stops drawing.**
   Options: invalidation off; the screen object hidden; invalidation off with animations paused.
   Recommendation: invalidation off, and hide the screen object if the tail matters.
   Cost: 15 M against 1.09 M a second for 24 arcs.
3. **Animations.**
   Options: keep the clock; freeze; restart.
   Recommendation: keep the clock, as for a sleeping task.
   Cost: 0.39 M a second for 24 animations.
4. **Bindings of a hidden tree.**
   Options: set always; skip and apply the latest on show.
   Recommendation: skip and apply the latest.
   Cost: a dirty bit and a walk on show.
5. **A `crui::run` under a hidden widget.**
   Options: with the display only; with its parent by a pull; with its parent by a draw event.
   Recommendation: with the display only, and `crui::is_visible(view)` for a task that wants to ask.
   Cost: one thin function.
6. **Screens.**
   Options: leave a screen that is not active to LVGL; pause the tasks of its trees too.
   Recommendation: leave it to LVGL now. Revisit with a program of several screens.
   Cost of the second: an LVGL event descriptor for each display.
7. **The opt-out.**
   Options: a switch for all pausing; none.
   Recommendation: one field, `pause_when_hidden`, default true.
   Cost: a branch in the node and the display.
8. **The check.**
   Options: a ctest test with counters; the probe in the nightly job; both.
   Recommendation: both. The test guards the logic and the probe guards the saving.
   Cost: the test is small, and the probe is 150 lines already written.

## The order of the work

- **Being built now**, in the `app.run()` pull request (branch `feat/app-run`): the display's visible state, and stopping the marking while it is hidden.
- **With the `crui::run` pull request**, after `crui::start` and `crui::job`: the pause of `crui::run`, the rule for bindings, and the settings.
- **Later**: the ctest test with counters comes with the first of these, and the probe in the nightly job when that job exists.

## What the owner decided

Decided 2026-11-19, on this note.

| # | Decision |
|---|---|
| 1 | The unit of visibility is the display only. |
| 2 | How a hidden display stops drawing is a setting, `hidden_display`. The first value, and the default, switches off marking (`"stop_marking"`). Hiding the screen object (`"hide_screen"`) is the other value. The place and the names are proposals, to align with `docs/research/settings.md`. |
| 3 | Animations keep the clock, so tasks and animations follow one rule. |
| 4 | Bindings: skip and apply the latest, unless the code changes external state, such as a file, a database or an external service. A binding that sets a widget's property is pixels only and skips while its display is hidden. `crui::effect`, `crui::changed`, and a computed that an effect or an always-running task reads, are never skipped. The table "The rule for followers of a state" applies this to every kind of follower. |
| 5 | A `crui::run` under a hidden widget pauses with the display only. `crui::is_visible(view)` is for a task that wants to ask. |
| 6 | A screen that is not active is left to LVGL. |
| 7 | The opt-out is the setting `pause_when_hidden`, default true. |
| 8 | The check is both: a ctest test with counters, and the probe in the nightly job. The probe is proposed at `tools/probes/visibility.cpp`, and reports one row for each pin, kind and scenario. |
| 9 | The order: the display's visible state and the stop of marking come with the `app.run()` pull request. The pause of `crui::run`, the bindings rule and the settings come with the `crui::run` pull request, after `crui::start` and `crui::job`. |
