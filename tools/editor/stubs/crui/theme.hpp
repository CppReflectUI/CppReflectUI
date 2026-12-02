#pragma once

// Editor stub of crui/theme.hpp. The members of a theme are in crui/generated.hpp.

#include <crui/detail/missing.hpp>
#include <crui/detail/theme_styles.hpp>
#include <crui/generated.hpp>
#include <crui/props.hpp>
#include <crui/style.hpp>

namespace crui::detail {
template <>
inline constexpr bool included<"crui/theme.hpp"> = true;
}  // namespace crui::detail

namespace crui {

/// A theme: the styles that every widget of a kind starts with. One member for each
/// LVGL widget (`arc`, `button`, `obj` for a plain box, `toggle` for the switch) and
/// `screen`, in alphabetical order. Each holds `style`, `style_pressed`, and the rest.
consteval theme_styles theme(const stub::theme_spec&) {
  return stub::theme_access::some();
}

}  // namespace crui
