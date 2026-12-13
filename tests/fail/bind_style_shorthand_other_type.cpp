// A shorthand of two values follows no state: its long forms hold a length each, and a watcher
// makes one value from the state's number.
#include <crui/crui.hpp>

constinit crui::state side{crui::counter{40}};
constexpr auto ui = crui::button({.style = crui::style({.size = crui::bind(side)})});

constinit crui::frame<64, 64> frame;

int main() {
  crui::application app;
  crui::display display{app, frame};
  auto root = crui::mount<ui>(display.screen());
}
