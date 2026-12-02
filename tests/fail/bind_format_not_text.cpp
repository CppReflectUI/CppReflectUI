#include <crui/crui.hpp>
#include <mp-units/systems/si.h>
using namespace mp_units::si::unit_symbols;
constinit crui::state n{0 * km / h};
constexpr auto ui = crui::arc({.value = crui::bind(n, "{}")});
