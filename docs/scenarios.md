# Scenarios: tests as the user meets the program

A scenario is a test of a program from its user's side: a finger goes down, a page comes in from the right, a tile follows the finger and never jumps back. It is written as a task whose steps each carry a sentence, so a person can read the test, and the report made from it, without reading code.

Header: `<crui/scenario.hpp>`; `<crui/pointer.hpp>` for the finger of the examples.

Which of a program's [features](features.md) a scenario verifies is said beside it, and the compiler checks that each case has one.

## A scenario is a task

A program's tests include `<crui/scenario.hpp>` themselves: it is not part of `<crui/all.hpp>`.

`crui::scenario s{"a tap", &print};` names the scenario and takes a function that gets each line of its report. `s.step(sentence)` says what the user does next, and `s.expect(sentence, holds)` what the user must see now. Between them stands ordinary code: the scenario feeds a `crui::pointer` or a `crui::encoder`, waits with `co_await crui::sleep(...)` as any [task](tasks.md) does, and reads a state of the program where no widget shows it. `s.done()` ends it.

<!-- snippet: tests/scenario.cpp tap -->
```cpp
crui::task<> a_tap(crui::scenario& s, crui::pointer<>& finger, crui::obj button) {
  s.step("Tap the button");
  co_await crui::tap(finger, crui::middle(button));
  co_await crui::sleep(settled);
  s.expect("The button heard one click", clicks == 1);
  s.expect("The button heard two clicks", clicks == 2);
  s.measure("clicks", clicks, "clicks");
  s.done();
}
```

While the scenario waits, the application runs. So one source runs in two places:

- On a host the test moves the clock. `crui::play(app, s, tick, most)` advances the application by `tick` and steps it until the scenario is done, at most `most` times, and returns false if it did not end.
- On a device the clock is real: the program spawns the scenario beside `app.run()`, and the lines go to the console. A wait there lasts at least as long as a frame, so a finger that must have a speed reads `crui::now()`, the time of the application, and stands where that time puts it: the same way in the same time, in fewer moves.

<!-- snippet: tests/scenario.cpp play -->
```cpp
  check(crui::spawn(a_tap(s, finger, button)));
  check(crui::play(app, s, tick, most_steps));
```

## What a scenario says

Each line starts with a word that a tool can find among the other lines of a console:

```text
SCENARIO a tap
STEP 1 Tap the button
PASS The button heard one click
FAIL The button heard two clicks
MEASURE clicks 1 clicks
RESULT a tap 1 passed 1 failed
```

`s.measure(name, value, unit)` puts a number into the report, such as a delay or the bytes of a heap. A line is at most `crui::longest_scenario_line` characters, 160; a longer one is cut. `s.succeeded()` is true once the scenario is done and every expectation held.

`python3 tools/scenario_report.py run.txt` makes a Markdown report of the lines: a table of the scenarios, then each scenario's steps with what held and what did not. With `--check` it exits with 1 when an expectation failed, when a scenario did not say its result (a device that restarted in the middle), or when it found no scenario.

`--run <program> <arguments>`, at the end of the command, runs the program and reads what it prints; `--check` then also fails when the program ends with another status than 0. `--log run.log` keeps the lines read, and `--html report.html` writes the report as one HTML page that needs no other file. The page holds the steps and their results, no pictures.

`--port <serial port>` reads a device's console in place of a file (it needs pyserial): for `--seconds`, 30 unless given, or until the scenario named by `--until` said its result. `--restart` restarts the device first, by the RTS line as the boards of Espressif take it. Only the lines of scenarios are taken from the console, so nothing else that a device says is printed or kept. `--until` also fails the run when that scenario never said its result: a program that says how it started as a scenario is checked after each install with `scenario_report.py --check --port <serial port> --restart --until start`, as [the watch on its board](targets.md) is. `--send <line>` sends the device a line first, `--after` seconds after the port was opened (15 unless given): a test build waits for such a line, so that an image never starts a test by itself.

