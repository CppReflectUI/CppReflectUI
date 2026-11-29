// The service page: the machine's settings, each a row that ends in its control. A chevron opens a
// page of its own, minus and plus change a value, a switch turns a setting on or off.

#include "service.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../parts/footer.hpp"
#include "../parts/header.hpp"
#include "../state.hpp"

#include <lv/icons.hpp>
#include <lv/look.hpp>
#include <lv/lv.hpp>
#include <lv/mode_look.hpp>
#include <lv/shown.hpp>
#include <lv/signal.hpp>

#include <algorithm>

namespace coffee {
namespace {

using namespace lv::units;

//! [service]
// The brightness of the screen, in tenths, and whether the machine saves power when idle.
constexpr lv::counter dimmest{1};
constexpr lv::counter brightest{10};

constinit lv::state bright{lv::counter{7}};
constinit lv::state eco{true};

void darker() { bright = lv::counter{std::max(dimmest.value, bright.get().value - 1)}; }
void brighter() { bright = lv::counter{std::min(brightest.value, bright.get().value + 1)}; }

// A row: the name of the setting, and its control at the end.
constexpr auto row(const char* name, lv::tree_node auto control) {
  return lv::group(
    {.look = lv::mode_look<"row">}, lv::label({.text = name, .style = body_text}), control
  );
}

// What a row says of its setting, and the chevron that opens its page.
constexpr auto value_then_page(const char* strong, const char* rest) {
  return lv::group(
    {.size = {lv::size_content, lv::size_content}, .look = lv::mode_look<"row-value">},
    lv::label({.text = strong, .look = lv::mode_look<"row-strong">, .style = fact_text}),
    lv::label({.text = rest, .style = body_text}),
    lv::group({.look = lv::mode_look<"go">}, lv::icon<"caret-right">({.style = small_icons}))
  );
}

constexpr auto brightness_control = lv::group(
  {.size = {lv::size_content, lv::size_content}, .style = lv::look<"mini">},
  lv::button(
    {.look = lv::mode_look<"flat-square">, .on_clicked = &darker},
    lv::icon<"minus">({.style = small_icons})
  ),
  lv::bar(
    {.range = {0, brightest.value}, .value = lv::bind(bright), .look = lv::mode_look<"track">}
  ),
  lv::button(
    {.look = lv::mode_look<"flat-square">, .on_clicked = &brighter},
    lv::icon<"plus">({.style = small_icons})
  )
);

// The mode as two segments, DAY and DARK: the one of the display's mode is checked, as the chosen
// tile is.
template <lv::signal::mode M>
constinit lv::computed in_mode{[](lv::signal::mode m) { return m == M; }, mode};

template <lv::signal::mode M>
constexpr auto segment(const char* text) {
  return lv::button(
    {.checked    = lv::bind(in_mode<M>),
     .look       = lv::mode_look<"choice">,
     .on_clicked = [] { mode = M; }},
    lv::label({.text = text, .style = label_text})
  );
}

constexpr auto mode_control = lv::group(
  {.size = {lv::size_content, lv::size_content}, .style = lv::look<"choices">},
  segment<lv::signal::mode::day>("DAY"), segment<lv::signal::mode::dark>("DARK")
);

// Five rows are more than the page holds: they scroll up and down, and a sideways drag is still a
// swipe.
constexpr auto rows = lv::group(
  {.scroll_dir = "ver", .scrollbar_mode = "off", .style = lv::look<"rows">},
  row("Descale", value_then_page("12 days", "left")),
  row("Water hardness", value_then_page("3", "of 5")), row("Brightness", brightness_control),
  row("Eco mode", lv::toggle({.checked = lv::bind(eco), .look = lv::mode_look<"switch">})),
  row("Display", mode_control)
);

// A swipe right does what BACK does.
void service_swiped(lv::swipe way) {
  if (way == lv::swipe::right) go<screen::drinks>();
}

constexpr auto service = lv::group(
  {.scroll_dir = "none", .look = lv::mode_look<"page">, .on_swiped = &service_swiped},
  header("SERVICE"), rows, footer(back("BACK", &go<screen::drinks>), nothing)
);
//! [service]

}  // namespace

constinit const lv::page service_page = lv::page_of<service>;

}  // namespace coffee
