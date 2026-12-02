#include <crui/crui.hpp>
// lv_spinner_set_arc_sweep takes the angle unsigned.
constexpr auto ui = crui::spinner({.arc_sweep = -1 * crui::deg});