`--each <name>...` runs each named scenario on a device that was started again for it: the device is restarted, gets the line of `--send` and the name (`g face_torch`), and is read until that scenario said its result. A scenario is written for a program as it starts, and a device runs it so, as a host does with a process for each. `--seconds` is then what one scenario gets: one that says no result in that time, or that the device never began, is listed as one that did not end, and the next is asked. The lines of each scenario go to `--log` as it ends, so a run that is stopped has kept what it read. A device that says nothing at all after its restart is not asked again: the scenarios left are listed as not ended, and the tool says which one met the silence. A device that spoke and began no scenario within 20 seconds of its line is started once more for that scenario. `--note REGEX` keeps the lines of each start that match in the log, as comments before the scenario: a chip's reason for its reset tells a start that went wrong from a scenario that did. A program takes such a line with a function of its board; the watch's board has `board::when_told(letter, function)` for a letter and a word.

## The finger

A scenario moves a finger as a user does, and the library brings the three moves as tasks. Each takes the finger, a `crui::pointer` or anything else that is pressed at a point, moved and let go (`crui::scenario_finger`), and ends when the finger leaves; what the program does then, a page that slides or a button that fades back, the scenario waits for with `crui::sleep`.

| Task | What the finger does |
|---|---|
| `crui::tap(finger, at)` | Goes down and leaves at one point: a click, where a widget takes clicks |
| `crui::press_and_hold(finger, at, held)` | Stays down for `held`: a long press past the pointer's `long_press`, a `crui::hold` that completes past the hold's time |
| `crui::drag(finger, {.from, .to, .takes, .rests})` | Goes from `from` to `to` in a straight line in the time `takes`, a `crui::finger_stroke`: a swipe, a drag, a flick. With `.rests` it stays at `to` before it leaves, so it leaves with no speed |

<!-- snippet: tests/scenario_fingers.cpp fingers -->
```cpp
crui::task<> a_swipe_and_a_long_press(crui::scenario& s, crui::pointer<>& finger, crui::obj button) {
  s.step("Swipe to the left");
  co_await crui::drag(finger, a_swipe);
  co_await crui::sleep(settled);
  s.expect("The box heard one swipe", swipes == 1);
  s.step("Press the button for a long time");
  co_await crui::press_and_hold(finger, crui::middle(button), held_long);
  co_await crui::sleep(settled);
  s.expect("It heard a long press", long_presses == 1);
  s.expect("It is not left pressed", !crui::has_state<"pressed">(button));
  s.done();
}
```

The finger of `crui::drag` stands where the application's clock says it is. On a host that steps its clock by `crui::finger_read`, 10 ms, it moves at each step; on a device whose frame takes 30 ms it goes the same way in the same time in a third of the moves, so a swipe has the same speed in both places. It leaves one read after its last move.

Where the finger goes is read from the widget: `crui::area_of(widget)` is the `crui::area` it covers on the screen, and `crui::middle(widget)` the point in the middle of it. A press reaches the front-most widget that takes presses at that point, so a tap on the middle of a label lands on what the label lies on: the button around it, or the row. A plain `crui::group` takes no press and passes it to what lies under it. `crui::widget_at(display, point)` says which widget a press at a point reaches.

A widget of the program's own tree needs no search: the scenario is given the mounted tree and asks it, `root->get<"go">()`, which the compiler checks. The names of a tree do not exist while the program runs, so there is no search by id at run time; a widget of another file is found by what the user reads on it, `crui::widget_with_text`.

What a widget shows of itself is its state: `crui::has_state<"checked">(box)` and `crui::has_state<"disabled">(button)` say whether a switch is on and whether a button is greyed, named as a style names a state.

LVGL clicks a widget when a long press on it ends, as it does after a short one. A program that must tell the two apart listens to the long press and ignores that click, and a scenario expects both.

## Wait until the screen has settled

