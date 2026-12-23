// Signal with its own typefaces: the theme sets the text, and the program makes the two
// larger fonts it shows. docs/themes.md walks through this file.
//
//   signal_type    writes signal_type.png

#include <crui/crui.hpp>
#include <crui/png.hpp>
#include <crui/signal_type.hpp>

using namespace crui::units;

//! [declared]
// The look that the compiler checks the text of this program with.
template <>
inline constexpr auto crui::display_themes<crui::override> =
  crui::themes_of<crui::signal::dark_with_type>;
//! [declared]

namespace {

//! [readme]
//! [fonts]
// A copy: a reference to the tokens would keep the token file in the program.
constexpr auto text = crui::signal::type_tokens.text;

constexpr auto title = crui::signal::type(text.title);  // 24 px, the space to the tilde
constexpr auto reading =
  crui::signal::numerals(text.numeral_l);  // 72 px, the sixteen characters of a reading
//! [fonts]

//! [tree]
constexpr auto ui = crui::column(
  {
    .flex_align = {"center", "center", "center"},
    .size       = {320 * px, 240 * px},
    .style      = {.pad_gap = crui::signal::dark_tokens.space._2},
  },
  crui::label(
    {.text = "LIVING ROOM", .style = crui::style({.text_font = title}) | text.title}
  ),  // and its spacing
  crui::label({
    .text  = "21.5°",
    .style = {.text_font = reading},
  }),
  crui::label({.text = "Heating to 22 degrees."}), crui::button(crui::label({.text = "HOLD"}))
);
//! [tree]
//! [readme]

constinit crui::frame<320, 240> frame;

}  // namespace

//! [main]
int main() {
  crui::application app;
  crui::display display{app, frame};
  auto root = crui::mount<ui>(display.screen());
  if (!root) return 1;
  return crui::write_png(display.screen(), "signal_type.png") ? 0 : 2;
}
//! [main]
