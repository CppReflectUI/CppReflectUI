// The screen of examples/images, with each picture decoded in a file of its own. docs/images.md walks
// through these files.
//
//   images_split    writes images_split.png

#include <crui/image.hpp>
#include <crui/crui.hpp>
#include <crui/png.hpp>

using namespace crui::units;

namespace {

//! [tree]
constexpr auto ui = crui::box(
  {.size = {320 * px, 240 * px}}, crui::image({.align = "center", .src = crui::image_of<"sky">}),
  crui::image({.align = "center", .src = crui::image_of<"sun">}),
  crui::label({
    .align = "bottom_mid",
    .text  = "Two pictures, no decoder on the device",
    .style = crui::contrast_unchecked<"the text is below the pictures">,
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
  return crui::write_png(display.screen(), "images_split.png") ? 0 : 2;
}
