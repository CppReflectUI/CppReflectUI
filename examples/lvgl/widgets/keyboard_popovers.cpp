#include "widgets.hpp"

namespace {

using namespace widgets;
using namespace crui::units;

// A keyboard whose keys show a magnified copy above the finger while they are held.
constexpr auto ui = crui::group(
  crui::textarea({
    .align            = "top_mid",
    .one_line         = true,
    .placeholder_text = "Press and hold a key",
    .width            = 90 * pct,
    .y                = 10 * px,
    .style            = original_colors | original_sizes,
  }),
  crui::widget<"keyboard">({
    .align    = "bottom_mid",
    .mode     = "text_lower",
    .popovers = true,
    .size     = {100 * pct, 60 * pct},
  })
);

}  // namespace

void widgets::keyboard_popovers(crui::obj screen) { crui::place<ui>(screen); }
