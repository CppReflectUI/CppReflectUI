// A duration in microseconds.
#include <crui/crui.hpp>
constexpr char doc[] = R"({"time": {"fast": {"$type": "duration", "$value": {"value": 2, "unit": "us"}}}})";
constexpr auto tok = crui::tokens<doc>;
