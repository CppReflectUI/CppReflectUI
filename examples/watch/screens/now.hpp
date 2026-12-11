#pragma once

// The time of day at the top of a screen that is no watch face: it is a watch, so the time is on
// every screen.

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../state.hpp"

#include <crui/crui.hpp>
#include <crui/look.hpp>

namespace watch {

//! [now]
inline constexpr auto now =
  crui::label({.text = crui::bind(clock), .style = crui::look<"now"> | label_text});
//! [now]

}  // namespace watch
