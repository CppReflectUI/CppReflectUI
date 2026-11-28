#pragma once

// The design of the program: its token file, named once. main.cpp and each font_*.cpp include it;
// it holds no font file, so a file that includes it draws nothing.

#include <lv/look.hpp>
#include <lv/lv.hpp>

namespace coffee {

constexpr char tokens_json[] = {
#embed "tokens.json"
  , 0
};
constexpr auto tok = lv::tokens<tokens_json>;

}  // namespace coffee

// The looks read this token file.
template <>
inline constexpr lv::design_of<decltype(coffee::tok)> lv::design<lv::override>{
  .tokens = coffee::tok
};
