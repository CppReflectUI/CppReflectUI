// Breathing: a ring that fills as the wearer breathes in and empties as they breathe out, for as
// long as the screen is open, and a count of the breaths.
#include "now.hpp"
#include "pages.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../state.hpp"

#include <crui/animate.hpp>
#include <crui/computed.hpp>
#include <crui/crui.hpp>
#include <crui/look.hpp>
#include <crui/shown.hpp>
#include <crui/task.hpp>

namespace watch {
namespace {

using namespace crui::units;

//! [breath]
constexpr crui::counter full{100};
constinit crui::state air{crui::counter{0}};  // how full the ring is, in percent
constinit crui::state breathing_in{true};
constinit crui::state breaths{crui::counter{0}};
constinit crui::computed what{
  [](bool in) { return in ? "BREATHE IN" : "BREATHE OUT"; }, breathing_in
};

// One breath after another. The task belongs to the ring: it ends when the page goes.
crui::task<> breathe() {
  for (;;) {
    breathing_in = true;
    co_await crui::animate(air, full, *tok.duration.breath, crui::ease::in_out);
    breathing_in = false;
    co_await crui::animate(air, crui::counter{0}, *tok.duration.breath, crui::ease::in_out);
    breaths.update([](crui::counter n) { return crui::counter{n.value + 1}; });
  }
}

constexpr auto breath = crui::group(
  {.scroll_dir = "none", .style = crui::look<"page">, .on_swiped = &swiped_down},
  crui::arc({
    .id        = "ring",
    .bg_angles = {0 * crui::deg, 360 * crui::deg},
    .clickable = false,
    .range     = {0, full.value},
    .rotation  = 270 * crui::deg,
    .value     = crui::bind(air),
    .style     = crui::look<"ring"> | crui::style({.arc_rounded = false}) |
             crui::on("indicator", {.arc_rounded = false}),
  }),
  now,
  crui::group(
    {.style = crui::look<"safe">},
    crui::label({.text = crui::bind(what), .style = crui::look<"muted"> | label_text}),
    crui::label({.text = crui::bind(breaths, "{}"), .style = reading_text}),
    crui::label({.text = "BREATHS", .style = crui::look<"muted"> | label_text})
  )
);
//! [breath]

// The count starts anew each time the screen is opened.
void begin(crui::held<breath> page) {
  air             = crui::counter{0};
  breaths         = crui::counter{0};
  const auto ring = page->get<"ring">();
  crui::spawn(breathe(), ring);
}

}  // namespace

constinit const crui::page breath_page = crui::page_of<breath, {.on_shown = &begin}>;

int breaths_taken() { return breaths.get().value; }

}  // namespace watch
