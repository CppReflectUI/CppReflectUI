#include <lv/lv.hpp>
#include <lv/resolver.hpp>

// A resolver that is no JSON.
constexpr char project[] = R"({"tile": {"bg_color": {"$value": "{color.surface}"}}})";
constexpr char day[] = R"({"color": {"$type": "color", "surface": {"$value": {"hex": "#ffffff", "colorSpace": "srgb", "components": [1, 1, 1]}}}})";
constexpr lv::token_files files{lv::token_file<"tokens.json", project>, lv::token_file<"day.json", day>};
constexpr char resolver[] = R"(not json)";
constexpr auto tok = lv::resolved_tokens<resolver, files>;
