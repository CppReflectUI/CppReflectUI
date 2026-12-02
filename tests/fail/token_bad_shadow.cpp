#include "legacy_tokens.hpp"
constexpr char doc[] = {
#embed "bad_shadow.json"
    , 0};
constexpr auto tok = crui::tokens<doc, legacy_tokens>;
