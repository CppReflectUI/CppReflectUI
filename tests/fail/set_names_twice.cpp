#include <lv/lv.hpp>

// One property named twice.
void f(lv::view<"arc"> arc) { arc.set<"value", "value">(10, 20); }
