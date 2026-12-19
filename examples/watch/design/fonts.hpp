#pragma once

// The fonts of the watch, as styles to merge. Each is drawn once, in a file of its own
// (font_*.cpp), and named here: a file that includes this header draws nothing.

#include "design.hpp"

#include <crui/crui.hpp>
#include <crui/font.hpp>
#include <crui/look.hpp>

namespace watch {

inline constexpr auto reading_text =
  crui::style({.text_font = crui::font_of<"text.numeral-xl">}) | tok.text.numeral_xl;
inline constexpr auto numeral_text = crui::style({.text_font = crui::font_of<"text.numeral">});
inline constexpr auto unit_text    = crui::style({.text_font = crui::font_of<"text.unit">});
inline constexpr auto label_text =
  crui::style({.text_font = crui::font_of<"text.label">}) | tok.text.label;
inline constexpr auto message_body  = crui::style({.text_font = crui::font_of<"text.message">});
inline constexpr auto caption_text  = crui::style({.text_font = crui::font_of<"text.caption">});
inline constexpr auto control_icons = crui::style({.text_font = crui::font_of<"icon.control">});
inline constexpr auto distance_text = crui::style({.text_font = crui::font_of<"text.numeral-l">});
inline constexpr auto title_text =
  crui::style({.text_font = crui::font_of<"text.title">}) | tok.text.title;
inline constexpr auto turn_icons = crui::style({.text_font = crui::font_of<"icon.turn">});
inline constexpr auto mark_icons = crui::style({.text_font = crui::font_of<"icon.mark">});

// The icons of the launcher's tiles, from the icon of the smallest tile to that of a whole one, every two pixels.
constexpr int largest_icon  = tok.size.icon_l->raw();
constexpr int smallest_icon = largest_icon * 6 / 10 / 2 * 2;
extern const crui::sized_font tile_icons;

}  // namespace watch
