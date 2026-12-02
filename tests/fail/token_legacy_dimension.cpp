// A dimension written "8px": the message names the token, the form found and the form expected.
#include <crui/crui.hpp>
constexpr char doc[] = R"({"s": {"$type": "dimension", "gap": {"$value": "8px"}}})";
constexpr auto tok = crui::tokens<doc>;
