#pragma once

// Editor stub of crui/mode_look.hpp: a look whose styles follow the mode of a display.
//
//   template <> inline constexpr crui::mode_designs_of<day, dark> crui::mode_designs<crui::override>{};
//
//   crui::button({.look = crui::mode_look<"tile">})
//
// The editor does not check that both token files hold the group with one shape: GCC does.

#include <crui/detail/missing.hpp>
#include <crui/detail/fixed_string.hpp>
#include <crui/look.hpp>
#include <crui/stub.hpp>

namespace crui::detail {
template <>
inline constexpr bool included<"crui/mode_look.hpp"> = true;
}  // namespace crui::detail

namespace crui {

/// The tags of the designs of the modes, in the order of the enumerators of the state.
template <class... Designs>
struct mode_designs_of {};

namespace detail {
struct no_modes {};
}  // namespace detail

/// The designs of the modes: specialize it once, as crui::design<crui::override> is for crui::look.
template <class = override>
inline constexpr detail::no_modes mode_designs{};

/// The look of a group in the design of each mode, for `.look`: crui::mode_look<"tile">.
template <detail::fixed Paths, class D>
  requires detail::included<"crui/mode_look.hpp">
inline constexpr stub::mode_look_ref mode_look<Paths, D>{};

}  // namespace crui
