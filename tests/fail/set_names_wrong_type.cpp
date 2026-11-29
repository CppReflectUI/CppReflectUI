#include <lv/lv.hpp>

// A value of the wrong type for its name: a text for a number.
void f(lv::view<"arc"> arc) { arc.set<"value", "range">("ten", {0, 100}); }
