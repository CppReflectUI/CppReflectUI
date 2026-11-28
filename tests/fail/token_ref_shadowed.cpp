// A token of the project at the path of a token of the file it refers to, in a project whose settings
// forbid that.
#include <lv/config.hpp>

template <>
inline constexpr lv::config lv::cfg<lv::override>{.allow = {.shadowed_tokens = false}};

#include <lv/lv.hpp>

constexpr char signal_like[] = R"({"color": {"$type": "color", "surface": {"$value": {"hex": "#ffffff"}}}})";
constexpr char project[] = R"({"color": {"$type": "color", "surface": {"$value": {"hex": "#000000"}}}})";
constexpr auto tok = lv::tokens_over<project, signal_like>;
