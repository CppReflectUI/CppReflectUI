// The quick settings: six switches. The bezel moves the focus and a press switches the focused
// one; a finger switches the one it taps.

#include "pages.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../state.hpp"

#include <crui/crui.hpp>
#include <crui/look.hpp>
#include <crui/shown.hpp>

#include <type_traits>

namespace watch {
namespace {

using namespace crui::units;

//! [switches]
// What the wearer has switched on.
constinit crui::state wifi{true};
constinit crui::state phone{true};
constinit crui::state silent{false};
constinit crui::state torch{false};
constinit crui::state flight{false};
constinit crui::state lock{false};

// What a tile says of its switch.
template <auto& On>
constinit crui::computed word{[](bool on) { return on ? "ON" : "OFF"; }, On};

// A tile: the name of a switch and its state. It is checked, and so filled, while the switch is on.
template <auto& On>
  requires crui::dependency<std::remove_cvref_t<decltype(On)>>
constexpr auto tile(const char* name) {
  return crui::button(
    {
      .checked    = crui::bind(On),
      .style      = crui::look<"tile">,
      .on_clicked = [] { On = !On.get(); },
    },
    crui::label({.text = name, .style = label_text}),
    crui::label({.text = crui::bind(word<On>), .style = caption_text})
  );
}
//! [switches]

constexpr auto tiles = crui::group(
  {.size = {crui::size_content, crui::size_content}, .style = crui::look<"tiles">},
  crui::group(
    {.size = {crui::size_content, crui::size_content}, .style = crui::look<"tile-row">},
    tile<wifi>("WI-FI"), tile<phone>("PHONE"), tile<silent>("SILENT")
  ),
  crui::group(
    {.size = {crui::size_content, crui::size_content}, .style = crui::look<"tile-row">},
    tile<torch>("TORCH"), tile<flight>("FLIGHT"), tile<lock>("LOCK")
  )
);

constexpr auto quick_settings = crui::group(
  {.scroll_dir = "none", .style = crui::look<"page">, .on_swiped = &swiped},
  crui::group(
    {.style = crui::look<"safe">},
    crui::label({.text = "QUICK SETTINGS", .style = crui::look<"muted"> | label_text}), tiles,
    crui::label(
      {.text = "Turn to move. Press to switch.", .style = crui::look<"muted"> | caption_text}
    )
  )
);

}  // namespace

bool torch_is_on() { return torch.get(); }

constinit const crui::page quick_settings_page = crui::page_of<quick_settings>;

}  // namespace watch
