#include <lv/lv.hpp>

// The same property named second and third: every pair is compared, not only the first name with the rest.
void f(lv::view<"arc"> arc) { arc.set<"range", "value", "value">({0, 100}, 10, 20); }
