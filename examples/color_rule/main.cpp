// One picture in the colours of its file and in those a rule makes of them. docs/images.md walks through
// this file.
//
//   color_rule    writes color_rule.png

#include <crui/color_rule.hpp>
#include <crui/crui.hpp>
#include <crui/image.hpp>
#include <crui/png.hpp>

using namespace crui::units;

namespace {

//! [rule]
// An invented town, with a palette of seven colours.
constexpr unsigned char town_png[] = {
#embed "town.png"
};

constexpr auto by_day   = crui::image_file<town_png>;
constexpr auto by_night = crui::image_file<town_png, crui::lightness_inverted>;
//! [rule]

constexpr auto caption = crui::contrast_unchecked<"the captions are below the pictures">;

constexpr auto ui = crui::box(
  {.size = {320 * px, 240 * px}},
  crui::image({.align = "center", .src = by_day, .x = -72 * px, .y = -12 * px}),
  crui::image({.align = "center", .src = by_night, .x = 72 * px, .y = -12 * px}),
  crui::label(
    {.align = "center", .text = "As in the file", .x = -72 * px, .y = 64 * px, .style = caption}
  ),
  crui::label(
    {.align = "center", .text = "Lightness inverted", .x = 72 * px, .y = 64 * px, .style = caption}
  )
);

constinit crui::frame<320, 240> frame;

}  // namespace

int main() {
  crui::application app;
  crui::display display{app, frame};
  auto root = crui::mount<ui>(display.screen());
  if (!root) return 1;
  return crui::write_png(display.screen(), "color_rule.png") ? 0 : 2;
}
