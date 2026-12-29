#pragma once

// Editor stub of crui/features.hpp: what a program does for its user, and the journeys that verify it.
//
//   struct features {
//     struct launcher {
//       static constexpr crui::feature about{.title = "The launcher", .tells = "Applications on a grid."};
//       static constexpr crui::use_case pull{.says = "A pull of the grid brings the next application to the centre"};
//     };
//   };
//   struct journeys {
//     static constexpr crui::journey<&a_pull, features::launcher::pull> launcher_pull{.title = "A pull of the grid"};
//   };
//   static_assert(crui::every_case_is_verified<features, journeys>());

#include <cstddef>
#include <span>
#include <string_view>

namespace crui {

/// A sentence of a feature, a case or a journey: a string literal, kept with its length.
struct sentence {
  const char* text;
  std::size_t size;

  template <std::size_t N>
  consteval sentence(const char (&from)[N]) : text(from), size(N - 1) {}  // NOLINT: implicit on purpose
  sentence() = delete;

  constexpr std::string_view view() const { return {text, size}; }
};

/// Why a manual has no chapter for a feature. Made by crui::no_chapter.
struct feature_chapter {
  const char* why  = "";
  std::size_t size = 0;
};

/// What a feature is called and what it gives its user, as a manual would say it.
struct feature {
  sentence title;
  sentence tells;
  feature_chapter chapter{};
};

/// Why a case has no journey. Made by crui::unverified.
struct case_proof {
  const char* why  = "";
  std::size_t size = 0;
  bool unverified  = false;
};

namespace stub {
template <std::size_t N>
struct reason {
  char text[N]{};
  consteval reason(const char (&from)[N]) {  // NOLINT: implicit on purpose
    for (std::size_t i = 0; i < N; ++i) text[i] = from[i];
  }
};

/// A journey's function, whose type the compiler finds by reflection: the editor takes it for any function.
struct any_function {
  template <class Function>
  constexpr operator Function() const {  // NOLINT: implicit on purpose
    __builtin_unreachable();
  }
  /// A runner calls a journey's function: one.run(scenario, stage). What it gives stands for the task; GCC
  /// checks the arguments.
  template <class... Given>
  constexpr any_function operator()(Given&&...) const {
    __builtin_unreachable();
  }
};
}  // namespace stub

/// crui::no_chapter<"why">: a manual tells its reader nothing of the feature, and this is why.
template <stub::reason Why>
inline constexpr feature_chapter no_chapter{.why = Why.text, .size = sizeof(Why.text) - 1};

/// crui::unverified<"why">: the case is part of the program, and nothing verifies it yet.
template <stub::reason Why>
inline constexpr case_proof unverified{.why = Why.text, .size = sizeof(Why.text) - 1, .unverified = true};

/// What the user does with a feature, as one sentence.
struct use_case {
  sentence says;
  case_proof proof{};
};

/// What a feature does at an edge: an input, a moment or a state that is easy to forget.
struct edge_case {
  sentence says;
  case_proof proof{};
};

/// Where a journey cannot run. Made by crui::on_desk.
struct journey_place {
  const char* why  = "";
  std::size_t size = 0;
};

/// crui::on_desk<"why">: the journey runs on the desk only. A runner on a device leaves it out.
template <stub::reason Why>
inline constexpr journey_place on_desk{.why = Why.text, .size = sizeof(Why.text) - 1};

/// A scenario's function, and the cases of the program's features that it verifies.
template <auto Run, const auto&... Cases>
struct journey {
  sentence title;
  journey_place place{};

  static constexpr auto run = Run;
};

/// One case of a feature, as text.
struct traced_case {
  const char* feature;
  const char* title;
  const char* tells;
  const char* no_chapter;
  const char* name;
  const char* says;
  const char* why;
  bool edge;
  bool unverified;
};

/// One journey, as text and its function.
template <class Run>
struct traced_journey {
  const char* name;
  const char* title;
  Run run;
  const char* desk_only;
};

/// One case that one journey verifies.
struct traced_link {
  const char* journey;
  const char* feature;
  const char* name;
};

/// Whether each case of the features in `Features` has a journey in `Journeys` that verifies it, or says why not.
template <class Features, class Journeys>
consteval bool every_case_is_verified() {
  return true;
}

/// The cases of the features in the struct `Features`, as text.
template <class Features>
inline constexpr std::span<const traced_case> traced_cases{};

/// The journeys in the struct `Journeys`. The compiler finds the type of their functions by reflection; the
/// editor takes any.
template <class Journeys>
inline constexpr std::span<const traced_journey<stub::any_function>> traced_journeys{};

/// For each journey of the struct `Journeys`, the cases it verifies.
template <class Features, class Journeys>
inline constexpr std::span<const traced_link> traced_links{};

}  // namespace crui
