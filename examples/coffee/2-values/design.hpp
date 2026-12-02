#pragma once

// The design of the program: its token file, named once. main.cpp and each font_*.cpp include it;
// it holds no font file, so a file that includes it draws nothing.

#include <crui/look.hpp>
#include <crui/crui.hpp>

namespace coffee {

constexpr char tokens_json[] = {
#embed "tokens.json"
  , 0
};
constexpr auto tok = crui::tokens<tokens_json>;

}  // namespace coffee

// The looks read this token file.
template <>
inline constexpr crui::design_of<decltype(coffee::tok)> crui::design<crui::override>{
  .tokens = coffee::tok
};
