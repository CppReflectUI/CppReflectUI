// A font whose size changes while the program runs. docs/fonts.md shows this file.
// It needs LVGL's TinyTTF: set(CPPREFLECTUI_TTF ON) in CMake.

#include <crui/crui.hpp>
#include <crui/scaled_font.hpp>

using namespace crui::units;

namespace {

constexpr unsigned char barlow_ttf[] = {
#embed "fonts/Barlow-Medium.ttf"
};
constexpr char tokens_json[] = {
#embed "tokens.json"
  , 0
};
constexpr auto tok = crui::tokens<tokens_json>;

//! [font]
constinit crui::scaled_font reading{barlow_ttf, tok.text.label};  // the size of the token: 16 px

constexpr auto ui = crui::column(
  {.size = {320 * px, 240 * px}}, crui::label({
                                    .id    = "reading",
                                    .text  = "21.5",
                                    .style = {.text_font = crui::bind(reading)},
                                  })
);
//! [font]

constinit crui::frame<320, 240> frame;

}  // namespace

int main() {
  crui::application app;
  crui::display display{app, frame};
  auto root = crui::mount<ui>(display.screen());
  if (!root) return 1;
  app.advance(50 * ms), app.step();  // one frame: the layout is worked out
  const auto small = root->get<"reading">().get<"height">();

  //! [resize]
  reading.resize(tok.text.title);      // 28 px: the label follows
  reading.resize(crui::raw(31 * px));  // a size that no token names
  //! [resize]

  app.advance(50 * ms), app.step();  // one frame: the layout is worked out
  const bool grew = root->get<"reading">().get<"height">() > small;
  return grew ? 0 : 2;
}
