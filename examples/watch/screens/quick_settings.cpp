// The quick settings: six tiles that act for the whole watch, each a full touch target. The
// bezel moves the focus and a press presses the focused one; a finger presses the one it taps.

#include "now.hpp"
#include "pages.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../state.hpp"
#include "../wifi.hpp"

#include <crui/crui.hpp>
#include <crui/icons.hpp>
#include <crui/look.hpp>
#include <crui/shown.hpp>

#include <type_traits>

namespace watch {
namespace {

using namespace crui::units;

//! [switches]
// A tile: the icon and the name of a switch for the whole watch. It is checked, and so filled,
// while the switch is on.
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

// The torch's tile switches nothing here: it opens the torch, which lights itself.
void open_the_torch() { nav.replace(screen::torch); }

// Nor does the one of the Wi-Fi: it is filled while the watch is on a network, and opens the list.
void open_the_wifi() { nav.replace(screen::wifi); }

constexpr auto tiles = crui::group(
  {.size = {crui::size_content, crui::size_content}, .style = crui::look<"tiles">},
  crui::group(
    {.size = {crui::size_content, crui::size_content}, .style = crui::look<"tile-row">},
    tile<kept.phone>(crui::icon<"bluetooth">({.style = control_icons}), "PHONE"),
    tile<kept.popups>(crui::icon<"bell">({.style = control_icons}), "POP-UPS"),
    tile<kept.muted>(crui::icon<"speaker-slash">({.style = control_icons}), "MUTE")
  ),
  crui::group(
    {.size = {crui::size_content, crui::size_content}, .style = crui::look<"tile-row">},
    crui::button(
      {.style = crui::look<"tile">, .on_clicked = &open_the_torch},
      crui::icon<"flashlight">({.style = control_icons}),
      crui::label({.text = "TORCH", .style = label_text})
    ),
    crui::button(
      {.style = crui::look<"tile">, .on_clicked = &next_brightness},
      crui::icon<"sun">({.style = control_icons}),
      crui::label({.text = crui::bind(kept.brightness, "LIGHT {}"), .style = label_text})
    ),
    crui::button(
      {
        .checked    = crui::bind(wifi_joined),
        .style      = crui::look<"tile">,
        .on_clicked = &open_the_wifi,
      },
      crui::icon<"wifi-high">({.style = control_icons}),
      crui::label({.text = "WI-FI", .style = label_text})
    )
  )
);

constexpr auto quick_settings = crui::group(
  {.scroll_dir = "none", .style = crui::look<"page">, .on_swiped = &not_a_tap}, now,
  crui::group(
    {.style = crui::look<"safe">},
    crui::label({.text = "QUICK SETTINGS", .style = crui::look<"muted"> | label_text}), tiles,
    crui::label({.text = "Turn, then press.", .style = crui::look<"muted"> | caption_text})
  )
);

}  // namespace

bool torch_is_on() { return torch_on.get(); }

constinit const crui::page quick_settings_page = crui::page_of<quick_settings>;

}  // namespace watch
