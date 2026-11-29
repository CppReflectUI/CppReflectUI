// The dark file sets two properties that the day file leaves out: the message names the first.
#include <lv/lv.hpp>
#include <lv/mode_look.hpp>

constexpr char day_json[] = R"({"tile": {"bg_color": {"$type": "color", "$value": {"hex": "#ffffff", "colorSpace": "srgb", "components": [1, 1, 1]}}}})";
constexpr char dark_json[] = R"({"tile": {"bg_color": {"$type": "color", "$value": {"hex": "#ffffff", "colorSpace": "srgb", "components": [1, 1, 1]}}, "border_width": {"$type": "dimension", "$value": {"value": 4, "unit": "px"}}, "radius": {"$type": "dimension", "$value": {"value": 4, "unit": "px"}}}})";
constexpr auto day_tokens = lv::tokens<day_json>;
constexpr auto dark_tokens = lv::tokens<dark_json>;
struct day_design {};
struct dark_design {};
template <>
inline constexpr lv::design_of<decltype(day_tokens)> lv::design<day_design>{.tokens = day_tokens};
template <>
inline constexpr lv::design_of<decltype(dark_tokens)> lv::design<dark_design>{.tokens = dark_tokens};
template <>
inline constexpr lv::mode_designs_of<day_design, dark_design> lv::mode_designs<lv::override>{};

constexpr auto ui = lv::box({.look = lv::mode_look<"tile">});

int main() {}
