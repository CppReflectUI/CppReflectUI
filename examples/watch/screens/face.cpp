// The watch face: the time, the date, three complications or what runs, and the day's activity as the ring.

#include "pages.hpp"
#include "running.hpp"
#include "sky.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../state.hpp"

#include <crui/computed.hpp>
#include <crui/crui.hpp>
#include <crui/icons.hpp>
#include <crui/look.hpp>
#include <crui/shown.hpp>

#include <algorithm>
#include <cstdint>
#include <functional>
#include <optional>

namespace watch {
namespace {

using namespace crui::units;

//! [face]
// What a platform measures. Nothing is known until it tells it, and the face then shows no number.
constinit crui::state steps_known{false};
constinit crui::state steps{crui::counter{0}};
constinit crui::state battery_known{false};
constinit crui::state battery{crui::counter{0}};
constinit crui::state charging{false};
constinit crui::computed no_steps{std::logical_not<>{}, steps_known};
constinit crui::computed no_battery{std::logical_not<>{}, battery_known};
constinit crui::computed battery_word{
  [](bool charges) { return charges ? "CHARGING" : "BATTERY"; }, charging
};

// The ring: the steps of the day, in hundredths of the goal.
constexpr int steps_a_day = 10'000;
constexpr int ring_full   = 100;
constinit crui::computed activity{
  [](crui::counter walked) {
    return crui::counter{
      std::min<std::int32_t>(walked.value, steps_a_day) * ring_full / steps_a_day
    };
  },
  steps
};

// A complication: a value, and what it is.
constexpr auto complication(crui::tree_node auto... parts) {
  return crui::group(
    {.size = {crui::size_content, crui::size_content}, .style = crui::look<"complication">},
    parts...
  );
}

// The weather among the complications: how warm it is and what the sky does. A press opens its screen.
constinit crui::computed no_weather{[](bool known) { return !known; }, weather_known};
constinit crui::computed sky_word{
  [](bool known, const char* word) { return known ? word : "WEATHER"; }, weather_known, sky_now
};
constexpr auto sky = crui::group(
  {
    .style      = crui::look<"complication complication-key">,
    .on_clicked = [] { nav.go(screen::weather); },
  },
  crui::label(
    {.hidden = crui::bind(no_weather), .text = crui::bind(warmth, "{}°"), .style = numeral_text}
  ),
  crui::label({.hidden = crui::bind(weather_known), .text = "--", .style = numeral_text}),
  crui::label({.text = crui::bind(sky_word), .style = crui::look<"muted"> | label_text})
);

//! [face-running]
// What runs takes the place of the complications: a tile for each, which opens its screen.
constexpr auto is_off = [](bool on) {
  return !on;
};
constinit crui::computed no_song{is_off, song_on_the_face};
constinit crui::computed no_timer{is_off, timer_runs};
constinit crui::computed no_stopwatch{is_off, stopwatch_on};
constinit crui::computed song_rests{is_off, song_plays};
constinit crui::computed something_runs{
  [](bool song, bool timer, bool stopwatch) { return song || timer || stopwatch; },
  song_on_the_face,
  timer_runs,
  stopwatch_on
};
constinit crui::computed nothing_runs{is_off, something_runs};

template <screen Opens, auto& Hidden, auto& Reading>
  requires crui::dependency<std::remove_cvref_t<decltype(Hidden)>> &&
           crui::dependency<std::remove_cvref_t<decltype(Reading)>>
constexpr auto running(crui::tree_node auto... icons) {
  return crui::button(
    {
      .hidden     = crui::bind(Hidden),
      .style      = crui::look<"tile tile-running">,
      .on_clicked = [] { nav.go(Opens); },
    },
    icons...,
    crui::label({.text = crui::bind(Reading), .style = label_text})
  );
}

constexpr auto lit = crui::look<"lit"> | control_icons;

constexpr auto what_runs = crui::group(
  {
    .hidden = crui::bind(nothing_runs),
    .size   = {crui::size_content, crui::size_content},
    .style  = crui::look<"tile-row">,
  },
  running<screen::media, no_song, song_played>(
    crui::icon<"music-notes">({.hidden = crui::bind(song_rests), .style = lit}),
    crui::icon<"pause">({.hidden = crui::bind(song_plays), .style = lit})
  ),
  running<screen::timer, no_timer, timer_left>(crui::icon<"hourglass">({.style = lit})),
  running<screen::stopwatch, no_stopwatch, stopwatch_ran>(crui::icon<"timer">({.style = lit}))
);
//! [face-running]

// A turn of the bezel on the face is the volume at once, and shows its ring.
void face_turned(crui::counter turns) {
  turn_volume(turns);
  side = beside::volume;
}

constexpr auto face = crui::group(
  {
    .scroll_dir = "none",
    .style      = crui::look<"page">,
    .on_swiped  = &swiped,
    .on_turned  = &face_turned,
  },
  crui::arc({
    .id        = "activity",
    .bg_angles = {0 * crui::deg, 360 * crui::deg},
    .clickable = false,
    .range     = {0, ring_full},
    .rotation  = 270 * crui::deg,
    .value     = crui::bind(activity),
    .style     = crui::look<"ring"> | crui::style({.arc_rounded = false}) |
             crui::on("indicator", {.arc_rounded = false}),
  }),
  crui::group(
    {.style = crui::look<"safe">},
    crui::label({.text = crui::bind(date), .style = crui::look<"muted"> | label_text}),
    crui::label({.id = "time", .text = crui::bind(clock), .style = reading_text}),
    crui::group(
      {
        .hidden = crui::bind(something_runs),
        .size   = {100 * pct, crui::size_content},
        .style  = crui::look<"complications">,
      },
      complication(
        crui::label(
          {.hidden = crui::bind(no_steps), .text = crui::bind(steps, "{}"), .style = numeral_text}
        ),
        crui::label({.hidden = crui::bind(steps_known), .text = "--", .style = numeral_text}),
        crui::label({.text = "STEPS", .style = crui::look<"muted"> | label_text})
      ),
      sky,
      complication(
        crui::label(
          {.hidden = crui::bind(no_battery),
           .text   = crui::bind(battery, "{}%"),
           .style  = numeral_text}
        ),
        crui::label({.hidden = crui::bind(battery_known), .text = "--", .style = numeral_text}),
        crui::label({.text = crui::bind(battery_word), .style = crui::look<"muted"> | label_text})
      )
    ),
    what_runs
  )
);
//! [face]

}  // namespace

constinit const crui::page face_page = crui::page_of<face>;

void set_steps(std::optional<int> today) {
  steps       = crui::counter{today.value_or(0)};
  steps_known = today.has_value();
}

void set_battery(std::optional<battery_told> told) {
  const battery_told now = told.value_or(battery_told{.percent = 0, .charging = false});
  battery                = crui::counter{now.percent};
  charging               = now.charging;
  battery_known          = told.has_value();
}

// sample: begin
void set_sample_day() {
  clock = "10:09";
  date  = "THU 10 DEC";
  set_steps(6420);
  set_battery(battery_told{.percent = 82, .charging = false});
}
// sample: end

}  // namespace watch
