// A typo in the first name of a font: the message says it is not in the token file.
#include <crui/look.hpp>

constexpr char tokens_json[] = {
#embed "look_tokens.json"
    , 0};
constexpr auto tok = crui::tokens<tokens_json>;
template <>
inline constexpr crui::design_of<decltype(tok)> crui::design<crui::override>{.tokens = tok};

constexpr auto font = crui::font_of<"txt.label">;

int main() {}
