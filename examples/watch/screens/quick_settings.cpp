// The quick settings: four switches, each a full touch target. The bezel moves the focus and a press switches the focused
// one; a finger switches the one it taps.

#include "now.hpp"
#include "pages.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../state.hpp"

#include <crui/crui.hpp>
#include <crui/icons.hpp>
#include <crui/look.hpp>
#include <crui/shown.hpp>

#include <type_traits>

namespace watch {
namespace {

using namespace crui::units;

//! [switches]
// What the wearer has switched on.
constinit crui::state wifi{true};
constinit crui::state silent{false};
constinit crui::state torch{false};
constinit crui::state flight{false};

// A tile: the icon and the name of a switch. It is checked, and so filled, while the switch is on.
template <auto& On>
  requires crui::dependency<std::remove_cvref_t<decltype(On)>>
constexpr auto tile(crui::tree_node auto icon, const char* name) {
  return crui::button(
    {
      .checked    = crui::bind(On),
      .style      = crui::look<"tile">,
      .on_clicked = [] { On = !On.get(); },
    },
    icon,
    crui::label({.text = name, .style = label_text})
  );
}
//! [switches]

constexpr auto tiles = crui::group(
  {.size = {crui::size_content, crui::size_content}, .style = crui::look<"tiles">},
  crui::group(
    {.size = {crui::size_content, crui::size_content}, .style = crui::look<"tile-row">},
    tile<wifi>(crui::icon<"wifi-high">({.style = control_icons}), "WI-FI"),
    tile<silent>(crui::icon<"bell-slash">({.style = control_icons}), "SILENT")
  ),
  crui::group(
    {.size = {crui::size_content, crui::size_content}, .style = crui::look<"tile-row">},
    tile<torch>(crui::icon<"flashlight">({.style = control_icons}), "TORCH"),
    tile<flight>(crui::icon<"airplane">({.style = control_icons}), "FLIGHT")
  )
);

constexpr auto quick_settings = crui::group(
  {.scroll_dir = "none", .style = crui::look<"page">, .on_swiped = &swiped}, now,
  crui::group(
    {.style = crui::look<"safe">},
    crui::label({.text = "QUICK SETTINGS", .style = crui::look<"muted"> | label_text}), tiles,
    crui::label({.text = "Turn, then press.", .style = crui::look<"muted"> | caption_text})
  )
);

}  // namespace

bool torch_is_on() { return torch.get(); }

constinit const crui::page quick_settings_page = crui::page_of<quick_settings>;

}  // namespace watch
