// The watch's scenarios on the Waveshare ESP32-S3-Touch-AMOLED-1.75: the scenarios of examples/watch/scenarios,
// unchanged, in real time on the board's panel. The image is a test build (-DWATCH_SCENARIOS=ON), never the
// watch: for the scenarios it starts no Wi-Fi, no link to a phone, no sound and no card, and keeps no setting.
//
// It waits for a line of the console. `g <name>` runs that one scenario on the watch as it started, which is
// how a scenario is written: tools/scenario_report.py restarts the board before each.
//   tools/scenario_report.py --check --port <port> --send g --each <name>...
// `g` alone runs the journeys of journeys.hpp one after another, each on the watch as the one before left it.
//   tools/scenario_report.py --check --port <port> --restart --send g --until "the journeys"
//
// `g hardware` checks the board's own parts (hardware_checks.hpp): the power and motion chips, the card, the satellite
// receiver, the saved Wi-Fi network and the link to a phone. It starts them, which `g` never does, so a run of
// scenarios begins on a board that was restarted.
//   tools/scenario_report.py --check --port <port> --restart --send "g hardware" --until "the hardware"
//
// The finger and the bezel are the scenarios' own: the touch chip is not read, so a hand on the glass
// changes nothing.

#include "hardware_checks.hpp"
#include "scenarios/journeys.hpp"
#include "shell.hpp"
#include "town.hpp"

#include <amoled_175.hpp>
#include <crui/crui.hpp>
#include <crui/encoder.hpp>
#include <crui/pointer.hpp>
#include <crui/scenario.hpp>
#include <crui/signal.hpp>
#include <crui/task.hpp>
#include <crui/touch.hpp>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <span>
#include <string_view>

static_assert(watch::across == board::across, "the watch is drawn for the panel of this board");

namespace {

using namespace crui::units;
using namespace watch::scenarios;

// The letter of the console's line that starts the scenarios.
constexpr char go = 'g';
// The word after the letter that starts the checks of the board's parts in place of a scenario.
constexpr std::string_view parts = "hardware";
// How often the program looks whether it was asked.
constexpr crui::duration asked_every = 100 * ms;

// What was asked for: every journey in a row, or the one scenario of this name.
constinit bool asked = false;
constinit char asked_for[64]{};
void ask() { asked = true; }
void ask_for(std::string_view name) {
  name.copy(asked_for, sizeof asked_for - 1);
  asked = true;
}

void say(std::string_view line) { std::printf("%.*s\n", static_cast<int>(line.size()), line.data()); }

// The time the pictures took to send. The watch's clock leaves it out, so that a journey with pictures is
// the journey without them: a picture takes seconds, and a resting screen or a held finger would see them.
constinit std::uint32_t sending_ms = 0;
crui::duration time_without_pictures() { return {board::since_start().ms - sending_ms}; }

// Sends what the panel shows over the console. The report's tool names the picture by the line that follows.
void take_a_picture(std::string_view, int) {
  const std::uint32_t before = board::since_start().ms;
  board::send_the_screen();
  sending_ms += board::since_start().ms - before;
}

// A pixel of what the panel shows. A point the panel has not drawn yet reads as black, which is what it shows.
int pixel(crui::point where) { return board::pixel_shown(where).value_or(0); }

// One scenario on the watch as it started. A name the image does not know fails, so that a list that names
// a scenario of another build is seen in the report.
crui::task<> run_one(stage on, std::string_view name) {
  const auto all = every_scenario();
  const auto one = std::ranges::find(all, name, &entry::name);
  if (one == all.end()) {
    crui::scenario s{name, &say};
    s.step("Ask the test image for the scenario");
    s.expect("The test image has a scenario of this name", false);
    co_return s.done();
  }
  if (!one->desk_only.empty()) co_return crui::scenario{one->title, &say, {.name = one->name}}.skipped(one->desk_only);
  crui::scenario s{one->title, &say, {.name = one->name, .screenshot = &take_a_picture}};
  co_await one->run(s, on);
}

// Every journey once, each on the watch as the one before left it, and then how many held.
crui::task<> run_the_journeys(stage on) {
  int held = 0;
  int ran  = 0;
  int left = 0;
  for (const auto& one : crui::traced_journeys<watch::journeys>) {
    if (!std::string_view{one.desk_only}.empty()) {  // the journey says why it stays on the desk
      crui::scenario{one.title, &say, {.name = one.name}}.skipped(one.desk_only);
      ++left;
      continue;
    }
    crui::scenario s{one.title, &say, {.name = one.name, .screenshot = &take_a_picture}};
    co_await one.run(s, on);
    co_await crui::sleep(at_rest);
    held += s.succeeded() ? 1 : 0;
    ++ran;
  }
  crui::scenario all{"the journeys", &say};
  all.step("Every journey of the test build ran on the board");
  all.measure("journeys", ran, "run");
  all.measure("journeys left to the desk", left, "left");
  all.expect("Every journey held", held == ran);
  all.done();
}

crui::task<> run_what_is_asked(stage on) {
  while (!asked) co_await crui::sleep(asked_every);
  if (asked_for == parts) co_return co_await hardware::check_the_parts(&say);
  if (asked_for[0] != 0) co_return co_await run_one(on, asked_for);
  co_await run_the_journeys(on);
}

}  // namespace

// ESP-IDF calls the program here, in a task of its own.
extern "C" void app_main() {
  static crui::application app{{.clock = &time_without_pictures}};
  static board::amoled_175 panel{app};
  if (!panel) return;
  crui::display* display = board::display_on(app, panel, crui::signal::dark);
  if (display == nullptr) return;
  static crui::encoder knob{*display};  // before the widgets: they join its focus order
  static crui::pointer finger{*display};
  static crui::touch fingers{*display};
  if (!start_the_watch(display->screen())) return;
  board::when_told(go, &ask);
  board::when_told(go, &ask_for);
  // Belongs to the whole program: it ends when what was asked for has run.
  crui::spawn(run_what_is_asked({app, *display, finger, knob, fingers, &watch::draw_the_town, &pixel, &board::frame_shown, &board::frames_handed}));
  app.run();
}
