#include "widgets.hpp"

namespace {

using namespace widgets;

// The corners of the line. The widget keeps a pointer to them, not a copy.
constexpr lv_point_precise_t path[] = {{5, 5}, {70, 70}, {120, 10}, {180, 60}, {240, 10}};  // C API

// A wide blue line with round ends, in the middle of the screen.
constexpr auto ui = crui::widget<"line">({
  .align  = "center",
  .points = {path, 5},
  .style = {
    .line_color   = tok.line.color,
    .line_rounded = true,
    .line_width   = tok.line.width,
  },
});

}  // namespace

void widgets::line_points(crui::obj screen) { crui::place<ui>(screen); }
