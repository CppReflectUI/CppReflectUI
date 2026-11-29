#include <lv/lv.hpp>
#include <lv/resolver.hpp>

// "context" for "contexts", as two examples of the Resolver Module write it.
constexpr char project[] = R"({"tile": {"bg_color": {"$value": "{color.surface}"}}})";
constexpr char day[] = R"({"color": {"$type": "color", "surface": {"$value": {"hex": "#ffffff", "colorSpace": "srgb", "components": [1, 1, 1]}}}})";
constexpr char resolver[] = R"({"version": "2025.10", "modifiers": {"mode": {"context": {"day": [{"$ref": "day.json"}]}, "default": "day"}}, "sets": {"project": {"sources": [{"$ref": "tokens.json"}]}}, "resolutionOrder": [{"$ref": "#/modifiers/mode"}, {"$ref": "#/sets/project"}]})";
constexpr lv::token_files files{lv::token_file<"tokens.json", project>, lv::token_file<"day.json", day>};
constexpr auto tok = lv::resolved_tokens<resolver, files>;
