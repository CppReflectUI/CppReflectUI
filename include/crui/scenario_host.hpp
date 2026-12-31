#pragma once

// The program that runs scenarios on a host: what a run asks for on its command line, the pictures and
// frames it keeps as evidence, and the scenarios it was asked for by name. A program writes how its
// application is built and what a scenario is handed; the rest is here.
//
//   int main(int argc, char** argv) {
//     crui::scenario_host host{frame, argc, argv};
//     if (host.asks_for("--features")) return host.print(crui::features_json<features, journeys>());
//     crui::application app;
//     crui::display display{app, frame};
//     crui::pointer finger{display};
//     if (!start(display.screen())) return 1;
//     return host.run(app, crui::traced_journeys<journeys>, stage{display, finger});
//   }
//
// The run's command line, in this order:
//
//   --features                      the program prints its list and runs nothing (the program decides)
//   --<option> <value> ...          --screenshots <directory>: a picture after each step and at a failure
//                                   --screencast <directory>: the frames of each scenario, for a moving picture
//                                   --frame <milliseconds>: one step of the clock
//                                   any other: the program's own, read with host.option("--kept")
//   <name> ...                      the scenarios to run, one after another in this one program
//
// A picture that could not be written fails the run, whatever its scenarios said: a step without its
// picture has no evidence. A run that is not understood runs nothing and says why: an option with no
// value, a --frame that is no number above 0, an option that neither the host nor the program reads, or
// no name at all. A scenario that does not end within the steps it is given ends the run: its task still
// holds the scenario, so nothing may step the application after it. cmake's cppreflectui_scenario_tests() makes a test of each scenario, their
// report and the check of the manual from such a program.
//
// Hosted: it allocates and writes files. One host at a time. It is included by itself, as scenario.hpp is.

#include "png.hpp"
#include "scenario.hpp"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace crui {

// How a host plays its scenarios.
struct scenario_host_options {
  // One step of the clock, unless the run names another with --frame: a device that takes 30 ms for a
  // frame steps its clock by 30 ms for each wait, and a scenario that runs there must hold with it.
  duration frame{10};
  // The steps after which a scenario that has not ended is given up.
  int most_steps = 100000;
  // Steps of the application after each scenario, past the longest sleep a task of the program takes on
  // its own, so that a scenario leaves no task asleep for the next one.
  int settling_steps = 0;
  // One frame in so many is kept for --screencast, and only when it differs from the one kept last.
  int screencast_every = 3;
};

namespace detail {

// What a run was asked for: its options with their values, then its names. All of it are views of the
// words the program was started with, which live as long as the program.
struct host_request {
  struct asked {
    std::string_view option;
    const char* value;  // nullptr for an option that is the last word
  };
  std::vector<asked> options;
  std::span<const char* const> names;
};

inline bool is_option(std::string_view word) { return word.starts_with("--"); }

inline host_request read_request(std::span<const char* const> words) {
  host_request out;
  std::size_t at = 0;
  for (; at < words.size() && is_option(words[at]); at += 2)
    out.options.push_back({words[at], at + 1 < words.size() ? words[at + 1] : nullptr});
  out.names = words.subspan(std::min(at, words.size()));
  return out;
}

inline const char* asked_value(const host_request& request, std::string_view option) {
  const auto found = std::ranges::find(request.options, option, &host_request::asked::option);
  return found == request.options.end() ? nullptr : found->value;
}

// The step of the clock a text names, or no time for a text that is no number above 0.
inline duration frame_of(std::string_view digits) {
  std::uint32_t ms = 0;
  const auto read  = std::from_chars(digits.data(), digits.data() + digits.size(), ms);
  return read.ec == std::errc{} && read.ptr == digits.data() + digits.size() ? duration{ms} : duration{};
}

// The options the host reads itself.
inline constexpr std::string_view pictures_option = "--screenshots";
inline constexpr std::string_view frames_option   = "--screencast";
inline constexpr std::string_view frame_option    = "--frame";
inline bool is_the_hosts(std::string_view option) {
  return option == pictures_option || option == frames_option || option == frame_option;
}

inline std::string evidence_path(const char* directory, std::string_view name, std::string_view kind, int number) {
  return std::string{directory} + "/" + std::string{name} + std::string{kind} + std::to_string(number) + ".png";
}

inline constexpr std::string_view picture_kind = "-";
inline constexpr std::string_view frame_kind   = "-frame-";

// The engine of a scenario_host: no template, because the hooks of a scenario are plain functions.
class host_core {
 public:
  using writer = bool (*)(const void* frame, const char* path);
  using reader = std::span<const std::byte> (*)(const void* frame);

  host_core(const void* frame, writer write, reader read, host_request request, scenario_host_options how)
      : frame_{frame}, write_{write}, read_frame_{read}, request_{std::move(request)}, how_{how} {
    pictures_ = asked_value(request_, pictures_option);
    frames_   = asked_value(request_, frames_option);
    if (const char* named = asked_value(request_, frame_option)) how_.frame = frame_of(named);
    std::error_code failed;  // a directory that cannot be made loses the first picture, which fails the run
    if (pictures_ != nullptr) std::filesystem::create_directories(pictures_, failed);
    if (frames_ != nullptr) std::filesystem::create_directories(frames_, failed);
  }

