// The dark file leaves out a property of the group: the message names it.
#include <crui/crui.hpp>
#include <crui/mode_look.hpp>

constexpr char day_json[] = {
#embed "mode_day.json"
    , 0};
constexpr char dark_json[] = {
#embed "mode_dark_other_shape.json"
    , 0};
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
