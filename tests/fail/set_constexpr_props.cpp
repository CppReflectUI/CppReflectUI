#include <crui/crui.hpp>

// A constexpr crui::props is no exception: set() takes its properties written in place. A factory
// still takes one (crui::arc(full)).
constexpr crui::props<"arc"> full{.value = 1};
void f(crui::view<"arc"> arc) { arc.set(full); }
