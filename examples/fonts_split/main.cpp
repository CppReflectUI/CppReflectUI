// The screen of examples/fonts, with each font drawn in a file of its own. docs/fonts.md walks
// through these files.
//
//   fonts_split    writes fonts_split.png

#include <crui/crui.hpp>
#include <crui/png.hpp>

#include "design.hpp"

using namespace crui::units;

namespace {

//! [tree]
constexpr auto ui = crui::column(
  {.flex_align = {"center", "center", "center"}, .size = {320 * px, 240 * px}},
  crui::label({
    .text  = "Wake up",
    .style = {.text_font = crui::font_of<"text.title">},
  }),
  crui::label({
    .text  = "06:45",
    .style = {.text_font = crui::font_of<"text.numeral">},
  }),
  crui::label({
    .text  = "Tomorrow, in 7 hours",
    .style = {.text_font = crui::font_of<"text.label">},
  })
);
//! [tree]

constinit crui::frame<320, 240> frame;

}  // namespace

int main() {
  crui::application app;
  crui::display display{app, frame};
  auto root = crui::mount<ui>(display.screen());
  if (!root) return 1;
  return crui::write_png(display.screen(), "fonts_split.png") ? 0 : 2;
}