  // The program read this option of the run.
  void read_by_the_program(std::string_view option) { read_.emplace_back(option); }

  // Why the run is not understood, or an empty text. The names are what the trouble is about.
  std::string trouble() const {
    for (const auto& one : request_.options) {
      if (one.value == nullptr) return "the option " + std::string{one.option} + " has no value";
      if (!is_the_hosts(one.option) && !std::ranges::contains(read_, one.option, [](const std::string& read) { return std::string_view{read}; }))
        return "this program reads no option " + std::string{one.option};
    }
    if (how_.frame.ms == 0) return "--frame takes a number of milliseconds above 0";
    return request_.names.empty() ? "the run names no scenario" : "";
  }

  const host_request& request() const { return request_; }
  const scenario_host_options& how() const { return how_; }
  bool lost_a_picture() const { return lost_; }

  scenario_options hooks(std::string_view name) const {
    return {.name       = name,
            .screenshot = pictures_ != nullptr ? &take_a_picture : nullptr,
            .screencast = frames_ != nullptr ? &keep_a_frame : nullptr};
  }

  // What an earlier run of the scenario left goes first: a run that takes fewer pictures, or cannot write
  // one, must not be shown with an old one.
  void forget(std::string_view name) {
    kept_last_.clear();
    if (pictures_ != nullptr)
      for (int picture = 1; std::remove(evidence_path(pictures_, name, picture_kind, picture).c_str()) == 0;) ++picture;
    if (frames_ != nullptr) forget_the_frames(name);
  }

  // The host whose scenario runs now: the hooks of a scenario are given no context.
  static inline constinit host_core* now = nullptr;

 private:
  void forget_the_frames(std::string_view name) const {
    const std::string start = std::string{name} + std::string{frame_kind};
    std::vector<std::filesystem::path> old;
    std::error_code failed;  // a directory that is not there holds no old frame
    for (const auto& file : std::filesystem::directory_iterator{frames_, failed})
      if (file.path().filename().string().starts_with(start)) old.push_back(file.path());
    for (const auto& file : old) std::filesystem::remove(file, failed);
  }

  // The frame as the display left it, as <name>-<picture>.png: what the user saw at that moment.
  static void take_a_picture(std::string_view name, int picture) {
    host_core& host = *now;
    if (host.write_(host.frame_, evidence_path(host.pictures_, name, picture_kind, picture).c_str())) return;
    std::puts("no picture could be written");
    host.lost_ = true;
  }

  // The frame after a look, as <name>-frame-<look>.png. The look's number says how long the frame
  // before it stood, so a screen that stands still is one file.
  static void keep_a_frame(std::string_view name, int look) {
    host_core& host = *now;
    if (look % host.how_.screencast_every != 0) return;
    const std::span<const std::byte> shown = host.read_frame_(host.frame_);
    if (std::ranges::equal(host.kept_last_, shown)) return;
    host.kept_last_.assign(shown.begin(), shown.end());
    if (!host.write_(host.frame_, evidence_path(host.frames_, name, frame_kind, look).c_str()))
      std::puts("no frame could be written");
  }

  const void* frame_;
  writer write_;
  reader read_frame_;
  std::vector<std::string> read_;  // the options the program asked about, kept: the caller's text may go
  host_request request_;
  scenario_host_options how_;
  const char* pictures_ = nullptr;
  const char* frames_   = nullptr;
  std::vector<std::byte> kept_last_;
  bool lost_ = false;
};

inline void say_to_output(std::string_view line) {
  std::printf("%.*s\n", static_cast<int>(line.size()), line.data());
}

inline constexpr int host_passed       = 0;
inline constexpr int host_failed       = 1;
inline constexpr int host_no_such_name = 2;
inline constexpr int host_not_understood = 3;

}  // namespace detail

// A frame that a host can keep as a picture: what crui::write_png takes, with its bytes for comparing.
template <class Frame>
concept scenario_frame = requires(const Frame& frame, const char* path) {
  { frame.bytes() } -> std::convertible_to<std::span<const std::byte>>;
  { static_cast<bool>(write_png(frame, path)) };
};

// A journey of a program's list: crui::traced_journeys gives them. `run` is called with the scenario
// and the stage.
template <class Journey, class Stage>
concept host_journey = requires(const Journey& journey, scenario& s, Stage stage) {
  { journey.name } -> std::convertible_to<std::string_view>;
  { journey.title } -> std::convertible_to<std::string_view>;
  { journey.run(s, stage) } -> std::same_as<task<>>;
};

// The program that runs scenarios on a host. `frame` is what the display draws into, and must outlive it.
class scenario_host {
  detail::host_core core_;
  int failed_   = 0;
  bool gave_up_ = false;  // a scenario did not end: its task still holds it, so nothing runs after it

