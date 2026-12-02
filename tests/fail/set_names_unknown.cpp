#include <crui/crui.hpp>

// A name the widget has no property of.
void f(crui::view<"arc"> arc) { arc.set<"vlaue", "range">(10, {0, 100}); }
