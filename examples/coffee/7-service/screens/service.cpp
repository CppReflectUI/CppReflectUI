// The service page: the machine's settings, each a row that ends in its control. A chevron opens a
// page of its own, minus and plus change a value, a switch turns a setting on or off.

#include "service.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../parts/footer.hpp"
#include "../parts/header.hpp"
#include "../state.hpp"

#include <crui/icons.hpp>
#include <crui/look.hpp>
#include <crui/crui.hpp>
#include <crui/mode_look.hpp>
#include <crui/shown.hpp>
#include <crui/signal.hpp>

#include <algorithm>

namespace coffee {
namespace {

using namespace crui::units;

//! [service]
// The brightness of the screen, in tenths, and whether the machine saves power when idle.
constexpr crui::counter dimmest{1};
constexpr crui::counter brightest{10};

constinit crui::state bright{crui::counter{7}};
constinit crui::state eco{true};

void darker() { bright = crui::counter{std::max(dimmest.value, bright.get().value - 1)}; }
void brighter() { bright = crui::counter{std::min(brightest.value, bright.get().value + 1)}; }

// A row: the name of the setting, and its control at the end.
constexpr auto row(const char* name, crui::tree_node auto control) {
  return crui::group(
    {.look = crui::mode_look<"row">}, crui::label({.text = name, .style = body_text}), control
  );
}

// What a row says of its setting, and the chevron that opens its page.
constexpr auto value_then_page(const char* strong, const char* rest) {
  return crui::group(
    {.size = {crui::size_content, crui::size_content}, .look = crui::mode_look<"row-value">},
    crui::label({.text = strong, .look = crui::mode_look<"row-strong">, .style = fact_text}),
    crui::label({.text = rest, .style = body_text}),
    crui::group({.look = crui::mode_look<"go">}, crui::icon<"caret-right">({.style = small_icons}))
  );
}

constexpr auto brightness_control = crui::group(
  {.size = {crui::size_content, crui::size_content}, .style = crui::look<"mini">},
  crui::button(
    {.look = crui::mode_look<"flat-square">, .on_clicked = &darker},
    crui::icon<"minus">({.style = small_icons})
  ),
  crui::bar(
    {.range = {0, brightest.value}, .value = crui::bind(bright), .look = crui::mode_look<"track">}
  ),
  crui::button(
    {.look = crui::mode_look<"flat-square">, .on_clicked = &brighter},
    crui::icon<"plus">({.style = small_icons})
  )
);

// The mode as two segments, DAY and DARK: the one of the display's mode is checked, as the chosen
// tile is.
template <crui::signal::mode M>
constinit crui::computed in_mode{[](crui::signal::mode m) { return m == M; }, mode};

template <crui::signal::mode M>
constexpr auto segment(const char* text) {
  return crui::button(
    {.checked    = crui::bind(in_mode<M>),
     .look       = crui::mode_look<"choice">,
     .on_clicked = [] { mode = M; }},
    crui::label({.text = text, .style = label_text})
  );
}

constexpr auto mode_control = crui::group(
  {.size = {crui::size_content, crui::size_content}, .style = crui::look<"choices">},
  segment<crui::signal::mode::day>("DAY"), segment<crui::signal::mode::dark>("DARK")
);

// Five rows are more than the page holds: they scroll up and down, and a sideways drag is still a
// swipe.
constexpr auto rows = crui::group(
  {.scroll_dir = "ver", .scrollbar_mode = "off", .style = crui::look<"rows">},
  row("Descale", value_then_page("12 days", "left")),
  row("Water hardness", value_then_page("3", "of 5")), row("Brightness", brightness_control),
  row(
    "Eco mode",
    crui::toggle(
      {.checked = crui::bind(eco), .ext_click_area = 8, .look = crui::mode_look<"switch">}
    )
  ),
  row("Display", mode_control)
);

// A swipe right does what BACK does.
void service_swiped(crui::swipe way) {
  if (way == crui::swipe::right) go<screen::drinks>();
}

constexpr auto service = crui::group(
  {.scroll_dir = "none", .look = crui::mode_look<"page">, .on_swiped = &service_swiped},
  header("SERVICE"), rows, footer(back("BACK", &go<screen::drinks>), nothing)
);
//! [service]

}  // namespace

constinit const crui::page service_page = crui::page_of<service>;

}  // namespace coffee
