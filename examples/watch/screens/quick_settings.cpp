// The quick settings: eight tiles that act for the whole watch, each a full touch target. The
// bezel moves the focus and a press presses the focused one; a finger presses the one it taps.
// RESTART acts only on a hold, and the ring of the face fills while the finger stays.

#include "now.hpp"
#include "pages.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../state.hpp"
#include "../wifi.hpp"

#include <crui/computed.hpp>
#include <crui/crui.hpp>
#include <crui/gesture.hpp>
#include <crui/icons.hpp>
#include <crui/look.hpp>
#include <crui/shown.hpp>
#include <crui/task.hpp>

#include <iterator>
#include <type_traits>
#include <utility>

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

// When the screen goes dark: never, while the arm is down ("raise" it and it is lit), and also while the
// watch lies still.
constinit crui::computed rests{
  [](crui::rest_when when) { return when != crui::rest_when::never; }, kept.rests
};
constinit crui::computed rests_when{
  [](crui::rest_when when) {
    if (when == crui::rest_when::never) return "REST OFF";
    return when == crui::rest_when::away ? "RAISE" : "+ STILL";
  },
  kept.rests
};

// How an alarm and a timer call: a speaker that is crossed out while the choice has no sound.
constinit crui::computed call_sounds{
  [](call_by way) { return calls_by(way, call_by::sound); }, call_way
};
constinit crui::computed call_silent{[](bool sounds) { return !sounds; }, call_sounds};
// The words in the order of the numbers of call_by.
constexpr const char* call_words[] = {
  "SOUND", "BLINK", "BOTH", "BUZZ", "S + BUZZ", "B + BUZZ", "ALL"
};
static_assert(
  std::size(call_words) == std::to_underlying(call_by::everything), "each way has its word"
);
constinit crui::computed call_said{
  [](call_by way) { return call_words[std::to_underlying(way) - 1]; }, call_way
};

// How long the finger has stayed on RESTART, and the ring that shows it: there is none while nobody
// holds the tile.
constexpr crui::counter whole_ring{100};
constinit crui::state held{crui::percent{0}};
constinit crui::computed ring_filled{[](crui::percent p) { return crui::counter{p.value}; }, held};
constinit crui::computed ring_empty{[](crui::percent p) { return p.value == 0; }, held};

// One hold asks once: the task ends with it, and the page it belongs to goes.
crui::task<> restart_on_a_hold(crui::obj key) {
  while (!co_await crui::hold(key, *tok.duration.restart_hold, held)) {
  }
  ask_for_a_restart();
}

constexpr auto tiles = crui::group(
  {.size = {crui::size_content, crui::size_content}, .style = crui::look<"tiles">},
  crui::group(
    {.size = {crui::size_content, crui::size_content}, .style = crui::look<"tile-row">},
    tile<kept.phone>(crui::icon<"bluetooth">({.style = control_icons}), "PHONE"),
    tile<kept.popups>(crui::icon<"bell">({.style = control_icons}), "POP-UPS"),
    crui::button(
      {.style = crui::look<"tile">, .on_clicked = &next_call},
      crui::icon<"speaker-high">({.hidden = crui::bind(call_silent), .style = control_icons}),
      crui::icon<"speaker-slash">({.hidden = crui::bind(call_sounds), .style = control_icons}),
      crui::label({.text = crui::bind(call_said), .style = label_text})
    )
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
  ),
  crui::group(
    {.size = {crui::size_content, crui::size_content}, .style = crui::look<"tile-row">},
    crui::button(
      {
        .checked    = crui::bind(rests),
        .style      = crui::look<"tile">,
        .on_clicked = &next_rest,
      },
      crui::icon<"moon">({.style = control_icons}),
      crui::label({.text = crui::bind(rests_when), .style = label_text})
    ),
    crui::button(
      {.id = "restart", .style = crui::look<"tile">},
      crui::icon<"arrow-counter-clockwise">({.style = control_icons}),
      crui::label({.text = "RESTART", .style = label_text})
    )
  )
);

constexpr auto quick_settings = crui::group(
  {.scroll_dir = "none", .style = crui::look<"page">, .on_swiped = &not_a_tap},
  crui::arc({
    .bg_angles = {0 * crui::deg, 360 * crui::deg},
    .clickable = false,
    .hidden    = crui::bind(ring_empty),
    .range     = {0, whole_ring.value},
    .rotation  = 270 * crui::deg,
    .value     = crui::bind(ring_filled),
    .style     = crui::look<"ring"> | crui::style({.arc_rounded = false}) |
             crui::on("indicator", {.arc_rounded = false}),
  }),
  now,
  crui::group(
    {.size = {crui::size_content, crui::size_content}, .style = crui::look<"safe">},
    crui::label({.text = "QUICK SETTINGS", .style = crui::look<"muted"> | label_text}), tiles
  )
);

// A page that comes again starts with an empty ring.
void start(crui::held<quick_settings> page) {
  held           = crui::percent{0};
  const auto key = page->get<"restart">();
  crui::spawn(restart_on_a_hold(key), key);
}

}  // namespace

bool torch_is_on() { return torch_on.get(); }

constinit const crui::page quick_settings_page =
  crui::page_of<quick_settings, {.on_shown = &start}>;

}  // namespace watch
