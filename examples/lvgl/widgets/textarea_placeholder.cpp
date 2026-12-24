#include "widgets.hpp"

namespace {

using namespace widgets;
using namespace crui::units;

// An empty field shows its hint; a field with a text hides it.
constexpr auto ui = crui::group(
  {.flex_flow = "column",
   .style     = crui::style({
         .flex_cross_place = "center",
         .flex_main_place  = "center",
         .flex_track_place = "center",
         .pad_row          = tok.gap.lg,
   })},
  crui::textarea({
    .one_line         = true,
    .placeholder_text = "Search...",
    .width            = 60 * pct,
    .style            = original_colors | original_sizes,
  }),
  crui::textarea({
    .one_line         = true,
    .placeholder_text = "Search\xE2\x80\xA6",
    .text             = "Hello world!",
    .width            = 60 * pct,
    .style            = original_colors | original_sizes,
  })
);

}  // namespace

void widgets::textarea_placeholder(crui::obj screen) { crui::place<ui>(screen); }
