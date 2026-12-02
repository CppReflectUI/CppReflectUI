#include <crui/crui.hpp>
constexpr char doc[] = {
#embed "tokens.json"
    , 0};
constexpr auto tok = crui::tokens<doc>;
constexpr auto s = crui::style({.radius = tok.color.primary});
