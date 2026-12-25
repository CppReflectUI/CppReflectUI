#include "widgets.hpp"

namespace {

using namespace widgets;
using namespace crui::units;

// The fruit that is chosen. The dropdown lists the enumerators, and the dropdown and the
// label follow the state, which the dropdown and the button write. The C example binds
// the dropdown to an integer subject.
//! [enum]
enum class fruit { Apple, Banana, Cherry, Date, Elderberry };
constinit crui::state<fruit> chosen{fruit::Apple};
//! [enum]

void pick_cherry() { chosen = fruit::Cherry; }

constexpr auto ui = crui::group(
  {.flex_flow = "column", .style = centered | crui::style({.pad_row = tok.gap.lg})},
  crui::label({.text = crui::bind(chosen, "Selected option: {}")}),
  //! [bound]
  crui::dropdown({
    .options  = crui::options_of<fruit>,
    .selected = crui::bind(chosen),
    .width    = 160 * px,
    .style    = original_sizes,
  }),
  //! [bound]
  crui::button(
    {.style = original_sizes, .on_clicked = &pick_cherry},
    crui::label({.align = "center", .text = "Pick Cherry"})
  )
);

}  // namespace

void widgets::dropdown_bind_value(crui::obj screen) { crui::place<ui>(screen); }
