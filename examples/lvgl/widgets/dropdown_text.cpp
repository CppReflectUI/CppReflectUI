#include "widgets.hpp"

namespace {

using namespace widgets;
using namespace crui::units;

// Without a text the button shows the chosen option. With one, it always shows the text.
constexpr auto ui = crui::group(
  crui::dropdown({
    .align   = "center",
    .options = {"Cut", "Copy", "Paste"},
    .width   = 110 * px,
    .x       = -100 * px,
    .style   = original_sizes,
  }),
  crui::dropdown({
    .align   = "center",
    .options = {"Cut", "Copy", "Paste"},
    .text    = "Menu",
    .width   = 110 * px,
    .x       = 100 * px,
    .style   = original_sizes,
  })
);

}  // namespace

void widgets::dropdown_text(crui::obj screen) { crui::place<ui>(screen); }
