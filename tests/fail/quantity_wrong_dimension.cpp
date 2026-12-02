#include <crui/crui.hpp>
#include <mp-units/systems/si.h>
using namespace mp_units::si::unit_symbols;
constinit crui::state speed{0 * km / h};
void f() { speed = 3 * m; }
