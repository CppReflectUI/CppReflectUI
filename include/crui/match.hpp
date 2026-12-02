#pragma once

// crui::match: choose by value, with every case checked at compile time.
//
//   enum class mode { off, eco, sport };
//
//   const char* name = crui::match(m)(
//       crui::is<mode::off>.then([] { return "Off"; }),
//       crui::is<mode::eco>.then([] { return "Eco"; }),
//       crui::is<mode::sport>.then([] { return "Sport"; }));
//
//   int level = crui::match(n)(
//       crui::is<1, 2>.then([] { return 0; }),    // 1 or 2
//       crui::otherwise.then([] { return 1; }));
//
// It follows the pattern matching proposed for C++29 (P2688, `match` and `case`) as
// far as a library can: one arm per case, alternatives in one arm, a wildcard, one
// result type, and hard errors for a case that is missing or given twice.
// For an enum, reflection checks that every enumerator is covered; the error names
// the ones that are not. For any other type the match needs an crui::otherwise arm,
// except bool, which is covered by true and false.
// A handler takes the matched value, or nothing.

#include <crui/detail/api.hpp>
#include <crui/detail/checked.hpp>

#include <concepts>
#include <meta>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace crui {

namespace detail {

// A pattern with what to do when it matches.
template <class Pattern, class F>
struct arm {
  F handler;
};

// An arm of crui::shown: a pattern and the tree it shows, or none (T = void). It and what an arm
// takes are in <crui/shown.hpp>; crui/detail/missing.hpp names that header without it.
template <class Pattern, class T>
struct tree_arm;
struct arm_options;

// The pattern "equal to one of these values".
template <auto... Values>
struct one_of {
  // An arm of crui::shown that shows `tree`: crui::is<page::home>(home_ui).
  template <class T>
  constexpr tree_arm<one_of, T> operator()(const T& tree) const {
    return {&tree, {}};
  }
  // The same with what happens when it is shown: crui::is<page::home>(home_ui, {.on_shown = &start}).
  template <class T>
  constexpr tree_arm<one_of, T> operator()(const T& tree, const arm_options& options) const {
    return {&tree, options};
  }
  // A tree made in the arm itself would be gone after the arm is made.
  template <class T>
  void operator()(const T&& tree) const = delete("crui: the tree of an arm of crui::shown is a constexpr variable of its own, so that its arm can be found again: constexpr auto home = crui::column(...); crui::is<page::home>(home).");
  template <class T>
  void operator()(const T&& tree, const arm_options& options) const = delete("crui: the tree of an arm of crui::shown is a constexpr variable of its own, so that its arm can be found again: constexpr auto home = crui::column(...); crui::is<page::home>(home).");
  // An arm of crui::shown that shows nothing: crui::is<page::none>().
  template <class Nothing = void>
  constexpr tree_arm<one_of, Nothing> operator()() const {
    return {};
  }

  // What to do when the value is one of these: crui::is<1, 2>.then([] { ... }).
  template <std::move_constructible F>
  constexpr arm<one_of, F> then(F handler) const {
    return {std::move(handler)};
  }
};

// The pattern "anything else".
struct anything {
  // The last arm of crui::shown: crui::otherwise(tree), crui::otherwise(tree, {...}), crui::otherwise().
  template <class T>
  constexpr tree_arm<anything, T> operator()(const T& tree) const {
    return {&tree, {}};
  }
  template <class T>
  constexpr tree_arm<anything, T> operator()(const T& tree, const arm_options& options) const {
    return {&tree, options};
  }
  // A tree made in the arm itself would be gone after the arm is made.
  template <class T>
  void operator()(const T&& tree) const = delete("crui: the tree of an arm of crui::shown is a constexpr variable of its own, so that its arm can be found again: constexpr auto home = crui::column(...); crui::is<page::home>(home).");
  template <class T>
  void operator()(const T&& tree, const arm_options& options) const = delete("crui: the tree of an arm of crui::shown is a constexpr variable of its own, so that its arm can be found again: constexpr auto home = crui::column(...); crui::is<page::home>(home).");
  template <class Nothing = void>
  constexpr tree_arm<anything, Nothing> operator()() const {
    return {};
  }

