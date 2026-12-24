# Where the time of day goes on the agenda

Research for the watch's agenda page, not built. Marks: `source` is a page whose text a fetch tool returned and quoted, or a file read in this repository; `summary` is a search engine's summary, the page not read; `recalled` is from memory; A `source` row that says "quoted" rests on the sentences the fetch tool quoted, not on the whole page. `reasoned` is arithmetic or a reading of code with no run behind it. Everything was checked 2026-12-24.

## The page today

A list of the day's entries, rows of 94 px at a pitch of 106 px, the chosen one at the centre; the day written sideways on the left; the time on an opaque patch at the top centre, 24 px down (`source`: `examples/watch/screens/agenda.cpp`, `now.hpp`, `design/tokens.json`). The row two above the chosen one lies at y -26 to 68 and the time at about y 24 to 50, so the time covers part of that row's lower line (`reasoned`).

The design's rule: every screen that is not a face shows the time at the top centre, and the agenda's day is the one text outside the middle 70 % (`source`: [design/watch/README.md](../../design/watch/README.md)).

The geometry any answer has to fit, `reasoned` from the tokens:

- The window of rows is 326 px wide, x 70 to 396. The strip right of it is empty.
- The round edge leaves 70 px right of the window at y 233, 65 px at y 186, 55 px at y 150 and 316, 41 px at y 120 and 346, and 13 px at y 80. "10:09" in `label` is about 46 px wide, so a time beside the rows fits only within about 80 px of the centre.
- The gap between rows is 12 px and `label` is 22 px: the time does not fit in a gap, a 4 px line does.

## What shipped products and guidelines do

### On a watch

