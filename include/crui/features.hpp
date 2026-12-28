#pragma once

// crui::feature: what a program does for its user, written down where the compiler reads it.
//
//   struct features {
//     struct launcher {
//       static constexpr crui::feature about{.title = "The launcher", .tells = "Applications on a grid."};
//       static constexpr crui::use_case pull{.says = "A pull of the grid brings the next application to the centre"};
//       static constexpr crui::edge_case resting{.says = "A finger that rests on the grid moves nothing"};
//       static constexpr crui::use_case heard{.says = "The wearer hears the alarm",
//                                             .proof = crui::unverified<"needs a person who listens">};
//     };
//   };
//
//   crui::task<> a_pull(crui::scenario&, stage);
//   crui::task<> a_flick(crui::scenario&, stage);
//
//   struct journeys {
//     static constexpr crui::journey<&a_pull, features::launcher::pull, features::launcher::resting> launcher_pull{
//       .title = "A pull of the grid"};
//     static constexpr crui::journey<&a_flick, features::launcher::pull> launcher_flick{
//       .title = "A flick of the grid", .place = crui::on_desk<"a flick is shorter than two frames of the device">};
//   };
//
//   static_assert(crui::every_case_is_verified<features, journeys>());
//
// A feature is a struct in the struct of the program's features, its cases are its static members, and the
// name of a case is its C++ name: `launcher.pull`. A journey is a scenario's function with the cases it
// verifies; the member's name is the name of the test. A journey names a case as an object, so a case that is
// renamed or taken away does not compile. The check stops the build for a case that no journey verifies,
// until the case says why it has none, and for a reason on a case that a journey verifies after all.
//
// The same as data, for a program that runs the journeys or prints the list:
//
//   crui::traced_cases<features>             every case, with its feature, its sentence and its reason
//   crui::traced_journeys<journeys>          every journey: name, title, function, and why it stays on the desk
//   crui::traced_links<features, journeys>   for each journey the cases it verifies
//
// Both structs are complete where they are read, so every file sees the same list.
//
// The header is opt-in and no part of the application: the program's scenarios include it.

#include "detail/api.hpp"
#include "detail/fixed_string.hpp"

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <initializer_list>
#include <meta>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace crui {

// A sentence of a feature, a case or a journey: a string literal, kept with its length.
struct sentence {
  const char* text;
  std::size_t size;

  template <std::size_t N>
  consteval sentence(const char (&from)[N]) : text(from), size(N - 1) {}  // NOLINT: implicit on purpose

  sentence() = delete("crui: a feature, a case and a journey say what they are: .title = \"...\" for a feature and a "
                      "journey, .tells = \"...\" for a feature, .says = \"...\" for a case.");

  constexpr std::string_view view() const { return {text, size}; }
};

// Why a manual has no chapter for a feature. Made by crui::no_chapter.
struct feature_chapter {
  const char* why  = "";
  std::size_t size = 0;
};

// crui::no_chapter<"why">: the feature is part of the program, and its user is told nothing of it: a look
// that several screens share, or a rule that other chapters tell. The reason is printed with the features.
template <detail::fixed Why>
inline constexpr feature_chapter no_chapter{.why = Why.s, .size = Why.sv().size()};

// What a feature is called and what it gives its user, as a manual would say it.
struct feature {
  sentence title;
  sentence tells;
  feature_chapter chapter{};
};

// Why a case has no journey. Made by crui::unverified.
struct case_proof {
  const char* why  = "";
  std::size_t size = 0;
  bool unverified  = false;
};

// crui::unverified<"why">: the case is part of the program, and nothing verifies it yet. The reason is
// printed with the features.
template <detail::fixed Why>
inline constexpr case_proof unverified{.why = Why.s, .size = Why.sv().size(), .unverified = true};

// What the user does with a feature, as one sentence.
struct use_case {
  sentence says;
  case_proof proof{};
};

// What a feature does at an edge: an input, a moment or a state that is easy to forget.
struct edge_case {
  sentence says;
  case_proof proof{};
};

// Where a journey cannot run. Made by crui::on_desk.
struct journey_place {
  const char* why  = "";
  std::size_t size = 0;
};

