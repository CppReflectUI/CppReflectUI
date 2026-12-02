// A dimension that is only a unit.
#include "legacy_tokens.hpp"
constexpr char doc[] = R"({"space": {"gap": {"$type": "dimension", "$value": "px"}}})";
constexpr auto tok = crui::tokens<doc, legacy_tokens>;
