// The alarm: a time of day and a switch. A tap on the time says whether the two squares and the
// bezel change its hours or its minutes. When the watch's clock shows that time, the alarm's
// screen comes to the front, and a tap on the switch ends it.
#include "now.hpp"
#include "pages.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../state.hpp"

#include <crui/computed.hpp>
#include <crui/crui.hpp>
#include <crui/icons.hpp>
#include <crui/look.hpp>
#include <crui/shown.hpp>
#include <cstdio>
#include <string_view>

namespace watch {
namespace {

using namespace crui::units;

//! [alarm]
constexpr int minutes_an_hour = 60;
constexpr int hours_a_day     = 24;
constexpr int minutes_a_day   = hours_a_day * minutes_an_hour;
constexpr int minute_step     = 5;
constexpr int at_first        = 7 * minutes_an_hour;  // seven in the morning

constinit crui::state at{crui::counter{at_first}};  // minutes after midnight
constinit crui::state is_set{false};
constinit crui::state rings{false};
constinit crui::state sets_hours{true};
constinit crui::computed heading{[](bool ringing) { return ringing ? "WAKE UP" : "ALARM"; }, rings};
constinit crui::computed part{
  [](bool hours) { return hours ? "TAP FOR MINUTES" : "TAP FOR HOURS"; }, sets_hours
};

char reading[sizeof "00:00"];
constinit crui::state<const char*> shown{"07:00"};

void show(crui::counter minutes) {
  const auto all = static_cast<unsigned>(minutes.value);
  std::snprintf(
    reading, sizeof reading, "%02u:%02u", all / minutes_an_hour % hours_a_day, all % minutes_an_hour
  );
  shown = reading;
}
constinit crui::effect reading_follows{&show, at};

// A step is an hour or five minutes, round the day.
void turned(crui::counter steps) {
  const int by = steps.value * (sets_hours.get() ? minutes_an_hour : minute_step);
  at.update([&](crui::counter m) {
    return crui::counter{((m.value + by) % minutes_a_day + minutes_a_day) % minutes_a_day};
  });
}

// The alarm rings once in its minute: it has rung until the clock shows another time.
constinit bool rang = false;
void look_at_the_clock(const char* time) {
  const bool now_is_the_time = std::string_view{time} == shown.get();
  if (now_is_the_time && is_set.get() && !rang) {
    rings   = true;
    current = screen::alarm;
  }
  rang = now_is_the_time;
}
constinit crui::effect clock_is_watched{&look_at_the_clock, clock};

// The switch ends an alarm that rings, and otherwise sets the alarm or takes it off.
void switched() {
  if (rings.get())
    rings = false;
  else
    is_set = !is_set.get();
}

constexpr auto alarm = crui::group(
  {
    .scroll_dir = "none",
    .style      = crui::look<"page">,
    .on_swiped  = &swiped_down,
    .on_turned  = &turned,
  },
  now,
  crui::group(
    {.style = crui::look<"safe">},
    crui::label({.text = crui::bind(heading), .style = crui::look<"muted"> | label_text}),
    crui::button(
      {.style = crui::look<"choice-wide">, .on_clicked = [] { sets_hours = !sets_hours.get(); }},
      crui::label({.text = crui::bind(shown), .style = distance_text})
    ),
    crui::group(
      {.size = {crui::size_content, crui::size_content}, .style = crui::look<"tile-row">},
      crui::button(
        {.style = crui::look<"square">, .on_clicked = [] { turned(crui::counter{-1}); }},
        crui::icon<"minus">({.style = control_icons})
      ),
      crui::button(
        {.checked = crui::bind(is_set), .style = crui::look<"tile">, .on_clicked = &switched},
        crui::icon<"alarm">({.style = control_icons})
      ),
      crui::button(
        {.style = crui::look<"square">, .on_clicked = [] { turned(crui::counter{1}); }},
        crui::icon<"plus">({.style = control_icons})
      )
    ),
    crui::label({.text = crui::bind(part), .style = crui::look<"muted"> | caption_text})
  )
);
//! [alarm]

// The reading follows its state, and the alarm the clock, from the first time the screen is opened.
void begin(crui::held<alarm>) {
  reading_follows.start();
  clock_is_watched.start();
}

}  // namespace

constinit const crui::page alarm_page = crui::page_of<alarm, {.on_shown = &begin}>;

int alarm_minutes() { return at.get().value; }
bool alarm_is_set() { return is_set.get(); }
bool alarm_rings() { return rings.get(); }

}  // namespace watch
