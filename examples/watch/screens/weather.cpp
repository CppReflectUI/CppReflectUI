// The weather: what the sky does, how warm it is, and the day's highest and lowest, as a platform told it.
#include "now.hpp"
#include "pages.hpp"
#include "sky.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../state.hpp"

#include <crui/computed.hpp>
#include <crui/crui.hpp>
#include <crui/icons.hpp>
#include <crui/look.hpp>
#include <crui/shown.hpp>

#include <iterator>

namespace watch {
namespace {

using namespace crui::units;

//! [weather]
// The codes are grouped as the table groups them: each group is named by its first code, highest first.
struct sky {
  int from;
  const char* word;
  const char* picture;
};
constexpr sky skies[]{
  {95, "STORM", crui::glyph<"cloud-lightning">},
  {85, "SNOW", crui::glyph<"cloud-snow">},
  {80, "SHOWERS", crui::glyph<"cloud-rain">},
  {71, "SNOW", crui::glyph<"cloud-snow">},
  {51, "RAIN", crui::glyph<"cloud-rain">},
  {45, "FOG", crui::glyph<"cloud-fog">},
  {3, "OVERCAST", crui::glyph<"cloud">},
  {1, "CLOUDY", crui::glyph<"cloud-sun">},
  {0, "CLEAR", crui::glyph<"sun">},
};
const sky& sky_at(int code) {
  for (const sky& s : skies)
    if (code >= s.from) return s;
  return *std::rbegin(skies);
}

constinit crui::state<const char*> sky_picture{crui::glyph<"cloud">};
constinit crui::state highest{crui::counter{0}};
constinit crui::state lowest{crui::counter{0}};
constinit crui::computed no_numbers{[](bool known) { return !known; }, weather_known};
constinit crui::state<const char*> from{""};  // who the weather is from, once it is fetched

constexpr auto weather = crui::group(
  {.scroll_dir = "none", .style = crui::look<"page">, .on_swiped = &not_a_tap}, now,
  crui::group(
    {.style = crui::look<"safe">},
    crui::label({.text = crui::bind(sky_now), .style = crui::look<"muted"> | label_text}),
    crui::label({.text = crui::bind(sky_picture), .style = control_icons}),
    crui::group(
      {
        .hidden = crui::bind(no_numbers),
        .size   = {crui::size_content, crui::size_content},
        .style  = crui::look<"reading-row">,
      },
      crui::label({.text = crui::bind(warmth, "{}"), .style = reading_text}),
      crui::label({.text = "°C", .style = crui::look<"unit"> | unit_text})
    ),
    crui::group(
      {
        .hidden = crui::bind(no_numbers),
        .size   = {crui::size_content, crui::size_content},
        .style  = crui::look<"buttons">,
      },
      crui::label({.text = crui::bind(highest, "HIGH {}"), .style = label_text}),
      crui::label({.text = crui::bind(lowest, "LOW {}"), .style = label_text})
    ),
    crui::label({.text = crui::bind(from), .style = crui::look<"muted"> | caption_text})
  )
);
//! [weather]

}  // namespace

constinit const crui::page weather_page = crui::page_of<weather>;

const char* sky_of(int code) { return sky_at(code).word; }

void set_weather(weather_told told) {
  const sky& seen = sky_at(told.sky_code);
  sky_now         = seen.word;
  sky_picture     = seen.picture;
  warmth          = crui::counter{told.now};
  highest         = crui::counter{told.highest};
  lowest          = crui::counter{told.lowest};
  from            = told.from;
  weather_known   = true;
}

// sample: begin
void set_sample_weather() {
  set_weather({.sky_code = 2, .now = 12, .highest = 14, .lowest = 6, .from = ""});
}
// sample: end

}  // namespace watch
