#include <crui/crui.hpp>
#include <mp-units/systems/si.h>
using namespace mp_units::si::unit_symbols;
constinit crui::state n{0 * km / h};
constexpr auto ui = crui::label({.text = crui::bind(n, "%d km/h")});
