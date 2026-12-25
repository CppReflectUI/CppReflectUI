#include "widgets.hpp"

namespace {

using namespace widgets;

// A short text, a longer one, and one with two lines.
constexpr auto ui = crui::group(
  {.flex_flow = "column", .style = centered | crui::style({.pad_row = tok.gap.lg})},
  crui::checkbox({.text = "Enable", .style = original_sizes}),
  crui::checkbox({.text = "Send anonymous usage data", .style = original_sizes}),
  crui::checkbox({.text = "I agree to the terms\nand the privacy policy", .style = original_sizes})
);

}  // namespace

void widgets::checkbox_text(crui::obj screen) { crui::place<ui>(screen); }
