#include <crui/crui.hpp>
constexpr char doc[] = {
#embed "bad_alias.json"
    , 0};
constexpr auto tok = crui::tokens<doc>;
