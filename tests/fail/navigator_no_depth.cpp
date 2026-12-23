#include <crui/crui.hpp>
#include <crui/navigator.hpp>

// A strip of no depth would take no gesture.
constexpr auto back = crui::swipe_from("bottom", 0 * crui::px);
