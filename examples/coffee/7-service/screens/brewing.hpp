#pragma once

// The page that brews the cup, with a ring that fills and a hold that cancels.
// Its file defines it, and the shell shows it. The seconds left and the stage are for main's
// checks.

#include <crui/crui.hpp>
#include <crui/shown.hpp>

#include <mp-units/systems/si.h>

namespace coffee {

extern const crui::page brewing_page;

using seconds = decltype(1 * mp_units::si::unit_symbols::s);

// The seconds the brewing has still to go.
extern constinit crui::state<seconds> left;

// Whether the machine is extracting, the stage of the mock-up's brewing picture.
bool extracting();

}  // namespace coffee
