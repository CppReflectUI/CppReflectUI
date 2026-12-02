// A screen of ten widget kinds, mounted: what each further kind costs the compiler.
#include <crui/crui.hpp>

constexpr auto ui = crui::column({})[
    crui::label({.text = "Hello"}),
    crui::button({})[crui::label({.text = "Go"})],
    crui::arc({.range = {0, 100}}),
    crui::slider({.range = {0, 100}}),
    crui::bar({.range = {0, 100}}),
    crui::toggle({}),
    crui::checkbox({.text = "Yes"}),
    crui::roller({}),
    crui::spinner({}),
    crui::textarea({})];

constinit crui::frame<320, 240> frame;

int main() {
  crui::application app;
  crui::display display{app, frame};
  auto root = crui::mount<ui>(display.screen());
  return root ? 0 : 1;
}
