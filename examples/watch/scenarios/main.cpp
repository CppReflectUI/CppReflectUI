// The watch's scenarios on a host: the clock is moved in steps, so a run is the same every time. What
// a scenario says goes to the output, where tools/scenario_report.py reads it.
//
//   watch_scenarios <name>...   runs the named scenarios, each on the watch as the one before left it
//   watch_scenarios --kept <file> <name>...   the same, with the watch's settings kept in that file
//   watch_scenarios --listed <name>...   checks that these are all the scenarios there are
//
// One scenario in a process of its own starts from the watch as it starts.

#include "journeys.hpp"

#include "../calendar.hpp"
#include "../messages.hpp"
#include "../town.hpp"

#include <crui/keep.hpp>
#include <crui/png.hpp>
#include <crui/signal.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// Every case of the watch's features has a journey, or says why it has none.
static_assert(crui::every_case_is_verified<watch::features, watch::journeys>());

namespace {

using namespace watch::scenarios;

constinit crui::frame<watch::across, watch::across> frame;

// One step of the clock, and the steps after which a scenario that has not ended is given up. `--frame`
// names another step: a device that takes 30 ms for a frame steps its clock by 30 ms for each wait, and a
// journey that runs there must hold with that step too.
constinit crui::duration tick = 10 * ms;
constexpr int most_steps      = 100000;  // a thousand seconds: a song pauses for ten minutes
// Past the longest sleep a task of the watch takes on its own (a menu's three seconds), so that a
// scenario leaves no task asleep when the program ends.
constexpr int settling_steps = 500;

int pixel(crui::point where) {
  constexpr std::size_t pixel_bytes = 2;
  static_assert(decltype(frame)::stride == watch::across * pixel_bytes);
  const std::byte* at = frame.bytes().data() +
                        static_cast<std::size_t>(where.y) * decltype(frame)::stride +
                        static_cast<std::size_t>(where.x) * pixel_bytes;
  return std::to_integer<int>(at[0]) | std::to_integer<int>(at[1]) << 8;
}

// The relative luminance of a pixel of RGB565, from 0 to 1 (WCAG 2.2, "relative luminance").
double luminance_of(int packed) {
  const auto linear = [packed](int low_bit, int most) {
    const double c = (packed >> low_bit & most) / static_cast<double>(most);
    return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
  };
  return 0.2126 * linear(11, 31) + 0.7152 * linear(5, 63) + 0.0722 * linear(0, 31);
}

int contrast_in_tenths(crui::area where) {
  double darkest  = 1;
  double lightest = 0;
  for (int y = where.y; y < where.y + where.height; ++y)
    for (int x = where.x; x < where.x + where.width; ++x) {
      const double one = luminance_of(pixel({x, y}));
      darkest          = std::min(darkest, one);
      lightest         = std::max(lightest, one);
    }
  constexpr double flare = 0.05;  // WCAG's allowance for light the screen reflects
  return static_cast<int>(10 * (lightest + flare) / (darkest + flare));
}

void say(std::string_view line) {
  std::printf("%.*s\n", static_cast<int>(line.size()), line.data());
}

std::vector<entry> every_scenario() {
  std::vector<entry> all;
  for (const auto& one : crui::traced_journeys<watch::journeys>)
    all.push_back({one.name, one.title, one.run});
  for (const std::span<const entry> journey :
       {face_scenarios(),
        map_scenarios(),
        map_finger_scenarios(),
        route_scenarios(),
        message_scenarios(),
        button_scenarios(),
        music_scenarios(),
        running_scenarios(),
        agenda_scenarios(),
        wifi_scenarios(),
        rest_scenarios(),
        settings_scenarios(),
        restart_scenarios(),
        call_scenarios()})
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

// Where the pictures of the scenarios go, when the run was asked for them (`--screenshots`).
constinit const char* pictures = nullptr;

std::string picture_path(std::string_view name, int picture) {
  return std::string{pictures} + "/" + std::string{name} + "-" + std::to_string(picture) + ".png";
}

// The pictures an earlier run of the scenario left go first: a run that takes fewer of them, or cannot
// write one, must not be shown with an old one.
void forget_the_pictures(std::string_view name) {
  if (pictures == nullptr) return;
  for (int picture = 1; std::remove(picture_path(name, picture).c_str()) == 0;) ++picture;
}

// Where every frame of the scenarios goes, when the run was asked for them (`--screencast`): tools/scenario_report.py
// makes a moving picture of each scenario from them.
constinit const char* frames = nullptr;

// One frame in `frame_every` is kept: a third of them still shows a slide of the pages as it moves.
constexpr int frame_every = 3;

std::string frame_path(std::string_view name, int look) {
  return std::string{frames} + "/" + std::string{name} + "-frame-" + std::to_string(look) + ".png";
}

// The frame kept last, so that a screen that stands still is one file: a frame is kept when it differs.
std::vector<std::byte> kept_last;

// The frame after a look, as the file <name>-frame-<look>.png. The look's number says how long the frame
// before it stood.
void keep_a_frame(std::string_view name, int look) {
  if (look % frame_every != 0) return;
  const std::span<const std::byte> now = frame.bytes();
  if (std::ranges::equal(kept_last, now)) return;
  kept_last.assign(now.begin(), now.end());
  if (!crui::write_png(frame, frame_path(name, look).c_str()))
    std::printf("no frame could be written\n");
}

// The frames an earlier run of the scenario left go first, as its pictures do.
void forget_the_frames(std::string_view name) {
  kept_last.clear();
  if (frames == nullptr) return;
  const std::string start = std::string{name} + "-frame-";
  std::vector<std::filesystem::path> old;
  std::error_code failed;  // a directory that is not there holds no old frame
  for (const auto& file : std::filesystem::directory_iterator{frames, failed})
    if (file.path().filename().string().starts_with(start)) old.push_back(file.path());
  for (const auto& file : old) std::filesystem::remove(file, failed);
}

// The frame as the display left it, as the file <name>-<picture>.png: what the wearer saw at that moment.
void take_a_picture(std::string_view name, int picture) {
  if (!crui::write_png(frame, picture_path(name, picture).c_str()))
    std::printf("no picture could be written\n");
}

int run(stage on, std::span<const char* const> names) {
  seen           = &on.display;
  const auto all = every_scenario();
  int failed     = 0;
  for (const std::string_view name : names) {
    const auto one = std::ranges::find(all, name, &entry::name);
    if (one == all.end()) return 2;
    forget_the_pictures(one->name);
    forget_the_frames(one->name);
    crui::scenario s{
      one->title,
      &say,
      {.name       = one->name,
       .screenshot = pictures != nullptr ? &take_a_picture : nullptr,
       .screencast = frames != nullptr ? &keep_a_frame : nullptr}
    };
    s.throughout("Every text on the way is drawn whole", &every_text_is_drawn);
    if (!crui::spawn(one->run(s, on))) return 3;  // belongs to the whole program: it ends itself
    crui::play(on.app, s, tick, most_steps);
    failed += s.succeeded() ? 0 : 1;
    for (int i = 0; i < settling_steps; ++i) on.app.advance(tick), on.app.step();
  }
  return failed == 0 ? 0 : 1;
}

}  // namespace

namespace {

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
  std::span<const char* const> args{argv + 1, static_cast<std::size_t>(argc - 1)};
  if (!args.empty() && std::string_view{args.front()} == "--listed")
    return check_the_list(args.subspan(1));
  crui::application app;
  crui::display display{app, frame, crui::signal::dark};
  crui::encoder knob{display};  // before the widgets: they join its focus order as they are made
  crui::pointer finger{display};
  crui::touch panel{display};  // a second pointer, which knows two fingers
  std::optional<text_file> store;
  std::optional<crui::keeper<watch::settings>> keeps;
  if (args.size() > 1 && std::string_view{args.front()} == "--kept") {
    keeps.emplace(store.emplace(args[1]), watch::kept);  // before the watch starts, as on a board
    args = args.subspan(2);
  }
  if (args.size() > 1 && std::string_view{args.front()} == "--screenshots") {
    pictures = args[1];
    args     = args.subspan(2);
  }
  if (args.size() > 1 && std::string_view{args.front()} == "--screencast") {
    frames = args[1];
    args   = args.subspan(2);
  }
  if (args.size() > 1 && std::string_view{args.front()} == "--frame") {
    tick = {static_cast<std::uint32_t>(std::atoi(args[1]))};
    if (tick.ms == 0) return 5;
    args = args.subspan(2);
  }
  if (!watch::start(display.screen())) return 4;
  watch::receive_samples();
  watch::set_sample_weather();
  watch::set_sample_day();
  watch::set_sample_calendar();
  for (int i = 0; i < 5; ++i) app.advance(tick), app.step();  // past the first refresh
  return run(
    {app, display, finger, knob, panel, &watch::draw_the_town, &contrast_in_tenths, &pixel}, args
  );
}
