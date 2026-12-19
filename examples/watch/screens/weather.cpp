// The weather: what the sky does, how warm it is, and the day's highest and lowest. The values
// stand still: the phone's companion application will write them.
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

//! [weather]
constinit crui::state<const char*> sky_now{"CLOUDY"};
constinit crui::state warmth{crui::counter{12}};  // in degrees Celsius
constinit crui::state highest{crui::counter{14}};
constinit crui::state lowest{crui::counter{6}};

constexpr auto weather = crui::group(
  {.scroll_dir = "none", .style = crui::look<"page">, .on_swiped = &swiped_down}, now,
  crui::group(
    {.style = crui::look<"safe">},
    crui::label({.text = crui::bind(sky_now), .style = crui::look<"muted"> | label_text}),
    crui::icon<"cloud-sun">({.style = control_icons}),
    crui::group(
      {.size = {crui::size_content, crui::size_content}, .style = crui::look<"reading-row">},
      crui::label({.text = crui::bind(warmth, "{}"), .style = reading_text}),
      crui::label({.text = "°C", .style = crui::look<"unit"> | unit_text})
    ),
    crui::group(
      {.size = {crui::size_content, crui::size_content}, .style = crui::look<"buttons">},
      crui::label({.text = crui::bind(highest, "HIGH {}"), .style = label_text}),
      crui::label({.text = crui::bind(lowest, "LOW {}"), .style = label_text})
    )
  )
);
//! [weather]

}  // namespace

constinit const crui::page weather_page = crui::page_of<weather>;

}  // namespace watch
