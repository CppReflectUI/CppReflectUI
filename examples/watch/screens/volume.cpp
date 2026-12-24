// The volume: the ring and the one number. The page takes the turns of the bezel, one step of
// the volume for each, and the two buttons do the same by touch.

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

//! [volume]
// A square with an icon: one step of the volume.
constexpr auto square(crui::tree_node auto icon, crui::tree_handler auto pressed) {
  return crui::button({.style = crui::look<"square">, .on_clicked = pressed}, icon);
}

constexpr auto volume_screen = crui::group(
  {
    .scroll_dir = "none",
    .style      = crui::look<"page">,
    .on_swiped  = &swiped,
    .on_turned  = &turn_volume,
  },
  crui::arc({
    .id        = "ring",
    .bg_angles = {0 * crui::deg, 360 * crui::deg},
    .clickable = false,
    .range     = {0, loudest.value},
    .rotation  = 270 * crui::deg,
    .value     = crui::bind(kept.volume),
    .style     = crui::look<"ring"> | crui::style({.arc_rounded = false}) |
             crui::on("indicator", {.arc_rounded = false}),
  }),
  now,
  crui::group(
    {.style = crui::look<"safe">},
    crui::label({.text = "VOLUME", .style = crui::look<"muted"> | label_text}),
    crui::group(
      {.size = {crui::size_content, crui::size_content}, .style = crui::look<"reading-row">},
      crui::label({.id = "value", .text = crui::bind(kept.volume, "{}"), .style = reading_text}),
      crui::label({.text = "%", .style = crui::look<"unit"> | unit_text})
    ),
    crui::group(
      {.size = {crui::size_content, crui::size_content}, .style = crui::look<"buttons">},
      square(crui::icon<"minus">({.style = control_icons}), [] { turn_volume(crui::counter{-1}); }),
      square(crui::icon<"plus">({.style = control_icons}), [] { turn_volume(crui::counter{1}); })
    )
  )
);
//! [volume]

}  // namespace

constinit const crui::page volume_page = crui::page_of<volume_screen>;

}  // namespace watch
