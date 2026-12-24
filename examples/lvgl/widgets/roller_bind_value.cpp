#include "widgets.hpp"

namespace {

using namespace widgets;
using namespace crui::units;

// The day that the roller shows. The button writes it, and so does the roller. The C
// example binds the roller to an integer subject and writes the place of Wednesday.
enum class day { Mon, Tue, Wed, Thu, Fri, Sat, Sun };
constinit crui::state<day> shown{day::Mon};

void jump_to_wednesday() { shown = day::Wed; }

constexpr auto ui = crui::group(
  {.flex_flow = "column", .style = centered | crui::style({.pad_row = tok.gap.lg})},
  crui::roller({
    .options           = {crui::options_of<day>, "normal"},
    .selected          = crui::bind(shown),
    .visible_row_count = 3,
    .width             = 160 * px,
  }),
  crui::button(
    {.style = original_sizes, .on_clicked = &jump_to_wednesday},
    crui::label({.align = "center", .text = "Jump to Wed"})
  )
);

}  // namespace

void widgets::roller_bind_value(crui::obj screen) { crui::place<ui>(screen); }
