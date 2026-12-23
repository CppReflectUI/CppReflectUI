// A picture whose pixels the program writes while it runs. docs/images.md walks through this file.
//
//   pixels    writes pixels.png

#include <crui/crui.hpp>
#include <crui/pixels.hpp>
#include <crui/png.hpp>

using namespace crui::units;

namespace {

//! [picture]
constexpr int wide = 240;
constexpr int high = 96;

constinit crui::pixel_room<wide, high> room;  // the bytes, all zeros until they are written
constinit crui::pixels chart{room};           // the picture over them
//! [picture]

//! [tree]
constexpr auto ui = crui::box(
  {.size = {320 * px, 240 * px}}, crui::image({.align = "center", .src = crui::bind(chart)}),
  crui::label({
    .align = "bottom_mid",
    .text  = "Drawn by the program, pixel by pixel",
    .style = crui::contrast_unchecked<"the text is below the picture">,
  })
);
//! [tree]

//! [draw]
constexpr auto ground = crui::rgb(0x10202c);
constexpr auto grid   = crui::rgb(0x2c4858);
constexpr auto trace  = crui::rgb(0xffb000);

constexpr int grid_every = 24;  // pixels between two lines of the grid
constexpr int teeth      = 4;   // of the saw the trace follows
constexpr int margin     = 8;   // the trace stays this far from the upper and the lower edge

// How high the trace is at `x`: a saw that rises and falls.
constexpr int trace_at(int x) {
  const int tooth = wide / teeth, swing = high - 2 * margin;
  const int along = x % tooth;
  const int up    = along < tooth / 2 ? along : tooth - along;
  return high - margin - up * swing / (tooth / 2);
}

void draw() {
  chart.fill(ground);
  for (int y = 0; y < high; ++y)
    for (int x = 0; x < wide; ++x)
      if (x % grid_every == 0 || y % grid_every == 0) chart.put(x, y, grid);
  for (int x = 0; x < wide; ++x) chart.put(x, trace_at(x), trace);
  chart.changed();  // the image draws again
}
//! [draw]

constinit crui::frame<320, 240> frame;

}  // namespace

int main() {
  crui::application app;
  crui::display display{app, frame};
  auto root = crui::mount<ui>(display.screen());
  if (!root) return 1;
  draw();
  return crui::write_png(display.screen(), "pixels.png") ? 0 : 2;
}