A scenario looks at the screen after the program has answered, and how long the answer takes depends on the device. A page of `crui::shown` that comes is built, pictures of the pages are taken where they slide as pictures, and a whole screen is drawn at the end: a desk does that between two steps, and a small board needs about as long as the slide itself. A sleep that is long enough on the desk then compares the screen from before the change on the board, once in a while. `crui::settled(display)` waits for the display instead: until no change of the pages is on its way and the display has drawn since, so that a panel that takes whole frames has the frame. The panel then holds all that the program asked to be drawn up to the end of the first frame after its changes, also what a handler of that end asked for. What a handler of a later frame asks for is another change and is not waited for, and neither is the next frame of an animation, so an animation that never ends does not hold the wait. On a display at rest it ends at the program's next step.

<!-- snippet: tests/settled.cpp settled -->
```cpp
crui::task<> a_tap_brings_the_next_page(crui::scenario& s, const crui::display& screen, crui::pointer<>& finger) {
  s.step("Tap the page");
  co_await crui::tap(finger, on_the_page);
  co_await crui::sleep(a_tap_is_read);
  s.expect("The screen comes to rest", co_await crui::settled(screen));
  s.expect("It shows the second page", static_cast<bool>(crui::widget_with_text(screen, "two")));
  s.done();
}
```

The wait knows the changes of pages, which the library makes in its own time. It does not know what the program times itself: an animation of 300 ms takes 300 ms on every device, and the scenario sleeps through it as before. The scenario sleeps before the wait too, because `crui::tap` ends when the finger leaves and LVGL reads that at its next step: a display asked right after a tap is still at rest. The task gives true when the display settled within the time of its second argument, `crui::settles_within` when it is left out, and false when it did not, so an expectation on it says in the report that the page never came.

## Screenshots and a screencast

A sentence that held is a claim; the screen at that moment is evidence. A scenario that is given a screenshot function shows the screen as each step left it, and once more where an expectation did not hold:

```cpp
crui::scenario s{"A pull of the grid", &say, {.name = "launcher_pull", .screenshot = &take_a_picture}};
```

It is a function of the program, `void (std::string_view name, int picture)`, and the scenario says a line for each picture it asked for:

```text
SCENARIO A pull of the grid
JOURNEY launcher_pull
STEP 1 Look at the watch face
PASS The face shows the date and the time
SCREEN 1 step
STEP 2 Pull the grid to the right
FAIL ALERTS is at the centre
SCREEN 2 failure
```

A screenshot must leave the program as it found it: draw nothing, take nothing from LVGL's heap, let no time pass, and cost nothing between two pictures. On a host that is `crui::write_png(frame, path)` of `<crui/png.hpp>`, which writes what the display last drew into its `crui::frame`; a picture made of the widgets (`crui::write_png(screen, path)`) draws them again and allocates, so it is not for a scenario. The picture's file is `<name>-<picture>.png`, which is why a scenario with a camera has a name. A step whose screen was shown already, because nothing ran since the newest picture, gets no second one.

`python3 tools/scenario_report.py --screenshots <directory> --html report.html run.log` puts the pictures into the page itself, so the page is one file that can be sent; the Markdown report links them, and the JSON document of `--json` names each by its file and the SHA-256 of its bytes. A picture whose file is not there is said to be "not kept". The watch's desk runner takes them with `watch_scenarios --screenshots <directory> <scenario>`.

A device sends its pictures over the console: its screenshot function prints the screen between the lines `SCREEN-BEGIN` and `SCREEN-END`, as runs of equal pixels, before the scenario says the `SCREEN` line, and `scenario_report.py --port <serial port> --screenshots <directory>` writes each as the file its line names. Sending a screen takes seconds, in which the wearer's ten seconds of a resting screen would pass: the device's camera takes the time it needed off the program's clock, so that a journey with pictures is the journey without them. A picture that arrives broken is said and not kept. On the board of the watch that is `board::keep_the_screen()` once and `board::send_the_screen()` in the camera (`ports/esp32s3_amoled_175/watch/main/scenarios_main.cpp`).

