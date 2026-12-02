// A screen of one label, mounted: what the first widget of a program costs the compiler.
#include <crui/crui.hpp>

constexpr auto ui = crui::label({.text = "Hello"});

constinit crui::frame<320, 240> frame;

int main() {
  crui::application app;
  crui::display display{app, frame};
  auto root = crui::mount<ui>(display.screen());
  return root ? 0 : 1;
}
