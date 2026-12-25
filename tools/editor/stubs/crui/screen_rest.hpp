#pragma once

// Editor stub of crui/screen_rest.hpp: a screen that dims and goes off while nobody looks at it.
//
//   constinit crui::screen_rest rest{{.when = kept.rest, .lit_while = torch_on}};
//   rest.start(display);
//   rest.set_attention(crui::attention::away);

#include <crui/detail/missing.hpp>
#include <crui/display.hpp>
#include <crui/state.hpp>
#include <crui/units.hpp>

#include <utility>

namespace crui::detail {
template <>
inline constexpr bool included<"crui/screen_rest.hpp"> = true;
}  // namespace crui::detail

namespace crui {

/// What a platform says of the screen. A screen that is turned away and lies still is `away`.
enum class attention { looked_at, away, still };

/// What the screen shows now.
enum class screen_light { lit, dim, off };

/// When a screen rests.
enum class rest_when { never = 0, away = 1, away_or_still = 2 };

namespace detail {
struct rest_setting {
  constexpr rest_setting(rest_when) {}
  constexpr rest_setting(const state<rest_when>&) {}
  rest_setting(const state<rest_when>&&) = delete("the screen follows the state: give it one that lives as long");
};
struct lit_switch {
  constexpr lit_switch() = default;
  constexpr lit_switch(const state<bool>&) {}
  lit_switch(const state<bool>&&) = delete("the screen follows the state: give it one that lives as long");
};
}  // namespace detail

struct rest_options {
  /// Whether it rests at all: a crui::rest_when, or a crui::state of one that the user sets.
  detail::rest_setting when = rest_when::away_or_still;
  /// The screen is lit while this crui::state<bool> is true.
  detail::lit_switch lit_while{};
  /// How long the light stays after an input or a wake(), while the screen is turned away.
  duration lit_for{10'000};
  /// How long after the last input a device that lies still dims.
  duration still_for{60'000};
  /// How long the screen is dim before it goes off.
  duration off_after{10'000};
  /// False: the screen stays dim.
  bool goes_off = true;
};

/// Keeps the screen lit while it lives: const auto lit = rest.hold();
class [[nodiscard]] screen_hold {
 public:
  screen_hold() = delete;
  screen_hold(screen_hold&&) noexcept {}
  screen_hold(const screen_hold&) = delete;
  screen_hold& operator=(const screen_hold&) = delete;
  ~screen_hold() {}
};

/// A screen that rests while nobody looks at it, and comes back when somebody does.
template <class O>
  requires detail::included<"crui/screen_rest.hpp">
class screen_rest<O> {
  state<screen_light> level_{screen_light::lit};

 public:
  constexpr screen_rest() {}
  constexpr explicit screen_rest(rest_options) {}
  screen_rest(const screen_rest&) = delete;
  screen_rest& operator=(const screen_rest&) = delete;

  /// From now on the screen of this display rests. A display rests by one crui::screen_rest.
  void start(display&) {}
  bool started() const noexcept { return true; }
  /// What the screen shows, for whatever makes the light of the panel.
  constexpr const state<screen_light>& level() const noexcept { return level_; }
  /// What the platform says of the screen, whenever that changes.
  void set_attention(attention) {}
  /// Something happened that is worth a look: lit as after an input, or for at least this time.
  void wake() {}
  void wake(duration) {}
  /// Lit while the result lives.
  screen_hold hold() { __builtin_unreachable(); }
  /// For a tool: what the platform says does not count until stop_pretending().
  void pretend(attention) {}
  void stop_pretending() {}
};

screen_rest() -> screen_rest<>;
explicit screen_rest(rest_options) -> screen_rest<>;

}  // namespace crui