A scenario can also be shown as it moved. `.screencast` of `crui::scenario_options` is called at each `look()` with the look's number, and a host keeps the display's frame there when it differs from the one it kept last, as the file `<name>-frame-<look>.png`. `scenario_report.py --screencast <directory> --screencasts <directory>` makes one moving picture (an animated PNG, which a browser plays) of each scenario's frames, in which a frame stands until the look of the next; `--look-ms` is the time between two looks, 10 unless given. A screencast is a file beside the page, since a page with every one inside is too large, and the JSON document names it by file and SHA-256. The watch's 83 desk scenarios are 3,183 frames and 28 MB of screencasts, recorded in 8 minutes (a Mac, 2026-12-27); `-DWATCH_SCENARIO_SCREENCASTS=ON` makes its build's report show them.

A device keeps no frames, but a camera can film it. A run read from a console says in its JSON document when each scenario began and ended (`seconds`, counted from `started`), and `python3 tools/scenario_film.py --film board.mp4 --film-ended <moment> --run run.json --out films` cuts one film of the whole run into `<name>.mp4` for each scenario that was not skipped, with a margin before and after. `--film-ended` is the moment the recording was stopped, in seconds since 1970 or as UTC: the film's own length then says when it began. `--film-started` says it directly. Which of the two is closer for a camera is not measured yet, and the margin is there for the difference. `scenario_report.py --films films --html report.html run.log` shows each part beside its scenario. A film shows a real room, so where it goes is its owner's choice: `films.json` names the film and each part by file and SHA-256, and is the record to keep where the films are not. The tool needs `ffmpeg`.

A build writes the report itself after its scenario tests, whether they passed or not: `cppreflectui_scenario_report(<name> RUNS <directory> OUT <directory> SCREENSHOTS <directory> SCREENCAST <directory> AFTER <test>...)` adds a test that reads every `.log` the tests kept in `RUNS` and writes `report.html`, `run.json` and `run.xml` into `OUT`, with the commit of the source tree. With `SCREENSHOTS` the test fails when a picture a scenario said it took is not in that directory, and names it: a step without its picture has no evidence. The watch's is `examples/watch/scenario_report/report.html` in the build directory.

`JOURNEY` says the scenario's name in the program's list of journeys ([Features and journeys](features.md)). `s.skipped("why")` says `SKIPPED why` in place of the steps for a scenario that is not run in this place, and `crui::say_run(&say, commit, place)` says `RUN <commit> <place>` once before the scenarios.

## The program that runs them

On a host the scenarios are a program of their own, and `crui::scenario_host` (`<crui/scenario_host.hpp>`) is all of it but the application: it reads what the run asks for, keeps the pictures and the frames, and runs the scenarios the run names from the program's journeys ([Features and journeys](features.md)).

<!-- snippet: examples/coffee/7-service/scenarios/main.cpp host -->
```cpp
int main(int argc, char** argv) {
  crui::scenario_host host{frame, argc, argv, {.frame = coffee::tick, .most_steps = most_steps}};
  if (host.asks_for("--features"))
    return host.print(crui::features_json<coffee::features, coffee::journeys>());
  crui::application app;
  crui::display display{app, frame, crui::signal::day};
  display.follow(coffee::mode, {crui::signal::day, crui::signal::dark});
  if (!coffee::start(display.screen())) return 1;
  crui::pointer finger{display};
  return host.run(
    app,
    crui::traced_journeys<coffee::journeys>,
    coffee::stage{.display = display, .finger = finger}
  );
}
```

The run's words come in a fixed order: options with their values, then the names of the scenarios, which run one after another in the one program. Nothing is reset between them: each scenario starts where the one before left the program. A scenario written for the program as it starts is run by itself, which is how `cppreflectui_scenario_tests` runs each name.

