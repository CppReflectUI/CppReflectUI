# A watch on a round display

A whole application to read before you start your own: nine screens of a watch on a round display, turned by a bezel and moved by a finger.
It lives in [examples/watch](../examples/watch/README.md), and every picture on this page is written by its test.

Header: none of its own. It uses `<crui/crui.hpp>`, `<crui/look.hpp>`, `<crui/shown.hpp>`, `<crui/list.hpp>` and `<crui/icons.hpp>` in the code of this page.

![The watch face: the time, the date and three complications](media/watch-face.png)

![The launcher: fourteen applications on a grid, the one at the centre chosen](media/watch-applications.png)

## What it shows

The watch is built from a mock-up in Signal, the built-in design system ([design/watch](../design/watch/README.md)).
A rotary encoder is the bezel, and a pointer is the finger.

| Screen | Picture | What the bezel does |
|---|---|---|
| Watch face | ![The watch face](media/watch-face.png) | A turn shows the next screen, or the one before |
| Quick settings | ![The quick settings](media/watch-quick-settings.png) | A turn moves the focus among the tiles, a press switches the focused one |
| Volume | ![The volume ring](media/watch-volume.png) | A turn is one step of the volume |
| Launcher | ![The launcher](media/watch-applications.png) | A turn brings the next application to the centre, a press opens it |
| Navigation | ![The navigation](media/watch-navigation.png) | Nothing |
| Map options | ![The options of the route](media/watch-map-options.png) | A turn moves the focus, a press switches the focused choice |
| Messages | ![Three messages in a list](media/watch-messages.png) | A tap on a message opens it; DISMISS clears it on the phone too |
| Notification | ![A message](media/watch-notification.png) | A turn moves the focus between the two answers |
| Media player | ![The player](media/watch-media.png) | A turn is the next track, or the one before |
| Agenda | ![Today's entries](media/watch-agenda.png) | A turn brings the next entry to the centre |
| Weather | ![The weather](media/watch-weather.png) | Nothing |
| Timer | ![The timer at five minutes](media/watch-timer.png) | A turn is a minute more or less, while it stands |
| Stopwatch | ![The stopwatch, stopped](media/watch-stopwatch.png) | Nothing |
| Alarm | ![The alarm rings](media/watch-alarm.png) | A turn is an hour, or five minutes, of its time |
| Torch | ![The torch, lit](media/watch-torch.png) | Nothing |
| Breathing | ![A breath in](media/watch-breath.png) | Nothing |
| Water | ![Four glasses of eight](media/watch-water.png) | A turn is a glass more or less |
| Dice | ![A die](media/watch-dice.png) | A turn rolls it |
| Calculator | ![12 x 3](media/watch-sums.png) | Nothing |
| About | ![About the watch](media/watch-about.png) | Nothing; FORGET PHONE, tapped twice, gives up the paired phone |

The first four lie side by side: a swipe to the left or to the right changes the screen too, except on the launcher, where a finger drags the grid.
The others are opened from the launcher, come up from below, and leave by a swipe down.
Every application of the launcher opens a screen that works.

What a device would measure stands still here: the time of day, the distance to the turn, how far a track has played, the weather.

## The screens are an enum and a state

Which screen the watch shows is one `crui::state` of an enum.
A turn, a swipe and a tap all write that state, and nothing else knows how a screen changes.

<!-- snippet: examples/watch/state.hpp screens -->
```cpp
// The screens. The first four lie side by side, in the order a turn or a swipe goes through them;
// the others are opened from the applications and left by a swipe down.
enum class screen {
  face,
  quick_settings,
  volume,
  applications,
  navigation,
  map_options,
  messages,
  notification,
  media,
  agenda,
  weather,
  timer,
  stopwatch,
  alarm,
  torch,
  breath,
  water,
  dice,
  sums,
  about
};

inline constinit crui::state<screen> current{screen::face};

// The screens from the face to this one lie side by side; the ones after it are opened from the
// applications, and no swipe to the side or turn reaches them.
inline constexpr screen last_beside = screen::applications;

// Goes `by` screens on, or back when it is negative, and stays at the first and the last.
inline void go_on(int by) {
  const int last = std::to_underlying(last_beside);
  const int to   = std::to_underlying(current.get()) + by;
  current        = static_cast<screen>(to < 0 ? 0 : to > last ? last : to);
}

// A swipe to the left shows the next screen, as a page that is pushed away; one to the right the
// screen before.
inline void swiped(crui::swipe way) {
  if (way == crui::swipe::left) go_on(1);
  if (way == crui::swipe::right) go_on(-1);
}

// A swipe down leaves a screen that was opened from the applications. Such a screen may use a
// swipe to the side for itself, so that is not its way out.
inline void swiped_down(crui::swipe way) {
  if (way == crui::swipe::down) current = screen::applications;
}
```

[State and bindings](state.md) explains a state, and [Swipes, holds and drags](gestures.md) the swipe that `swiped` takes.

## Pages that follow the state

The frame of the watch is one `crui::shown` over that state.
Each arm names a page that is defined in a file of its own, so the frame compiles none of their trees.
The order of the enumerators is the direction: going on, a page slides in from the right, and going back, from the left.
A screen opened from the launcher names its own transitions in its arm.

<!-- snippet: examples/watch/shell.cpp pages -->
```cpp
// Going on, the new page slides in from the right and the old one out to the left; going back, to
// an earlier screen of the enum, the other way. The time and the curve are the token file's.
constexpr auto slide_in =
  crui::transition({.x = {across * px, 0 * px}}, *tok.duration.enter, *tok.ease.out);
constexpr auto slide_out =
  crui::transition({.x = {0 * px, -across * px}}, *tok.duration.enter, *tok.ease.out);
constexpr auto back_in =
  crui::transition({.x = {-across * px, 0 * px}}, *tok.duration.enter, *tok.ease.out);
constexpr auto back_out =
  crui::transition({.x = {0 * px, across * px}}, *tok.duration.enter, *tok.ease.out);

// A screen opened from the applications comes up from below and pushes them away upward; a swipe
// down sends it back the way it came. The applications themselves still leave to the right when
// the volume comes back: an arm's way back is its own way forward unless it names one.
constexpr auto from_below =
  crui::transition({.y = {across * px, 0 * px}}, *tok.duration.enter, *tok.ease.out);
constexpr auto to_below =
  crui::transition({.y = {0 * px, across * px}}, *tok.duration.enter, *tok.ease.out);
constexpr auto to_above =
  crui::transition({.y = {0 * px, -across * px}}, *tok.duration.enter, *tok.ease.out);
constexpr auto from_above =
  crui::transition({.y = {-across * px, 0 * px}}, *tok.duration.enter, *tok.ease.out);

constexpr auto ui = crui::group(
  crui::shown(
    current, {.enter = slide_in, .leave = slide_out, .enter_back = back_in, .leave_back = back_out},
    crui::is<screen::face>(face_page), crui::is<screen::quick_settings>(quick_settings_page),
    crui::is<screen::volume>(volume_page),
    crui::is<screen::applications>(
      applications_page, {.leave = to_above, .enter_back = from_above, .leave_back = back_out}
    ),
    crui::is<screen::navigation>(navigation_page, {.enter = from_below, .leave_back = to_below}),
    crui::is<screen::map_options>(map_options_page, {.enter = from_below, .leave_back = to_below}),
    crui::is<screen::messages>(messages_page, {.enter = from_below, .leave_back = to_below}),
    crui::is<screen::notification>(
      notification_page, {.enter = from_below, .leave_back = to_below}
    ),
    crui::is<screen::media>(media_page, {.enter = from_below, .leave_back = to_below}),
    crui::is<screen::agenda>(agenda_page, {.enter = from_below, .leave_back = to_below}),
    crui::is<screen::weather>(weather_page, {.enter = from_below, .leave_back = to_below}),
    crui::is<screen::timer>(timer_page, {.enter = from_below, .leave_back = to_below}),
    crui::is<screen::stopwatch>(stopwatch_page, {.enter = from_below, .leave_back = to_below}),
    crui::is<screen::alarm>(alarm_page, {.enter = from_below, .leave_back = to_below}),
    crui::is<screen::torch>(torch_page, {.enter = from_below, .leave_back = to_below}),
    crui::is<screen::breath>(breath_page, {.enter = from_below, .leave_back = to_below}),
    crui::is<screen::water>(water_page, {.enter = from_below, .leave_back = to_below}),
    crui::is<screen::dice>(dice_page, {.enter = from_below, .leave_back = to_below}),
    crui::is<screen::sums>(sums_page, {.enter = from_below, .leave_back = to_below}),
    crui::is<screen::about>(about_page, {.enter = from_below, .leave_back = to_below})
  )
);
```

[Where a tree lives](mounting.md) has the details of `crui::shown`, its pages and its transitions.

## One screen: the volume

A screen is a constant tree, and its look comes from the token file by name.
The ring follows the volume, and the page takes the turns of the bezel with `.on_turned`: one step of the volume for each.
The two buttons call the same function, so touch and bezel cannot disagree.

![The volume: a ring, the number and two buttons](media/watch-volume.png)

<!-- snippet: examples/watch/screens/volume.cpp volume -->
```cpp
// A square with an icon: one step of the volume.
constexpr auto square(crui::tree_node auto icon, crui::tree_handler auto pressed) {
  return crui::button({.style = crui::look<"square">, .on_clicked = pressed}, icon);
}

constexpr auto volume_screen = crui::group(
  {
    .scroll_dir = "none",
    .style      = crui::look<"page">,
    .on_swiped  = &swiped,
    .on_turned  = &turn_volume,
  },
  crui::arc({
    .id        = "ring",
    .bg_angles = {0 * crui::deg, 360 * crui::deg},
    .clickable = false,
    .range     = {0, loudest.value},
    .rotation  = 270 * crui::deg,
    .value     = crui::bind(volume),
    .style     = crui::look<"ring"> | crui::style({.arc_rounded = false}) |
             crui::on("indicator", {.arc_rounded = false}),
  }),
  now,
  crui::group(
    {.style = crui::look<"safe">},
    crui::label({.text = "VOLUME", .style = crui::look<"muted"> | label_text}),
    crui::group(
      {.size = {crui::size_content, crui::size_content}, .style = crui::look<"reading-row">},
      crui::label({.id = "value", .text = crui::bind(volume, "{}"), .style = reading_text}),
      crui::label({.text = "%", .style = crui::look<"unit"> | unit_text})
    ),
    crui::group(
      {.size = {crui::size_content, crui::size_content}, .style = crui::look<"buttons">},
      square(crui::icon<"minus">({.style = control_icons}), [] { turn_volume(crui::counter{-1}); }),
      square(crui::icon<"plus">({.style = control_icons}), [] { turn_volume(crui::counter{1}); })
    )
  )
);
```

What the turn changes is ordinary state:

<!-- snippet: examples/watch/state.hpp state -->
```cpp
// The time of day and the date, as the watch shows them. The platform's clock writes them; here they stand still.
inline constinit crui::state<const char*> clock{"10:09"};
inline constinit crui::state<const char*> date{"THU 10 DEC"};

// The code a phone asks the wearer to type while the two pair, or nothing: the platform writes it.
inline constinit crui::state<const char*> pairing_code{""};

// The torch: a switch of the quick settings, and an application that lights the whole face.
inline constinit crui::state torch_on{false};

// The volume, in percent of the loudest.
inline constexpr crui::counter loudest{100};
inline constexpr crui::counter volume_step{5};

inline constinit crui::state volume{crui::counter{40}};

// Louder by `steps` steps, or quieter when it is negative, between silence and the loudest.
inline void turn_volume(crui::counter steps) {
  volume.update([&](crui::counter v) {
    const int to = v.value + steps.value * volume_step.value;
    return crui::counter{to < 0 ? 0 : to > loudest.value ? loudest.value : to};
  });
}
```

[A rotary encoder](encoder.md) explains which widget takes a turn, and [Looks](looks.md) a look.

## The launcher: positions that follow a state

Fourteen applications stand like bricks on a grid larger than the face: a row of five, a row of four half a tile aside, and a row of five.
Where each stands and the screen it opens are one table, which the launcher and the example's checks read.

<!-- snippet: examples/watch/screens/apps.hpp apps -->
```cpp
// The applications in reading order: a row of five, a row of four that stands half a tile aside, as
// bricks do, and a row of five again. Every one opens a screen.
enum app : int {
  mail,
  map,
  music,
  dates,
  sky,
  timer,
  stopwatch,
  alarm,
  torch,
  breath,
  water,
  dice,
  sums,
  about
};

inline constexpr std::array opens{
  screen::messages,
  screen::navigation,
  screen::media,
  screen::agenda,
  screen::weather,
  screen::timer,
  screen::stopwatch,
  screen::alarm,
  screen::torch,
  screen::breath,
  screen::water,
  screen::dice,
  screen::sums,
  screen::about,
};

inline constexpr int last_app = static_cast<int>(opens.size()) - 1;

// The launcher opens with this one at the centre: it stands in the middle row.
inline constexpr int first_choice = stopwatch;

inline constexpr int long_row  = 5;
inline constexpr int short_row = long_row - 1;
inline constexpr int row_pair  = long_row + short_row;

constexpr int app_row(int at) { return at / row_pair * 2 + (at % row_pair >= long_row ? 1 : 0); }
constexpr int app_column(int at) {
  const int in_pair = at % row_pair;
  return in_pair >= long_row ? in_pair - long_row : in_pair;
}

// Where an application stands on the grid, in pixels from the first one. A short row stands half
// a tile aside, so that a tile has six neighbours at nearly one distance.
inline constexpr int pitch = tok.layout.pitch->raw();
constexpr int grid_x(int at) { return app_column(at) * pitch + app_row(at) % 2 * pitch / 2; }
constexpr int grid_y(int at) { return app_row(at) * pitch; }
```

The grid stands at one place, held by two states, and where a tile is and how large it is drawn are computed from them.
A finger drags the grid: the two states follow it (`crui::dragged`), and on release the grid comes to rest on the nearest tile.
An animation moves the two states to the choice, so a newer move, or a finger, takes over from where the grid stands.

![The grid on its way to the next application](media/watch-launcher-moving.png)

<!-- snippet: examples/watch/screens/launcher.cpp move -->
```cpp
// The grid comes to rest with the choice at the centre. A newer move takes over from where the
// grid stands. Both belong to the whole program: they end when the grid is there.
crui::task<> rest_x(int to) {
  co_await crui::animate(pan_x, to * px, *tok.duration.settle, *tok.ease.out);
}
crui::task<> rest_y(int to) {
  co_await crui::animate(pan_y, to * px, *tok.duration.settle, *tok.ease.out);
}

void choose(int at) {
  if (at < 0 || at > last) return;
  heading = application{at};
  crui::spawn(rest_x(grid_x(at)));
  crui::spawn(rest_y(grid_y(at)));
}

// A turn of the bezel goes to the next application, in reading order.
void turned(crui::counter steps) {
  const int to = heading.get().value + steps.value;
  choose(to < 0 ? 0 : to > last ? last : to);
}

// A swipe down that starts at the top edge leaves the launcher for the face.
void swiped_at_the_top(crui::swipe way) {
  if (way == crui::swipe::down) current = screen::face;
}
```

The tiles themselves are in [screens/launcher.cpp](../examples/watch/screens/launcher.cpp): `.x` and `.y` of a tile are bound to its computed place.
[Animation](animation.md) explains an animation that moves a state, and [Swipes, holds and drags](gestures.md) a drag.

## The agenda: a long list through a window

The agenda holds three days of entries and builds the widgets of six rows.
`crui::each_visible` shows the rows that a window covers; the list stands where a state says, and a turn or a finger moves that state.
A swipe to the left is the next day, and one to the right the day before.

![Today's entries, the next one at the centre](media/watch-agenda.png)

The screen is [screens/agenda.cpp](../examples/watch/screens/agenda.cpp), and [Lists](lists.md) explains the window.

## The messages: a list the phone fills

The messages the phone still has are a `crui::list` of eight rows, newest first. The platform adds a message when the phone tells of it and takes it away when the phone clears it; a ninth pushes the oldest out.

<!-- snippet: examples/watch/messages.hpp messages -->
```cpp
// The phone's number of a message. No message has 0.
struct message_id {
  std::uint32_t value;
};

inline constexpr std::size_t message_kind_bytes = 25;
inline constexpr std::size_t message_text_bytes = 241;

struct message {
  message_id id;  // names the row
  char kind[message_kind_bytes];
  char title[message_text_bytes];
  char text[message_text_bytes];
};

// The watch keeps the newest eight: a ninth pushes the oldest out.
inline constexpr std::size_t most_messages = 8;
inline constinit crui::list<message, most_messages> messages;
```

The list's page shows a row for each message with `crui::each`. A row is a button, and a task that belongs to the row opens its message at each tap: `.on_row` starts it, and it ends when the row goes.

<!-- snippet: examples/watch/screens/messages.cpp list -->
```cpp
constinit crui::computed has_messages{
  [](crui::counter n) { return n.value > 0; }, messages.count()
};

// One message: which app sent it, and its title on one line.
constexpr auto message_row = crui::button(
  {.size = {100 * pct, crui::size_content}, .style = crui::look<"message-row">},
  crui::label({.text = crui::bind(&message::kind), .style = crui::look<"advice"> | label_text}),
  crui::label({
    .long_mode = "dots",
    .text      = crui::bind(&message::title),
    .width     = 100 * pct,
    .style     = title_text,
  })
);

// A tap on a row opens its message, each time. The task ends with the row.
crui::task<> open_on_tap(crui::obj row, message_id id) {
  for (;;) {
    co_await row.next().clicked;
    open_message(id);
  }
}

void start_row(crui::obj row, const message& m) { crui::spawn(open_on_tap(row, m.id), row); }

constexpr auto list = crui::group(
  {.scroll_dir = "none", .style = crui::look<"page">, .on_swiped = &swiped_down},
  crui::group(
    {.scroll_dir = "ver", .style = crui::look<"message-page">},
    crui::label({.text = "MESSAGES", .style = crui::look<"muted"> | label_text}),
    crui::label({
      .hidden = crui::bind(has_messages),
      .text   = "Nothing waits on the phone.",
      .style  = message_body,
    }),
    crui::each(messages, &message::id, {.on_row = &start_row}, message_row)
  ),
  crui::group({.scroll_dir = "none", .style = crui::look<"edge">, .on_swiped = &swiped_down}), now
);
```

A message that arrives is shown at once, over whatever screen is open, and stays in the list when it is closed. DISMISS takes it off the list and the platform tells the phone, which clears it there. The board's side of this is `ports/esp32s3_amoled_175`: Apple's notification service over Bluetooth LE.

## The design

The watch has one token file, `design/tokens.json`, read over Signal's dark file: its looks name Signal's colours, so the file holds none of its own.
Every size, distance and time on a screen is a token, and a screen names a look, never a number.
Each font is drawn by the compiler in one file of its own, with only the characters the watch shows ([Fonts](fonts.md)).

## How it is checked

`examples/watch/main.cpp` is the test `example_watch`: it turns a knob and swipes a finger through every screen, checks what each one shows, and writes the pictures.
A second test for each picture compares it with the one on this page, so a page cannot show what the program no longer draws.
The same pages run in a desktop window, where the mouse is the finger and the wheel is the bezel (`platform/window.cpp`).

## The small applications: time that runs as an animation

The stopwatch and the timer keep time while their screens are away, so their tasks belong to the whole program.
The time moves as an animation of its state, a minute at a time: an animation follows the clock, so a slow frame loses nothing, and a stop ends the minute that runs.

<!-- snippet: examples/watch/screens/stopwatch.cpp stopwatch -->
```cpp
// How long the watch has run, in tenths of a second.
constinit crui::state ran{crui::counter{0}};
constinit crui::state running{false};
constinit crui::computed stopped{[](bool runs) { return !runs; }, running};

constexpr unsigned tenths_a_second  = 10;
constexpr unsigned seconds_a_minute = 60;
constexpr unsigned minutes_shown    = 100;  // two digits of minutes
constexpr crui::counter a_minute{static_cast<int>(seconds_a_minute * tenths_a_second)};

char reading[sizeof "00:00.0"];
constinit crui::state<const char*> shown{"00:00.0"};

void show(crui::counter t) {
  const auto tenths = static_cast<unsigned>(t.value);
  std::snprintf(
    reading,
    sizeof reading,
    "%02u:%02u.%u",
    tenths / (seconds_a_minute * tenths_a_second) % minutes_shown,
    tenths / tenths_a_second % seconds_a_minute,
    tenths % tenths_a_second
  );
  shown = reading;
}
constinit crui::effect reading_follows{&show, ran};

// The time moves as an animation of its state, a minute at a time: an animation follows the
// clock, so no tenth is lost between two frames. A stop ends the minute that runs. The task
// belongs to the whole program: the watch runs on while its page is away.
crui::task<> run() {
  while (running.get()) {
    const crui::counter a_minute_on{ran.get().value + a_minute.value};
    co_await crui::first(
      crui::animate(ran, a_minute_on, static_cast<int>(seconds_a_minute) * crui::sec),
      crui::changed(running)
    );
  }
}

void start_or_stop() {
  running = !running.get();
  if (running.get()) crui::spawn(run());
}

void set_back() {
  running = false;
  ran     = crui::counter{0};
}

constexpr auto stopwatch = crui::group(
  {.scroll_dir = "none", .style = crui::look<"page">, .on_swiped = &swiped_down}, now,
  crui::group(
    {.style = crui::look<"safe">},
    crui::label({.text = "STOPWATCH", .style = crui::look<"muted"> | label_text}),
    crui::label({.text = crui::bind(shown), .style = distance_text}),
    crui::group(
      {.size = {crui::size_content, crui::size_content}, .style = crui::look<"buttons">},
      crui::button(
        {.style = crui::look<"square">, .on_clicked = &set_back},
        crui::icon<"arrow-counter-clockwise">({.style = control_icons})
      ),
      crui::button(
        {.style = crui::look<"square-fill">, .on_clicked = &start_or_stop},
        crui::icon<"play">({.hidden = crui::bind(running), .style = control_icons}),
        crui::icon<"pause">({.hidden = crui::bind(stopped), .style = control_icons})
      )
    )
  )
);
```

The timer runs down the same way and puts its screen in front when the time is up; the alarm does so when the watch's clock shows its time.
Breathing is a task its ring owns: it ends when the page goes.
The others are the [timer](../examples/watch/screens/timer.cpp), the [alarm](../examples/watch/screens/alarm.cpp), the [torch](../examples/watch/screens/torch.cpp), the [weather](../examples/watch/screens/weather.cpp), [breathing](../examples/watch/screens/breath.cpp), the [water](../examples/watch/screens/water.cpp), the [die](../examples/watch/screens/dice.cpp), the [calculator](../examples/watch/screens/sums.cpp) and [about](../examples/watch/screens/about.cpp).

## Run it

```sh
cmake --preset host-v96 && cmake --build --preset host-v96 --target watch
ctest --preset host-v96 -R example_watch
```

The window needs SDL2: configure with `-DCPPREFLECTUI_BUILD_WINDOW_EXAMPLES=ON` and build the target `watch_window`.

## What is not here yet

- Three screens of the mock-up are not built: the gallery of faces, the game and the animated face.
- A reply to a message: it can be dismissed and closed, not answered.
- The weather stands still until the phone's companion application writes it, and the alarm and the timer show their screen without a sound.
- The calculator's keys are 70 px, below the 94 px a finger gets elsewhere: sixteen keys and the result do not fit the round face otherwise.
- The browser page and a board with a round display.

The [status page](https://cppreflectui.github.io/status.html) lists what is planned, and the example's [readme](../examples/watch/README.md) what each missing screen waits for.