  // What to do for every other value: crui::otherwise.then([] { ... }).
  template <std::move_constructible F>
  constexpr arm<anything, F> then(F handler) const {
    return {std::move(handler)};
  }
};

template <class T>
inline constexpr bool is_arm = false;
template <class Pattern, class F>
inline constexpr bool is_arm<arm<Pattern, F>> = true;

// A handler of a match on Subject: it takes the matched value, or nothing.
template <class F, class Subject>
concept handler_for = std::invocable<F&, const Subject&> || std::invocable<F&>;

// An arm of a match on Subject: a pattern with a handler for that subject.
template <class A, class Subject>
concept arm_for =
    is_arm<A> && requires(A& a) { requires handler_for<decltype(a.handler), Subject>; };

template <class T>
inline constexpr bool is_wildcard = false;
template <class F>
inline constexpr bool is_wildcard<arm<anything, F>> = true;

template <class T, class Subject>
constexpr decltype(auto) run_arm(T& a, const Subject& subject) {
  if constexpr (requires { a.handler(subject); })
    return a.handler(subject);
  else
    return a.handler();
}

template <class... R>
struct match_result : std::common_type<R...> {};
template <class... R>
  requires(std::is_void_v<R> && ...)
struct match_result<R...> {
  using type = void;
};

// A whole number as text.
consteval std::string number_text(long long n) {
  if (n == 0) return "0";
  std::string out;
  for (auto m = n < 0 ? -n : n; m > 0; m /= 10) out.insert(out.begin(), static_cast<char>('0' + m % 10));
  return n < 0 ? "-" + out : out;
}

// The name of the enumerator of E that has the value v.
template <class E>
consteval std::string enumerator_text(E v) {
  for (auto e : std::meta::enumerators_of(^^E))
    if (std::meta::extract<E>(e) == v) return str(std::meta::identifier_of(e));
  return "(not an enumerator)";
}

// How a value is written in an error message: the enumerator's name, or the number.
template <class Subject>
consteval std::string value_text(Subject v) {
  if constexpr (std::is_enum_v<Subject>)
    return enumerator_text(v);
  else if constexpr (std::same_as<Subject, bool>)
    return v ? "true" : "false";
  else if constexpr (std::integral<Subject>)
    return number_text(static_cast<long long>(v));
  else
    return "(a value)";
}

// Collects the values of an arm's pattern, converted to the subject's type.
template <class Subject, auto... Values, class F>
consteval void add_values(std::vector<Subject>& out, std::type_identity<arm<one_of<Values...>, F>>) {
  (out.push_back(static_cast<Subject>(Values)), ...);
}
template <class Subject, class F>
consteval void add_values(std::vector<Subject>&, std::type_identity<arm<anything, F>>) {}

template <class Subject>
consteval bool contains(const std::vector<Subject>& values, Subject v) {
  for (Subject x : values)  // by value: a std::vector<bool> has no real references
    if (x == v) return true;
  return false;
}

// What is wrong with where crui::otherwise stands among the arms, or nothing.
template <class... Arms>
consteval std::string_view wildcard_problem() {
  if ((int{is_wildcard<Arms>} + ...) > 1) return "crui::match has more than one crui::otherwise arm.";
  if ((is_wildcard<Arms> || ...) && !is_wildcard<Arms...[sizeof...(Arms) - 1]>)
    return "crui::match: crui::otherwise must be the last arm; the arms after it can never match.";
  return {};
}

// The first value that two arms both name, as an error, or nothing.
template <class Subject>
consteval std::string_view duplicate_problem(const std::vector<Subject>& covered) {
  for (std::size_t i = 0; i < covered.size(); ++i)
    for (std::size_t j = i + 1; j < covered.size(); ++j)
      if (covered[i] == covered[j])
        return std::define_static_string("crui::match has two arms for " + value_text(covered[i]) +
                                         ". Each value needs exactly one.");
  return {};
}

// Whether every value of Subject can be listed: an enum, or bool.
template <class Subject>
inline constexpr bool listable = std::is_enum_v<Subject> || std::same_as<Subject, bool>;

// Every value a subject of this type can have. Two enumerators may share a value.
template <class Subject>
consteval std::vector<Subject> all_values() {
  std::vector<Subject> all;
  if constexpr (std::is_enum_v<Subject>) {
    for (auto e : std::meta::enumerators_of(^^Subject))
      if (const Subject v = std::meta::extract<Subject>(e); !contains(all, v)) all.push_back(v);
  } else if constexpr (std::same_as<Subject, bool>) {
    all = {false, true};
  }
  return all;
}

// The values of Subject that no arm names, as a comma-separated list.
template <class Subject>
consteval std::string missing_values(const std::vector<Subject>& covered) {
  std::string missing;
  for (Subject v : all_values<Subject>())
    if (!contains(covered, v)) missing += (missing.empty() ? "" : ", ") + value_text(v);
  return missing;
}

// What is wrong with how the arms cover the values of Subject, or nothing.
template <class Subject>
consteval std::string_view coverage_problem(const std::vector<Subject>& covered, bool wildcard) {
  if (!listable<Subject>)
    return wildcard ? std::string_view{}
                    : "crui::match on this type cannot list every value, so it needs a last arm "
                      "`crui::otherwise.then(...)`.";
  const auto missing = missing_values(covered);
  if (!wildcard && !missing.empty())
    return std::define_static_string("crui::match does not cover: " + missing +
                                     ". Add an arm for each, or a last arm `crui::otherwise.then(...)`.");
  if (wildcard && missing.empty())
    return "crui::match already covers every value, so its crui::otherwise arm can never match. "
           "Remove it.";
  return {};
}

// Whether the value V may stand in a pattern on Subject: an enum takes only its own
// enumerators, and a value of an enum stands only for that enum. Other values convert.
template <class Subject, auto V>
inline constexpr bool value_of_subject =
    !(std::is_enum_v<Subject> || std::is_enum_v<decltype(V)>) || std::same_as<Subject, decltype(V)>;

// The first value of an arm that names another type than Subject, as an error, or nothing.
template <class Subject, auto... Values, class F>
consteval std::string_view type_problem(std::type_identity<arm<one_of<Values...>, F>>) {
  std::string_view problem;
  ((problem.empty() && !value_of_subject<Subject, Values>
        ? problem = std::define_static_string(
              "crui::match on " + str(std::meta::display_string_of(^^Subject)) + " has an arm with a value of " +
              str(std::meta::display_string_of(^^decltype(Values))) + ". Name a value of " +
              str(std::meta::display_string_of(^^Subject)) + ": crui::is<" +
              str(std::meta::display_string_of(^^Subject)) + "::...>.")
        : problem),
   ...);
  return problem;
}
template <class Subject, class F>
consteval std::string_view type_problem(std::type_identity<arm<anything, F>>) {
  return {};
}

// What is wrong with the arms of a match on Subject, or an empty string.
template <class Subject, class... Arms>
consteval std::string_view match_problem() {
  if (const auto p = wildcard_problem<Arms...>(); !p.empty()) return p;
  std::string_view wrong_type;
  ((wrong_type = wrong_type.empty() ? type_problem<Subject>(std::type_identity<Arms>{}) : wrong_type), ...);
  if (!wrong_type.empty()) return wrong_type;
  std::vector<Subject> covered;
  (add_values(covered, std::type_identity<Arms>{}), ...);
  if (const auto p = duplicate_problem(covered); !p.empty()) return p;
  return coverage_problem(covered, (is_wildcard<Arms> || ...));
}

template <std::equality_comparable Subject>
struct matcher {
  const Subject& subject;

