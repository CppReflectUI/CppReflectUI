#include <crui/crui.hpp>

// An alias that neither the file nor the file it refers to holds.
constexpr char signal_like[] = R"({"color": {"$type": "color", "surface": {"$value": {"hex": "#ffffff"}}}})";
constexpr char project[] = R"({"tile": {"bg_color": {"$value": "{color.surfce}"}}})";
constexpr auto tok = crui::tokens_over<project, signal_like>;
