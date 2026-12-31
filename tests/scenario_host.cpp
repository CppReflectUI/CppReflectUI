// crui::scenario_host: the program that runs scenarios on a host. What a run asks for on its command line,
// the pictures and frames it keeps, and what the program returns. The test is given a directory of its own.
#include <crui/crui.hpp>
#include <crui/pointer.hpp>
#include <crui/scenario_host.hpp>

#include "check.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace {

using namespace crui::units;
using namespace std::string_view_literals;

constexpr int across = 160;
constexpr int down   = 120;

int clicks = 0;
void clicked() { ++clicks; }

// Where the button stands: moving it changes what the display draws, so that a frame differs from the one before.
constinit crui::state<crui::length> at{0 * px};
constexpr int moved_by = 20;

constexpr auto ui = crui::group(
  {.size = {across * px, down * px}},
  crui::button({.id = "go", .size = {100 * px, 50 * px}, .x = crui::bind(at), .on_clicked = &clicked})
);

constinit crui::frame<across, down> frame;

static_assert(crui::scenario_frame<crui::frame<across, down>>);
static_assert(!crui::scenario_frame<int>);
static_assert(!std::is_copy_constructible_v<crui::scenario_host>);

// A run's words: its options with their values, then its names.
constexpr std::array words{"--screenshots", "out", "--own", "mine", "first", "second"};
void a_run_is_options_then_names() {
  const auto asked = crui::detail::read_request(words);
  check(asked.options.size() == 2 && asked.names.size() == 2);
  check(crui::detail::asked_value(asked, "--own") == "mine"sv);
  check(crui::detail::asked_value(asked, "--other") == nullptr);
  check(asked.names[0] == "first"sv && asked.names[1] == "second"sv);

  constexpr std::array last_word{"--features"};
  const auto alone = crui::detail::read_request(last_word);
  check(alone.options.size() == 1 && alone.names.empty());
  check(alone.options[0].value == nullptr);

  constexpr std::array names_only{"first", "--late"};  // an option after a name is a name: the order is fixed
  check(crui::detail::read_request(names_only).names.size() == 2);
  check(crui::detail::read_request({}).names.empty());
}

constexpr crui::duration usual{10};
void a_text_names_a_frame() {
  check(crui::detail::frame_of("30").ms == 30);
  check(crui::detail::frame_of("0").ms == 0);
  check(crui::detail::frame_of("30ms").ms == 0);
  check(crui::detail::frame_of("").ms == 0);
  check(crui::detail::frame_of("-5").ms == 0);
}

// What a scenario is handed here.
struct stage {
  crui::pointer<>& finger;
  crui::obj button;
};

constexpr crui::duration settled{100};

crui::task<> two_steps(crui::scenario& s, stage on) {
  s.step("Tap the button");
  co_await crui::tap(on.finger, crui::middle(on.button));
  co_await crui::sleep(settled);
  s.expect("It was clicked", clicks > 0);
  s.step("Move it");
  at.set(moved_by * px);
  co_await crui::sleep(settled);
  at.set(0 * px);
  co_await crui::sleep(settled);
  s.done();
}

crui::task<> never_true(crui::scenario& s, stage) {
  s.step("Expect what is not so");
  s.expect("Nothing was clicked", clicks < 0);
  s.done();
  co_return;
}

// A scenario that waits for what never comes.
int began = 0;
crui::task<> never_ends(crui::scenario& s, stage) {
  ++began;
  s.step("Wait for ever");
  for (;;) co_await crui::sleep(settled);
}

struct journey {
  std::string_view name;
  std::string_view title;
  crui::task<> (*run)(crui::scenario&, stage);
};
constexpr std::array journeys{journey{"passes", "Two steps", &two_steps}, journey{"fails", "A false sentence", &never_true},
                              journey{"hangs", "No end", &never_ends}};
static_assert(crui::host_journey<journey, stage>);
static_assert(!crui::host_journey<journey, int>);

bool is_there(const std::filesystem::path& file) {
  std::error_code failed;
  return std::filesystem::exists(file, failed);
}

// The numbers of the looks whose frames a run kept, from the files <start><look>.png.
std::vector<int> looks_kept(const std::filesystem::path& directory, std::string_view start) {
  std::vector<int> looks;
  std::error_code failed;
  for (const auto& file : std::filesystem::directory_iterator{directory, failed})
    if (const std::string name = file.path().filename().string(); name.starts_with(start))
      looks.push_back(std::atoi(name.c_str() + start.size()));
  return looks;
}

void leave(const std::filesystem::path& file) { std::ofstream{file} << "old"; }

// A run that passes keeps a picture of each step and frames of what moved, and takes away what an
// earlier, longer run left under the same name.
void a_run_keeps_its_evidence(crui::application& app, stage on, const std::filesystem::path& out) {
  const std::string pictures = (out / "pictures").string();
  const std::string frames   = (out / "frames").string();
  std::filesystem::create_directories(pictures);
  std::filesystem::create_directories(frames);
  leave(out / "pictures" / "passes-1.png");
  leave(out / "pictures" / "passes-2.png");
  leave(out / "pictures" / "passes-3.png");
  leave(out / "pictures" / "other-1.png");
  leave(out / "frames" / "passes-frame-999.png");
  leave(out / "frames" / "other-frame-3.png");

  const std::array run{"host", "--screenshots", pictures.c_str(), "--screencast", frames.c_str(), "--own", "mine", "passes"};
  crui::scenario_host host{frame, static_cast<int>(run.size()), run.data()};
  check(host.asks_for("--own") && !host.asks_for("--features"));
  check(host.option("--own") == "mine"sv && host.option("--kept") == nullptr);
  check(host.names().size() == 1 && host.frame().ms == usual.ms && host.understood());
  check(host.run(app, journeys, on) == 0);
  check(is_there(out / "pictures" / "passes-1.png") && is_there(out / "pictures" / "passes-2.png"));
  check(!is_there(out / "pictures" / "passes-3.png"));  // the old run's third step
  check(std::filesystem::file_size(out / "pictures" / "passes-1.png") > 3);  // a picture, not the old text
  check(is_there(out / "pictures" / "other-1.png"));  // another scenario's stays
  check(!is_there(out / "frames" / "passes-frame-999.png") && is_there(out / "frames" / "other-frame-3.png"));
  // A look in three is kept, and a screen that stands still is kept once: fewer files than a third of the looks.
  const std::vector<int> kept = looks_kept(out / "frames", "passes-frame-");
  const crui::scenario_host_options usually;
  check(!kept.empty());
  check(std::ranges::all_of(kept, [&](int look) { return look % usually.screencast_every == 0; }));
  if (!kept.empty()) check(static_cast<int>(kept.size()) < std::ranges::max(kept) / usually.screencast_every);
}

