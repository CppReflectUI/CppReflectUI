// Icons from Phosphor: a name checked by the compiler, drawn in a font of only those icons.
// docs/icons.md walks through this file.
//
//   icons    writes icons.png

#include <crui/font.hpp>
#include <crui/icons.hpp>
#include <crui/icons_font.hpp>
#include <crui/crui.hpp>
#include <crui/png.hpp>

using namespace crui::units;

namespace {

//! [type]
constexpr char tokens_json[] = {
#embed "tokens.json"
  , 0
};
constexpr auto tok = crui::tokens<tokens_json>;

constexpr unsigned char barlow_ttf[] = {
#embed "fonts/Barlow-Medium.ttf"
};

constexpr auto type = crui::typeface({
  {"Barlow", 500, barlow_ttf},
  {"Phosphor",
   700,
   crui::icons::phosphor_bold_ttf,
   crui::glyphs<"arrow-left", "gear", "plus", "minus">},
});

constexpr auto label_font = type(tok.text.label);
constexpr auto icon_font  = type(tok.icon.md);
//! [type]

//! [tree]
constexpr auto ui = crui::column(
  {.flex_align = {"center", "center", "center"}, .size = {320 * px, 240 * px}},
  crui::row(
    {.flex_align = {"center", "center", "center"}, .size = {300 * px, 60 * px}},
    crui::icon<"arrow-left">({.style = {.text_color = tok.color.accent, .text_font = icon_font}}),
    crui::label({.text = " Back", .style = {.text_color = tok.color.ink, .text_font = label_font}})
  ),
  crui::row(
    {.flex_align = {"center", "center", "center"}, .size = {300 * px, 60 * px}},
    crui::icon<"minus">({.style = {.text_color = tok.color.ink, .text_font = icon_font}}),
    crui::label(
      {.text = " 2 cups ", .style = {.text_color = tok.color.ink, .text_font = label_font}}
    ),
    crui::icon<"plus">({.style = {.text_color = tok.color.ink, .text_font = icon_font}})
  ),
  crui::icon<"gear">({.style = {.text_color = tok.color.accent, .text_font = icon_font}})
);
//! [tree]

constinit crui::frame<320, 240> frame;

}  // namespace

int main() {
  crui::application app;
  crui::display display{app, frame};
  auto root = crui::mount<ui>(display.screen());
  if (!root) return 1;
  return crui::write_png(display.screen(), "icons.png") ? 0 : 2;
}
