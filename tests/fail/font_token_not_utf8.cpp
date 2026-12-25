// The characters of a typography token are not text.
#include <crui/crui.hpp>
#include <crui/font.hpp>

constexpr unsigned char barlow_ttf[] = {
#embed "fonts/Barlow-Medium.ttf"
};

constexpr char tokens_json[] =
  "{\"text\": {\"$type\": \"typography\", \"title\": {\"$value\": {\"fontFamily\": \"Barlow\", \"fontSize\": {\"value\": 16, \"unit\": \"px\"}, "
  "\"fontWeight\": 500, \"letterSpacing\": {\"value\": 0, \"unit\": \"px\"}, \"lineHeight\": 1}, "
  "\"$extensions\": {\"io.github.cppreflectui\": {\"characters\": \"a\xFF\"}}}}}";
constexpr auto tok  = crui::tokens<tokens_json>;
constexpr auto type = crui::typeface({{"Barlow", 500, barlow_ttf}});

constexpr auto font = type(tok.text.title);
