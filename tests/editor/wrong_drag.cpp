// A drag that names no state is marked where it is written, with the message of the real header.
// Read by Clang with the editor stubs only (the test editor_wrong_drag).
#include <crui/crui.hpp>
#include <crui/gesture.hpp>

crui::state<crui::scale> zoom{crui::scale{256}};
crui::state<crui::length> pan{crui::length::px(0)};

void use(crui::obj grid) {
  // expected-error@+1 {{crui: two fingers size a state of crui::scale: crui::state<crui::scale> zoom{crui::scale{256}}, and crui::with_pinch(zoom, crui::scale{128}, crui::scale{1024}). 256 is the thing's own size.}}
  crui::with_pinch(pan, crui::length::px(0), crui::length::px(9));
  // expected-error@+1 {{crui: two fingers turn a state of crui::angle or of crui::decidegrees: crui::state<crui::angle> heading{0 * crui::deg}, and crui::with_twist(heading).}}
  crui::with_twist(zoom);
  // expected-error@+1 {{crui: crui::dragged names the states that follow the finger: crui::dragged(widget, {.x = crui::against_finger(pan, first, last)}), with .y for the other direction.}}
  crui::dragged(grid);
}
