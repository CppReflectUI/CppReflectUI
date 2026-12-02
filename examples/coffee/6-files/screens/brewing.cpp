// The page that brews the cup: a ring that fills over the drink's brew time, the seconds left, the
// stage, and a hold of the ring that cancels.

#include "brewing.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../parts/footer.hpp"
#include "../parts/header.hpp"
#include "../state.hpp"

#include <crui/gesture.hpp>
#include <crui/look.hpp>
#include <crui/crui.hpp>
#include <crui/mode_look.hpp>
#include <crui/shown.hpp>

#include <mp-units/systems/si.h>

#include <string_view>
#include <utility>

namespace coffee {

using namespace crui::units;
using namespace mp_units::si::unit_symbols;

//! [brewing]
// How long each drink brews, in the order of the enum: a value of the program, in seconds.
namespace {

constexpr seconds brew_times[] = {25 * s, 35 * s, 45 * s, 50 * s};

constexpr seconds brew_time(drink d) { return brew_times[std::to_underlying(d)]; }

}  // namespace

constinit crui::state<seconds> left{brew_time(drink::espresso)};

namespace {

// What the machine is doing, by how much of the time has gone: grinding for the first fifth,
// extracting up to nine tenths, then finishing.
constexpr const char* stage_at(seconds gone, seconds total) {
  if (gone * 5 < total) return "GRINDING";
  if (gone * 10 < total * 9) return "EXTRACTING";
  return "FINISHING";
}

constinit crui::computed stage{
  [](drink d, seconds still) { return stage_at(brew_time(d) - still, brew_time(d)); }, chosen, left
};

// The ring counts in hundredths of the brewing.
constexpr int ring_full = 100;

constexpr int filled(seconds gone, seconds total) {
  return gone.numerical_value_in(s) * ring_full / total.numerical_value_in(s);
}

// Each second moves the ring on for a second and counts one down; at the end the cup is ready.
crui::task<> count_down(crui::view<"arc"> ring) {
  const seconds total = brew_time(chosen.get());
  for (left = total; left.get() > 0 * s; left -= 1 * s) {
    const seconds gone = total - left.get();
    co_await crui::animate(
      ring, {.value = {filled(gone, total), filled(gone + 1 * s, total)}}, 1 * sec
    );
  }
  go<screen::enjoy>();
}

// A finger that stays on the ring for a second cancels; one that leaves sooner does not.
crui::task<> hold_to_cancel(crui::view<"obj"> ring) {
  while (!co_await crui::hold(ring, 1 * sec)) {
  }
  go<screen::your_cup>();
}

constexpr auto ring = crui::group(
  {.id = "ring-box", .style = crui::look<"ring-box">},
  crui::arc({
    .id        = "ring",
    .bg_angles = {0 * crui::deg, 360 * crui::deg},
    .clickable = false,
    .range     = {0, ring_full},
    .rotation  = 270 * crui::deg,
    .value     = 0,
    .look      = crui::mode_look<"ring">,
    .style = crui::style({.arc_rounded = false}) | crui::on("indicator", {.arc_rounded = false}),
  }),
  // The middle passes a press on to the ring's box, which the hold waits on.
  crui::group(
    {.clickable = false, .style = crui::look<"ring-centre">},
    crui::label({.text = crui::bind(left, "{}"), .style = seconds_text}),
    crui::label(
      {.text = "SECONDS LEFT", .look = crui::mode_look<"seconds-label">, .style = overline_text}
    )
  )
);

// A fact of the cup: its name, and its value.
constexpr auto fact(const char* what, const crui::dependency auto& value) {
  return crui::group(
    {.size = {100 * pct, crui::size_content}, .look = crui::mode_look<"fact">},
    crui::label({.text = what, .look = crui::mode_look<"fact-name">, .style = body_text}),
    crui::label({.text = crui::bind(value), .style = fact_text})
  );
}

constexpr auto side = crui::group(
  {.size = {100 * pct, crui::size_content}, .style = crui::look<"side">},
  crui::group(
    {.size = {100 * pct, crui::size_content}, .style = crui::look<"stage">},
    crui::label({.text = "NOW", .look = crui::mode_look<"overline">, .style = overline_text}),
    crui::label({.id = "stage", .text = crui::bind(stage), .style = label_text})
  ),
  crui::group(
    {.size = {100 * pct, crui::size_content}, .style = crui::look<"facts">},
    fact("Drink", drink_name), fact("Strength", strength_name), fact("Size", cup)
  )
);

// The brewing takes no swipe: the page keeps the swipes of what lies in it and does nothing with
// them. Only the hold of the ring, or CANCEL, stops it.
constexpr auto brewing = crui::group(
  {.gesture_bubble = false, .look = crui::mode_look<"page">}, header("BREWING", 3, "3 / 4"),
  crui::group({.style = crui::look<"brew">}, ring, side),
  footer(outline("CANCEL", &go<screen::your_cup>), nothing)
);

}  // namespace

bool extracting() { return std::string_view{stage.get()} == "EXTRACTING"; }

namespace {

// The tasks of the brewing belong to the ring: leaving the page ends them.
void start_brewing(crui::held<brewing> page) {
  crui::spawn(count_down(page->get<"ring">()), page->get<"ring">());
  crui::spawn(hold_to_cancel(page->get<"ring-box">()), page->get<"ring-box">());
}
//! [brewing]

}  // namespace

constinit const crui::page brewing_page = crui::page_of<brewing, {.on_shown = &start_brewing}>;

}  // namespace coffee
