// The watch's scenarios on the Waveshare ESP32-S3-Touch-AMOLED-1.75: the journeys of examples/watch/scenarios,
// unchanged, in real time on the board's panel. The image is a test build (-DWATCH_SCENARIOS=ON), never the
// watch: it starts no Wi-Fi, no link to a phone, no sound and no card, and keeps no setting.
//
// It waits for the line `g` of the console, runs every journey once and says each as a scenario:
//   tools/scenario_report.py --check --port <port> --restart --send g --until "the journeys"
//
// The finger and the bezel are the scenarios' own: the touch chip is not read, so a hand on the glass
// changes nothing.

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

#include <cstdint>
#include <cstdio>
#include <span>
#include <string_view>

static_assert(watch::across == board::across, "the watch is drawn for the panel of this board");

namespace {

using namespace crui::units;
using namespace watch::scenarios;

// The line of the console that starts the journeys.
constexpr char go = 'g';
// How often the program looks whether it was asked.
constexpr crui::duration asked_every = 100 * ms;

constinit bool asked = false;
void ask() { asked = true; }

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

// Every journey once, each on the watch as the one before left it, and then how many held.
crui::task<> run_the_journeys(stage on) {
  while (!asked) co_await crui::sleep(asked_every);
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
  if (!watch::start(display->screen())) return;
  board::when_told(go, &ask);
  // Belongs to the whole program: it ends when the journeys have run.
  crui::spawn(run_the_journeys({app, *display, finger, knob, fingers, &watch::draw_the_town, &pixel}));
  app.run();
}
