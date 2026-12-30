// The watch's scenarios on a host: the clock is moved in steps, so a run is the same every time. What
// a scenario says goes to the output, where tools/scenario_report.py reads it.
//
//   watch_scenarios <name>...   runs the named scenarios, each on the watch as the one before left it
//   watch_scenarios --kept <file> <name>...   the same, with the watch's settings kept in that file
//   watch_scenarios --features   prints the features and journeys as the document features.json holds
//
// One scenario in a process of its own starts from the watch as it starts.

#include "journeys.hpp"

#include "../calendar.hpp"
#include "../messages.hpp"
#include "../town.hpp"

#include <crui/features_json.hpp>
#include <crui/keep.hpp>
#include <crui/png.hpp>
#include <crui/signal.hpp>

#include <algorithm>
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
// Room for two pictures of the screen: the pages slide as pictures, as they do on the board.
crui::pictures_for<crui::frame<watch::across, watch::across>> page_pictures;

// One step of the clock, and the steps after which a scenario that has not ended is given up. `--frame`
// names another step: a device that takes 30 ms for a frame steps its clock by 30 ms for each wait, and a
// journey that runs there must hold with that step too.
constinit crui::duration tick = 10 * ms;
constexpr int most_steps      = 100000;  // a thousand seconds: a song pauses for ten minutes
// Past the longest sleep a task of the watch takes on its own (a menu's three seconds), so that a
// scenario leaves no task asleep when the program ends.
constexpr int settling_steps = 500;

std::span<const std::byte> shown() { return frame.bytes(); }

int pixel(crui::point where) {
  constexpr std::size_t pixel_bytes = 2;
  static_assert(decltype(frame)::stride == watch::across * pixel_bytes);
  const std::byte* at = frame.bytes().data() +
                        static_cast<std::size_t>(where.y) * decltype(frame)::stride +
                        static_cast<std::size_t>(where.x) * pixel_bytes;
  return std::to_integer<int>(at[0]) | std::to_integer<int>(at[1]) << 8;
}

void say(std::string_view line) {
  std::printf("%.*s\n", static_cast<int>(line.size()), line.data());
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

// A step whose picture could not be written has no evidence: the run then fails, whatever its scenarios said.
constinit bool lost_a_picture = false;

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
  if (crui::write_png(frame, picture_path(name, picture).c_str())) return;
  std::printf("no picture could be written\n");
  lost_a_picture = true;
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
  return failed == 0 && !lost_a_picture ? 0 : 1;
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
  if (!args.empty() && std::string_view{args.front()} == "--features")
    return std::fputs(crui::features_json<watch::features, watch::journeys>().c_str(), stdout) < 0
             ? 1
             : 0;
  crui::application app;
  crui::display display{app, frame, crui::signal::dark};
  display.slide_with(page_pictures);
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
    std::error_code
      failed;  // a directory that cannot be made loses the first picture, which fails the run
    std::filesystem::create_directories(pictures, failed);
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
  if (!start_the_watch(display.screen())) return 4;
  for (int i = 0; i < 5; ++i) app.advance(tick), app.step();  // past the first refresh
  return run({app, display, finger, knob, panel, &watch::draw_the_town, &pixel, &shown}, args);
}
