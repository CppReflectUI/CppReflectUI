// A font weight that is no number and no name.
#include <crui/crui.hpp>
constexpr char doc[] = R"({"type": {"weight": {"$type": "fontWeight", "$value": "thin"}}})";
constexpr auto tok = crui::tokens<doc>;
