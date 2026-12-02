#pragma once

// The fonts of the machine, as styles to merge. Each is drawn once, in a file of its own
// (font_*.cpp), and named here: a file that includes this header draws nothing. A note is set in
// the overline's face without its tracking, a fact in the label's face, and the headline in the
// numeral's face with a label's tracking.

#include "design.hpp"

#include <crui/look.hpp>
#include <crui/crui.hpp>

namespace coffee {

//! [fonts]
inline constexpr auto title_text =
  crui::style({.text_font = crui::font_of<"text.title">}) | tok.text.title;
inline constexpr auto label_text =
  crui::style({.text_font = crui::font_of<"text.label">}) | tok.text.label;
inline constexpr auto fact_text     = crui::style({.text_font = crui::font_of<"text.label">});
inline constexpr auto price_text    = crui::style({.text_font = crui::font_of<"text.price">});
inline constexpr auto caption_text  = crui::style({.text_font = crui::font_of<"text.caption">});
inline constexpr auto currency_text = crui::style({.text_font = crui::font_of<"text.currency">});
inline constexpr auto note_text =
  crui::style({.text_font = crui::font_of<"text.overline">}) | tok.text.note;
inline constexpr auto numeral_text = crui::style({.text_font = crui::font_of<"text.numeral">});
inline constexpr auto body_text    = crui::style({.text_font = crui::font_of<"text.body">});
inline constexpr auto overline_text =
  crui::style({.text_font = crui::font_of<"text.overline">}) | tok.text.overline;
inline constexpr auto headline_text =
  crui::style({.text_font = crui::font_of<"text.numeral">}) | tok.text.headline;
inline constexpr auto seconds_text =
  crui::style({.text_font = crui::font_of<"text.numeral-large">}) | tok.text.numeral_large;
inline constexpr auto mark_text   = crui::style({.text_font = crui::font_of<"icon.mark">});
inline constexpr auto small_icons = crui::style({.text_font = crui::font_of<"icon.small">});
inline constexpr auto large_icons = crui::style({.text_font = crui::font_of<"icon.medium">});
//! [fonts]

}  // namespace coffee
