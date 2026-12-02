#include <crui/crui.hpp>

// set() takes its properties written in place; a prepared set of properties is a function.
void f(crui::view<"arc"> arc) {
  crui::props<"arc"> p{.value = 1};
  arc.set(p);
}
