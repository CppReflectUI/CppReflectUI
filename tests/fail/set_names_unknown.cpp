#include <lv/lv.hpp>

// A name the widget has no property of.
void f(lv::view<"arc"> arc) { arc.set<"vlaue", "range">(10, {0, 100}); }
