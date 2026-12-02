#include <crui/crui.hpp>
using namespace crui::units;
constinit crui::state turn{90 * deg};
constexpr auto ui = crui::widget<"image">({.rotation = crui::bind(turn)});
