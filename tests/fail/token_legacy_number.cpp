// A bare number for a dimension: pixels before the standard, an object now.
#include <crui/crui.hpp>
constexpr char doc[] = R"({"s": {"$type": "dimension", "gap": {"$value": 8}}})";
constexpr auto tok = crui::tokens<doc>;
