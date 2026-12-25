// A font of icons, drawn where their names are not known.
#include <crui/crui.hpp>
#include <crui/font.hpp>
#include <crui/look.hpp>

constexpr unsigned char barlow_ttf[] = {
#embed "fonts/Barlow-Medium.ttf"
};
constexpr char tokens_json[] = R"({"text": {"$type": "typography", "title": {
  "$value": {"fontFamily": "Barlow", "fontSize": {"value": 16, "unit": "px"}, "fontWeight": 500, "letterSpacing": {"value": 0, "unit": "px"}, "lineHeight": 1},
  "$extensions": {"io.github.cppreflectui": {"icons": "check"}}}}})";
constexpr auto tok = crui::tokens<tokens_json>;
template <>
inline constexpr crui::design_of<decltype(tok)> crui::design<crui::override>{.tokens = tok};

constexpr auto type = crui::typeface({{"Barlow", 500, barlow_ttf}});
constexpr auto title = type(tok.text.title);
