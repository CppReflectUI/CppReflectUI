#include <crui/crui.hpp>
#include <crui/resolver.hpp>

// A source that names a part of the resolver instead of a file.
constexpr char project[] = R"({"tile": {"bg_color": {"$value": "{color.surface}"}}})";
constexpr char day[] = R"({"color": {"$type": "color", "surface": {"$value": {"hex": "#ffffff", "colorSpace": "srgb", "components": [1, 1, 1]}}}})";
constexpr crui::token_files files{crui::token_file<"tokens.json", project>, crui::token_file<"day.json", day>};
constexpr char resolver[] = R"({"version": "2025.10", "sets": {"s": {"sources": [{"$ref": "#/sets/t"}]}}, "resolutionOrder": [{"$ref": "#/sets/s"}]})";
constexpr auto tok = crui::resolved_tokens<resolver, files>;
