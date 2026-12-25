// A key of a typography token that says nothing about its characters.
#include <crui/crui.hpp>

constexpr char tokens_json[] = R"({"text": {"$type": "typography", "title": {
  "$value": {"fontFamily": "Barlow", "fontSize": {"value": 16, "unit": "px"}, "fontWeight": 500, "letterSpacing": {"value": 0, "unit": "px"}, "lineHeight": 1},
  "$extensions": {"io.github.cppreflectui": {"glyphs": "€"}}}}})";
constexpr auto tok = crui::tokens<tokens_json>;
