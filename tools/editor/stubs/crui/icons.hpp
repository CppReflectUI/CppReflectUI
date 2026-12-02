#pragma once

// Editor stub of crui/icons.hpp.

#include <crui/detail/fixed_string.hpp>
#include <crui/detail/missing.hpp>
#include <crui/tree.hpp>

#include <string_view>

namespace crui {

/// The text of one of Phosphor's icons, for `.text` of a label: crui::glyph<"gear">.
template <detail::fixed Name>
inline constexpr const char* glyph = nullptr;

/// The characters of several icons, for a typeface: crui::glyphs<"arrow-left", "gear">.
template <detail::fixed... Names>
inline constexpr std::string_view glyphs{};

/// A label that shows an icon: crui::icon<"gear">({.style = {.text_font = icon_font}}).
template <detail::fixed Name, class D = void>
constexpr node<"label"> icon(const props<"label">& p = {}) {
  return {p.id};
}

}  // namespace crui
