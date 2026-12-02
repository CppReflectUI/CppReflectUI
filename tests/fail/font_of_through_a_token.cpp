// A font path that goes on after a token: a token holds no group.
#include <crui/look.hpp>

constexpr char tokens_json[] = {
#embed "look_tokens.json"
    , 0};
constexpr auto tok = crui::tokens<tokens_json>;
template <>
inline constexpr crui::design_of<decltype(tok)> crui::design<crui::override>{.tokens = tok};

constexpr auto font = crui::font_of<"text.label.big">;

int main() {}
