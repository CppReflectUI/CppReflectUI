// The screen of examples/images, with each picture decoded in a file of its own. docs/images.md walks
// through these files.
//
//   images_split    writes images_split.png

#include <lv/image.hpp>
#include <lv/lv.hpp>
#include <lv/png.hpp>

using namespace lv::units;

namespace {

//! [tree]
constexpr auto ui = lv::box(
  {.size = {320 * px, 240 * px}}, lv::image({.align = "center", .src = lv::image_of<"sky">}),
  lv::image({.align = "center", .src = lv::image_of<"sun">}),
  lv::label({.align = "bottom_mid", .text = "Two pictures, no decoder on the device"})
);
//! [tree]

constinit lv::frame<320, 240> frame;

}  // namespace

int main() {
  lv::application app;
  lv::display display{app, frame};
  auto root = lv::mount<ui>(display.screen());
  if (!root) return 1;
  return lv::write_png(display.screen(), "images_split.png") ? 0 : 2;
}