 public:
  template <scenario_frame Frame>
  scenario_host(const Frame& frame, int argc, const char* const* argv, scenario_host_options how = {})
    pre(argc >= 1 && argv != nullptr)
      : core_{&frame,
              [](const void* from, const char* path) { return static_cast<bool>(write_png(*static_cast<const Frame*>(from), path)); },
              [](const void* from) -> std::span<const std::byte> { return static_cast<const Frame*>(from)->bytes(); },
              detail::read_request({argv + 1, static_cast<std::size_t>(argc - 1)}), how} {
    detail::host_core::now = &core_;
  }
  scenario_host(const scenario_host&)            = delete;
  scenario_host& operator=(const scenario_host&) = delete;
  ~scenario_host() { detail::host_core::now = nullptr; }

  // Whether the run names the option, with a value or as its last word. The option is then the program's.
  bool asks_for(std::string_view option) {
    core_.read_by_the_program(option);
    return std::ranges::contains(core_.request().options, option, &detail::host_request::asked::option);
  }
  // The value the run gave an option of the program's own, or nullptr.
  const char* option(std::string_view name) {
    core_.read_by_the_program(name);
    return detail::asked_value(core_.request(), name);
  }
  // Whether the run can be run, said after the program asked for its own options. It says why when not.
  bool understood() const {
    const std::string trouble = core_.trouble();
    if (!trouble.empty()) std::printf("%s\n", trouble.c_str());
    return trouble.empty();
  }
  // The scenarios the run asks for.
  std::span<const char* const> names() const { return core_.request().names; }
  // One step of the clock in this run.
  duration frame() const { return core_.how().frame; }

  // Prints a document, such as crui::features_json, and gives the program's result.
  int print(std::string_view document) const {
    return std::fwrite(document.data(), 1, document.size(), stdout) == document.size() ? detail::host_passed
                                                                                        : detail::host_failed;
  }

  // Runs one scenario to its end. `start` is given the scenario and returns its task; it may say first
  // what holds throughout. The name and the title must live until play returns. After a scenario that did
  // not end, it runs nothing more.
  template <std::invocable<scenario&> Start>
    requires std::same_as<std::invoke_result_t<Start, scenario&>, task<>>
  bool play(application& app, std::string_view name, std::string_view title, Start&& start) {
    if (gave_up_) return false;
    core_.forget(name);
    scenario s{title, &detail::say_to_output, core_.hooks(name)};
    // The scenario belongs to the whole program: it ends itself.
    const bool started = static_cast<bool>(spawn(std::forward<Start>(start)(s)));
    const bool passed  = started && ended(app, s, name) && s.succeeded();
    failed_           += passed ? 0 : 1;
    return passed;
  }

  // What the program returns: 0 when every scenario played so far passed and no picture was lost.
  int result() const { return failed_ == 0 && !core_.lost_a_picture() ? detail::host_passed : detail::host_failed; }

  // Runs the scenarios the run names from a program's journeys, each handed `stage`, and gives the
  // program's result: 0 passed, 1 failed, 2 for a name the program does not have, 3 for a run that is not
  // understood. `before` is called with each scenario before it starts: for s.throughout.
  template <std::ranges::forward_range Journeys, class Stage, std::invocable<scenario&> Before>
    requires host_journey<std::ranges::range_value_t<Journeys>, Stage>
  int run(application& app, const Journeys& journeys, Stage stage, Before before) {
    if (!understood()) return detail::host_not_understood;
    for (const std::string_view name : names()) {
      const auto one = std::ranges::find(journeys, name, [](const auto& journey) { return std::string_view{journey.name}; });
      if (one == std::ranges::end(journeys)) return unknown(name);
      play(app, one->name, one->title, [&](scenario& s) {
        before(s);
        return one->run(s, stage);
      });
    }
    return result();
  }
  template <std::ranges::forward_range Journeys, class Stage>
    requires host_journey<std::ranges::range_value_t<Journeys>, Stage>
  int run(application& app, const Journeys& journeys, Stage stage) {
    return run(app, journeys, stage, [](scenario&) {});
  }

 private:
  // Steps the application until the scenario ends, then the settling steps. False for one that did not
  // end: the run is over then, and nothing more is stepped.
  bool ended(application& app, scenario& s, std::string_view name) {
    gave_up_ = !crui::play(app, s, core_.how().frame, core_.how().most_steps);
    if (gave_up_) {
      std::printf("the scenario %.*s did not end\n", static_cast<int>(name.size()), name.data());
      return false;
    }
    for (int i = 0; i < core_.how().settling_steps; ++i) app.advance(core_.how().frame), app.step();
    return true;
  }

  static int unknown(std::string_view name) {
    std::printf("no scenario %.*s\n", static_cast<int>(name.size()), name.data());
    return detail::host_no_such_name;
  }
};

}  // namespace crui
