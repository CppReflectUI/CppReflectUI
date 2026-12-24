#pragma once

// The design of the watch: its token file, named once, read over Signal's dark file. The colours of
// the looks name Signal's ("{color.surface}"), so the token file holds none. Every file of the
// program includes it; it holds no font file, so a file that includes it draws nothing.

#include <crui/crui.hpp>
#include <crui/look.hpp>
#include <crui/signal.hpp>

namespace watch {

constexpr char tokens_json[] = {
#embed "tokens.json"
  , 0
};
constexpr auto tok = crui::tokens_over<tokens_json, crui::signal::dark_document>;

// Signal's values that the code reads.
constexpr const auto& sig = crui::signal::dark_tokens;

}  // namespace watch

//! [look]
// The look of the display: the compiler checks with it that every text can be read.
template <>
inline constexpr auto crui::display_themes<crui::override> = crui::themes_of<crui::signal::dark>;
//! [look]

//! [touch]
// What a finger presses is 9 mm on the watch's panel: the compiler checks each control against it.
template <>
inline constexpr auto crui::touch_target<crui::override> = watch::tok.size.target;

namespace watch {
// The keys of the calculator and of the password are smaller: size.key, 6.7 mm.
inline constexpr auto small_key =
  crui::touch_unchecked<"sixteen keys and a result share the round face">;
}  // namespace watch
//! [touch]

template <>
inline constexpr crui::design_of<decltype(watch::tok)> crui::design<crui::override>{
  .tokens = watch::tok
};
