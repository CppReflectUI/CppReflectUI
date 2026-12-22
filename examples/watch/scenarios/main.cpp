// The watch's scenarios on a host: the clock is moved in steps, so a run is the same every time. What
// a scenario says goes to the output, where tools/scenario_report.py reads it.
//
//   watch_scenarios <name>...   runs the named scenarios, each on the watch as the one before left it
//   watch_scenarios --listed <name>...   checks that these are all the scenarios there are
//
// One scenario in a process of its own starts from the watch as it starts.

#include "scenarios.hpp"

#include "../messages.hpp"
#include "../town.hpp"

#include <crui/signal.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <span>
#include <string_view>
#include <vector>

namespace {

using namespace watch::scenarios;

constinit crui::frame<watch::across, watch::across> frame;

// One step of the clock, and the steps after which a scenario that has not ended is given up.
constexpr crui::duration tick = 10 * ms;
constexpr int most_steps      = 20000;
// Past the longest sleep a task of the watch takes on its own (a menu's three seconds), so that a
// scenario leaves no task asleep when the program ends.
constexpr int settling_steps = 500;

void say(std::string_view line) {
  std::printf("%.*s\n", static_cast<int>(line.size()), line.data());
}

std::vector<entry> every_scenario() {
  std::vector<entry> all;
  for (const std::span<const entry> journey :
       {face_scenarios(),
        launcher_scenarios(),
        launcher_finger_scenarios(),
        map_scenarios(),
        map_finger_scenarios(),
        route_scenarios(),
        message_scenarios()})
    all.insert(all.end(), journey.begin(), journey.end());
  return all;
}

// Whether `names` are the names of all the scenarios, in any order.
int check_the_list(std::span<const char* const> names) {
  const auto all = every_scenario();
  int missing    = 0;
  for (const entry& one : all)
    if (std::ranges::find(names, one.name, [](const char* n) { return std::string_view{n}; }) ==
        names.end()) {
      std::printf(
        "no test runs the scenario %.*s\n", static_cast<int>(one.name.size()), one.name.data()
      );
      ++missing;
    }
  return missing == 0 && names.size() == all.size() ? 0 : 1;
}

int run(stage on, std::span<const char* const> names) {
  const auto all = every_scenario();
  int failed     = 0;
  for (const std::string_view name : names) {
    const auto one = std::ranges::find(all, name, &entry::name);
    if (one == all.end()) return 2;
    crui::scenario s{one->title, &say};
    if (!crui::spawn(one->run(s, on))) return 3;  // belongs to the whole program: it ends itself
    crui::play(on.app, s, tick, most_steps);
    failed += s.succeeded() ? 0 : 1;
    for (int i = 0; i < settling_steps; ++i) on.app.advance(tick), on.app.step();
  }
  return failed == 0 ? 0 : 1;
}

}  // namespace

int main(int argc, char** argv) {
  const std::span<const char* const> args{argv + 1, static_cast<std::size_t>(argc - 1)};
  if (!args.empty() && std::string_view{args.front()} == "--listed")
    return check_the_list(args.subspan(1));
  crui::application app;
  crui::display display{app, frame, crui::signal::dark};
  crui::encoder knob{display};  // before the widgets: they join its focus order as they are made
  crui::pointer finger{display};
  crui::touch panel{display};  // a second pointer, which knows two fingers
  if (!watch::start(display.screen())) return 4;
  watch::receive_samples();
  for (int i = 0; i < 5; ++i) app.advance(tick), app.step();  // past the first refresh
  return run({app, display, finger, knob, panel, &watch::draw_the_town}, args);
}
