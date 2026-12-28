// Every scenario of the watch in one list, for the program that runs them: a host, or a device's test image.

#include "journeys.hpp"

namespace watch::scenarios {

std::vector<entry> every_scenario() {
  std::vector<entry> all;
  for (const auto& one : crui::traced_journeys<watch::journeys>)
    all.push_back({one.name, one.title, one.run, one.desk_only});
  return all;
}

}  // namespace watch::scenarios
