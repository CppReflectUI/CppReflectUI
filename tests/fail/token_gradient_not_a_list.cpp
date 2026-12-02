// A gradient that is a number.
#include <crui/crui.hpp>
constexpr char doc[] = R"({"fill": {"sky": {"$type": "gradient", "$value": 5}}})";
constexpr auto tok = crui::tokens<doc>;
