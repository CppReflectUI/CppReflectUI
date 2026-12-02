#include "get_started.hpp"

namespace {

using namespace get_started;

// The C example styles the screen itself. Here a group that fills the screen
// carries the background and the text color, which the label inherits.
constexpr auto ui = crui::group(
  {
    .style = {
      .bg_color   = tok.screen.background,
      .bg_opa     = tok.opacity.opaque,
      .text_color = tok.screen.text,
    },
  },
  crui::label({.align = "center", .text = "Hello world"})
);

}  // namespace

void get_started::hello_world(crui::obj screen) { crui::place<ui>(screen); }
