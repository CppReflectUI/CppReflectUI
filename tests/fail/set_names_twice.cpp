#include <crui/crui.hpp>

// One property named twice.
void f(crui::view<"arc"> arc) { arc.set<"value", "value">(10, 20); }
