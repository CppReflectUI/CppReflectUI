#include <lv/lv.hpp>
#include <lv/resolver.hpp>

// resolutionOrder names a set that the document does not hold.
constexpr char project[] = R"({"tile": {"bg_color": {"$value": "{color.surface}"}}})";
constexpr char day[] = R"({"color": {"$type": "color", "surface": {"$value": {"hex": "#ffffff", "colorSpace": "srgb", "components": [1, 1, 1]}}}})";
constexpr lv::token_files files{lv::token_file<"tokens.json", project>, lv::token_file<"day.json", day>};
constexpr char resolver[] = R"({"version": "2025.10", "resolutionOrder": [{"$ref": "#/sets/none"}]})";
constexpr auto tok = lv::resolved_tokens<resolver, files>;
