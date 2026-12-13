// A drag that names no state is marked where it is written, with the message of the real header.
// Read by Clang with the editor stubs only (the test editor_wrong_drag).
#include <crui/crui.hpp>
#include <crui/gesture.hpp>

void use(crui::obj grid) {
  // expected-error@+1 {{crui: crui::dragged names the states that follow the finger: crui::dragged(widget, {.x = crui::against_finger(pan, first, last)}), with .y for the other direction.}}
  crui::dragged(grid);
}
