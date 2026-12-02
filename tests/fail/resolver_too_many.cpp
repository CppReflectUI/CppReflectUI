#include <crui/crui.hpp>
#include <crui/resolver.hpp>

// One reading of more files than a token file refers to.
constexpr char project[] = R"({"tile": {"bg_color": {"$value": "{color.surface}"}}})";
constexpr char day[] = R"({"color": {"$type": "color", "surface": {"$value": {"hex": "#ffffff", "colorSpace": "srgb", "components": [1, 1, 1]}}}})";
constexpr char resolver[] = R"({"version": "2025.10", "sets": {"a": {"sources": [{"$ref": "day.json"}, {"$ref": "day.json"}, {"$ref": "day.json"}, {"$ref": "day.json"}, {"$ref": "day.json"}, {"$ref": "tokens.json"}]}}, "resolutionOrder": [{"$ref": "#/sets/a"}]})";
constexpr crui::token_files files{crui::token_file<"tokens.json", project>, crui::token_file<"day.json", day>};
constexpr auto tok = crui::resolved_tokens<resolver, files>;
