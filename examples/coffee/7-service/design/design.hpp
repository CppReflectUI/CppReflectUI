#pragma once

// The design of the program: its token file, named once, read over Signal's day file and over its
// dark file. The colours of the looks name Signal's ("{color.surface}"), so the token file holds
// none, and each look that has a colour follows the mode (crui::mode_look). Every file of the
// program includes it; it holds no font file, so a file that includes it draws nothing.

#include <crui/look.hpp>
#include <crui/crui.hpp>
#include <crui/mode_look.hpp>
#include <crui/signal.hpp>

namespace coffee {

constexpr char tokens_json[] = {
#embed "tokens.json"
  , 0
};
constexpr auto tok      = crui::tokens_over<tokens_json, crui::signal::day_document>;
constexpr auto tok_dark = crui::tokens_over<tokens_json, crui::signal::dark_document>;

// Signal's values that the code reads: the same in both modes.
constexpr const auto& sig = crui::signal::day_tokens;

struct day_design {};
struct dark_design {};

}  // namespace coffee

// The looks read the day reading; a mode look reads both, in the order of the modes.
template <>
inline constexpr crui::design_of<decltype(coffee::tok)> crui::design<crui::override>{
  .tokens = coffee::tok
};
template <>
inline constexpr crui::design_of<decltype(coffee::tok)> crui::design<coffee::day_design>{
  .tokens = coffee::tok
};
template <>
inline constexpr crui::design_of<decltype(coffee::tok_dark)> crui::design<coffee::dark_design>{
  .tokens = coffee::tok_dark
};
template <>
inline constexpr crui::mode_designs_of<coffee::day_design, coffee::dark_design>
  crui::mode_designs<crui::override>{};
