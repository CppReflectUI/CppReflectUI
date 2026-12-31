// The runner of the machine's scenarios on the desk (docs/scenarios.md). Its tests run one scenario in a
// process, because the machine keeps what the user chose.
//
//   coffee_7_scenarios --features                          prints features.json
//   coffee_7_scenarios [--screenshots <directory>] <name>  runs the scenario

#include "features.hpp"

#include "../state.hpp"

#include <crui/crui.hpp>
#include <crui/features_json.hpp>
#include <crui/pointer.hpp>
#include <crui/scenario_host.hpp>
#include <crui/signal.hpp>

namespace {

constinit crui::frame<coffee::width, coffee::height> frame;

// Enough steps of the application for the longest journey: 100 seconds.
constexpr int most_steps = 10000;

}  // namespace

//! [host]
int main(int argc, char** argv) {
  crui::scenario_host host{frame, argc, argv, {.frame = coffee::tick, .most_steps = most_steps}};
  if (host.asks_for("--features"))
    return host.print(crui::features_json<coffee::features, coffee::journeys>());
  crui::application app;
  crui::display display{app, frame, crui::signal::day};
  display.follow(coffee::mode, {crui::signal::day, crui::signal::dark});
  if (!coffee::start(display.screen())) return 1;
  crui::pointer finger{display};
  return host.run(
    app,
    crui::traced_journeys<coffee::journeys>,
    coffee::stage{.display = display, .finger = finger}
  );
}
//! [host]
