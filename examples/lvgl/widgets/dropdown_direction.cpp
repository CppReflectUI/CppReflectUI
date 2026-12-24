#include "widgets.hpp"

namespace {

using namespace widgets;
using namespace crui::units;

// Four dropdowns, each opening its list in another direction.
constexpr auto ui = crui::group(
  crui::dropdown({
    .align   = "top_mid",
    .options = {"Apple", "Banana", "Orange", "Melon"},
    .y       = 20 * px,
    .style   = original_sizes,
  }),
  crui::dropdown({
    .align   = "bottom_mid",
    .dir     = "top",
    .options = {"Apple", "Banana", "Orange", "Melon"},
    .y       = -20 * px,
    .style   = original_sizes,
  }),
  crui::dropdown({
    .align   = "left_mid",
    .dir     = "right",
    .options = {"Apple", "Banana", "Orange", "Melon"},
    .width   = 80 * px,
    .x       = 20 * px,
    .style   = original_sizes,
  }),
  crui::dropdown({
    .align   = "right_mid",
    .dir     = "left",
    .options = {"Apple", "Banana", "Orange", "Melon"},
    .width   = 80 * px,
    .x       = -20 * px,
    .style   = original_sizes,
  })
);

}  // namespace

void widgets::dropdown_direction(crui::obj screen) { crui::place<ui>(screen); }
