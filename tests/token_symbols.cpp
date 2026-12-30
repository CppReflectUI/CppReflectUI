// A token file that the program must not store: the object file of this file defines no symbol `kept_out`
// (tools/check_symbols.py --absent, the test token_symbols).
//
// The compiler reads a token file; the program needs its values, not its text. A text of the file (a font
// family, a stroke style, the characters of a font, a value of the vendor data, the group another one
// extends) is what could point back into the file, and a struct of tokens that code reads at run time is
// stored: with one text that lies in the file, the whole file is stored too.

#include <crui/crui.hpp>

#include <string_view>

static constexpr char kept_out[] = R"({
  "family": {"body": {"$type": "fontFamily", "$value": ["Barlow", "sans-serif"]}},
  "edge": {"style": {"$type": "strokeStyle", "$value": "dashed"}},
  "text": {
    "title": {
      "$type": "typography",
      "$value": {
        "fontFamily": "Barlow Condensed",
        "fontSize": {"value": 24, "unit": "px"},
        "fontWeight": 600,
        "letterSpacing": {"value": 0, "unit": "px"},
        "lineHeight": 1.2
      },
      "$extensions": {"io.github.cppreflectui": {"extra_characters": "ż"}}
    }
  },
  "card": {
    "$extensions": {"io.github.cppreflectui": {"flex_flow": "row"}},
    "pad": {"$type": "dimension", "$value": {"value": 8, "unit": "px"}}
  },
  "card-wide": {
    "$extends": "{card}",
    "gap": {"$type": "dimension", "$value": {"value": 4, "unit": "px"}}
  }
})";

static constexpr auto tok = crui::tokens<kept_out>;

// A read the compiler cannot fold: which text is asked for is known only at run time.
extern std::string_view a_text(int which);
std::string_view a_text(int which) {
  const auto* tokens = &tok;
  const std::string_view texts[] = {*tokens->family.body,
                                    *tokens->edge.style,
                                    tokens->text.title->font_family,
                                    tokens->text.title->extra_characters,
                                    *tokens->card.cppreflectui_vendor.flex_flow,
                                    tokens->card_wide.cppreflectui_extends.target};
  return texts[which];
}
