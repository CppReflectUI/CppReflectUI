#pragma once

// The design of the project: its token file, named once. Every file of the program includes it.
// It holds no font file: the files that draw the fonts embed them (font_*.cpp).
#include <crui/look.hpp>
#include <crui/crui.hpp>

constexpr char tokens_json[] = {
#embed "tokens.json"
  , 0
};
constexpr auto tok = crui::tokens<tokens_json>;

template <>
inline constexpr crui::design_of<decltype(tok)> crui::design<crui::override>{.tokens = tok};