| Finding | Mark | Link |
|---|---|---|
| Wear OS: "Display the time at the top of the app, as this provides a consistent place"; not in dialogs, confirmations and pickers | `source` | [App design principles](https://developer.android.com/design/ui/wear/guides/surfaces/apps-principles) |
| Wear OS `TimeText` is curved on a round screen, straight on a rectangular one; with leading text the arc is at most a quarter of the face; over a list it fades or scrolls away as the list scrolls | `source` | [TimeText](https://developer.android.com/design/ui/wear/guides/components/time-text) |
| Wear OS 8 (preview): the system draws the time at 12 o'clock; it hides while the user scrolls and returns after about 2 s of rest | `source` | [System status bar](https://developer.android.com/training/wearables/status-bar) |
| Wear OS has type styles of its own for curved text ("arc"), made for text along the top of a round screen, with tabular spacing advised; no minimum size is stated on the page | `source` | [Type scale](https://developer.android.com/design/ui/wear/guides/styles/typography/type-scale-tokens) |
| Wear OS lists (`TransformingLazyColumn`) shrink items near the top and bottom edges | `summary` | [Material 3 Expressive](https://android-developers.googleblog.com/2025/08/introducing-material-3-expressive-for-wear-os.html?hl=en) |
| Apple Watch Calendar has Up Next, List, Day, Week and Month views; "To jump back to the current day and time, tap the current time in the top-right corner"; in Week view "A line across the week indicates the current time" | `source`, quoted | [Watch Ultra guide](https://support.apple.com/en-mt/guide/watch-ultra/apd1b51754cc/watchos) |
| A red now line in the watch's Day view | `recalled` | |
| watchOS toolbar buttons sit in the top corners or along the bottom, and stay while content scrolls under them; the page says nothing about the time | `source` | [Toolbars](https://developer.apple.com/design/human-interface-guidelines/toolbars.md) |
| Fantastical on Apple Watch lists the next days' entries; the fetched help page names no now line and no dimming | `summary` | [Apple Watch help](https://flexibits.com/fantastical-ios/help/apple-watch) |
| Google Calendar on Wear OS replaces the Agenda app; a tile shows the next entry, a complication the date and a countdown to the next event; the fetched help page names no now line | `summary` | [Help](https://support.google.com/wearos/answer/14143488?hl=en) |
| Garmin's calendar glance shows upcoming appointments from the phone | `summary` | [Manual](https://www8.garmin.com/manuals-apac/webhelp/lily2active/EN-SG/GUID-10811A6E-0361-40F6-A9A3-D83E2AE29C8A-941.html) |
| Huawei watches show week or month views of the phone's calendar | `summary` | [Support](https://consumer.huawei.com/en/support/content/en-us15818718/) |

The text sizes for a watch are in [device-ui.md](device-ui.md): Apple's 16 pt default and 12 pt minimum ("Notifications on a watch"), and the angles the watch's sizes are made for ("Text size by viewing distance", whose thresholds are `recalled`).

### On a phone or a desktop

| Finding | Mark | Link |
|---|---|---|
| FullCalendar draws its now indicator in the time-grid and timeline views only, not in its list view | `source`, quoted | [now indicator](https://fullcalendar.io/docs/now-indicator) |
| Google Calendar on Android has a button that jumps to today | `summary` | [9to5Google](https://9to5google.com/2023/09/28/google-calendar-today-date/) |
| Google Calendar's Schedule view puts a line with a dot among today's entries | `summary` | The search did not say which guide: [Zapier](https://zapier.com/blog/how-to-use-google-calendar/) or [AnsonAlex](https://ansonalex.com/tutorials/google-calendar-tutorial/) |
| Google Calendar can dim past events | `summary` | [LinkedIn Learning](https://www.linkedin.com/learning/google-calendar-essential-training-22151542/explore-the-interface) |
| Apple Calendar marks now with a red line and a dot | `summary` | [Apple Community](https://discussions.apple.com/thread/252405953) |
| Outlook draws a current time indicator that cannot be turned off | `summary` | [Tech Community](https://techcommunity.microsoft.com/discussions/microsoft-365/need-to-turn-off-time-line-on-365-outlook-calendar/1372318/replies/1374072) |
| Fantastical can dim entries of previous days | `summary` | [Settings](https://flexibits.com/fantastical-ios/help/settings) |

### Not found

- What Samsung's or Fitbit's watch calendar shows as now; anything on now in Amazfit's.
- A study of the legibility of a time curved along a round rim. A University of Toronto paper on [text on a circular display](https://www.dgp.toronto.edu/~yupeng/Cir_Paper.pdf) sets out to compare paragraph layouts, not curved text (`source`, first four pages only).
- A line in Apple's Human Interface Guidelines, among the pages on watchOS design, layout and toolbars, that says where an app's time goes.
- The Wear OS edge button and `ScalingLazyColumn` were not looked up.
- A product that moves its clock to the side when now leaves the view. The owner's idea has no precedent here (`reasoned`).

No list on a watch was found that draws a now line between rows. The guidelines that speak of the time put it at the top and let it leave while the list moves.

## The options

`=` is a row, `>` the chosen row, `--` the now line. Every option needs no change of the library (`reasoned`, nothing built).

| | Option | Time seen when the list is moved away | Changes the design rule |
|---|---|---|---|
| A | A line at now; the time beside it, or at the right edge | Yes | Yes |
| B | The time curved along the top rim | Yes | No (same place) |
| C | The time in the left strip with the day | Yes | Yes |
| D | The running or next row carries the time | No | Yes |
| E | No clock, a now line only | No | Yes |
| F | The top clock leaves while the list moves | At rest | A little |
| G | The list starts under a band for the clock | Yes | No |

### A. A line at now, the time beside it or at the right edge (the owner's)

```
        .------------.
      /  [ 09:00 === ] \
     |    [========]    |
  THU|   -----------    |10:09    line in the gap, time at its end
     |   >[12:00 ===]<  |
      \   [13:30 ===]  /
        '------------'
```

Now out of view, the same label waits at the middle of the right edge: `10:09` with a small mark above or below that says where now is.

What it uses:

- One label in the right strip, a sibling of the window in the page, with `.text = crui::bind(clock)` and `.y` bound to a `crui::computed` of `pan` and a new state, the place of now in the list. A position follows a computed (`source`: `tests/bind_layout.cpp`).
- The line as a child of the window written before `crui::each_visible`. A window may hold children before its rows (`source`: `tests/each_visible.cpp`, `the_rows_follow_the_children_before_them`), and LVGL draws them under the rows, so the line shows in the gaps and never crosses a row's words (`reasoned`). It moves with the window at a change of day. `.y` and `.hidden` follow computed values. The window has no layout of its own, so `.y` places the line.
- The label says what it lies on (`crui::text_ground`) or why it is not checked, as the day label does, because the window passes under the strip at a change of day.
- `write_the_rows` (`calendar.cpp`) gives the place of now beside the row that matters: a pure function with a test.

"In view" is: the line's y lies within 80 px of the centre, a token. The row k's top is at `106 k - pan`, so the gap above it is 6 px higher.

| Case | What shows |
|---|---|
| Before the first entry | Line above the first row, time beside it. Today opens so, with the next entry at the centre |
| After the last | Line under the last row. Today opens so |
| Between two entries | Line in their gap |
| Inside a running entry | No line across the row: the time stands beside it at the height that matches how much has passed, with a short tick at the window's edge. The bar at the row's foot stays |
| Another day | No line. The time at the middle of the right edge, no direction mark |
| An empty day | As another day |

Risks:

- The right strip is outside the middle 70 %, so the rule about the one text there changes too.
- Rows are of one height, so the line says between which entries now is, not how long until the next.
- Overlapping entries have no single place: an entry that is over can follow one that runs (`source`: the rows are in the order of their start, `calendar.cpp`). The rule would be the running entry that started last. Entries of a whole day stay above the line, and the `N MORE` row stays last.
- The time changes place: at rest beside a row, parked when the list is moved. A glance has to find it.
- A turn moves the label with the list; at the band's edge it jumps to its parked place.

### B. The time curved along the top rim

```
        .- 1 0 : 0 9 -.
      /  [===========]  \
     |    [========]     |
  THU|   >[========]<    |
     |    [========]     |
      \   [========]    /
        '------------'
```

Uses `crui::widget<"arclabel">`, as the map's credit does (`source`: `screens/map.cpp`); it needs `crui::text_ground`. Whether its `.text` takes `crui::bind(clock)` is not checked: the reference gives it a `const char*`.

Edges: the same in all six cases; no now line.

Risks: it does not by itself stop the clock covering a row, because the arc's letters lie where the flat label lies (y about 24 to 50), so it needs G's band or F's hiding as well. It differs from every other page unless all change. Curved letters at this size are untested on the panel.

### C. The time in the left strip with the day

```
        .------------.
      /  [===========]  \
  10:09|  [========]     |
  THU  |  >[=======]<    |
  10   |   [========]    |
      \   [========]    /
        '------------'
```

Uses the `agenda-side` group with a second label, upright, over a shorter turned day. Turned with the day instead ("THU 10 DEC 10:09") it needs one label, but the time is then read sideways.

Edges: the same in all six cases; no now line.

Risks: 70 px of strip for an upright time and a turned day is tight (`reasoned`). The top of the list is freed. The clock is in one place on this page and another on the rest.

### D. The running or next row carries the time

```
        .------------.
      /  [===========]  \
     |    [========]     |
  THU|   >[09:30 STAND ]<|
     |    [10:09 . 21 m] |
      \   [========]    /
        '------------'
```

Uses the row's `note`, which `write_the_rows` already words ("21 min left", "in 1 h 51 min"): the time goes in front. No new widget.

Edges: before the first, after the last and between two entries, the next or last row carries it (after the last the words need a new form); inside a running entry, that row; another day or an empty day, no time unless the top clock returns there.

Risks: the time is gone as soon as the wearer moves three rows. It is small and among other words, not one glance. Two running entries would both carry it.

### E. No clock on this page, a now line only

```
        .------------.
      /  [===========]  \
     |    [========]     |
  THU|   -----o-----     |
     |   >[========]<    |
      \   [========]    /
        '------------'
```

Uses the line of A alone.

Edges: before, after and between as in A; inside a running entry, the bar is the mark; another day or an empty day, nothing.

Risks: it breaks "the time is on every screen", and Wear OS advises the opposite. A wearer cannot read the time without leaving.

### F. The top clock leaves while the list moves and returns at rest

```
   moving:                    at rest:
        .------------.        .----10:09---.
      /  [===========]  \   /  [===========] \
  THU|   >[========]<    |  |  >[========]<   |
```

Uses `.hidden` bound to a state that `follow_the_finger` and `rest` set, or `crui::animate` of the label. It is what Wear OS 8's status bar does.

Edges: the same in all six cases.

Risks: at rest the clock still lies over the row two above, which is what the owner sees. It can only be combined with A, B or G.

### G. The list starts under a band for the clock

```
        .----10:09---.
      /  ____________   \
     |    [========]     |
  THU|   >[========]<    |
     |    [========]     |
      \   [========]    /
        '------------'
```

Uses the look `now-over-text`, which other pages that scroll already have (`now_over_text` in `now.hpp`).

Edges: the same in all six cases; an A or E line can be added.

Risks: about 50 px of list are lost at the top, and the row above the chosen one is the last one seen whole there.

## Recommendation

A, with these choices: one time label for the whole page in the right strip, beside the line when now is within 80 px of the centre and parked at the middle right with a direction mark otherwise; the line under the rows, so it shows in the gaps only; no line across a running row.

Why: it is the only option that answers both questions, what time it is and where today stands, in one place and without covering a row. It costs one state, a few computed values, a line, a label and its direction mark, all in the example. Its price is a change of two design rules, so `design/watch/README.md` and the mock-up change first, and a departure from where Wear OS and Apple put a watch's time. If that departure is not wanted, G is the small fix and can take the line of E.

It would be proved by a scenario that turns the list until now leaves the band, at both ends, and by pictures of the six cases.

## Questions for the owner

1. Where does the time wait when now is out of view? (a) the middle of the right edge with a direction mark; (b) near the top or the bottom of the strip, on the side where now is; (c) the middle, no mark.
2. What marks now inside a running entry? (a) the time beside the row with a tick, no line across it; (b) a line across the row, under its words; (c) nothing but the row's bar.
3. Where is the time on another day or an empty one? (a) the middle of the right edge; (b) back at the top centre; (c) not shown.
4. Does a tap on the parked time do anything? (a) brings today's now to the centre, as Apple's corner clock does; (b) nothing. A target of 94 px does not fit the 70 px strip, so (a) needs a touch area that reaches over the rows' edge.
