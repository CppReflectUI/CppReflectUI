// The watch's scenarios on a host: the clock is moved in steps, so a run is the same every time. What
// a scenario says goes to the output, where tools/scenario_report.py reads it.
//
//   watch_scenarios <name>...   runs the named scenarios, each on the watch as the one before left it
//   watch_scenarios --kept <file> <name>...   the same, with the watch's settings kept in that file
//   watch_scenarios --features   prints the features and journeys as the document features.json holds
//
// --screenshots, --screencast and --frame are the library's (crui/scenario_host.hpp).
//
// One scenario in a process of its own starts from the watch as it starts.

#include "journeys.hpp"

#include "../calendar.hpp"
#include "../messages.hpp"
#include "../town.hpp"

#include <crui/features_json.hpp>
#include <crui/keep.hpp>
#include <crui/scenario_host.hpp>
#include <crui/signal.hpp>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <optional>
#include <span>
#include <string>

// Every case of the watch's features has a journey, or says why it has none.
static_assert(crui::every_case_is_verified<watch::features, watch::journeys>());

namespace {

using namespace watch::scenarios;

constinit crui::frame<watch::across, watch::across> frame;
// Room for two pictures of the screen: the pages slide as pictures, as they do on the board.
crui::pictures_for<crui::frame<watch::across, watch::across>> page_pictures;

// A thousand seconds at the step of a host: a song pauses for ten minutes.
constexpr int most_steps = 100000;
// Past the longest sleep a task of the watch takes on its own (a menu's three seconds), so that a
// scenario leaves no task asleep when the program ends.
constexpr int settling_steps = 500;
// The first refresh of the display, before a scenario looks.
constexpr int first_steps = 5;

std::span<const std::byte> shown() { return frame.bytes(); }

int pixel(crui::point where) {
  constexpr std::size_t pixel_bytes = 2;
  static_assert(decltype(frame)::stride == watch::across * pixel_bytes);
  const std::byte* at = frame.bytes().data() +
                        static_cast<std::size_t>(where.y) * decltype(frame)::stride +
                        static_cast<std::size_t>(where.x) * pixel_bytes;
  return std::to_integer<int>(at[0]) | std::to_integer<int>(at[1]) << 8;
}

// The display of the scenario that runs.
constinit const crui::display* seen = nullptr;

// A character that a font lacks is drawn as an empty box. The line beside the report says which.
bool every_text_is_drawn() {
  const crui::undrawn found = crui::undrawn_text(*seen);
  if (found)
    std::printf(
      "a text on the screen has no glyph for U+%04X\n", static_cast<unsigned>(found.character)
    );
  return !found;
}

// The settings of a watch that is restarted: a line for each, its key and its number. The last line of a key
// is the one that holds.
class text_file {
  const char* path_;

 public:
  explicit text_file(const char* path) : path_{path} {}

  std::optional<std::int32_t> read(const char* key) {
    std::ifstream lines{path_};
    std::optional<std::int32_t> found;
    std::string name;
    for (std::int32_t number = 0; lines >> name >> number;)
      if (name == key) found = number;
    return found;
  }
  bool write(const char* key, std::int32_t number) {
    std::ofstream lines{path_, std::ios::app};
    lines << key << ' ' << number << '\n';
    return static_cast<bool>(lines);
  }
};

}  // namespace

int main(int argc, char** argv) {
  crui::scenario_host host{
    frame, argc, argv, {.most_steps = most_steps, .settling_steps = settling_steps}
  };
  if (host.asks_for("--features"))
    return host.print(crui::features_json<watch::features, watch::journeys>());
  crui::application app;
  crui::display display{app, frame, crui::signal::dark};
  display.slide_with(page_pictures);
  crui::encoder knob{display};  // before the widgets: they join its focus order as they are made
  crui::pointer finger{display};
  crui::touch panel{display};  // a second pointer, which knows two fingers
  std::optional<text_file> store;
  std::optional<crui::keeper<watch::settings>> keeps;
  if (const char* kept = host.option("--kept"))
    keeps.emplace(store.emplace(kept), watch::kept);  // before the watch starts, as on a board
  if (!start_the_watch(display.screen())) return 4;
  for (int i = 0; i < first_steps; ++i) app.advance(host.frame()), app.step();
  seen = &display;
  return host.run(
    app,
    crui::traced_journeys<watch::journeys>,
    stage{app, display, finger, knob, panel, &watch::draw_the_town, &pixel, &shown},
    [](crui::scenario& s) {
      s.throughout("Every text on the way is drawn whole", &every_text_is_drawn);
    }
  );
}
