// The timer: a number of minutes, set with the bezel or the two squares, that runs down to
// nothing, also while another screen is open. When the time is up its screen comes to the front.
#include "now.hpp"
#include "pages.hpp"
#include "running.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../state.hpp"

#include <crui/animate.hpp>
#include <crui/computed.hpp>
#include <crui/crui.hpp>
#include <crui/icons.hpp>
#include <crui/look.hpp>
#include <crui/shown.hpp>
#include <crui/task.hpp>
#include <cstdio>

namespace watch {
namespace {

using namespace crui::units;

//! [timer]
constexpr unsigned seconds_a_minute = 60;
constexpr unsigned minutes_shown    = 100;  // two digits of minutes
constexpr crui::counter shortest{1};
constexpr crui::counter longest{60};

constexpr crui::counter at_first{5};

constinit crui::state minutes{at_first};  // what the wearer set
constinit crui::state left{
  crui::counter{at_first.value * static_cast<int>(seconds_a_minute)}
};                                // seconds
constinit crui::state up{false};  // the time is up, until the wearer says so
constinit crui::computed stopped{[](bool runs) { return !runs; }, timer_runs};
constinit crui::computed heading{[](bool is_up) { return is_up ? "TIME IS UP" : "TIMER"; }, up};

char reading[sizeof "00:00"];

void show(crui::counter seconds) {
  const auto all = static_cast<unsigned>(seconds.value);
  std::snprintf(
    reading,
    sizeof reading,
    "%02u:%02u",
    all / seconds_a_minute % minutes_shown,
    all % seconds_a_minute
  );
  timer_left = reading;
}
constinit crui::effect reading_follows{&show, left};

void wind_up() {
  up   = false;
  left = crui::counter{minutes.get().value * static_cast<int>(seconds_a_minute)};
}

// A step of the bezel is a minute more or less, while the timer stands.
void turned(crui::counter steps) {
  if (timer_runs.get()) return;
  const int to = minutes.get().value + steps.value;
  minutes      = crui::counter{
    to < shortest.value  ? shortest.value
         : to > longest.value ? longest.value
                              : to
  };
  wind_up();
}

// The time runs down as an animation of its state, a minute at a time, so it follows the clock. A
// stop ends the minute that runs. The task belongs to the whole program: the timer runs on while
// its page is away, and shows its screen when the time is up.
crui::task<> run() {
  while (timer_runs.get() && left.get().value > 0) {
    const int a_minute = static_cast<int>(seconds_a_minute);
    const int span     = left.get().value < a_minute ? left.get().value : a_minute;
    co_await crui::first(
      crui::animate(left, crui::counter{left.get().value - span}, span * crui::sec),
      crui::changed(timer_runs)
    );
  }
  if (!timer_runs.get()) co_return;
  timer_runs = false;
  up         = true;
  nav.replace(screen::timer);
}

void start_or_stop() {
  if (up.get()) return wind_up();
  timer_runs = !timer_runs.get();
  if (timer_runs.get()) crui::spawn(run());
}

constexpr auto timer = crui::group(
  {
    .scroll_dir = "none",
    .style      = crui::look<"page">,
    .on_swiped  = &not_a_tap,
    .on_turned  = &turned,
  },
  now,
  crui::group(
    {.style = crui::look<"safe">},
    crui::label({.text = crui::bind(heading), .style = crui::look<"muted"> | label_text}),
    crui::label({.text = crui::bind(timer_left), .style = distance_text}),
    crui::group(
      {.size = {crui::size_content, crui::size_content}, .style = crui::look<"tile-row">},
      crui::button(
        {.style = crui::look<"square">, .on_clicked = [] { turned(crui::counter{-1}); }},
        crui::icon<"minus">({.style = control_icons})
      ),
      crui::button(
        {.style = crui::look<"square-fill">, .on_clicked = &start_or_stop},
        crui::icon<"play">({.hidden = crui::bind(timer_runs), .style = control_icons}),
        crui::icon<"pause">({.hidden = crui::bind(stopped), .style = control_icons})
      ),
      crui::button(
        {.style = crui::look<"square">, .on_clicked = [] { turned(crui::counter{1}); }},
        crui::icon<"plus">({.style = control_icons})
      )
    )
  )
);
//! [timer]

// The reading follows its state from the first time the screen is opened.
void begin(crui::held<timer>) { reading_follows.start(); }

}  // namespace

constinit const crui::page timer_page = crui::page_of<timer, {.on_shown = &begin}>;

int timer_seconds() { return left.get().value; }
bool timer_is_up() { return up.get(); }

}  // namespace watch
