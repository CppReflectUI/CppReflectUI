// The stopwatch: it runs from a tap to a tap, in tenths of a second, also while another screen is
// open. The square beside the start sets it back.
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
#include <cstring>

namespace watch {
namespace {

using namespace crui::units;

//! [stopwatch]
// How long the watch has run, in tenths of a second.
constinit crui::state ran{crui::counter{0}};
constinit crui::computed stopped{[](bool runs) { return !runs; }, stopwatch_on};

constexpr unsigned tenths_a_second  = 10;
constexpr unsigned seconds_a_minute = 60;
constexpr unsigned minutes_shown    = 100;  // two digits of minutes
constexpr crui::counter a_minute{static_cast<int>(seconds_a_minute * tenths_a_second)};

// The face shows no tenths, so its text changes once a second.
char face_reading[sizeof "00:00"]{"00:00"};
void show_on_the_face(unsigned seconds) {
  char next[sizeof face_reading];
  std::snprintf(
    next,
    sizeof next,
    "%02u:%02u",
    seconds / seconds_a_minute % minutes_shown,
    seconds % seconds_a_minute
  );
  if (std::strcmp(next, face_reading) == 0) return;
  std::memcpy(face_reading, next, sizeof next);
  stopwatch_ran = face_reading;
}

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
  show_on_the_face(tenths / tenths_a_second);
}
constinit crui::effect reading_follows{&show, ran};

// The time moves as an animation of its state, a minute at a time: an animation follows the
// clock, so no tenth is lost between two frames. A stop ends the minute that runs. The task
// belongs to the whole program: the watch runs on while its page is away.
crui::task<> run() {
  while (stopwatch_on.get()) {
    const crui::counter a_minute_on{ran.get().value + a_minute.value};
    co_await crui::first(
      crui::animate(ran, a_minute_on, static_cast<int>(seconds_a_minute) * crui::sec),
      crui::changed(stopwatch_on)
    );
  }
}

void start_or_stop() {
  stopwatch_on = !stopwatch_on.get();
  if (stopwatch_on.get()) crui::spawn(run());
}

void set_back() {
  stopwatch_on = false;
  ran          = crui::counter{0};
}

constexpr auto stopwatch = crui::group(
  {.scroll_dir = "none", .style = crui::look<"page">, .on_swiped = &not_a_tap}, now,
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
        crui::icon<"play">({.hidden = crui::bind(stopwatch_on), .style = control_icons}),
        crui::icon<"pause">({.hidden = crui::bind(stopped), .style = control_icons})
      )
    )
  )
);
//! [stopwatch]

// The reading follows its state from the first time the screen is opened.
void begin(crui::held<stopwatch>) { reading_follows.start(); }

}  // namespace

constinit const crui::page stopwatch_page = crui::page_of<stopwatch, {.on_shown = &begin}>;

int stopwatch_tenths() { return ran.get().value; }
bool stopwatch_runs() { return stopwatch_on.get(); }

}  // namespace watch
