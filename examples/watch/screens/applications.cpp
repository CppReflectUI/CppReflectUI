// The applications: one tile for each screen that is built. The bezel moves the focus and a press
// opens the focused one; a finger opens the one it taps. It stands in for the launcher of the
// mock-up, which waits for a position and a size bound to a state.

#include "now.hpp"
#include "pages.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../state.hpp"

#include <crui/crui.hpp>
#include <crui/icons.hpp>
#include <crui/look.hpp>
#include <crui/shown.hpp>

namespace watch {
namespace {

using namespace crui::units;

//! [applications]
// A tile that opens a screen.
template <screen To>
constexpr auto opens(crui::tree_node auto icon, const char* name) {
  return crui::button(
    {.style = crui::look<"tile">, .on_clicked = [] { current = To; }},
    icon,
    crui::label({.text = name, .style = label_text})
  );
}

constexpr auto tiles = crui::group(
  {.size = {crui::size_content, crui::size_content}, .style = crui::look<"tiles">},
  crui::group(
    {.size = {crui::size_content, crui::size_content}, .style = crui::look<"tile-row">},
    opens<screen::navigation>(crui::icon<"map-trifold">({.style = control_icons}), "MAP"),
    opens<screen::map_options>(crui::icon<"signpost">({.style = control_icons}), "ROUTE")
  ),
  crui::group(
    {.size = {crui::size_content, crui::size_content}, .style = crui::look<"tile-row">},
    opens<screen::notification>(crui::icon<"chat-circle">({.style = control_icons}), "INBOX"),
    opens<screen::media>(crui::icon<"music-notes">({.style = control_icons}), "MUSIC")
  )
);
//! [applications]

constexpr auto applications = crui::group(
  {.scroll_dir = "none", .style = crui::look<"page">, .on_swiped = &swiped}, now,
  crui::group(
    {.style = crui::look<"safe">},
    crui::label({.text = "APPLICATIONS", .style = crui::look<"muted"> | label_text}), tiles,
    crui::label({.text = "Turn, then press.", .style = crui::look<"muted"> | caption_text})
  )
);

}  // namespace

constinit const crui::page applications_page = crui::page_of<applications>;

}  // namespace watch
