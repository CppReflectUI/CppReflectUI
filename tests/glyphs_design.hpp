#pragma once

// The design of tests/glyphs.cpp: three fonts that tests/glyphs_font.cpp draws, and what their tokens say of them.

#include <crui/look.hpp>
#include <crui/tokens.hpp>

// A font that no token names, as one of a file of C.
extern const lv_font_t from_c;

constexpr char design_json[] = R"({
  "color": {"ink": {"$type": "color", "$value": {"hex": "#212121", "colorSpace": "srgb", "components": [0.1294, 0.1294, 0.1294]}}},
  "text": {
    "$type": "typography",
    "title": {"$value": {"fontFamily": "Barlow", "fontSize": {"value": 20, "unit": "px"}, "fontWeight": 500, "letterSpacing": {"value": 0, "unit": "px"}, "lineHeight": 1},
              "$extensions": {"io.github.cppreflectui": {"extra_characters": "ą\u00b0"}}},
    "plain": {"$value": {"fontFamily": "Barlow", "fontSize": {"value": 16, "unit": "px"}, "fontWeight": 500, "letterSpacing": {"value": 0, "unit": "px"}, "lineHeight": 1}},
    "reading": {"$value": {"fontFamily": "Barlow", "fontSize": {"value": 24, "unit": "px"}, "fontWeight": 500, "letterSpacing": {"value": 0, "unit": "px"}, "lineHeight": 1},
                "$extensions": {"io.github.cppreflectui": {"characters": "0123456789: km/h\"\\"}}},
    "same": {"$value": "{text.reading}"}
  },
  "tile": {
    "text_font": {"$type": "typography", "$value": "{text.reading}"},
    "pressed": {"text_font": {"$type": "typography", "$value": "{text.title}"}}
  }
})";
constexpr auto tok = crui::tokens<design_json>;

constexpr unsigned char barlow_ttf[] = {
#embed "fonts/Barlow-Medium.ttf"
};
constexpr auto barlow = crui::typeface({{"Barlow", 500, barlow_ttf}});

template <>
inline constexpr crui::design_of<decltype(tok)> crui::design<crui::override>{.tokens = tok, .type = barlow};
