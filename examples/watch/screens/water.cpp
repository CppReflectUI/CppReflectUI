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
constexpr crui::counter most{12};
constinit crui::state glasses{crui::counter{0}};

void drink(crui::counter by) {
  glasses.update([&](crui::counter n) {
    const int to = n.value + by.value;
    return crui::counter{to < 0 ? 0 : to > most.value ? most.value : to};
  });
}

constexpr auto water = crui::group(
  {
    .scroll_dir = "none",
    .style      = crui::look<"page">,
    .on_swiped  = &swiped_down,
    .on_turned  = &drink,
  },
  crui::arc({
    .bg_angles = {0 * crui::deg, 360 * crui::deg},
    .clickable = false,
    .range     = {0, goal.value},
    .rotation  = 270 * crui::deg,
    .value     = crui::bind(glasses),
    .style     = crui::look<"ring"> | crui::style({.arc_rounded = false}) |
             crui::on("indicator", {.arc_rounded = false}),
  }),
  now,
  crui::group(
    {.style = crui::look<"safe">},
    crui::label({.text = "GLASSES OF 8", .style = crui::look<"muted"> | label_text}),
    crui::label({.text = crui::bind(glasses, "{}"), .style = reading_text}),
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

int glasses_drunk() { return glasses.get().value; }

}  // namespace watch
