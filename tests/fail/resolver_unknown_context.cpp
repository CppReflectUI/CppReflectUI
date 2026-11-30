#include <lv/lv.hpp>
#include <lv/resolver.hpp>

// A context that the modifier does not have.
constexpr char project[] = R"({"tile": {"bg_color": {"$value": "{color.surface}"}}})";
constexpr char day[] = R"({"color": {"$type": "color", "surface": {"$value": {"hex": "#ffffff", "colorSpace": "srgb", "components": [1, 1, 1]}}}})";
constexpr char resolver[] = R"({"version": "2025.10", "modifiers": {"mode": {"contexts": {"day": [{"$ref": "day.json"}], "dusk": [{"$ref": "day.json"}]}, "default": "day"}}, "sets": {"project": {"sources": [{"$ref": "tokens.json"}]}}, "resolutionOrder": [{"$ref": "#/modifiers/mode"}, {"$ref": "#/sets/project"}]})";
constexpr lv::token_files files{lv::token_file<"tokens.json", project>, lv::token_file<"day.json", day>};
constexpr auto tok = lv::resolved_tokens<resolver, files, {.mode = "night"}>;
