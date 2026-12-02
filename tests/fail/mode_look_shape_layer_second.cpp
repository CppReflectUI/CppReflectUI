// The second layer is another state in the dark file.
#include <crui/crui.hpp>
#include <crui/mode_look.hpp>

constexpr char day_json[] = R"({"tile": {"bg_color": {"$type": "color", "$value": {"hex": "#ffffff", "colorSpace": "srgb", "components": [1, 1, 1]}}, "checked": {"bg_color": {"$type": "color", "$value": {"hex": "#ffffff", "colorSpace": "srgb", "components": [1, 1, 1]}}}, "focused": {"bg_color": {"$type": "color", "$value": {"hex": "#ffffff", "colorSpace": "srgb", "components": [1, 1, 1]}}}}})";
constexpr char dark_json[] = R"({"tile": {"bg_color": {"$type": "color", "$value": {"hex": "#ffffff", "colorSpace": "srgb", "components": [1, 1, 1]}}, "checked": {"bg_color": {"$type": "color", "$value": {"hex": "#ffffff", "colorSpace": "srgb", "components": [1, 1, 1]}}}, "pressed": {"bg_color": {"$type": "color", "$value": {"hex": "#ffffff", "colorSpace": "srgb", "components": [1, 1, 1]}}}}})";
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
