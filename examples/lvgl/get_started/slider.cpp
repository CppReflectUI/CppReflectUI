#include "get_started.hpp"

#include <mp-units/systems/si.h>

namespace {

using namespace crui::units;

// One value shared by the slider and the label: drag the slider and the label follows.
constinit crui::state level{50 * mp_units::percent};

constexpr auto ui = crui::group(
  crui::label({
    .align = "center",
    .text  = crui::bind(level, "{}"),
    .y     = -20 * px,
  }),
  crui::slider({
    .align = "center",
    .value = crui::bind(level),
    .width = 90 * pct,
    .y     = 20 * px,
    .style = get_started::original_sizes,
  })
);

}  // namespace

void get_started::slider(crui::obj screen) { crui::place<ui>(screen); }
