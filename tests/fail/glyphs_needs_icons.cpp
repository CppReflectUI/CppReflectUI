// The token of the font names icons, and this file does not know their characters.
#include <crui/crui.hpp>
#include <crui/look.hpp>

constexpr char tokens_json[] = R"({"text": {"$type": "typography", "title": {
  "$value": {"fontFamily": "Barlow", "fontSize": {"value": 16, "unit": "px"}, "fontWeight": 500, "letterSpacing": {"value": 0, "unit": "px"}, "lineHeight": 1},
  "$extensions": {"io.github.cppreflectui": {"icons": "check"}}}}})";
constexpr auto tok = crui::tokens<tokens_json>;
template <>
inline constexpr crui::design_of<decltype(tok)> crui::design<crui::override>{.tokens = tok};

constexpr auto ui = crui::label({.text = "a", .style = {.text_font = crui::font_of<"text.title">}});

void build(crui::obj screen) { crui::place<ui>(screen); }
