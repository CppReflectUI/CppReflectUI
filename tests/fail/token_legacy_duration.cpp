// A duration written "200ms".
#include <crui/crui.hpp>
constexpr char doc[] = R"({"t": {"$type": "duration", "fast": {"$value": "200ms"}}})";
constexpr auto tok = crui::tokens<doc>;
