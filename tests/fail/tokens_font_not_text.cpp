// The characters of a font are a text.
#include <crui/crui.hpp>

constexpr char tokens_json[] = R"({"text": {"$type": "typography", "title": {
  "$value": {"fontFamily": "Barlow", "fontSize": {"value": 16, "unit": "px"}, "fontWeight": 500, "letterSpacing": {"value": 0, "unit": "px"}, "lineHeight": 1},
  "$extensions": {"io.github.cppreflectui": {"characters": 5}}}}})";
constexpr auto tok = crui::tokens<tokens_json>;