| The run says | What happens |
|---|---|
| `--features` | `host.asks_for("--features")` is true: the program prints its list and runs nothing |
| `--screenshots <directory>` | a picture after each step and at a failure, `<name>-<number>.png` |
| `--screencast <directory>` | the frames of each scenario, `<name>-frame-<look>.png` |
| `--frame <milliseconds>` | one step of the clock, for a device whose frame is longer than a host's step |
| any other option | the program's own: `host.option("--kept")` gives its value |

- The program returns 0 when every scenario passed, 1 when one failed, 2 for a name it does not have and 3 for a run it does not understand, which runs nothing and says why: an option with no value, a `--frame` that is no number above 0, an option that neither the host nor the program reads, or no name at all.
- A scenario that does not end within its steps fails the run and ends it. Its task still holds the scenario, so the names after it are not run. A picture that could not be written fails the run, whatever its scenarios said: a step without its picture has no evidence.
- The pictures and frames an earlier run left under the scenario's name go first, so a report never shows an old one.
- `host.run(app, journeys, stage, before)` calls `before` with each scenario before it starts, for `s.throughout`. `host.play(app, name, title, start)` runs one scenario, for a program that builds something of its own for each; `host.result()` is then what the program returns.
- `scenario_host_options` names the step of the clock, the steps after which a scenario is given up, and the steps of the application after each scenario (`.settling_steps`), which a program that runs several in one process needs so that no task of one is asleep in the next.

One call of CMake makes the tests of such a program:

```cmake
cppreflectui_scenario_tests(coffee_7_scenario PROGRAM coffee_7_scenarios DATA 7-service/features.json
                            MANUAL 7-service/manual/README.md)
```

It adds `coffee_7_scenario_features` (the committed list is what the program prints), a test `coffee_7_scenario_<name>` for each scenario of the list, each in a process of its own, `coffee_7_scenario_report` after them, passed or not (`coffee_7_scenario_report/report.html`, `run.json` and `run.xml` in the build directory), and with `MANUAL` the check of the manual against that run ([The user manual](manual.md)). `EXCEPT <regex>` leaves scenarios to tests of the program's own, `SCREENCAST` keeps the frames, and `TESTS <variable>` gives the tests' names.

## What must hold all the way

Some things must hold at every step, whatever the scenario is about. `s.throughout(sentence, &check)` names one, with a function that says whether it holds now. `crui::play` asks after each step, a program on a device calls `s.look()` where it steps its application, and the scenario says once at its end whether it held all the way. A scenario watches at most `crui::most_watched` things, 4.

`crui::undrawn_text(display)` is made for it. It is the front-most label that the user can see and whose text holds a character that its font, and the fonts that one falls back to, cannot draw: LVGL draws an empty box for such a character. It gives the label and the character, and is false when every label is drawn whole. So a text that comes from outside the program, such as a name in another language, fails a scenario on any page it passes, without an expectation written for it. It reads labels only.

The watch example keeps its scenarios beside it, in [examples/watch/scenarios](../examples/watch/scenarios), one file for each journey and one test for each scenario.

## Follow a widget on the screen

`crui::track seen{widget};` follows a widget as the user sees it. Each time LVGL has drawn and the widget stands elsewhere, has another size, or was hidden or shown, the track keeps a `crui::sighting`: the time, the `crui::area` on the screen, and whether it is hidden. Expectations read the track:

| Member | What it says |
|---|---|
| `still()` | The widget was seen in one place only |
| `moved()` | The way from the first sighting to the last, a `crui::point` |
| `one_way()` | It never turned round, along x and along y: a page that comes in from the wrong side and corrects itself fails here |
| `longest_step()` | The longest step between two sightings, along x and along y: a jump shows here |
| `size()`, `[i]`, `first()`, `last()` | The sightings themselves |
| `full()` | There were more sightings than places |
| `restart()` | Forgets what it saw and starts from where the widget stands now |

