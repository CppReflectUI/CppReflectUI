// A cubic bezier that is a number.
#include <crui/crui.hpp>
constexpr char doc[] = R"({"ease": {"out": {"$type": "cubicBezier", "$value": 5}}})";
constexpr auto tok = crui::tokens<doc>;
