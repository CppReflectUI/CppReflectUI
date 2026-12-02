// The dark file sets two properties that the day file leaves out: the message names the first.
#include <crui/crui.hpp>
#include <crui/mode_look.hpp>

constexpr char day_json[] = R"({"tile": {"bg_color": {"$type": "color", "$value": {"hex": "#ffffff", "colorSpace": "srgb", "components": [1, 1, 1]}}}})";
constexpr char dark_json[] = R"({"tile": {"bg_color": {"$type": "color", "$value": {"hex": "#ffffff", "colorSpace": "srgb", "components": [1, 1, 1]}}, "border_width": {"$type": "dimension", "$value": {"value": 4, "unit": "px"}}, "radius": {"$type": "dimension", "$value": {"value": 4, "unit": "px"}}}})";
constexpr auto day_tokens = crui::tokens<day_json>;
constexpr auto dark_tokens = crui::tokens<dark_json>;
struct day_design {};
struct dark_design {};
template <>
inline constexpr crui::design_of<decltype(day_tokens)> crui::design<day_design>{.tokens = day_tokens};
template <>
inline constexpr crui::design_of<decltype(dark_tokens)> crui::design<dark_design>{.tokens = dark_tokens};
template <>
inline constexpr crui::mode_designs_of<day_design, dark_design> crui::mode_designs<crui::override>{};

constexpr auto ui = crui::box({.look = crui::mode_look<"tile">});

int main() {}
