#pragma once

// Editor stub of crui/keep.hpp: settings that outlive the program.
//
//   struct settings {
//     crui::state_between<crui::counter, 0, 100> volume{crui::counter{40}};
//     crui::state<bool> muted{false};
//   };
//   constinit settings kept;
//   crui::keeper keeps{store, kept};
//
// The editor does not check the members of the settings; GCC does.

#include <crui/computed.hpp>
#include <crui/detail/missing.hpp>
#include <crui/state.hpp>
#include <crui/units.hpp>

#include <concepts>
#include <cstdint>
#include <optional>
#include <type_traits>

namespace crui::detail {
template <>
inline constexpr bool included<"crui/keep.hpp"> = true;
}  // namespace crui::detail

namespace crui {

/// A state of a number that says what the number may be, from Least to Most, both included.
template <class T, std::int32_t Least, std::int32_t Most>
class state_between : public state<T> {
  static_assert(!std::is_same_v<T, bool> && !std::is_enum_v<T>,
                "crui::state_between says what a number may be. A bool and an enum know their values: leave the range "
                "out, crui::state<bool> muted{false};");
  static_assert(Least <= Most, "crui::state_between<T, Least, Most>: Least is more than Most, so no number is in between.");

 public:
  static constexpr bool may_be(std::int32_t number) { return number >= Least && number <= Most; }

  constexpr explicit state_between(T start) : state<T>{start} {}
  using state<T>::operator=;
};

template <class T, std::int32_t Least, std::int32_t Most>
struct detail::value_of_dependency<state_between<T, Least, Most>> {
  using type = T;
};

/// Where a keeper keeps numbers, each under a key of at most 15 characters.
template <class S>
concept kept_store = requires(S& store, const char* key, std::int32_t number) {
  { store.read(key) } -> std::same_as<std::optional<std::int32_t>>;
  { store.write(key, number) } -> std::same_as<bool>;
};

struct keep_options {
  /// How long nothing kept has changed before it is written.
  duration rest = duration{2000};
};

/// Keeps every state of a struct of settings in a store: reads them where it is made, and writes what changed.
template <class S>
  requires detail::included<"crui/keep.hpp">
class keeper<S> {
 public:
  template <kept_store Store>
  keeper(Store&, S&, keep_options = {}) {}
  keeper(const keeper&) = delete;
  keeper& operator=(const keeper&) = delete;

  /// Writes at once what has changed. False if the store refused some of it.
  bool save() { return true; }
};

template <class Store, class S>
keeper(Store&, S&) -> keeper<S>;
template <class Store, class S>
keeper(Store&, S&, keep_options) -> keeper<S>;

}  // namespace crui