<!-- snippet: tests/scenario.cpp track -->
```cpp
// A box that the program moves to the right in steps, as an animation would: the track has a
// sighting for each place, says how far it went, its longest step, and that it never turned round.
crui::task<> a_box_that_moves(crui::scenario& s, crui::obj box) {
  crui::track seen{box};
  s.step("Wait and watch");
  co_await crui::sleep(a_while);
  s.expect("A box that nothing moves stands still", seen.still() && seen.size() == 1);
  s.step("The box goes right");
  for (int i = 1; i <= reads; ++i) {
    at.set((100 + i * a_read) * px);
    co_await crui::sleep(a_while);
  }
  s.expect("It was seen in each place", seen.size() == reads + 1 && !seen.full());
  s.expect("It went right by the whole way", seen.moved() == crui::point{reads * a_read, 0});
  s.expect("No step was longer than one read", seen.longest_step() == crui::point{a_read, 0});
  s.expect("It never turned round", seen.one_way());
  s.expect("Its first place is where it stood", seen.first().where == crui::area{100, 0, box_side, box_side});
  s.expect("Its last place is where it stands", seen[seen.size() - 1] == seen.last() && seen.last().where.x == 100 + reads * a_read);
  s.expect("A later sighting has a later time", seen.last().at.ms > seen.first().at.ms);
  s.step("The box jumps back");
  at.set(100 * px);
  co_await crui::sleep(a_while);
  s.expect("A jump back is a turn", !seen.one_way());
  s.expect("And a long step", seen.longest_step().x == reads * a_read);
  s.expect("It is back where it started", seen.moved() == crui::point{0, 0});
  s.step("Look again from here");
  seen.restart();
  s.expect("A track that starts again has one sighting", seen.still() && seen.one_way() && seen.longest_step() == crui::point{});
  s.done();
}
```

A scenario needs no id in the program to find its widget: `crui::widget_at(display, point)` is the widget that a press at the point would reach, as LVGL's pointer finds it, so `crui::track seen{crui::widget_at(display, centre)};` follows what is under the finger. It is false where nothing takes a press.

A scenario also finds what the user reads: `crui::widget_with_text(display, "ROUTE")` is the label that shows the text and can be seen, the front-most one if several do. A label that is hidden, lies on something hidden, or lies wholly outside what it lies on does not count; what is drawn over it is not looked at. So `static_cast<bool>(crui::widget_with_text(display, "ROUTE"))` says that the word is on the screen, and `crui::track seen{crui::widget_with_text(display, "ROUTE")};` follows it, and its `first().where` is where to tap. The text is the whole text of the label, so an icon or a part of a sentence is not found this way.

A track keeps 64 sightings in itself and allocates nothing; `crui::track<200> seen{widget};` keeps more. When it is full, its last place holds the newest sighting, so `moved()` stays true and `full()` says that steps are missing. A track of fewer than two places is a compile error. A track stops when its widget is deleted and keeps what it saw. It must not outlive the display of its widget.

## Checks

- `crui::track<1>` does not compile: "a track keeps at least 2 sightings, where the widget stood first and last".
- `crui::has_state<"ticked">(box)` does not compile: "widgets have no state 'ticked'", followed by the states there are.
- A scenario without a function for its lines, a track of no widget, and a sighting past `size()` break a precondition.
- `crui::area_of`, `crui::middle` and `crui::has_state` of no widget break a precondition, and the run ends there with no result. `crui::widget_with_text` and `crui::widget_at` give a widget that is false when the screen has none, so a scenario expects it first: `s.expect("The screen says ROUTE", static_cast<bool>(label))`.
- On macOS the message of a broken precondition may name another function, file and line: GCC 16.2 writes the place of a contract in a way that the linker there can mix up. The condition in the message is the right one.

## What it costs

A scenario and a track allocate nothing of their own: a track is its sightings, 24 bytes each, and LVGL keeps two handlers for it on its heap while the track lives. Not measured yet on a device.