// A scenario that fails, and a name the program does not have, are the program's result.
void a_run_says_how_it_went(crui::application& app, stage on) {
  {
    const std::array run{"host", "--frame", "30", "passes", "fails", "passes"};
    crui::scenario_host host{frame, static_cast<int>(run.size()), run.data()};
    check(host.frame().ms == 30);
    check(host.run(app, journeys, on) == 1);  // one failed, and the ones after it ran
  }
  {
    const std::array run{"host", "passes", "nowhere"};
    crui::scenario_host host{frame, static_cast<int>(run.size()), run.data()};
    check(host.run(app, journeys, on) == 2);
  }
}

// A run that is not understood runs nothing, and the program's result says so.
int result_of(crui::application& app, stage on, std::span<const char* const> run) {
  crui::scenario_host host{frame, static_cast<int>(run.size()), run.data()};
  const bool own = host.asks_for("--own");
  check(own == std::ranges::contains(run, "--own"sv, [](const char* word) { return std::string_view{word}; }));
  return host.run(app, journeys, on);
}

void a_run_that_is_not_understood_runs_nothing(crui::application& app, stage on) {
  constexpr int not_understood = 3;
  const int before = clicks;
  check(result_of(app, on, std::array{"host"}) == not_understood);  // no name
  check(result_of(app, on, std::array{"host", "--frame", "0", "passes"}) == not_understood);
  check(result_of(app, on, std::array{"host", "--frame", "fast", "passes"}) == not_understood);
  check(result_of(app, on, std::array{"host", "--screenshot", "out", "passes"}) == not_understood);  // misspelt
  check(result_of(app, on, std::array{"host", "--screenshots"}) == not_understood);  // no value
  check(clicks == before);
  check(result_of(app, on, std::array{"host", "--own", "mine", "passes"}) == 0);  // the program's own option
  check(clicks > before);
}

// A scenario that does not end within its steps fails the run and ends it: the names after it do not run,
// because its task still holds the scenario.
void a_scenario_that_does_not_end_ends_the_run(crui::application& app, stage on) {
  constexpr int few_steps = 50;
  const std::array run{"host", "hangs", "passes", "hangs"};
  crui::scenario_host host{frame, static_cast<int>(run.size()), run.data(), {.most_steps = few_steps, .settling_steps = 3}};
  began            = 0;
  const int before = clicks;
  check(host.run(app, journeys, on) == 1);
  check(began == 1 && clicks == before);
  check(!host.play(app, "passes", "Two steps", [&](crui::scenario& s) { return two_steps(s, on); }));
  check(clicks == before && host.result() == 1);
}

// A step whose picture cannot be written has no evidence: the run fails though its scenario passed.
void a_lost_picture_fails_the_run(crui::application& app, stage on, const std::filesystem::path& out) {
  const std::string no_directory = (out / "a_file").string();
  leave(out / "a_file");
  const std::array run{"host", "--screenshots", no_directory.c_str(), "passes"};
  crui::scenario_host host{frame, static_cast<int>(run.size()), run.data()};
  int said = 0;
  const bool played = host.play(app, "passes", "Two steps", [&](crui::scenario& s) {
    ++said;
    return two_steps(s, on);
  });
  check(played && said == 1);
  check(host.result() == 1);
}

// What holds throughout is said before a scenario starts.
bool always() { return true; }
void a_run_says_what_holds_throughout(crui::application& app, stage on) {
  const std::array run{"host", "passes", "passes"};
  crui::scenario_host host{frame, static_cast<int>(run.size()), run.data(), {.settling_steps = 3}};
  int started = 0;
  check(host.run(app, journeys, on, [&](crui::scenario& s) {
    ++started;
    s.throughout("It holds", &always);
  }) == 0);
  check(started == 2);
}

}  // namespace

int main(int argc, char** argv) {
  if (argc != 2) return 2;
  const std::filesystem::path out{argv[1]};
  std::error_code failed;
  std::filesystem::remove_all(out, failed);
  std::filesystem::create_directories(out);

  a_run_is_options_then_names();
  a_text_names_a_frame();

  crui::application app;
  crui::display display{app, frame};
  auto root = crui::mount<ui>(display.screen());
  if (!root) return 1;
  crui::pointer finger{display};
  const stage on{finger, root->get<"go">()};
  for (int i = 0; i < 5; ++i) app.advance(usual), app.step();

  a_run_keeps_its_evidence(app, on, out);
  a_run_says_how_it_went(app, on);
  a_lost_picture_fails_the_run(app, on, out);
  a_run_says_what_holds_throughout(app, on);
  a_run_that_is_not_understood_runs_nothing(app, on);
  a_scenario_that_does_not_end_ends_the_run(app, on);  // the last: its task is asleep until the program ends

  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
