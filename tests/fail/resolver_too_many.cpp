#include <lv/lv.hpp>
#include <lv/resolver.hpp>

// One reading of more files than a token file refers to.
constexpr char project[] = R"({"tile": {"bg_color": {"$value": "{color.surface}"}}})";
constexpr char day[] = R"({"color": {"$type": "color", "surface": {"$value": {"hex": "#ffffff", "colorSpace": "srgb", "components": [1, 1, 1]}}}})";
constexpr char resolver[] = R"({"version": "2025.10", "sets": {"a": {"sources": [{"$ref": "day.json"}, {"$ref": "day.json"}, {"$ref": "day.json"}, {"$ref": "day.json"}, {"$ref": "day.json"}, {"$ref": "tokens.json"}]}}, "resolutionOrder": [{"$ref": "#/sets/a"}]})";
constexpr lv::token_files files{lv::token_file<"tokens.json", project>, lv::token_file<"day.json", day>};
constexpr auto tok = lv::resolved_tokens<resolver, files>;
