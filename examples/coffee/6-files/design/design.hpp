#pragma once

// The design of the coffee machine: its token file, named once. Every file of the program includes
// it. It holds no font file: each font_*.cpp embeds the face it draws.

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
