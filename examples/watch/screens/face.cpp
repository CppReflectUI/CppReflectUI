// The watch face: the time, the date, three complications, and the day's activity as the ring.

#include "pages.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../state.hpp"

#include <crui/crui.hpp>
#include <crui/look.hpp>
#include <crui/shown.hpp>

namespace watch {
namespace {

using namespace crui::units;

//! [face]
// What the face shows. The platform's clock and sensors write them; here they stand still.
constinit crui::state<const char*> date{"THU 10 DEC"};
constinit crui::state steps{crui::counter{6420}};
constinit crui::state pulse{crui::counter{64}};
constinit crui::state battery{crui::counter{82}};

// The day's activity, in hundredths of the goal: the ring.
constexpr int ring_full = 100;
constinit crui::state activity{crui::counter{64}};

// A complication: a value, and what it is.
constexpr auto complication(crui::tree_node auto value, const char* what) {
  return crui::group(
    {.size = {crui::size_content, crui::size_content}, .style = crui::look<"complication">},
    value,
    crui::label({.text = what, .style = crui::look<"muted"> | label_text})
  );
}

// A turn of the bezel on the face goes to the next screen, or to the one before.
void face_turned(crui::counter turns) { go_on(turns.value > 0 ? 1 : -1); }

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
      {.size = {100 * pct, crui::size_content}, .style = crui::look<"complications">},
      complication(crui::label({.text = crui::bind(steps, "{}"), .style = numeral_text}), "STEPS"),
      complication(crui::label({.text = crui::bind(pulse, "{}"), .style = numeral_text}), "BPM"),
      complication(
        crui::label({.text = crui::bind(battery, "{}%"), .style = numeral_text}), "BATTERY"
      )
    )
  )
);
//! [face]

}  // namespace

constinit const crui::page face_page = crui::page_of<face>;

}  // namespace watch
