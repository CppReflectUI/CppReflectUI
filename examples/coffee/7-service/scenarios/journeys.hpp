#pragma once

// The journeys of the machine's scenarios, one function each.

#include "user.hpp"

#include <crui/crui.hpp>
#include <crui/scenario.hpp>

namespace coffee {

crui::task<> choose_a_drink(crui::scenario& s, stage user);
crui::task<> set_the_cup(crui::scenario& s, stage user);
crui::task<> meet_the_limits(crui::scenario& s, stage user);
crui::task<> brew_a_cup(crui::scenario& s, stage user);
crui::task<> stop_a_brewing(crui::scenario& s, stage user);
crui::task<> swipe_while_it_brews(crui::scenario& s, stage user);
crui::task<> open_the_service_page(crui::scenario& s, stage user);
crui::task<> turn_the_screen_dark(crui::scenario& s, stage user);

}  // namespace coffee
