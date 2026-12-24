// Water: the glasses drunk today, against a goal of eight. The bezel and the two squares count.
#include "now.hpp"
#include "pages.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../state.hpp"

#include <crui/crui.hpp>
#include <crui/icons.hpp>
#include <crui/look.hpp>
#include <crui/shown.hpp>

namespace watch {
namespace {

using namespace crui::units;

//! [water]
constexpr crui::counter goal{8};

void drink(crui::counter by) {
  kept.glasses.update([&](crui::counter n) {
    const int to = n.value + by.value;
    return crui::counter{to < 0 ? 0 : to > most_glasses.value ? most_glasses.value : to};
  });
}

constexpr auto water = crui::group(
  {
    .scroll_dir = "none",
    .style      = crui::look<"page">,
    .on_swiped  = &not_a_tap,
    .on_turned  = &drink,
  },
  crui::arc({
    .bg_angles = {0 * crui::deg, 360 * crui::deg},
    .clickable = false,
    .range     = {0, goal.value},
    .rotation  = 270 * crui::deg,
    .value     = crui::bind(kept.glasses),
    .style     = crui::look<"ring"> | crui::style({.arc_rounded = false}) |
             crui::on("indicator", {.arc_rounded = false}),
  }),
  now,
  crui::group(
    {.style = crui::look<"safe">},
    crui::label({.text = "GLASSES OF 8", .style = crui::look<"muted"> | label_text}),
    crui::label({.text = crui::bind(kept.glasses, "{}"), .style = reading_text}),
    crui::group(
      {.size = {crui::size_content, crui::size_content}, .style = crui::look<"buttons">},
      crui::button(
        {.style = crui::look<"square">, .on_clicked = [] { drink(crui::counter{-1}); }},
        crui::icon<"minus">({.style = control_icons})
      ),
      crui::button(
        {.style = crui::look<"square-fill">, .on_clicked = [] { drink(crui::counter{1}); }},
        crui::icon<"plus">({.style = control_icons})
      )
    )
  )
);
//! [water]

}  // namespace

constinit const crui::page water_page = crui::page_of<water>;

int glasses_drunk() { return kept.glasses.get().value; }

// The day comes from a phone or a time server: one that no calendar has is not taken. What was drunk before the
// watch knew any day counts for the first one it is told.
void set_day(std::chrono::sys_days today) {
  const auto number = today.time_since_epoch().count();
  if (number < 1 || number > last_day || number == kept.glasses_day.get().value) return;
  if (kept.glasses_day.get().value != 0) kept.glasses = crui::counter{0};
  kept.glasses_day = crui::counter{static_cast<int>(number)};
}

}  // namespace watch
