#pragma once

// Signal's typefaces, drawn once in a library instead of in every file.
//
//   #include <crui/signal_fonts.hpp>     // and link cppreflectui::signal_type
//
//   crui::display display{app, frame, crui::signal::dark_with_type};
//   crui::label({.text = "21.5", .style = {.text_font = crui::font_of<"text.numeral-m", crui::signal::type_design>}})
//
// The names are those of crui/signal_type.hpp, and the fonts are the same: `dark_with_type`,
// `day_with_type`, `body_font`, `label_font`, `type_tokens`. The difference is where the
// compiler draws them. crui/signal_type.hpp draws two fonts in each file that includes it (about
// 168 G instructions of compile time). This header draws none: a font is the address of an
// object that the library `cppreflectui::signal_type` defines, one file for each of the eight text
// tokens (lib/signal_type). Include this header or crui/signal_type.hpp in a program, not both.
//
// The library's fonts are the full text from the space to the tilde for `title`, `label`,
// `body` and `caption`, and only what a reading shows (the digits, the point, the colon, the
// minus, the percent sign, the degree sign and the space) for the four `numeral-*` sizes. A
// font nobody names costs no flash: the linker takes the files of the library that the program
// uses. Name any of the eight as above: `crui::font_of<"text.title", crui::signal::type_design>`.

#include <crui/detail/missing.hpp>
#include <crui/look.hpp>
#include <crui/signal.hpp>

static_assert(!crui::detail::included<"crui/signal_type.hpp">,
              "crui: crui/signal_fonts.hpp and crui/signal_type.hpp both give Signal's fonts, one linked and one drawn in each "
              "file. Include one of them.");

namespace crui::detail {
template <>
inline constexpr bool included<"crui/signal_fonts.hpp"> = true;
}  // namespace crui::detail

#include <crui/signal_type_design.hpp>

namespace crui::signal {

// The two fonts of the themes, for a style of your own: `.text_font = crui::signal::label_font`.
inline constexpr auto body_font = crui::font_of<"text.body", type_design>;
inline constexpr auto label_font = crui::font_of<"text.label", type_design>;

// `label` is set with wide spacing: the space between its letters comes from the token too.
inline constexpr auto label_spacing = crui::detail::part(type_tokens.text.label->letter_spacing);

inline constexpr crui::theme_styles dark_with_type = detail::themed<dark_tokens>(body_font, label_font, label_spacing);
inline constexpr crui::theme_styles day_with_type = detail::themed<day_tokens>(body_font, label_font, label_spacing);

}  // namespace crui::signal
