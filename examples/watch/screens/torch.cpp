// The torch: the whole face, lit. Opening it switches it on, a tap switches it, and leaving
// switches it off. It is the switch of the quick settings.
#include "now.hpp"
#include "pages.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../state.hpp"

#include <crui/crui.hpp>
#include <crui/look.hpp>
#include <crui/shown.hpp>

namespace watch {
namespace {

using namespace crui::units;

//! [torch]
constexpr auto torch = crui::group(
  {
    .checked    = crui::bind(torch_on),
    .scroll_dir = "none",
    .style      = crui::look<"torch">,
    .on_clicked = [] { torch_on = !torch_on.get(); },
  },
  now,
  crui::label({
    .align  = "center",
    .hidden = crui::bind(torch_on),
    .text   = "TAP FOR LIGHT",
    .style  = crui::look<"muted"> | label_text,
  })
);
//! [torch]

void light(crui::held<torch>) { torch_on = true; }

}  // namespace

constinit const crui::page torch_page = crui::page_of<torch, {.on_shown = &light}>;

}  // namespace watch
