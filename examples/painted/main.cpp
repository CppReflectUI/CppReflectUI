// A sheet the program paints: a tile laid over and over, turned and sized as LVGL draws it, with a label on
// top. docs/images.md walks through this file.
//
//   painted    writes painted.png

#include <crui/crui.hpp>
#include <crui/painted.hpp>
#include <crui/png.hpp>

using namespace crui::units;

namespace {

//! [tile]
constexpr int side  = 64;  // pixels of a side of the tile
constexpr int road  = 6;   // the width of the two roads that cross it
constexpr auto land = crui::rgb(0x10202c);
constexpr auto lane = crui::rgb(0xffb000);

constinit crui::pixel_room<side, side> room;
constinit crui::pixels tile{room};

void draw_the_tile() {
  tile.fill(land);
  for (int y = 0; y < side; ++y)
    for (int x = 0; x < side; ++x)
      if (x < road || y < road) tile.put(x, y, lane);
}
//! [tile]

//! [paint]
constexpr int wide   = 320;  // the screen
constexpr int high   = 240;
constexpr int across = 3;  // tiles each way from the middle one

// The tiles in rows and columns about the middle of the screen, all turned about it together.
void paint_the_streets(crui::painted_line& line, crui::angle heading, crui::scale zoom) {
  for (int row = -across; row <= across; ++row)
    for (int column = -across; column <= across; ++column)
      crui::copy_turned(
        line,
        tile,
        {.at    = {wide / 2, high / 2},
         .pivot = {column * side, row * side},
         .scale = zoom,
         .turn  = heading}
      );
}
//! [paint]

//! [tree]
constinit crui::state<crui::angle> heading{30 * deg};
constinit crui::state<crui::scale> zoom{crui::scale{320}};  // a quarter larger than the tile

// The name stands on a plate of the roads' colour, and the sheet fills the screen to its edges.
constexpr auto plate = crui::style(
  {.bg_color   = crui::raw(lane),
   .bg_opa     = crui::raw(crui::opa::cover),
   .pad_all    = crui::raw(8 * px),
   .radius     = crui::raw(8 * px),
   .text_color = crui::raw(land)}
);
constexpr auto sheet = crui::style(
  {.border_width = crui::raw(0 * px), .pad_all = crui::raw(0 * px), .radius = crui::raw(0 * px)}
);

constexpr auto ui = crui::box(
  {.scroll_dir = "none", .size = {wide * px, high * px}, .style = sheet},
  crui::painted(&paint_the_streets, heading, zoom),
  crui::label({.align = "center", .text = "Old Town", .style = plate})
);
//! [tree]

constinit crui::frame<wide, high> frame;

}  // namespace

int main() {
  draw_the_tile();
  crui::application app;
  crui::display display{app, frame};
  auto root = crui::mount<ui>(display.screen());
  if (!root) return 1;
  return crui::write_png(display.screen(), "painted.png") ? 0 : 2;
}
