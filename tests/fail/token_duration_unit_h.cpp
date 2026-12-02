// A duration in hours.
#include <crui/crui.hpp>
constexpr char doc[] = R"({"time": {"fast": {"$type": "duration", "$value": {"value": 2, "unit": "h"}}}})";
constexpr auto tok = crui::tokens<doc>;
