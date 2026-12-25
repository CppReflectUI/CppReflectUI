# A screen that rests

A battery lasts longer when the screen is dark while nobody looks at it. A `crui::screen_rest` dims the screen of a display, turns it off a while later, and lights it again when somebody looks at it or touches it.

Header: `<crui/screen_rest.hpp>`.

The platform says what its sensor sees, and nothing more. When to dim, how long to wait and what keeps the light are decided in the library, on the application's clock, so a test steps through a minute of rest in a moment.

## The smallest example

<!-- snippet: tests/screen_rest.cpp policy -->
```cpp
// What the wearer chose, and what must stay lit.
constinit crui::state<crui::rest_when> rests{crui::rest_when::away};
constinit crui::state<bool> torch{false};
constinit crui::state<crui::percent> brightness{80 * pct};

constinit crui::screen_rest rest{{.when = rests, .lit_while = torch}};

// The light of the panel: the wearer's own, less while the screen rests.
constinit crui::computed light{
    [](crui::percent own, crui::screen_light now) {
      if (now == crui::screen_light::off) return 0 * pct;
      return now == crui::screen_light::dim ? 10 * pct : own;
    },
    brightness, rest.level()};
```

The rest never writes to the wearer's own brightness. `rest.level()` is a `crui::state` with the values `lit`, `dim` and `off`, and the program makes the light of its panel from both.

Start it once the display is made, and let the panel follow the light:

<!-- snippet: tests/screen_rest.cpp start -->
```cpp
  rest.start(display);
  crui::effect shines{&shine, light};
  shines.start();
```

## What the platform says

<!-- snippet: tests/screen_rest.cpp platform -->
```cpp
  rest.set_attention(crui::attention::away);  // the sensor sees the arm go down
```

| `crui::attention` | When a platform says it | What the screen does |
|---|---|---|
| `looked_at` | The wrist turned up, somebody came near. It holds until the platform says something else | Lit |
| `away` | The arm is down, or nobody is near. Also when the device lies still, turned away | Dims at once |
| `still` | The sensor sees no movement. Say so at once: the library counts the time | Dims when nothing was touched for `.still_for` |

A device without a sensor says `still` once, at its start: its screen then dims after a time without a touch.

## What brings the light back

- The platform says `looked_at`.
- An input of a `crui::pointer`, a `crui::touch` or a `crui::encoder` of the display. **The press that wakes a screen presses nothing:** no widget hears of it, nor of its moves and its release, so a tap in the dark starts nothing. The next press is an ordinary one. A turn of a knob that wakes does nothing either until the knob has stood still for 300 ms, so one movement of the hand is one waking. This holds for a dim screen as for one that is off.
- `rest.wake()`, for something that happened, and `rest.wake(time)` for as long as that needs:

<!-- snippet: tests/screen_rest.cpp wake -->
```cpp
  rest.wake(5 * crui::sec);  // a message arrived: time to read it
```

While the device is still turned away, the light stays for `.lit_for` after the last input. While a finger is down it stays.

## What keeps the light

`.lit_while` names a `crui::state<bool>`, such as a torch: the screen is lit while it is true. A task or a scope holds the light with an object:

<!-- snippet: tests/screen_rest.cpp hold -->
```cpp
// The screen is lit until the measurement is over, or its page is gone.
crui::task<> measure() {
  const auto lit = rest.hold();
  co_await crui::sleep(30 * crui::sec);
}
```

The hold ends with the task, and the task ends with the widget it was given to, so a page that is closed keeps nothing lit:

<!-- snippet: tests/screen_rest.cpp spawn -->
```cpp
  const bool measuring = crui::spawn(measure(), page);
```

## The options

| Option | Default | What it says |
|---|---|---|
| `.when` | `crui::rest_when::away_or_still` | `never`, `away` (lying still is no reason) or `away_or_still`. Or a `crui::state` of it, which the wearer sets and a [`crui::keeper`](keeping-settings.md) keeps |
| `.lit_while` | none | A `crui::state<bool>` that keeps the screen lit |
| `.lit_for` | 10 s | How long the light stays after an input or a `wake()` while the screen is turned away |
| `.still_for` | 60 s | How long after the last input a device that lies still dims |
| `.off_after` | 10 s | How long the screen is dim before it goes off |
| `.goes_off` | `true` | `false`: the screen stays dim |

## Off

While the screen is off its display is not visible: `display.visible()` is false, nothing is drawn, and what follows the display pauses, as for a window that is hidden. The two do not undo each other: a window that is hidden and shown again while the screen rests stays dark. The library does not hide the panel itself, because a hidden window gets no input that could wake it. A platform that can switch its panel off does so when the level is `off`.

When the light comes back the screen is drawn whole. Until that frame is there, a panel may show the one it had last.

## Tools and tests

A device on a desk is turned away and lies still, which is a nuisance for whoever takes pictures of its screen. A tool says what the sensor would:

- `rest.pretend(crui::attention::looked_at)`: the screen stays lit, whatever the sensor sees.
- `rest.pretend(crui::attention::away)`: the screen rests, by its own rules.
- `rest.stop_pretending()`: the sensor's word counts again.

It is no setting, and nothing of it is kept. A [scenario](scenarios.md) reads `rest.level()` as any other state.

## Limits and costs

- One `crui::screen_rest` for a display. It allocates one timer and one event of LVGL in `start()`, and nothing afterwards (test `screen_rest`).
- It ends with its display and may then be started on another one.
- The first press after the screen went dark is lost on purpose. A device whose first press must count, such as a big emergency key, keeps its screen lit.
- A keypad does not wake the screen: there is no keypad object yet.

## The compiler's messages

| Mistake | Message | Test |
|---|---|---|
| `crui::screen_rest` without its header | `crui::screen_rest is in <crui/screen_rest.hpp>: add #include <crui/screen_rest.hpp>` | `missing_header_screen_rest` |
| A temporary state for `.when` | `the screen follows the state: give it one that lives as long` | `screen_rest_temporary_state` |
| A temporary state for `.lit_while` | `the screen follows the state: give it one that lives as long` | `screen_rest_temporary_switch` |

Starting it twice, starting a second one on the same display and `wake()` for no time are violated preconditions, which stop the program.

The [watch](watch.md) rests this way: a tile of its quick settings chooses among the three levels. A call of the watch holds the light with `rest.hold()`, also while its panel blinks.
