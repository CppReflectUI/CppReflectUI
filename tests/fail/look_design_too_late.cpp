// The registration comes after a look has read the design: like crui::cfg, it must come first.
#include <crui/look.hpp>
#include <crui/crui.hpp>

constexpr char tokens_json[] = {
#embed "look_tokens.json"
    , 0};
constexpr auto tok = crui::tokens<tokens_json>;

constexpr auto ui = crui::box({.style = crui::look<"tile">});

template <>
inline constexpr crui::design_of<decltype(tok)> crui::design<crui::override>{.tokens = tok};

int main() {}