  // Only on the temporary that crui::match returns: the matcher holds a reference to
  // the value, so it must not outlive the expression it was made in.
  template <class... Arms>
    requires(sizeof...(Arms) > 0) && (arm_for<Arms, Subject> && ...)
  constexpr auto operator()(Arms... arms) && {
    static_assert(match_problem<Subject, Arms...>().empty(), match_problem<Subject, Arms...>());
    // Precondition: the value has an arm. With every value covered, only an enum
    // holding a value that is none of its enumerators fails it.
    // A check in the body, not pre(): on GCC 16.2, pre() crashes with a deduced
    // return type, and a fold over the parameters in pre() is not a constant.
    contract_assert((matches(arms) || ...));
    keep_checked((matches(arms) || ...));
    using result = typename match_result<decltype(run_arm(arms, subject))...>::type;
    return choose<result>(arms...);
  }

  // The same signature without the constraint: chosen only when the one above does
  // not apply, to say why.
  template <class... Wrong>
  void operator()(Wrong...) && = delete(
      "crui::match takes arms: crui::is<...>.then(handler) or crui::otherwise.then(handler). "
      "A handler takes the matched value or nothing.");

  template <class... Any>
  void operator()(Any...) const& = delete(
      "crui::match(value)(arms...) must be one expression: the matcher refers to the value "
      "and must not be stored.");

 private:
  template <auto... Values, class F>
  constexpr bool matches(const arm<one_of<Values...>, F>&) const {
    return ((subject == static_cast<Subject>(Values)) || ...);
  }
  template <class F>
  constexpr bool matches(const arm<anything, F>&) const {
    return true;
  }

  template <class Result, class First, class... Rest>
  constexpr Result choose(First& first, Rest&... rest) const {
    if (matches(first)) return static_cast<Result>(run_arm(first, subject));
    if constexpr (sizeof...(Rest) > 0)
      return choose<Result>(rest...);
    else
      std::unreachable();  // excluded by the precondition in operator()
  }
};

}  // namespace detail

// The pattern "equal to this value", or to one of several: crui::is<1, 2>.
template <auto... Values>
  requires(sizeof...(Values) > 0)
inline constexpr detail::one_of<Values...> is{};

// The pattern "anything else". It must be the last arm.
inline constexpr detail::anything otherwise{};

// crui::match(value)(arms...). See the top of this file.
template <std::equality_comparable Subject>
constexpr detail::matcher<Subject> match(const Subject& subject) {
  return {subject};
}

}  // namespace crui
