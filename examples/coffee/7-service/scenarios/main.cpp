// The runner of the machine's scenarios on the desk (docs/scenarios.md). One run is one scenario,
// because the machine keeps what the user chose.
//
//   coffee_7_scenarios --features                          prints features.json
//   coffee_7_scenarios [--screenshots <directory>] <name>  runs one scenario

#include "features.hpp"

#include "../state.hpp"

#include <crui/crui.hpp>
#include <crui/features_json.hpp>
#include <crui/png.hpp>
#include <crui/pointer.hpp>
#include <crui/signal.hpp>

#include <array>
#include <cstddef>
#include <cstdio>
#include <string_view>

namespace {

constinit crui::frame<coffee::width, coffee::height> frame;

// Where the pictures go: the screenshot function is given no context.
const char* pictures = nullptr;

constexpr std::size_t longest_path = 1024;

// Enough steps of the application for the longest journey: 100 seconds.
constexpr int most_steps = 10000;

void say(std::string_view line) {
  std::printf("%.*s\n", static_cast<int>(line.size()), line.data());
}

void take_a_picture(std::string_view name, int picture) {
  std::array<char, longest_path> path{};
  std::snprintf(
    path.data(),
    path.size(),
    "%s/%.*s-%d.png",
    pictures,
    static_cast<int>(name.size()),
    name.data(),
    picture
  );
  if (!crui::write_png(frame, path.data())) say("MEASURE picture_lost 1 pictures");
}

// Builds the machine and runs one journey on it.
int run(const auto& journey) {
  crui::application app;
  crui::display display{app, frame, crui::signal::day};
  display.follow(coffee::mode, {crui::signal::day, crui::signal::dark});
  if (!coffee::start(display.screen())) return 1;
  crui::pointer finger{display};
  crui::scenario s{
    journey.title,
    &say,
    {.name = journey.name, .screenshot = pictures != nullptr ? &take_a_picture : nullptr}
  };
  // The scenario belongs to the whole program, which ends with it.
  if (!crui::spawn(journey.run(s, coffee::stage{.display = display, .finger = finger}))) return 1;
  if (!crui::play(app, s, coffee::tick, most_steps)) return 1;
  return s.succeeded() ? 0 : 1;
}

int run_named(std::string_view name) {
  for (const auto& journey : crui::traced_journeys<coffee::journeys>)
    if (name == journey.name) return run(journey);
  std::printf("no scenario %.*s\n", static_cast<int>(name.size()), name.data());
  return 1;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc == 2 && std::string_view{argv[1]} == "--features") {
    std::fputs(crui::features_json<coffee::features, coffee::journeys>().c_str(), stdout);
    return 0;
  }
  if (argc == 4 && std::string_view{argv[1]} == "--screenshots") {
    pictures = argv[2];
    return run_named(argv[3]);
  }
  if (argc == 2) return run_named(argv[1]);
  std::puts("usage: coffee_7_scenarios --features | [--screenshots <directory>] <name>");
  return 1;
}
