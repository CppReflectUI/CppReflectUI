#include <crui/crui.hpp>

// A value of the wrong type for its name: a text for a number.
void f(crui::view<"arc"> arc) { arc.set<"value", "range">("ten", {0, 100}); }
