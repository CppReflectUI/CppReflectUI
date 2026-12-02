// A typo in a variant, which is a sibling group.
#include <crui/look.hpp>
#include <crui/crui.hpp>

constexpr char tokens_json[] = {
#embed "look_tokens.json"
    , 0};
constexpr auto tok = crui::tokens<tokens_json>;
template <>
inline constexpr crui::design_of<decltype(tok)> crui::design<crui::override>{.tokens = tok};

constexpr auto ui = crui::box({.style = crui::look<"tile-pritn">});

int main() {}
