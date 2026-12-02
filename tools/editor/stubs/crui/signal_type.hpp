#pragma once

// Editor stub of crui/signal_type.hpp: Signal's typefaces, and its themes that set text in them.

#include <crui/font.hpp>
#include <crui/signal.hpp>
#include <crui/signal_tokens.hpp>
#include <crui/style.hpp>

namespace crui::signal {

/// The files of Barlow that Signal uses, for a typeface of your own with other characters.
inline constexpr unsigned char barlow_medium_ttf[1]{};
inline constexpr unsigned char barlow_condensed_semibold_ttf[1]{};
inline constexpr unsigned char barlow_condensed_bold_ttf[1]{};

/// Signal's typography: type_tokens.text.title, type_tokens.font.display and so on.
inline constexpr crui::stub::signal_type_tokens type_tokens{};

/// Signal's typeface: type(type_tokens.text.title) is the font of that style.
inline constexpr crui::typeface type{crui::face_file{}};

/// Signal's numerals with only the characters of a reading: numerals(type_tokens.text.numeral_l).
inline constexpr crui::typeface numerals{crui::face_file{}};

/// The two fonts of the themes, for a style of your own: .text_font = crui::signal::label_font.
inline constexpr auto body_font = type(type_tokens.text.body);
inline constexpr auto label_font = type(type_tokens.text.label);

/// The letter spacing of `label`, from the token.
inline constexpr auto label_spacing = crui::token<crui::length>{};

/// Signal's dark theme with every text in Barlow: crui::display display{app, frame, crui::signal::dark_with_type}.
inline constexpr crui::theme_styles dark_with_type = crui::stub::theme_access::some();
/// Signal's day theme with every text in Barlow.
inline constexpr crui::theme_styles day_with_type = crui::stub::theme_access::some();

}  // namespace crui::signal
