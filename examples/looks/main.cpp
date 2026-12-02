// The screen of examples/looks/screen.hpp, drawn. docs/looks.md walks through it.
//
//   looks    writes looks.png

#include "screen.hpp"

#include <crui/png.hpp>

namespace {
constinit crui::frame<320, 240> frame;
}

int main() {
  crui::application app;
  crui::display display{app, frame};
  auto root = crui::mount<looks::ui>(display.screen());
  return root && crui::write_png(display.screen(), "looks.png") ? 0 : 1;
}
