// One screen, drawn with two themes: Signal, which comes with CppReflectUI, and a theme
// made here from a token file. docs/themes.md walks through this file.
//
//   theme    writes theme_signal.png and theme_paper.png

#include <crui/crui.hpp>
#include <crui/png.hpp>
#include <crui/signal.hpp>
#include <crui/theme.hpp>

using namespace crui::units;

namespace {

//! [tree]
constexpr auto ui = crui::column(
  {.flex_align = {"center", "center", "center"}, .size = {320 * px, 240 * px}},
  crui::label({.text = "Battery"}),
  crui::arc(
    {
      .range = {0, 100},
      .size  = {110 * px, 110 * px},
      .value = 72,
    },
    crui::label({.align = "center", .text = "72 %"})
  ),
  crui::button({.size = {96 * px, 48 * px}}, crui::label({.align = "center", .text = "Charge"}))
);
//! [tree]

//! [paper]
constexpr char tokens_json[] = {
#embed "tokens.json"
  , 0
};
constexpr auto tok = crui::tokens<tokens_json>;

constexpr auto paper =
  crui::theme(
    {
      //! [arc]
      .arc = {
        .style           = {.arc_color = tok.color.rule, .arc_width = tok.stroke.ring},
        .style_indicator = {.arc_color = tok.color.accent, .arc_width = tok.stroke.ring},
        .style_knob      = {.bg_opa = tok.opacity.none},
      },
      //! [arc]
      //! [button]
      .button = {
        .style = {
          .bg_color     = tok.color.accent,
          .pad_hor      = tok.space.button_x,
          .pad_ver      = tok.space.button_y,
          .radius       = tok.radius.button,
          .shadow_width = tok.space.none,
          .text_color   = tok.color.on_accent,
        },
        .style_pressed = {.bg_color = tok.color.ink},
      },
      //! [button]
      .obj = {
        .style = {
          .bg_opa       = tok.opacity.none,
          .border_width = tok.space.none,
          .pad_all      = tok.space.edge,
          .pad_gap      = tok.space.gap,
          .text_color   = tok.color.ink,
        },
      },
      //! [screen]
      .screen = {
        .style = {.bg_color = tok.color.paper, .bg_opa = tok.opacity.opaque},
      },
      //! [screen]
    }
  );
//! [paper]

}  // namespace

//! [declared]
// The two looks: the compiler checks with each that every text can be read.
template <>
inline constexpr auto crui::display_themes<crui::override> =
  crui::themes_of<crui::signal::dark, paper>;
//! [declared]

namespace {

constinit crui::frame<320, 240> frame;

//! [draw]
bool draw(crui::application& app, crui::theme_styles theme, const char* file) {
  crui::display display{app, frame, theme};
  auto root = crui::mount<ui>(display.screen());
  return root && crui::write_png(display.screen(), file);
}
//! [draw]

}  // namespace

//! [main]
int main() {
  crui::application app;
  if (!draw(app, crui::signal::dark, "theme_signal.png")) return 1;
  if (!draw(app, paper, "theme_paper.png")) return 2;
  return 0;
}
//! [main]
