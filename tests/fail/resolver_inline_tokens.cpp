#include <crui/crui.hpp>
#include <crui/resolver.hpp>

// Tokens written in the resolver itself, which are not read yet.
constexpr char project[] = R"({"tile": {"bg_color": {"$value": "{color.surface}"}}})";
constexpr char day[] = R"({"color": {"$type": "color", "surface": {"$value": {"hex": "#ffffff", "colorSpace": "srgb", "components": [1, 1, 1]}}}})";
constexpr crui::token_files files{crui::token_file<"tokens.json", project>, crui::token_file<"day.json", day>};
constexpr char resolver[] = R"({"version": "2025.10", "sets": {"s": {"sources": [{"color": {}}]}}, "resolutionOrder": [{"$ref": "#/sets/s"}]})";
constexpr auto tok = crui::resolved_tokens<resolver, files>;
