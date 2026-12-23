// Pictures from PNG files, decoded by the compiler. docs/images.md walks through this file.
//
//   images    writes images.png

#include <crui/image.hpp>
#include <crui/crui.hpp>
#include <crui/png.hpp>

using namespace crui::units;

namespace {

//! [files]
constexpr unsigned char sky_png[] = {
#embed "sky.png"
};
constexpr unsigned char sun_png[] = {
#embed "sun.png"
};

constexpr auto sky =
  crui::image_file<sky_png>;  // every pixel opaque: stored as the display's own pixels
constexpr auto sun =
  crui::image_file<sun_png>;  // see-through around the sun: stored with an alpha plane
//! [files]

//! [tree]
constexpr auto ui = crui::box(
  {.size = {320 * px, 240 * px}}, crui::image({.align = "center", .src = sky}),
  crui::image({.align = "center", .src = sun}),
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
  return crui::write_png(display.screen(), "images.png") ? 0 : 2;
}
