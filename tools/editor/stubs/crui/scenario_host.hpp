#pragma once

// Editor stub of crui/scenario_host.hpp: the program that runs scenarios on a host.

#include "application.hpp"
#include "scenario.hpp"
#include "task.hpp"

#include <concepts>
#include <cstddef>
#include <ranges>
#include <span>
#include <string_view>

namespace crui {

/// How a host plays its scenarios.
struct scenario_host_options {
  /// One step of the clock, unless the run names another with --frame.
  duration frame{10};
  /// The steps after which a scenario that has not ended is given up.
  int most_steps = 100000;
  /// Steps of the application after each scenario, so that it leaves no task asleep for the next one.
  int settling_steps = 0;
  /// One frame in so many is kept for --screencast, and only when it differs from the one kept last.
  int screencast_every = 3;
};

/// A frame that a host can keep as a picture.
template <class Frame>
concept scenario_frame = requires(const Frame& frame) {
  { frame.bytes() } -> std::convertible_to<std::span<const std::byte>>;
};

/// A journey of a program's list, as crui::traced_journeys gives them.
template <class Journey, class Stage>
concept host_journey = requires(const Journey& journey) {
  { journey.name } -> std::convertible_to<std::string_view>;
  { journey.title } -> std::convertible_to<std::string_view>;
};

/// The program that runs scenarios on a host: it reads --screenshots, --screencast and --frame from the
/// command line, keeps the pictures, and runs the scenarios the run names.
class scenario_host {
 public:
  template <scenario_frame Frame>
  scenario_host(const Frame&, int, const char* const*, scenario_host_options = {}) {}
  scenario_host(const scenario_host&)            = delete;
  scenario_host& operator=(const scenario_host&) = delete;

  /// Whether the run names the option.
  bool asks_for(std::string_view) { return false; }
  /// The value the run gave an option of the program's own, or nullptr.
  const char* option(std::string_view) { return nullptr; }
  /// Whether the run can be run; it says why when not.
  bool understood() const { return true; }
  /// The scenarios the run asks for.
  std::span<const char* const> names() const { return {}; }
  /// One step of the clock in this run.
  duration frame() const { return {}; }
  /// Prints a document, such as crui::features_json, and gives the program's result.
  int print(std::string_view) const { return 0; }
  /// Runs one scenario to its end. `start` is given the scenario and returns its task.
  template <std::invocable<scenario&> Start>
  bool play(application&, std::string_view, std::string_view, Start&&) {
    return false;
  }
  /// What the program returns: 0 when every scenario played so far passed and no picture was lost.
  int result() const { return 0; }
  /// Runs the scenarios the run names from a program's journeys, each handed `stage`.
  template <std::ranges::forward_range Journeys, class Stage, std::invocable<scenario&> Before>
  int run(application&, const Journeys&, Stage, Before) {
    return 0;
  }
  template <std::ranges::forward_range Journeys, class Stage>
  int run(application&, const Journeys&, Stage) {
    return 0;
  }
};

}  // namespace crui
