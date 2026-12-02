#include <crui/crui.hpp>

// An alias that names a group of the file it refers to, not a token.
constexpr char signal_like[] = R"({"color": {"$type": "color", "surface": {"$value": {"hex": "#ffffff"}}}})";
constexpr char project[] = R"({"tile": {"bg_color": {"$value": "{color}"}}})";
constexpr auto tok = crui::tokens_over<project, signal_like>;
