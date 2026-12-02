// A token of the project at the path of a token of the file it refers to, in a project whose settings
// forbid that.
#include <crui/config.hpp>

template <>
inline constexpr crui::config crui::cfg<crui::override>{.allow = {.shadowed_tokens = false}};

#include <crui/crui.hpp>

constexpr char signal_like[] = R"({"color": {"$type": "color", "surface": {"$value": {"hex": "#ffffff"}}}})";
constexpr char project[] = R"({"color": {"$type": "color", "surface": {"$value": {"hex": "#000000"}}}})";
constexpr auto tok = crui::tokens_over<project, signal_like>;