// crui::on_desk<"why">: the journey runs on the desk only, where the clock is moved in steps. A runner on
// a device leaves it out and says the reason.
template <detail::fixed Why>
inline constexpr journey_place on_desk{.why = Why.s, .size = Why.sv().size()};

namespace detail {

template <class T>
concept a_case = std::same_as<T, use_case> || std::same_as<T, edge_case>;

template <class T>
concept a_function = std::is_pointer_v<T> && std::is_function_v<std::remove_pointer_t<T>>;

consteval bool no_case_twice(std::span<const std::meta::info> cases) {
  for (std::size_t i = 0; i < cases.size(); ++i)
    for (std::size_t j = i + 1; j < cases.size(); ++j)
      if (cases[i] == cases[j]) return false;
  return true;
}

}  // namespace detail

// A scenario's function, and the cases of the program's features that it verifies. The member's name is the
// name of the test.
template <auto Run, const auto&... Cases>
struct journey {
  static_assert(detail::a_function<decltype(Run)>,
                "crui::journey: the first argument is the scenario's function, such as &a_pull, and the cases it "
                "verifies follow: crui::journey<&a_pull, features::launcher::pull>.");
  static_assert(sizeof...(Cases) > 0,
                "crui::journey names the cases it verifies: crui::journey<&a_pull, features::launcher::pull>. A "
                "scenario that verifies nothing a feature promises is no journey.");
  static_assert((detail::a_case<std::remove_cvref_t<decltype(Cases)>> && ...),
                "crui::journey verifies cases: each argument after the function is a crui::use_case or a "
                "crui::edge_case of a feature, such as features::launcher::pull.");
  static_assert(detail::no_case_twice(std::initializer_list<std::meta::info>{std::meta::reflect_object(Cases)...}),
                "crui::journey names a case twice. Name each case it verifies once.");

  sentence title;
  journey_place place{};

  static constexpr auto run = Run;
};

// One case of a feature, as text.
struct traced_case {
  const char* feature;  // the struct's name
  const char* title;    // the feature's title
  const char* tells;    // what the feature tells of itself
  const char* no_chapter;  // why a manual has no chapter for the feature; empty when it has one
  const char* name;     // the case's name
  const char* says;
  const char* why;  // why no journey verifies it; empty when one does
  bool edge;
  bool unverified;
};

// One journey, as text and its function.
template <class Run>
struct traced_journey {
  const char* name;  // the member's name: the name of the test
  const char* title;
  Run run;
  const char* desk_only;  // why it stays on the desk; empty when it runs anywhere
};

// One case that one journey verifies.
struct traced_link {
  const char* journey;
  const char* feature;
  const char* name;
};

