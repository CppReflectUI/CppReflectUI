// A typography token for a color property.
#include <crui/look.hpp>

#include "legacy_tokens.hpp"

constexpr char tokens_json[] = {
#embed "look_bad.json"
    , 0};
constexpr auto tok = crui::tokens<tokens_json, legacy_tokens>;
template <>
inline constexpr crui::design_of<decltype(tok)> crui::design<crui::override>{.tokens = tok};

constexpr auto ui = crui::box({.style = crui::look<"font_for_color">});

int main() {}