namespace detail {

inline constexpr auto every_member = std::meta::access_context::unchecked();

struct found_case {
  std::meta::info feature;
  std::meta::info member;
  std::meta::info object;
  std::string_view says;  // a string literal's characters
  case_proof proof;
  bool edge;
};

consteval bool is_case(std::meta::info member) {
  if (!std::meta::is_variable(member)) return false;
  const std::meta::info type = std::meta::remove_cv(std::meta::type_of(member));
  return type == ^^use_case || type == ^^edge_case;
}

consteval found_case read_case(std::meta::info feature, std::meta::info member) {
  if (std::meta::remove_cv(std::meta::type_of(member)) == ^^use_case) {
    const use_case& one = std::meta::extract<const use_case&>(member);
    return {feature, member, std::meta::reflect_object(one), one.says.view(), one.proof, false};
  }
  const edge_case& one = std::meta::extract<const edge_case&>(member);
  return {feature, member, std::meta::reflect_object(one), one.says.view(), one.proof, true};
}

// The cases of the features in a struct, in the order they are written.
consteval std::vector<found_case> cases_in(std::meta::info features) {
  std::vector<found_case> all;
  for (const std::meta::info feature : std::meta::members_of(features, every_member)) {
    if (!std::meta::is_type(feature) || !std::meta::is_class_type(feature)) continue;
    for (const std::meta::info member : std::meta::members_of(feature, every_member))
      if (is_case(member)) all.push_back(read_case(feature, member));
  }
  return all;
}

struct found_journey {
  std::meta::info object;
  std::meta::info type;
};

consteval bool is_journey(std::meta::info member) {
  if (!std::meta::is_variable(member)) return false;
  const std::meta::info type = std::meta::remove_cv(std::meta::type_of(member));
  return std::meta::has_template_arguments(type) && std::meta::template_of(type) == ^^journey;
}

// The journeys in a struct, in the order they are written.
consteval std::vector<found_journey> journeys_in(std::meta::info journeys) {
  std::vector<found_journey> all;
  for (const std::meta::info one : std::meta::members_of(journeys, every_member))
    if (is_journey(one)) all.push_back({one, std::meta::remove_cv(std::meta::type_of(one))});
  return all;
}

// The cases a journey's type names: its template arguments after the function.
consteval std::vector<std::meta::info> verified_by(std::meta::info journey_type) {
  std::vector<std::meta::info> arguments = std::meta::template_arguments_of(journey_type);
  arguments.erase(arguments.begin());
  return arguments;
}

// Every case that a journey of the struct verifies.
consteval std::vector<std::meta::info> verified_in(std::meta::info journeys) {
  std::vector<std::meta::info> all;
  for (const found_journey& one : journeys_in(journeys))
    for (const std::meta::info verified_case : verified_by(one.type)) all.push_back(verified_case);
  return all;
}

consteval std::string case_name(const found_case& one) {
  return std::string{std::meta::identifier_of(one.feature)} + "." + std::string{std::meta::identifier_of(one.member)};
}

// The names of the cases for which `wrong` holds, with commas between them.
template <class Wrong>
consteval std::string names_of(std::span<const found_case> cases, Wrong wrong) {
  std::string names;
  for (const found_case& one : cases) {
    if (!wrong(one)) continue;
    if (!names.empty()) names += ", ";
    names += case_name(one);
  }
  return names;
}

consteval bool check_cases(std::meta::info features, std::meta::info journeys) {
  const std::vector<found_case> cases         = cases_in(features);
  const std::vector<std::meta::info> verified = verified_in(journeys);
  const auto has_one = [&](const found_case& c) { return std::ranges::find(verified, c.object) != verified.end(); };
  const std::string none = names_of(cases, [&](const found_case& c) { return !c.proof.unverified && !has_one(c); });
  if (!none.empty())
    fail("crui: no journey verifies these cases: " + none +
         ". Name each among the cases of a crui::journey, or say why it has none: .proof = "
         "crui::unverified<\"why\">.");
  const std::string stale = names_of(cases, [&](const found_case& c) { return c.proof.unverified && has_one(c); });
  if (!stale.empty())
    fail("crui: these cases say crui::unverified and a journey verifies them: " + stale +
         ". Take the .proof away: the reason no longer holds.");
  return true;
}

consteval const char* constant_text(std::string_view text) { return std::define_static_string(text); }

// What a feature says of itself: its member of type crui::feature.
consteval const feature& about_of(std::meta::info feature_struct) {
  for (const std::meta::info member : std::meta::members_of(feature_struct, every_member))
    if (std::meta::is_variable(member) && std::meta::remove_cv(std::meta::type_of(member)) == ^^feature)
      return std::meta::extract<const feature&>(member);
  fail("crui: the feature " + std::string{std::meta::identifier_of(feature_struct)} +
       " does not say what it is. Give it a member: static constexpr crui::feature about{.title = \"...\", .tells = "
       "\"...\"};");
}

consteval std::span<const traced_case> trace_cases(std::meta::info features) {
  std::vector<traced_case> rows;
  for (const found_case& one : cases_in(features))
    rows.push_back({constant_text(std::meta::identifier_of(one.feature)), constant_text(about_of(one.feature).title.view()),
                    constant_text(about_of(one.feature).tells.view()),
                    constant_text({about_of(one.feature).chapter.why, about_of(one.feature).chapter.size}),
                    constant_text(std::meta::identifier_of(one.member)), constant_text(one.says),
                    constant_text({one.proof.why, one.proof.size}), one.edge, one.proof.unverified});
  return std::define_static_array(rows);
}

// A journey's title and place, reached by its reflection. They are read by reference: a value that points at a
// string literal is no constant a reflection holds.
template <const auto& Journey>
inline constexpr const sentence& journey_title_of = Journey.title;
template <const auto& Journey>
inline constexpr const journey_place& journey_place_of = Journey.place;

// The functions of the journeys in a struct are run from one list, so they have one type.
template <class Run>
consteval void check_one_run_type(std::meta::info journeys) {
  for (const found_journey& one : journeys_in(journeys))
    if (std::meta::type_of(std::meta::template_arguments_of(one.type)[0]) != ^^Run)
      fail("crui: the journey " + std::string{std::meta::identifier_of(one.object)} +
           " has a function of another type than the first journey. A program's journeys are run from one list, so "
           "their functions take the same parameters and return the same type.");
}

template <class Run>
consteval std::span<const traced_journey<Run>> trace_journeys(std::meta::info journeys) {
  check_one_run_type<Run>(journeys);
  std::vector<traced_journey<Run>> rows;
  for (const found_journey& one : journeys_in(journeys)) {
    const std::meta::info object = std::meta::object_of(one.object);
    const sentence& title        = std::meta::extract<const sentence&>(std::meta::substitute(^^journey_title_of, {object}));
    const journey_place& place =
      std::meta::extract<const journey_place&>(std::meta::substitute(^^journey_place_of, {object}));
    rows.push_back({constant_text(std::meta::identifier_of(one.object)), constant_text(title.view()),
                    std::meta::extract<Run>(std::meta::template_arguments_of(one.type)[0]),
                    constant_text({place.why, place.size})});
  }
  return std::define_static_array(rows);
}

// The reflection of the type of the first journey's function.
consteval std::meta::info run_type_in(std::meta::info journeys) {
  const std::vector<found_journey> all = journeys_in(journeys);
  if (all.empty())
    fail("crui: the struct " + std::string{std::meta::identifier_of(journeys)} +
         " holds no journey. Give it members: static constexpr crui::journey<&a_pull, features::launcher::pull> "
         "launcher_pull{.title = \"...\"};");
  return std::meta::type_of(std::meta::template_arguments_of(all.front().type)[0]);
}

template <class Journeys>
using run_type = [:run_type_in(^^Journeys):];

consteval std::span<const traced_link> trace_links(std::meta::info features, std::meta::info journeys) {
  const std::vector<found_case> cases = cases_in(features);
  std::vector<traced_link> rows;
  for (const found_journey& one : journeys_in(journeys))
    for (const std::meta::info verified_case : verified_by(one.type)) {
      const auto found = std::ranges::find(cases, verified_case, &found_case::object);
      if (found == cases.end())
        fail("crui: the journey " + std::string{std::meta::identifier_of(one.object)} +
             " verifies a case that is no member of a feature of the struct given. Declare the case in a feature "
             "there.");
      rows.push_back({constant_text(std::meta::identifier_of(one.object)), constant_text(std::meta::identifier_of(found->feature)),
                      constant_text(std::meta::identifier_of(found->member))});
    }
  return std::define_static_array(rows);
}

}  // namespace detail

// Whether each case of the features in the struct `Features` has a journey in the struct `Journeys` that
// verifies it, or says why it has none. It is true or the build stops with the names of the cases.
template <class Features, class Journeys>
consteval bool every_case_is_verified() {
  return detail::check_cases(^^Features, ^^Journeys);
}

// The cases of the features in the struct `Features`, as text, in the order they are written.
template <class Features>
inline constexpr std::span<const traced_case> traced_cases = detail::trace_cases(^^Features);

// The journeys in the struct `Journeys`, in the order they are written.
template <class Journeys>
inline constexpr std::span<const traced_journey<detail::run_type<Journeys>>> traced_journeys =
  detail::trace_journeys<detail::run_type<Journeys>>(^^Journeys);

// For each journey of the struct `Journeys`, the cases it verifies.
template <class Features, class Journeys>
inline constexpr std::span<const traced_link> traced_links = detail::trace_links(^^Features, ^^Journeys);

}  // namespace crui
